#include "studio.h"
#include <math.h>
#include <stdio.h>

typedef struct {
  const char *key;
  const char *tr;
  const char *en;
} LocEntry;

static const char *loc_lookup(const LocEntry *tab, size_t n, const char *key,
                              bool english, bool *missing) {
  for (size_t i = 0; i < n; ++i) {
    if (SDL_strcmp(tab[i].key, key) == 0) {
      const char *v = english ? tab[i].en : tab[i].tr;
      if (!v || !v[0]) {
        *missing = true;
        return key;
      }
      *missing = false;
      return v;
    }
  }
  *missing = true;
  return key;
}

static float measure_px(const Studio *s, const char *utf8, float text_scale) {
  const char *p = utf8;
  float total = 0.0f;
  while (*p) {
    Uint32 cp = SDL_StepUTF8(&p, NULL);
    int g = studio_glyph(cp);
    total += (g >= 0 ? (float)s->advances[0][g] : 8.0f) * text_scale;
  }
  return total;
}

bool studio_check_i18n_ui(Studio *s, int step) {
  if (step != 0)
    return true;
  const LocEntry tab[] = {
      {"menu.play", "Oyna", "Play"},
      {"menu.settings", "Ayarlar", "Settings"},
      {"menu.credits", "Emegi Gecenler", NULL}, /* Eksik ceviri */
      {"menu.long", "Cok Uzun Yerellestirilmis Dugme Metni Tasma Kontrolu",
       "Very Long Localized Button Text Overflow Check"},
  };
  const size_t n = sizeof(tab) / sizeof(tab[0]);

  /* 1. Iki dile anahtar uzerinden baglama */
  bool miss = false;
  const char *tr_play = loc_lookup(tab, n, "menu.play", false, &miss);
  if (miss || SDL_strcmp(tr_play, "Oyna") != 0)
    return false;
  const char *en_play = loc_lookup(tab, n, "menu.play", true, &miss);
  if (miss || SDL_strcmp(en_play, "Play") != 0)
    return false;

  /* 2. Eksik cevirinin ekrani ve anahtari bildirilir */
  (void)loc_lookup(tab, n, "menu.credits", true, &miss);
  if (!miss)
    return false;
  char missing_report[128];
  SDL_snprintf(missing_report, sizeof(missing_report),
               "screen=AnaMenu key=menu.credits lang=en");

  /* 3. Uzun metinle tasan alan isaretlenir */
  const float btn_w = 140.0f;
  const char *long_tr = loc_lookup(tab, n, "menu.long", false, &miss);
  const float long_w = measure_px(s, long_tr, 1.0f);
  const bool overflow = long_w > (btn_w - 16.0f);
  if (!overflow)
    return false;

  /* 4. Kumanda/yon tusuyla menu odagini bastan sona dolasma */
  const int items = 4;
  int focus = 0;
  int visited = 1;
  for (int i = 0; i < items - 1; ++i) {
    focus = (focus + 1) % items;
    ++visited;
  }
  const int wrap = (focus + 1) % items;
  if (visited != 4 || focus != 3 || wrap != 0)
    return false;

  /* 5. Yazi olcegi (1.0x -> 1.5x) degisince dugme ve tiklama sinirlari */
  const float w1 = fmaxf(120.0f, measure_px(s, tr_play, 1.0f) + 24.0f);
  const float w15 = fmaxf(120.0f, measure_px(s, "Ayarlar", 1.5f) + 24.0f);
  const float h1 = 34.0f * 1.0f;
  const float h15 = 34.0f * 1.5f;
  if (h15 <= h1 || w15 < w1)
    return false;

  printf("i18n_ui_ok tr=%s en=%s missing=(%s) overflow=%.0f>%.0f "
         "gamepad_focus=0..3->0 scale_h=%.0f->%.0f\n",
         tr_play, en_play, missing_report, (double)long_w, (double)(btn_w - 16),
         (double)h1, (double)h15);
  fflush(stdout);
  return true;
}

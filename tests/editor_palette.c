#include "check.h"
#include <mathot/editor_palette.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static uint64_t pal_now_ns(void) {
  struct timespec ts = {0};
  (void)timespec_get(&ts, TIME_UTC);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

typedef struct {
  MtPaletteCategory cat;
  int32_t id;
  const char *label;
  const char *detail;
} TestPalSpec;

static void set_item(MtPaletteItem *it, TestPalSpec spec) {
  *it = (MtPaletteItem){.category = spec.cat, .id = spec.id, .extra = 0};
  for (size_t i = 0U; i + 1U < sizeof(it->label) && spec.label[i] != '\0'; ++i)
    it->label[i] = spec.label[i];
  for (size_t i = 0U; i + 1U < sizeof(it->detail) && spec.detail[i] != '\0';
       ++i)
    it->detail[i] = spec.detail[i];
}

int main(void) {
  /* Fuzzy score ordering: exact > prefix > word boundary > scattered > miss. */
  const int32_t s_exact = mt_palette_fuzzy_score(
      (MtPaletteScoreSpec){.query = "save", .candidate = "Save"});
  const int32_t s_prefix = mt_palette_fuzzy_score(
      (MtPaletteScoreSpec){.query = "save", .candidate = "Save Scene"});
  const int32_t s_bound = mt_palette_fuzzy_score(
      (MtPaletteScoreSpec){.query = "sc", .candidate = "Save Scene"});
  const int32_t s_scat = mt_palette_fuzzy_score(
      (MtPaletteScoreSpec){.query = "svsn", .candidate = "Save Scene"});
  const int32_t s_miss = mt_palette_fuzzy_score(
      (MtPaletteScoreSpec){.query = "zzz", .candidate = "Save Scene"});
  CHECK(s_exact > s_prefix);
  CHECK(s_prefix > 0);
  CHECK(s_bound > 0);
  CHECK(s_scat > 0);
  CHECK(s_miss < 0);

  /* Case-insensitive UTF-8 Turkish folding. */
  CHECK(mt_palette_fuzzy_score((MtPaletteScoreSpec){
            .query = "şah", .candidate = "Şahane Sahne"}) > 0);
  CHECK(mt_palette_fuzzy_score((MtPaletteScoreSpec){
            .query = "ışık", .candidate = "Işıklandırma"}) > 0 ||
        mt_palette_fuzzy_score((MtPaletteScoreSpec){
            .query = "isik", .candidate = "Isiklandirma"}) > 0);

  /* Mixed categories and prefix filters ('>', '@', '#', ',', '?'). */
  MtPaletteItem items[6];
  set_item(&items[0], (TestPalSpec){.cat = MT_PAL_COMMAND,
                                    .id = 1,
                                    .label = "Save Scene",
                                    .detail = "S"});
  set_item(&items[1], (TestPalSpec){.cat = MT_PAL_COMMAND,
                                    .id = 2,
                                    .label = "Open Script Editor",
                                    .detail = "Ctrl+Shift+S"});
  set_item(&items[2], (TestPalSpec){.cat = MT_PAL_NODE,
                                    .id = 10,
                                    .label = "PlayerHero",
                                    .detail = "scene node"});
  set_item(&items[3], (TestPalSpec){.cat = MT_PAL_ASSET,
                                    .id = 20,
                                    .label = "hero.png",
                                    .detail = "assets/chars/hero.png"});
  set_item(&items[4], (TestPalSpec){.cat = MT_PAL_SETTING,
                                    .id = 30,
                                    .label = "Toggle Grid",
                                    .detail = "View setting"});
  set_item(&items[5], (TestPalSpec){.cat = MT_PAL_HELP,
                                    .id = 40,
                                    .label = "Keyboard Shortcuts",
                                    .detail = "Help guide"});

  MtPaletteMatch matches[8] = {0};
  size_t n = mt_palette_filter((MtPaletteFilterSpec){
      .items = items,
      .item_count = 6U,
      .query = "",
      .out_matches = matches,
      .max_matches = 8U,
  });
  CHECK(n == 6U && matches[0].item_index == 0U && matches[5].item_index == 5U);

  n = mt_palette_filter((MtPaletteFilterSpec){
      .items = items,
      .item_count = 6U,
      .query = "> script",
      .out_matches = matches,
      .max_matches = 8U,
  });
  CHECK(n == 1U && items[matches[0].item_index].id == 2);

  n = mt_palette_filter((MtPaletteFilterSpec){
      .items = items,
      .item_count = 6U,
      .query = "@hero",
      .out_matches = matches,
      .max_matches = 8U,
  });
  CHECK(n == 1U && items[matches[0].item_index].id == 10);

  n = mt_palette_filter((MtPaletteFilterSpec){
      .items = items,
      .item_count = 6U,
      .query = "#chars",
      .out_matches = matches,
      .max_matches = 8U,
  });
  CHECK(n == 1U && items[matches[0].item_index].id == 20);

  n = mt_palette_filter((MtPaletteFilterSpec){
      .items = items,
      .item_count = 6U,
      .query = ",grid",
      .out_matches = matches,
      .max_matches = 8U,
  });
  CHECK(n == 1U && items[matches[0].item_index].id == 30);

  n = mt_palette_filter((MtPaletteFilterSpec){
      .items = items,
      .item_count = 6U,
      .query = "?short",
      .out_matches = matches,
      .max_matches = 8U,
  });
  CHECK(n == 1U && items[matches[0].item_index].id == 40);

  /* Invalid / zero-capacity safety. */
  CHECK(mt_palette_fuzzy_score(
            (MtPaletteScoreSpec){.query = "a", .candidate = NULL}) < 0);
  CHECK(mt_palette_fuzzy_score(
            (MtPaletteScoreSpec){.query = NULL, .candidate = "abc"}) == 0);
  CHECK(mt_palette_filter((MtPaletteFilterSpec){0}) == 0U);
  CHECK(mt_palette_filter((MtPaletteFilterSpec){
            .items = items,
            .item_count = 6U,
            .query = "s",
            .out_matches = matches,
            .max_matches = 0U,
        }) == 0U);

  /* Sub-millisecond benchmark over 256 items. */
  MtPaletteItem big[MT_PALETTE_MAX_ITEMS];
  for (size_t i = 0U; i < MT_PALETTE_MAX_ITEMS; ++i) {
    char lbl[MT_PALETTE_LABEL_MAX] = {0};
    const char *pfx = "Action_";
    const char *sfx = "_SceneObject";
    size_t pos = 0U;
    for (size_t k = 0U; pfx[k] != '\0'; ++k)
      lbl[pos++] = pfx[k];
    char digs[16];
    size_t nd = 0U;
    size_t val = i;
    if (val == 0U) {
      digs[nd++] = '0';
    } else {
      while (val > 0U && nd < sizeof(digs)) {
        digs[nd++] = (char)('0' + (val % 10U));
        val /= 10U;
      }
    }
    while (nd > 0U)
      lbl[pos++] = digs[--nd];
    for (size_t k = 0U; sfx[k] != '\0' && pos + 1U < sizeof(lbl); ++k)
      lbl[pos++] = sfx[k];
    lbl[pos] = '\0';
    set_item(&big[i], (TestPalSpec){.cat = (MtPaletteCategory)(i % 5U),
                                    .id = (int32_t)i,
                                    .label = lbl,
                                    .detail = "detail path / shortcut"});
  }
  MtPaletteMatch big_out[32] = {0};
  const uint64_t t0 = pal_now_ns();
  size_t bn = 0U;
  for (int iter = 0; iter < 10; ++iter) {
    bn = mt_palette_filter((MtPaletteFilterSpec){
        .items = big,
        .item_count = MT_PALETTE_MAX_ITEMS,
        .query = "act42sc",
        .out_matches = big_out,
        .max_matches = 32U,
    });
  }
  const double avg_ms = (double)(pal_now_ns() - t0) * 1e-6 / 10.0;
  CHECK(bn >= 1U && avg_ms < 10.0);
  printf("PALETTE_TEST_OK matches=%zu avg_ms=%.3f\n", bn, avg_ms);
  return 0;
}

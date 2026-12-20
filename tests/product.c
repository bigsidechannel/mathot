#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

static int test_audio_dsp(void) {
  const MtSpatialListener listener = {
      .position = {0.0F, 0.0F, 0.0F},
      .right = {1.0F, 0.0F, 0.0F},
  };
  const MtSpatialSource right_src = {
      .position = {4.0F, 0.0F, 0.0F},
      .ref_dist = 2.0F,
      .max_dist = 20.0F,
      .rolloff = 1.0F,
  };
  MtStereoGains gains = {0};
  if (mt_audio_spatial_gains(&listener, &right_src, &gains) != MT_SUCCESS) {
    return 1;
  }
  /* Kaynak sagda: sag kanal > sol kanal, zayiflama 2 / (2 + 2) = 0.5 */
  if (!near_f(gains.attenuation, 0.5F) || gains.right <= gains.left) {
    return 2;
  }

  const MtAudioMixer mixer = {
      .master = 0.8F,
      .music = 0.5F,
      .sfx = 1.0F,
      .voice = 0.75F,
      .muted = false,
  };
  float g = 0.0F;
  if (mt_audio_mixer_gain(&mixer, MT_AUDIO_BUS_MUSIC, &g) != MT_SUCCESS ||
      !near_f(g, 0.4F)) {
    return 3;
  }

  MtLowpassFilter lp = {0};
  if (mt_dsp_lowpass_init((MtLowpassSpec){1000.0F, 48000.0F}, &lp) !=
      MT_SUCCESS) {
    return 4;
  }
  float buf[4] = {1.0F, 1.0F, 1.0F, 1.0F};
  if (mt_dsp_lowpass_apply(&lp, buf, 4U) != MT_SUCCESS) {
    return 5;
  }
  if (!(buf[0] > 0.0F && buf[0] < buf[1] && buf[1] < buf[2] &&
        buf[2] < buf[3] && buf[3] < 1.0F)) {
    return 6;
  }
  return 0;
}

static int test_i18n(void) {
  MtI18n table = {0};
  if (mt_i18n_init(&table, "tr") != MT_SUCCESS) {
    return 1;
  }
  if (mt_i18n_add(&table, (MtI18nBinding){"tr", "menu.start", "Başla"}) !=
          MT_SUCCESS ||
      mt_i18n_add(&table, (MtI18nBinding){"en", "menu.start", "Start"}) !=
          MT_SUCCESS ||
      mt_i18n_add(&table, (MtI18nBinding){"tr", "shot.one", "1 atış"}) !=
          MT_SUCCESS ||
      mt_i18n_add(&table, (MtI18nBinding){"tr", "shot.many", "Çoklu atış"}) !=
          MT_SUCCESS) {
    return 2;
  }
  if (strcmp(mt_i18n_get(&table, "menu.start"), "Başla") != 0) {
    return 3;
  }
  if (strcmp(mt_i18n_get(&table, "missing.key"), "missing.key") != 0) {
    return 4;
  }
  if (strcmp(mt_i18n_plural(&table,
                            (MtI18nPluralQuery){"shot.one", "shot.many", 1U}),
             "1 atış") != 0 ||
      strcmp(mt_i18n_plural(&table,
                            (MtI18nPluralQuery){"shot.one", "shot.many", 3U}),
             "Çoklu atış") != 0) {
    return 5;
  }
  if (mt_i18n_set_locale(&table, "en") != MT_SUCCESS ||
      strcmp(mt_i18n_get(&table, "menu.start"), "Start") != 0) {
    return 6;
  }
  return 0;
}

static int test_accessibility(void) {
  MtAccessibility p = mt_accessibility_default();
  p.text_scale = 1.5F;
  float px = 0.0F;
  if (mt_accessibility_scale_font(&p, 16.0F, &px) != MT_SUCCESS ||
      !near_f(px, 24.0F)) {
    return 1;
  }

  const MtColor red = {1.0F, 0.0F, 0.0F, 1.0F};
  const MtColor prot =
      mt_color_accessibility(red, MT_COLORBLIND_PROTANOPIA, false);
  if (prot.r >= 0.9F || prot.g <= 0.4F) {
    return 2;
  }
  const MtColor hc = mt_color_accessibility((MtColor){0.7F, 0.3F, 0.5F, 1.0F},
                                            MT_COLORBLIND_NONE, true);
  if (!(hc.r > 0.7F && hc.g < 0.3F && near_f(hc.b, 0.5F))) {
    return 3;
  }
  return 0;
}

int main(void) {
  if (test_audio_dsp() != 0) {
    fputs("product: audio_dsp testi basarisiz\n", stderr);
    return 1;
  }
  if (test_i18n() != 0) {
    fputs("product: i18n testi basarisiz\n", stderr);
    return 2;
  }
  if (test_accessibility() != 0) {
    fputs("product: accessibility testi basarisiz\n", stderr);
    return 3;
  }
  return 0;
}

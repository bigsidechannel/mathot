#include <float.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

static int test_audio_dsp(void) {
  const MtSpatialListener listener = {
      .position = {0.0F, 0.0F},
      .right = {1.0F, 0.0F},
  };
  const MtSpatialSource right_src = {
      .position = {4.0F, 0.0F},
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

  /* 08.04: coklu veri yolu solo / mute / hata koruma */
  MtAudioBusMixer bmx = mt_audio_bus_mixer_default();
  bmx.master = 0.8F;
  bmx.buses[MT_AUDIO_BUS_MUSIC].volume = 0.5F;
  bmx.buses[MT_AUDIO_BUS_SFX].volume = 0.9F;
  bmx.buses[MT_AUDIO_BUS_VOICE].volume = 0.75F;
  if (mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_MUSIC, &g) != MT_SUCCESS ||
      !near_f(g, 0.4F)) {
    return 7;
  }
  bmx.buses[MT_AUDIO_BUS_SFX].solo = true;
  if (mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_MUSIC, &g) != MT_SUCCESS ||
      g != 0.0F ||
      mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_VOICE, &g) != MT_SUCCESS ||
      g != 0.0F ||
      mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_SFX, &g) != MT_SUCCESS ||
      !near_f(g, 0.72F)) {
    return 8;
  }
  bmx.buses[MT_AUDIO_BUS_VOICE].solo = true;
  if (mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_VOICE, &g) != MT_SUCCESS ||
      !near_f(g, 0.6F) ||
      mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_MUSIC, &g) != MT_SUCCESS ||
      g != 0.0F) {
    return 9;
  }
  bmx.buses[MT_AUDIO_BUS_SFX].muted = true;
  if (mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_SFX, &g) != MT_SUCCESS ||
      g != 0.0F) {
    return 10;
  }
  bmx.muted = true;
  if (mt_audio_bus_mixer_gain(&bmx, MT_AUDIO_BUS_VOICE, &g) != MT_SUCCESS ||
      g != 0.0F) {
    return 11;
  }
  float sentinel = 0.37F;
  MtAudioBusMixer bad_bmx = mt_audio_bus_mixer_default();
  bad_bmx.buses[MT_AUDIO_BUS_SFX].volume = NAN;
  if (mt_audio_bus_mixer_gain(NULL, MT_AUDIO_BUS_SFX, &sentinel) !=
          MT_ERROR_INVALID_ARGUMENT ||
      mt_audio_bus_mixer_gain(&bmx, (MtAudioBus)99, &sentinel) !=
          MT_ERROR_INVALID_ARGUMENT ||
      mt_audio_bus_mixer_gain(&bad_bmx, MT_AUDIO_BUS_MUSIC, &sentinel) !=
          MT_ERROR_INVALID_ARGUMENT ||
      !near_f(sentinel, 0.37F)) {
    return 12;
  }

  /* 08.05: hareketli kaynagin stereo panning ve mesafe zayiflamasi */
  static const float kXs[8] = {-8.0F, -4.0F, -2.0F, 0.0F,
                               2.0F,  4.0F,  8.0F,  25.0F};
  float prev_bal = -2.0F;
  MtStereoGains neg4 = {0};
  MtStereoGains pos4 = {0};
  for (size_t i = 0; i < 8U; ++i) {
    const MtSpatialSource mv = {
        .position = {kXs[i], 2.0F},
        .ref_dist = 2.0F,
        .max_dist = 20.0F,
        .rolloff = 1.0F,
    };
    MtStereoGains sg = {0};
    if (mt_audio_spatial_gains(&listener, &mv, &sg) != MT_SUCCESS) {
      return 13;
    }
    if (i < 7U) {
      const float bal = (sg.right - sg.left) / (sg.right + sg.left);
      if (bal <= prev_bal) {
        return 14;
      }
      prev_bal = bal;
      if (i == 1U) {
        neg4 = sg;
      } else if (i == 3U && !near_f(bal, 0.0F)) {
        return 15;
      } else if (i == 5U) {
        pos4 = sg;
      }
    } else if (sg.attenuation != 0.0F || sg.left != 0.0F || sg.right != 0.0F) {
      return 16;
    }
  }
  if (!near_f(neg4.left, pos4.right) || !near_f(neg4.right, pos4.left)) {
    return 17;
  }

  /* D9.8: buyuk koordinatlarda (dist_sq float tasmasi) sessiz zayiflama,
     uc frekanslarda lowpass alpha ve bozuk/NaN ornek korumasi */
  const MtSpatialSource far_src = {
      .position = {1.0e20F, 0.0F},
      .ref_dist = 2.0F,
      .max_dist = 100.0F,
      .rolloff = 1.0F,
  };
  const MtSpatialListener far_listener = {
      .position = {-1.0e20F, 0.0F},
      .right = {1.0F, 0.0F},
  };
  if (mt_audio_spatial_gains(&far_listener, &far_src, &gains) != MT_SUCCESS ||
      gains.attenuation != 0.0F || gains.left != 0.0F || gains.right != 0.0F) {
    return 18;
  }
  const MtSpatialSource nan_src = {
      .position = {NAN, 0.0F},
      .ref_dist = 2.0F,
      .max_dist = 10.0F,
      .rolloff = 1.0F,
  };
  if (mt_audio_spatial_gains(&listener, &nan_src, &gains) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 19;
  }

  MtLowpassFilter tiny_lp = {0};
  if (mt_dsp_lowpass_init((MtLowpassSpec){FLT_TRUE_MIN, FLT_TRUE_MIN},
                          &tiny_lp) != MT_SUCCESS ||
      !isfinite(tiny_lp.alpha) || tiny_lp.alpha < 0.0F ||
      tiny_lp.alpha > 1.0F) {
    return 20;
  }
  float nan_buf[2] = {0.5F, NAN};
  const float prev_state = lp.state;
  if (mt_dsp_lowpass_apply(&lp, nan_buf, 2U) != MT_ERROR_INVALID_ARGUMENT ||
      lp.state != prev_state || nan_buf[0] != 0.5F) {
    return 21;
  }
  MtLowpassFilter bad_state_lp = {.alpha = 0.5F, .state = NAN};
  float ok_buf[1] = {0.25F};
  if (mt_dsp_lowpass_apply(&bad_state_lp, ok_buf, 1U) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 22;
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

  /* 09.06: parlaklik, WCAG karsitlik orani ve gri tonlama. */
  const MtColor white = {1.0F, 1.0F, 1.0F, 1.0F};
  const MtColor black = {0.0F, 0.0F, 0.0F, 1.0F};
  if (!near_f(mt_color_luminance(white), 1.0F) ||
      !near_f(mt_color_luminance(black), 0.0F) ||
      !near_f(mt_color_luminance((MtColor){NAN, -2.0F, 5.0F, 1.0F}), 0.0722F)) {
    return 4;
  }
  const float bw_ratio = mt_color_contrast_ratio((MtColorPair){white, black});
  const float same_ratio = mt_color_contrast_ratio((MtColorPair){white, white});
  if (!near_f(bw_ratio, 21.0F) || !near_f(same_ratio, 1.0F)) {
    return 5;
  }
  const MtColor focus_fg = {0.95F, 0.97F, 1.0F, 1.0F};
  const MtColor focus_bg = {0.12F, 0.15F, 0.20F, 1.0F};
  if (mt_color_contrast_ratio((MtColorPair){focus_fg, focus_bg}) < 4.5F) {
    return 6;
  }
  const MtColor gray = mt_color_grayscale((MtColor){0.2F, 0.6F, 0.4F, 0.8F});
  const float expected_l =
      (0.2126F * 0.2F) + (0.7152F * 0.6F) + (0.0722F * 0.4F);
  if (!near_f(gray.r, expected_l) || !near_f(gray.g, expected_l) ||
      !near_f(gray.b, expected_l) || !near_f(gray.a, 0.8F)) {
    return 7;
  }
  const MtColor deut =
      mt_color_accessibility(focus_fg, MT_COLORBLIND_DEUTERANOPIA, true);
  const MtColor trit =
      mt_color_accessibility(focus_fg, MT_COLORBLIND_TRITANOPIA, true);
  if (mt_color_contrast_ratio((MtColorPair){deut, focus_bg}) < 4.5F ||
      mt_color_contrast_ratio((MtColorPair){trit, focus_bg}) < 4.5F) {
    return 8;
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

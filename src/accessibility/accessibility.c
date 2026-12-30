#include <math.h>
#include <mathot/accessibility.h>

static float clamp01(float v) {
  if (!isfinite(v) || v < 0.0F) {
    return 0.0F;
  }
  if (v > 1.0F) {
    return 1.0F;
  }
  return v;
}

MtAccessibility mt_accessibility_default(void) {
  return (MtAccessibility){
      .text_scale = 1.0F,
      .reduced_motion = false,
      .high_contrast = false,
      .colorblind_mode = MT_COLORBLIND_NONE,
  };
}

MtResult mt_accessibility_scale_font(const MtAccessibility *profile,
                                     float base_px, float *out_px) {
  if (!profile || !out_px || !isfinite(base_px) || base_px <= 0.0F ||
      !isfinite(profile->text_scale) || profile->text_scale < 0.75F ||
      profile->text_scale > 2.5F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_px = base_px * profile->text_scale;
  return MT_SUCCESS;
}

MtColor mt_color_accessibility(MtColor color, MtColorblindMode mode,
                               bool high_contrast) {
  float r = clamp01(color.r);
  float g = clamp01(color.g);
  float b = clamp01(color.b);
  const float a = clamp01(color.a);

  if (mode == MT_COLORBLIND_PROTANOPIA) {
    const float nr = (0.567F * r) + (0.433F * g);
    const float ng = (0.558F * r) + (0.442F * g);
    const float nb = (0.242F * g) + (0.758F * b);
    r = nr;
    g = ng;
    b = nb;
  } else if (mode == MT_COLORBLIND_DEUTERANOPIA) {
    const float nr = (0.625F * r) + (0.375F * g);
    const float ng = (0.700F * r) + (0.300F * g);
    const float nb = (0.300F * g) + (0.700F * b);
    r = nr;
    g = ng;
    b = nb;
  } else if (mode == MT_COLORBLIND_TRITANOPIA) {
    const float nr = (0.950F * r) + (0.050F * g);
    const float ng = (0.433F * g) + (0.567F * b);
    const float nb = (0.475F * g) + (0.525F * b);
    r = nr;
    g = ng;
    b = nb;
  }

  if (high_contrast) {
    r = clamp01(((r - 0.5F) * 1.35F) + 0.5F);
    g = clamp01(((g - 0.5F) * 1.35F) + 0.5F);
    b = clamp01(((b - 0.5F) * 1.35F) + 0.5F);
  }

  return (MtColor){clamp01(r), clamp01(g), clamp01(b), a};
}

float mt_color_luminance(MtColor color) {
  const float r = clamp01(color.r);
  const float g = clamp01(color.g);
  const float b = clamp01(color.b);
  return (0.2126F * r) + (0.7152F * g) + (0.0722F * b);
}

float mt_color_contrast_ratio(MtColorPair pair) {
  const float l1 = mt_color_luminance(pair.foreground);
  const float l2 = mt_color_luminance(pair.background);
  const float hi = fmaxf(l1, l2);
  const float lo = fminf(l1, l2);
  return (hi + 0.05F) / (lo + 0.05F);
}

MtColor mt_color_grayscale(MtColor color) {
  const float l = mt_color_luminance(color);
  return (MtColor){l, l, l, clamp01(color.a)};
}

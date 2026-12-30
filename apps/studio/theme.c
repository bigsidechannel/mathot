#include "theme.h"
#include <math.h>

const StudioTheme studio_theme_obsidian_dark = {
    .background = 0x111111U,
    .panel = 0x191919U,
    .surface = 0x232323U,
    .hover = 0x2D2D2DU,
    .active = 0x282828U,
    .disabled = 0x1D1D1DU,

    .border = 0x2C2C2CU,
    .border_disabled = 0x222222U,
    .separator = 0x252525U,

    .text_primary = 0xE6E6E6U,
    .text_secondary = 0x9E9E9EU,
    .text_muted = 0x686868U,
    .text_on_accent = 0xFFFFFFU,

    .focus = 0x2D7FF9U,
    .focus_hover = 0x243E66U,
    .focus_tint = 0x1C304DU,
    .focus_active = 0x256CE0U,

    .play = 0x2EA043U,
    .play_hover = 0x39B44FU,
    .play_tint = 0x1B2E20U,

    .pause = 0xD29922U,
    .pause_hover = 0xE1A832U,
    .pause_tint = 0x2E2718U,

    .stop = 0xD94A4AU,
    .stop_hover = 0xE65D5DU,
    .stop_tint = 0x321D1DU,

    .axis_x = 0xE05252U,
    .axis_y = 0x4BB543U,
    .axis_rotation = 0x4C8BF5U,

    .space_xs = 4.0f,
    .space_sm = 8.0f,
    .space_md = 12.0f,

    .radius_control = 4.0f,
    .radius_card = 6.0f,

    .icon_md = 16.0f,
    .icon_sm = 14.0f,

    .border_width = 1.0f,
    .accent_bar_width = 2.0f,
    .focus_ring_width = 2.0f,

    .overlay_alpha = 0.88f,
    .scrim_alpha = 0.62f,
    .grid_alpha = 0.085f,
};

static float srgb_to_linear(uint32_t channel_byte) {
  const float v = (float)(channel_byte & 0xFFU) / 255.0f;
  return v < 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

const StudioTheme *studio_theme_current(void) {
  return &studio_theme_obsidian_dark;
}

MtColor studio_theme_color(uint32_t rgb, float alpha) {
  const float a = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
  return (MtColor){srgb_to_linear(rgb >> 16), srgb_to_linear(rgb >> 8),
                   srgb_to_linear(rgb), a};
}

bool studio_theme_validate(const StudioTheme *t) {
  if (!t)
    return false;
  return t->background == 0x111111U && t->panel == 0x191919U &&
         t->surface == 0x232323U && t->hover == 0x2D2D2DU &&
         t->border == 0x2C2C2CU && t->separator == 0x252525U &&
         t->text_primary == 0xE6E6E6U && t->text_secondary == 0x9E9E9EU &&
         t->text_muted == 0x686868U && t->focus == 0x2D7FF9U &&
         t->play == 0x2EA043U && t->pause == 0xD29922U &&
         t->stop == 0xD94A4AU && t->axis_x == 0xE05252U &&
         t->axis_y == 0x4BB543U && t->axis_rotation == 0x4C8BF5U &&
         t->space_xs == 4.0f && t->space_sm == 8.0f && t->space_md == 12.0f &&
         t->radius_control == 4.0f && t->radius_card == 6.0f &&
         t->icon_md == 16.0f && t->icon_sm == 14.0f &&
         t->border_width == 1.0f && t->accent_bar_width == 2.0f &&
         t->focus_ring_width == 2.0f && t->overlay_alpha > 0.0f &&
         t->overlay_alpha <= 1.0f && t->scrim_alpha > 0.0f &&
         t->scrim_alpha <= 1.0f && t->grid_alpha > 0.0f &&
         t->grid_alpha <= 1.0f;
}

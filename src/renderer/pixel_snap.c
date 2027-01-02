#include "pixel_snap.h"

#include <math.h>

static constexpr float MT_PIXEL_MIN_ZOOM = 8.0f;
static constexpr float MT_PIXEL_UNIT_PX = 12.0f;

static float safe_finite(float v, float fallback) {
  return isfinite(v) ? v : fallback;
}

static float safe_positive(float v, float fallback) {
  return (isfinite(v) && v > 0.0f) ? v : fallback;
}

static int compute_integer_scale(float view_w, float view_h, int base_w,
                                 int base_h) {
  if (!isfinite(view_w) || !isfinite(view_h) || view_w < 1.0f ||
      view_h < 1.0f || base_w <= 0 || base_h <= 0)
    return 1;
  const int vw = (int)view_w;
  const int vh = (int)view_h;
  const int sx = vw / base_w;
  const int sy = vh / base_h;
  const int s = sx < sy ? sx : sy;
  return s < 1 ? 1 : s;
}

MtViewScaleResult mt_view_resolve_scale(MtViewScaleQuery query) {
  const float fallback_home =
      (isfinite(query.view_w) && query.view_w > 0.0f &&
       isfinite(query.view_h) && query.view_h > 0.0f)
          ? fminf(query.view_w / 16.0f, query.view_h / 9.0f)
          : 1.0f;
  const float home = safe_positive(query.edit_home_zoom, fallback_home);
  const float edit_z = safe_positive(query.edit_zoom, home);

  MtViewScaleResult out = {
      .mode = query.mode == MT_VIEW_SCALE_GAME ? MT_VIEW_SCALE_GAME
                                               : MT_VIEW_SCALE_EDIT,
      .effective_zoom = edit_z,
      .edit_zoom_ratio = edit_z / home,
      .game_zoom_ratio = edit_z / home,
      .integer_scale = 0,
      .uses_integer_scale = false,
      .game_pixel_perfect = false,
  };

  if (out.mode == MT_VIEW_SCALE_GAME) {
    out.game_pixel_perfect = query.game_pixel_perfect;
    if (query.game_pixel_perfect && query.base_width > 0 &&
        query.base_height > 0) {
      const int iscale = compute_integer_scale(
          query.view_w, query.view_h, query.base_width, query.base_height);
      out.integer_scale = iscale;
      out.uses_integer_scale = true;
      out.effective_zoom =
          fmaxf(MT_PIXEL_MIN_ZOOM, (float)iscale * MT_PIXEL_UNIT_PX);
    } else {
      const float gz = safe_positive(query.game_zoom, 1.0f);
      out.effective_zoom = edit_z * gz;
    }
    out.game_zoom_ratio = out.effective_zoom / home;
  }

  return out;
}

float mt_view_texture_scale_ratio(float drawn_px, uint32_t tex_px) {
  if (!isfinite(drawn_px) || drawn_px <= 0.0f || tex_px == 0U)
    return 0.0f;
  return drawn_px / (float)tex_px;
}

bool mt_pixel_should_snap(MtPixelAlignProfile profile,
                          bool game_pixel_perfect) {
  if (profile == MT_PIXEL_PROFILE_SMOOTH_2D)
    return false;
  if (profile == MT_PIXEL_PROFILE_PIXEL_ART)
    return true;
  return game_pixel_perfect;
}

MtPixelAlignOrigin mt_pixel_align_origin(float view_cx, float view_cy,
                                         float cam_x, float cam_y, float zoom) {
  const float cx = safe_finite(view_cx, 0.0f);
  const float cy = safe_finite(view_cy, 0.0f);
  const float px = safe_finite(cam_x, 0.0f);
  const float py = safe_finite(cam_y, 0.0f);
  const float z = safe_positive(zoom, 1.0f);
  const float sx = cx - px * z;
  const float sy = cy + py * z;
  return (MtPixelAlignOrigin){
      .smooth_x = sx,
      .smooth_y = sy,
      .snapped_x = roundf(sx),
      .snapped_y = roundf(sy),
  };
}

MtPixelSpritePlacement mt_pixel_align_sprite(MtPixelAlignOrigin origin,
                                             MtPixelSpriteInput input) {
  const float z = safe_positive(input.zoom, 1.0f);
  const float wx = safe_finite(input.world_x, 0.0f);
  const float wy = safe_finite(input.world_y, 0.0f);
  const float raw_w = fabsf(safe_finite(input.scale_x, 0.0f)) * z;
  const float raw_h = fabsf(safe_finite(input.scale_y, 0.0f)) * z;
  const bool snap =
      mt_pixel_should_snap(input.profile, input.game_pixel_perfect);

  if (!snap) {
    return (MtPixelSpritePlacement){
        .center_x = safe_finite(origin.smooth_x, 0.0f) + wx * z,
        .center_y = safe_finite(origin.smooth_y, 0.0f) - wy * z,
        .size_w = raw_w,
        .size_h = raw_h,
        .snapped = false,
    };
  }

  const float sw = raw_w > 0.0f ? fmaxf(1.0f, roundf(raw_w)) : 0.0f;
  const float sh = raw_h > 0.0f ? fmaxf(1.0f, roundf(raw_h)) : 0.0f;
  const float odd_x = (((int)sw & 1) != 0) ? 0.5f : 0.0f;
  const float odd_y = (((int)sh & 1) != 0) ? 0.5f : 0.0f;
  return (MtPixelSpritePlacement){
      .center_x = safe_finite(origin.snapped_x, 0.0f) + roundf(wx * z) + odd_x,
      .center_y = safe_finite(origin.snapped_y, 0.0f) - roundf(wy * z) + odd_y,
      .size_w = sw,
      .size_h = sh,
      .snapped = true,
  };
}

MtPixelTileRect mt_pixel_align_tile_rect(MtPixelAlignOrigin origin,
                                         MtPixelTileInput input) {
  const float z = safe_positive(input.zoom, 1.0f);
  const float wx = safe_finite(input.world_x, 0.0f);
  const float wy = safe_finite(input.world_y, 0.0f);
  const float ww = fmaxf(0.0f, safe_finite(input.world_w, 0.0f));
  const float wh = fmaxf(0.0f, safe_finite(input.world_h, 0.0f));
  const bool snap =
      mt_pixel_should_snap(input.profile, input.game_pixel_perfect);

  if (!snap) {
    return (MtPixelTileRect){
        .x = safe_finite(origin.smooth_x, 0.0f) + wx * z,
        .y = safe_finite(origin.smooth_y, 0.0f) - (wy + wh) * z,
        .width = ww * z,
        .height = wh * z,
        .snapped = false,
    };
  }

  const float lx0 = roundf(wx * z);
  const float lx1 = roundf((wx + ww) * z);
  const float ly0 = roundf((wy + wh) * z);
  const float ly1 = roundf(wy * z);
  return (MtPixelTileRect){
      .x = safe_finite(origin.snapped_x, 0.0f) + lx0,
      .y = safe_finite(origin.snapped_y, 0.0f) - ly0,
      .width = ww > 0.0f ? fmaxf(1.0f, lx1 - lx0) : 0.0f,
      .height = wh > 0.0f ? fmaxf(1.0f, ly0 - ly1) : 0.0f,
      .snapped = true,
  };
}

void mt_pixel_align_parallax_pos(float raw_x, float raw_y,
                                 MtPixelAlignProfile profile,
                                 bool game_pixel_perfect, float *out_x,
                                 float *out_y) {
  const float rx = safe_finite(raw_x, 0.0f);
  const float ry = safe_finite(raw_y, 0.0f);
  const bool snap = mt_pixel_should_snap(profile, game_pixel_perfect);
  if (out_x)
    *out_x = snap ? roundf(rx) : rx;
  if (out_y)
    *out_y = snap ? roundf(ry) : ry;
}

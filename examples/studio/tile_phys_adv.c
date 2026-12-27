#include "engine_systems.h"

#include <math.h>
#include <string.h>

static bool tile_matches(const uint8_t *grid, int w, int h, int x, int y,
                         uint8_t tile_id) {
  if (!grid || x < 0 || y < 0 || x >= w || y >= h)
    return false;
  return grid[y * w + x] == tile_id;
}

uint8_t studio_autotile_mask4(const uint8_t *grid, int w, int h, int x, int y,
                              uint8_t tile_id) {
  uint8_t m = 0U;
  if (tile_matches(grid, w, h, x, y - 1, tile_id))
    m |= 1U; /* N */
  if (tile_matches(grid, w, h, x + 1, y, tile_id))
    m |= 2U; /* E */
  if (tile_matches(grid, w, h, x, y + 1, tile_id))
    m |= 4U; /* S */
  if (tile_matches(grid, w, h, x - 1, y, tile_id))
    m |= 8U; /* W */
  return m;
}

uint8_t studio_autotile_mask8(const uint8_t *grid, int w, int h, int x, int y,
                              uint8_t tile_id) {
  const uint8_t c = studio_autotile_mask4(grid, w, h, x, y, tile_id);
  uint8_t m = c;
  /* Diagonal corners only count when both adjacent cardinals match */
  if ((c & (1U | 2U)) == (1U | 2U) &&
      tile_matches(grid, w, h, x + 1, y - 1, tile_id))
    m |= 16U; /* NE */
  if ((c & (2U | 4U)) == (2U | 4U) &&
      tile_matches(grid, w, h, x + 1, y + 1, tile_id))
    m |= 32U; /* SE */
  if ((c & (4U | 8U)) == (4U | 8U) &&
      tile_matches(grid, w, h, x - 1, y + 1, tile_id))
    m |= 64U; /* SW */
  if ((c & (8U | 1U)) == (8U | 1U) &&
      tile_matches(grid, w, h, x - 1, y - 1, tile_id))
    m |= 128U; /* NW */
  return m;
}

int studio_autotile_blob47_index(uint8_t mask8) {
  /* Canonical 47-tile Wang/blob lookup table mapping masked 8-bit states */
  static const uint8_t kCanonical[47] = {
      0,   1,   2,   3,   4,   5,   6,   7,   8,   9,   10,  11,
      12,  13,  14,  15,  19,  23,  27,  31,  38,  39,  46,  47,
      55,  63,  76,  77,  78,  79,  95,  110, 111, 127, 137, 139,
      141, 143, 155, 159, 175, 191, 205, 207, 223, 239, 255};
  for (int i = 0; i < 47; ++i) {
    if (kCanonical[i] == mask8)
      return i;
  }
  return (int)(mask8 & 15U);
}

StudioChunkRange studio_tilemap_visible_chunks(int map_w, int map_h,
                                               int chunk_size, float tile_size,
                                               MtRect view_world) {
  StudioChunkRange r = {0, 0, -1, -1, 0};
  if (map_w <= 0 || map_h <= 0 || chunk_size <= 0 || !isfinite(tile_size) ||
      tile_size <= 0.0f || view_world.width <= 0.0f ||
      view_world.height <= 0.0f)
    return r;
  const int max_cx = (map_w - 1) / chunk_size;
  const int max_cy = (map_h - 1) / chunk_size;
  const float chunk_world = (float)chunk_size * tile_size;
  int cx0 = (int)floorf(view_world.x / chunk_world);
  int cy0 = (int)floorf(view_world.y / chunk_world);
  int cx1 = (int)floorf((view_world.x + view_world.width) / chunk_world);
  int cy1 = (int)floorf((view_world.y + view_world.height) / chunk_world);
  if (cx1 < 0 || cy1 < 0 || cx0 > max_cx || cy0 > max_cy)
    return r;
  if (cx0 < 0)
    cx0 = 0;
  if (cy0 < 0)
    cy0 = 0;
  if (cx1 > max_cx)
    cx1 = max_cx;
  if (cy1 > max_cy)
    cy1 = max_cy;
  r.cx0 = cx0;
  r.cy0 = cy0;
  r.cx1 = cx1;
  r.cy1 = cy1;
  r.visible_chunks = (cx1 - cx0 + 1) * (cy1 - cy0 + 1);
  return r;
}

StudioPhysMaterial studio_phys_material_preset(StudioPhysMaterialKind kind) {
  switch (kind) {
  case STUDIO_PMAT_ICE:
    return (StudioPhysMaterial){STUDIO_PMAT_ICE, 0.04f, 0.0f};
  case STUDIO_PMAT_BOUNCY:
    return (StudioPhysMaterial){STUDIO_PMAT_BOUNCY, 0.30f, 0.85f};
  case STUDIO_PMAT_STICKY:
    return (StudioPhysMaterial){STUDIO_PMAT_STICKY, 1.0f, 0.0f};
  case STUDIO_PMAT_DEFAULT:
  default:
    return (StudioPhysMaterial){STUDIO_PMAT_DEFAULT, 0.55f, 0.10f};
  }
}

bool studio_phys_oneway_collide(float prev_bottom_y, float curr_bottom_y,
                                float platform_top_y, float vel_y, bool y_up) {
  const float eps = 1e-3f;
  if (y_up) {
    return vel_y <= 0.0f && prev_bottom_y >= platform_top_y - eps &&
           curr_bottom_y <= platform_top_y + eps;
  }
  return vel_y >= 0.0f && prev_bottom_y <= platform_top_y + eps &&
         curr_bottom_y >= platform_top_y - eps;
}

MtVec2 studio_phys_project_slope(MtVec2 velocity, MtVec2 surface_normal,
                                 float max_slope_deg, bool *walkable) {
  const float len = sqrtf(surface_normal.x * surface_normal.x +
                          surface_normal.y * surface_normal.y);
  if (len < 1e-6f) {
    if (walkable)
      *walkable = false;
    return velocity;
  }
  const MtVec2 n = {surface_normal.x / len, surface_normal.y / len};
  const float cos_angle = fabsf(n.y);
  const float cos_max = cosf(max_slope_deg * 3.14159265f / 180.0f);
  const bool ok_slope = cos_angle >= cos_max - 1e-4f;
  if (walkable)
    *walkable = ok_slope;
  const float dot = velocity.x * n.x + velocity.y * n.y;
  return (MtVec2){velocity.x - dot * n.x, velocity.y - dot * n.y};
}

void studio_platformer_init(StudioPlatformerBody *b) {
  if (!b)
    return;
  memset(b, 0, sizeof *b);
  b->coyote_duration = 0.12f;
  b->jump_buffer_duration = 0.12f;
  b->jump_speed = 9.5f;
  b->gravity = -24.0f;
  b->max_slope_deg = 45.0f;
}

bool studio_platformer_step(StudioPlatformerBody *b, bool grounded_now,
                            bool jump_pressed, float move_x, float move_speed,
                            float dt) {
  if (!b || !isfinite(dt) || dt <= 0.0f)
    return false;
  b->grounded = grounded_now;
  if (grounded_now)
    b->coyote_timer = b->coyote_duration;
  else if (b->coyote_timer > 0.0f)
    b->coyote_timer = b->coyote_timer - dt > 0.0f ? b->coyote_timer - dt : 0.0f;

  if (jump_pressed)
    b->jump_buffer_timer = b->jump_buffer_duration;
  else if (b->jump_buffer_timer > 0.0f)
    b->jump_buffer_timer =
        b->jump_buffer_timer - dt > 0.0f ? b->jump_buffer_timer - dt : 0.0f;

  b->vel.x = move_x * move_speed;
  bool jumped = false;
  if (b->jump_buffer_timer > 0.0f && b->coyote_timer > 0.0f) {
    b->vel.y = b->jump_speed;
    b->coyote_timer = 0.0f;
    b->jump_buffer_timer = 0.0f;
    b->grounded = false;
    jumped = true;
  } else if (!b->grounded) {
    b->vel.y += b->gravity * dt;
  }
  b->pos.x += b->vel.x * dt;
  b->pos.y += b->vel.y * dt;
  return jumped;
}

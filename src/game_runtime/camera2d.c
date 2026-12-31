#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint64_t cam_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static float clampf(float v, float lo, float hi) {
  if (!isfinite(v) || v < lo)
    return lo;
  if (v > hi)
    return hi;
  return v;
}

static float next_signed_rand(uint32_t *state) {
  uint32_t x = *state ? *state : 2463534242U;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return ((float)(x & 0xFFFFU) / 32767.5f) - 1.0f;
}

void studio_camera2d_init(StudioCamera2D *c) {
  if (!c)
    return;
  memset(c, 0, sizeof *c);
  c->zoom = 1.0f;
  c->damping = 8.0f;
  c->base_width = 320;
  c->base_height = 180;
  c->shake_decay = 2.5f;
  c->shake_max_offset = 0.35f;
  c->shake_seed = 0x5A17C2D1U;
}

void studio_camera2d_add_trauma(StudioCamera2D *c, float amount) {
  if (!c || !isfinite(amount) || amount <= 0.0f)
    return;
  c->shake_trauma = clampf(c->shake_trauma + amount, 0.0f, 1.0f);
}

static void step_shake(StudioCamera2D *c, float dt) {
  if (c->shake_trauma > 0.0f) {
    const float shake = c->shake_trauma * c->shake_trauma;
    c->shake_offset.x =
        c->shake_max_offset * shake * next_signed_rand(&c->shake_seed);
    c->shake_offset.y =
        c->shake_max_offset * shake * next_signed_rand(&c->shake_seed);
    c->shake_trauma = clampf(c->shake_trauma - c->shake_decay * dt, 0.0f, 1.0f);
  } else {
    c->shake_offset = (MtVec2){0.0f, 0.0f};
  }
}

static void step_zones(StudioCamera2D *c, MtVec2 target_pos, float dt,
                       MtVec2 view_world) {
  MtCameraZone2 raw[STUDIO_CAM_ZONE_MAX];
  for (int i = 0; i < c->zone_count; ++i)
    raw[i] = c->zones[i].zone;
  if (!c->zone_rig_initialized) {
    if (mt_camera_zone_rig_init(&c->zone_rig, c->pos,
                                c->zoom > 0.0f ? c->zoom : 1.0f) != MT_SUCCESS)
      return;
    c->zone_rig_initialized = true;
  }
  const MtCameraZoneStep2 step = {.target_pos = target_pos,
                                  .view_world = view_world,
                                  .deadzone = c->deadzone,
                                  .damping = c->damping,
                                  .dt = dt};
  if (mt_camera_zone_rig_step(&c->zone_rig, raw, (size_t)c->zone_count, step) !=
      MT_SUCCESS)
    return;
  c->pos = c->zone_rig.pos;
  c->zoom = c->zone_rig.zoom;
}

void studio_camera2d_step(StudioCamera2D *c, MtVec2 target_pos, bool has_target,
                          float dt) {
  if (!c || !isfinite(dt) || dt <= 0.0f)
    return;
  if (c->zone_count > 0 && has_target) {
    step_zones(c, target_pos, dt, (MtVec2){16.0f, 9.0f});
  } else {
    if (has_target) {
      float desired_x = c->pos.x;
      float desired_y = c->pos.y;
      const float dx = target_pos.x - c->pos.x;
      const float dy = target_pos.y - c->pos.y;
      if (dx > c->deadzone.x)
        desired_x = target_pos.x - c->deadzone.x;
      else if (dx < -c->deadzone.x)
        desired_x = target_pos.x + c->deadzone.x;
      if (dy > c->deadzone.y)
        desired_y = target_pos.y - c->deadzone.y;
      else if (dy < -c->deadzone.y)
        desired_y = target_pos.y + c->deadzone.y;

      if (c->damping <= 0.0f) {
        c->pos.x = desired_x;
        c->pos.y = desired_y;
      } else {
        const float t = 1.0f - expf(-c->damping * dt);
        c->pos.x += (desired_x - c->pos.x) * t;
        c->pos.y += (desired_y - c->pos.y) * t;
      }
    }
    if (c->use_bounds && c->max_x >= c->min_x && c->max_y >= c->min_y) {
      c->pos.x = clampf(c->pos.x, c->min_x, c->max_x);
      c->pos.y = clampf(c->pos.y, c->min_y, c->max_y);
    }
  }
  step_shake(c, dt);
}

int studio_camera2d_integer_scale(int view_w, int view_h, int base_w,
                                  int base_h) {
  if (view_w <= 0 || view_h <= 0 || base_w <= 0 || base_h <= 0)
    return 1;
  const int sx = view_w / base_w;
  const int sy = view_h / base_h;
  const int s = sx < sy ? sx : sy;
  return s < 1 ? 1 : s;
}

MtVec2 studio_camera2d_render_pos(const StudioCamera2D *c,
                                  float pixels_per_unit) {
  if (!c)
    return (MtVec2){0.0f, 0.0f};
  MtVec2 p = {c->pos.x + c->shake_offset.x, c->pos.y + c->shake_offset.y};
  if (c->pixel_perfect && isfinite(pixels_per_unit) && pixels_per_unit > 0.0f) {
    p.x = roundf(p.x * pixels_per_unit) / pixels_per_unit;
    p.y = roundf(p.y * pixels_per_unit) / pixels_per_unit;
  }
  return p;
}

MtVec2 studio_camera2d_parallax_offset(const StudioCamera2D *c, int layer_idx) {
  if (!c || layer_idx < 0 || layer_idx >= c->parallax_count)
    return (MtVec2){0.0f, 0.0f};
  const StudioParallaxLayer *l = &c->parallax[layer_idx];
  return (MtVec2){c->pos.x * l->scroll_x, c->pos.y * l->scroll_y};
}

int studio_camera2d_add_parallax(StudioCamera2D *c, StudioParallaxLayer layer) {
  if (!c || c->parallax_count >= STUDIO_PARALLAX_MAX)
    return -1;
  if (!layer.name[0])
    SDL_snprintf(layer.name, sizeof layer.name, "Parallax_%d",
                 c->parallax_count);
  c->parallax[c->parallax_count] = layer;
  return c->parallax_count++;
}

static bool cam_name_ok(const char *name) {
  for (const char *p = name; *p; ++p) {
    const unsigned char ch = (unsigned char)*p;
    if (ch < 0x20U || ch == 0x7fU || ch == '|')
      return false;
  }
  return true;
}

int studio_camera2d_add_zone(StudioCamera2D *c, StudioCameraZone zone) {
  if (!c || c->zone_count >= STUDIO_CAM_ZONE_MAX ||
      mt_camera_zone_validate(zone.zone) != MT_SUCCESS)
    return -1;
  for (int i = 0; i < c->zone_count; ++i)
    if (c->zones[i].zone.id == zone.zone.id)
      return -1;
  if (!zone.name[0] || !cam_name_ok(zone.name))
    SDL_snprintf(zone.name, sizeof zone.name, "Zone_%d", c->zone_count);
  c->zones[c->zone_count] = zone;
  return c->zone_count++;
}

void studio_camera2d_clear_zones(StudioCamera2D *c) {
  if (!c)
    return;
  c->zone_count = 0;
  c->zone_rig_initialized = false;
}

uint64_t studio_camera2d_hash(const StudioCamera2D *c, uint64_t seed) {
  if (!c)
    return seed;
  uint64_t h = cam_fnv(seed, &c->pos, sizeof c->pos);
  h = cam_fnv(h, &c->zoom, sizeof c->zoom);
  h = cam_fnv(h, &c->follow_node_id, sizeof c->follow_node_id);
  h = cam_fnv(h, &c->damping, sizeof c->damping);
  h = cam_fnv(h, &c->deadzone, sizeof c->deadzone);
  h = cam_fnv(h, &c->use_bounds, sizeof c->use_bounds);
  h = cam_fnv(h, &c->min_x, sizeof c->min_x);
  h = cam_fnv(h, &c->min_y, sizeof c->min_y);
  h = cam_fnv(h, &c->max_x, sizeof c->max_x);
  h = cam_fnv(h, &c->max_y, sizeof c->max_y);
  h = cam_fnv(h, &c->pixel_perfect, sizeof c->pixel_perfect);
  h = cam_fnv(h, &c->base_width, sizeof c->base_width);
  h = cam_fnv(h, &c->base_height, sizeof c->base_height);
  h = cam_fnv(h, &c->parallax_count, sizeof c->parallax_count);
  for (int i = 0; i < c->parallax_count; ++i)
    h = cam_fnv(h, &c->parallax[i], sizeof c->parallax[i]);
  h = cam_fnv(h, &c->zone_count, sizeof c->zone_count);
  for (int i = 0; i < c->zone_count; ++i)
    h = cam_fnv(h, &c->zones[i], sizeof c->zones[i]);
  return h;
}

bool studio_camera2d_write_fp(const StudioCamera2D *c, FILE *fp) {
  if (!c || !fp)
    return false;
  bool ok =
      fprintf(fp,
              "mathot-camera-v1\npos=%.3f %.3f %.3f\nfollow=%u %.3f %.3f %.3f\n"
              "bounds=%d %.3f %.3f %.3f %.3f\npixel=%d %d %d\n",
              (double)c->pos.x, (double)c->pos.y, (double)c->zoom,
              c->follow_node_id, (double)c->damping, (double)c->deadzone.x,
              (double)c->deadzone.y, c->use_bounds ? 1 : 0, (double)c->min_x,
              (double)c->min_y, (double)c->max_x, (double)c->max_y,
              c->pixel_perfect ? 1 : 0, c->base_width, c->base_height) >= 0;
  for (int i = 0; ok && i < c->parallax_count; ++i) {
    const StudioParallaxLayer *l = &c->parallax[i];
    if (l->opacity > 0.0f && l->opacity < 0.999f)
      ok = fprintf(fp, "parallax=%s|%s|%.3f|%.3f|%d|%d|%d|%.3f\n", l->name,
                   l->asset_path, (double)l->scroll_x, (double)l->scroll_y,
                   l->repeat_x ? 1 : 0, l->repeat_y ? 1 : 0, l->z_order,
                   (double)l->opacity) >= 0;
    else
      ok = fprintf(fp, "parallax=%s|%s|%.3f|%.3f|%d|%d|%d\n", l->name,
                   l->asset_path, (double)l->scroll_x, (double)l->scroll_y,
                   l->repeat_x ? 1 : 0, l->repeat_y ? 1 : 0, l->z_order) >= 0;
  }
  for (int i = 0; ok && i < c->zone_count; ++i) {
    const StudioCameraZone *zn = &c->zones[i];
    ok = fprintf(fp,
                 "zone=%s|%u|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f|"
                 "%.3f|%d\n",
                 zn->name, zn->zone.id, (double)zn->zone.trigger.min.x,
                 (double)zn->zone.trigger.min.y, (double)zn->zone.trigger.max.x,
                 (double)zn->zone.trigger.max.y, (double)zn->zone.bounds.min.x,
                 (double)zn->zone.bounds.min.y, (double)zn->zone.bounds.max.x,
                 (double)zn->zone.bounds.max.y, (double)zn->zone.transition_sec,
                 (double)zn->zone.target_zoom, zn->zone.priority) >= 0;
  }
  return ok;
}

bool studio_camera2d_save(const StudioCamera2D *c, const char *scene_path) {
  if (!c || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.camera", scene_path) >=
          (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_camera2d_write_fp(c, fp);
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, dst)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

static bool cam_split(const char **p, char *out, size_t cap, bool last) {
  const char *s = *p;
  const char *end = last ? strpbrk(s, "\r\n") : strchr(s, '|');
  if (!end) {
    if (!last)
      return false;
    end = s + strlen(s);
  }
  const size_t n = (size_t)(end - s);
  if (n >= cap)
    return false;
  memcpy(out, s, n);
  out[n] = '\0';
  *p = last ? end : end + 1;
  return true;
}

static bool cam_split_opt(const char **p, char *out, size_t cap, bool *more) {
  const char *s = *p;
  const char *end = strpbrk(s, "|\r\n");
  if (!end)
    end = s + strlen(s);
  const size_t n = (size_t)(end - s);
  if (n >= cap)
    return false;
  memcpy(out, s, n);
  out[n] = '\0';
  *more = *end == '|';
  *p = *more ? end + 1 : end;
  return true;
}

static bool cam_float_field(const char **p, float *out, bool last) {
  char tok[64];
  if (!cam_split(p, tok, sizeof tok, last))
    return false;
  float value = 0.0f;
  int used = 0;
  if (sscanf(tok, "%f%n", &value, &used) != 1 || used <= 0 ||
      tok[used] != '\0' || !isfinite(value))
    return false;
  *out = value;
  return true;
}

static bool cam_int_field(const char **p, int *out, bool last) {
  char tok[64];
  if (!cam_split(p, tok, sizeof tok, last))
    return false;
  int value = 0;
  int used = 0;
  if (sscanf(tok, "%d%n", &value, &used) != 1 || used <= 0 || tok[used] != '\0')
    return false;
  *out = value;
  return true;
}

int studio_camera2d_load(StudioCamera2D *c, const char *scene_path) {
  if (!c || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.camera", scene_path) >= (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[512];
  if (!fgets(line, sizeof line, fp) ||
      strncmp(line, "mathot-camera-v1", 16) != 0 ||
      (line[16] != '\n' && line[16] != '\r' && line[16] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioCamera2D parsed;
  studio_camera2d_init(&parsed);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    if (strncmp(line, "pos=", 4) == 0) {
      ok = sscanf(line + 4, "%f %f %f", &parsed.pos.x, &parsed.pos.y,
                  &parsed.zoom) == 3;
    } else if (strncmp(line, "follow=", 7) == 0) {
      ok = sscanf(line + 7, "%u %f %f %f", &parsed.follow_node_id,
                  &parsed.damping, &parsed.deadzone.x, &parsed.deadzone.y) == 4;
    } else if (strncmp(line, "bounds=", 7) == 0) {
      int ub = 0;
      ok = sscanf(line + 7, "%d %f %f %f %f", &ub, &parsed.min_x, &parsed.min_y,
                  &parsed.max_x, &parsed.max_y) == 5;
      parsed.use_bounds = ub != 0;
    } else if (strncmp(line, "pixel=", 6) == 0) {
      int pp = 0;
      ok = sscanf(line + 6, "%d %d %d", &pp, &parsed.base_width,
                  &parsed.base_height) == 3;
      parsed.pixel_perfect = pp != 0;
    } else if (strncmp(line, "parallax=", 9) == 0) {
      const char *p = line + 9;
      char tok[64];
      bool more = false;
      StudioParallaxLayer l = {0};
      int rx = 0, ry = 0;
      if (!cam_split(&p, l.name, sizeof l.name, false) ||
          !cam_split(&p, l.asset_path, sizeof l.asset_path, false) ||
          !cam_split(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &l.scroll_x) != 1 ||
          !cam_split(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &l.scroll_y) != 1 ||
          !cam_split(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%d", &rx) != 1 ||
          !cam_split(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%d", &ry) != 1 ||
          !cam_split_opt(&p, tok, sizeof tok, &more) ||
          sscanf(tok, "%d", &l.z_order) != 1) {
        ok = false;
      } else if (more) {
        ok = cam_float_field(&p, &l.opacity, true) && l.opacity >= 0.0f &&
             l.opacity <= 1.0f;
      }
      if (ok) {
        l.repeat_x = rx != 0;
        l.repeat_y = ry != 0;
        ok = studio_camera2d_add_parallax(&parsed, l) >= 0;
      }
    } else if (strncmp(line, "zone=", 5) == 0) {
      const char *p = line + 5;
      StudioCameraZone z = {0};
      int id = 0, priority = 0;
      if (!cam_split(&p, z.name, sizeof z.name, false) ||
          !cam_name_ok(z.name) || !cam_int_field(&p, &id, false) || id <= 0 ||
          !cam_float_field(&p, &z.zone.trigger.min.x, false) ||
          !cam_float_field(&p, &z.zone.trigger.min.y, false) ||
          !cam_float_field(&p, &z.zone.trigger.max.x, false) ||
          !cam_float_field(&p, &z.zone.trigger.max.y, false) ||
          !cam_float_field(&p, &z.zone.bounds.min.x, false) ||
          !cam_float_field(&p, &z.zone.bounds.min.y, false) ||
          !cam_float_field(&p, &z.zone.bounds.max.x, false) ||
          !cam_float_field(&p, &z.zone.bounds.max.y, false) ||
          !cam_float_field(&p, &z.zone.transition_sec, false) ||
          !cam_float_field(&p, &z.zone.target_zoom, false) ||
          !cam_int_field(&p, &priority, true)) {
        ok = false;
      } else {
        z.zone.id = (uint32_t)id;
        z.zone.priority = priority;
        ok = studio_camera2d_add_zone(&parsed, z) >= 0;
      }
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok)
    return -1;
  *c = parsed;
  return 1;
}

void studio_camera2d_measure_jitter(const MtVec2 *screen_pos_a,
                                    const MtVec2 *screen_pos_b,
                                    const int *widths_px, const int *heights_px,
                                    int count, StudioPixelJitterReport *out) {
  if (!out)
    return;
  memset(out, 0, sizeof *out);
  if (!screen_pos_a || count <= 0)
    return;
  out->samples = count;
  const float rel_x0 =
      screen_pos_b ? (screen_pos_b[0].x - screen_pos_a[0].x) : 0.0f;
  const float rel_y0 =
      screen_pos_b ? (screen_pos_b[0].y - screen_pos_a[0].y) : 0.0f;
  int min_w = widths_px ? widths_px[0] : 0;
  int max_w = min_w;
  int min_h = heights_px ? heights_px[0] : 0;
  int max_h = min_h;
  const float net_x = screen_pos_a[count - 1].x - screen_pos_a[0].x;
  const float net_y = screen_pos_a[count - 1].y - screen_pos_a[0].y;
  const float step_x = count > 1 ? net_x / (float)(count - 1) : 0.0f;
  const float step_y = count > 1 ? net_y / (float)(count - 1) : 0.0f;
  for (int i = 0; i < count; ++i) {
    const float sx = screen_pos_a[i].x;
    const float sy = screen_pos_a[i].y;
    const float sub_err = fmaxf(fabsf(sx - roundf(sx)), fabsf(sy - roundf(sy)));
    if (sub_err > out->max_subpixel_err)
      out->max_subpixel_err = sub_err;
    if (screen_pos_b) {
      const float dx = (screen_pos_b[i].x - sx) - rel_x0;
      const float dy = (screen_pos_b[i].y - sy) - rel_y0;
      const float drift = hypotf(dx, dy);
      if (drift > out->max_rel_drift_px)
        out->max_rel_drift_px = drift;
    }
    if (widths_px) {
      if (widths_px[i] < min_w)
        min_w = widths_px[i];
      if (widths_px[i] > max_w)
        max_w = widths_px[i];
    }
    if (heights_px) {
      if (heights_px[i] < min_h)
        min_h = heights_px[i];
      if (heights_px[i] > max_h)
        max_h = heights_px[i];
    }
    if (count > 1) {
      const float ex = screen_pos_a[0].x + step_x * (float)i;
      const float ey = screen_pos_a[0].y + step_y * (float)i;
      const float err = hypotf(sx - ex, sy - ey);
      if (err > out->max_step_err_px)
        out->max_step_err_px = err;
    }
    if (i > 0) {
      const float dx = sx - screen_pos_a[i - 1].x;
      const float dy = sy - screen_pos_a[i - 1].y;
      if ((fabsf(net_x) > 1e-4f && dx * net_x < -1e-4f) ||
          (fabsf(net_y) > 1e-4f && dy * net_y < -1e-4f)) {
        out->reversals++;
      }
    }
  }
  if (widths_px)
    out->width_jitter_px = max_w - min_w;
  if (heights_px)
    out->height_jitter_px = max_h - min_h;
}

static void effective_cam_bounds(float min_v, float max_v, float half_view,
                                 float *out_lo, float *out_hi) {
  const float lo = min_v + half_view;
  const float hi = max_v - half_view;
  if (lo <= hi) {
    *out_lo = lo;
    *out_hi = hi;
  } else {
    const float mid = 0.5f * (min_v + max_v);
    *out_lo = mid;
    *out_hi = mid;
  }
}

void studio_camera2d_step_clamped(StudioCamera2D *c, MtVec2 target_pos,
                                  bool has_target, float dt,
                                  MtVec2 view_world) {
  if (!c || !isfinite(dt) || dt <= 0.0f)
    return;
  if (c->zone_count > 0 && has_target) {
    step_zones(c, target_pos, dt, view_world);
    step_shake(c, dt);
    const bool zone_bounds = c->zone_rig.has_active_bounds;
    if (!zone_bounds &&
        (!c->use_bounds || c->max_x < c->min_x || c->max_y < c->min_y))
      return;
    const MtAabb2 bounds =
        zone_bounds ? c->zone_rig.active_bounds
                    : (MtAabb2){{c->min_x, c->min_y}, {c->max_x, c->max_y}};
    const float hw = isfinite(view_world.x) && view_world.x > 0.0f
                         ? view_world.x * 0.5f
                         : 0.0f;
    const float hh = isfinite(view_world.y) && view_world.y > 0.0f
                         ? view_world.y * 0.5f
                         : 0.0f;
    float lo_x = 0.0f, hi_x = 0.0f, lo_y = 0.0f, hi_y = 0.0f;
    effective_cam_bounds(bounds.min.x, bounds.max.x, hw, &lo_x, &hi_x);
    effective_cam_bounds(bounds.min.y, bounds.max.y, hh, &lo_y, &hi_y);
    c->pos.x = clampf(c->pos.x, lo_x, hi_x);
    c->pos.y = clampf(c->pos.y, lo_y, hi_y);
    const float rx = clampf(c->pos.x + c->shake_offset.x, lo_x, hi_x);
    const float ry = clampf(c->pos.y + c->shake_offset.y, lo_y, hi_y);
    c->shake_offset.x = rx - c->pos.x;
    c->shake_offset.y = ry - c->pos.y;
    return;
  }
  studio_camera2d_step(c, target_pos, has_target, dt);
  if (!c->use_bounds || c->max_x < c->min_x || c->max_y < c->min_y)
    return;
  const float hw = isfinite(view_world.x) && view_world.x > 0.0f
                       ? view_world.x * 0.5f
                       : 0.0f;
  const float hh = isfinite(view_world.y) && view_world.y > 0.0f
                       ? view_world.y * 0.5f
                       : 0.0f;
  float lo_x = 0.0f, hi_x = 0.0f, lo_y = 0.0f, hi_y = 0.0f;
  effective_cam_bounds(c->min_x, c->max_x, hw, &lo_x, &hi_x);
  effective_cam_bounds(c->min_y, c->max_y, hh, &lo_y, &hi_y);
  c->pos.x = clampf(c->pos.x, lo_x, hi_x);
  c->pos.y = clampf(c->pos.y, lo_y, hi_y);
  const float rx = clampf(c->pos.x + c->shake_offset.x, lo_x, hi_x);
  const float ry = clampf(c->pos.y + c->shake_offset.y, lo_y, hi_y);
  c->shake_offset.x = rx - c->pos.x;
  c->shake_offset.y = ry - c->pos.y;
}

void studio_camera2d_measure_boundary(const MtVec2 *cam_positions,
                                      const MtVec2 *targets, int count,
                                      MtAabb2 map_bounds, MtVec2 view_world,
                                      StudioCamBoundReport *out) {
  if (!out)
    return;
  memset(out, 0, sizeof *out);
  out->target_always_visible = true;
  if (!cam_positions || count <= 0)
    return;
  out->samples = count;
  const float hw = isfinite(view_world.x) && view_world.x > 0.0f
                       ? view_world.x * 0.5f
                       : 0.0f;
  const float hh = isfinite(view_world.y) && view_world.y > 0.0f
                       ? view_world.y * 0.5f
                       : 0.0f;
  float lo_x = 0.0f, hi_x = 0.0f, lo_y = 0.0f, hi_y = 0.0f;
  effective_cam_bounds(map_bounds.min.x, map_bounds.max.x, hw, &lo_x, &hi_x);
  effective_cam_bounds(map_bounds.min.y, map_bounds.max.y, hh, &lo_y, &hi_y);
  const float net_x = cam_positions[count - 1].x - cam_positions[0].x;
  const float net_y = cam_positions[count - 1].y - cam_positions[0].y;
  for (int i = 0; i < count; ++i) {
    const MtVec2 p = cam_positions[i];
    const float ox = fmaxf(0.0f, fmaxf(lo_x - p.x, p.x - hi_x));
    const float oy = fmaxf(0.0f, fmaxf(lo_y - p.y, p.y - hi_y));
    if (ox > out->max_overshoot_x)
      out->max_overshoot_x = ox;
    if (oy > out->max_overshoot_y)
      out->max_overshoot_y = oy;
    if (fabsf(p.x - lo_x) <= 1e-3f || fabsf(p.x - hi_x) <= 1e-3f ||
        fabsf(p.y - lo_y) <= 1e-3f || fabsf(p.y - hi_y) <= 1e-3f) {
      out->clamped_frames++;
    }
    if (i > 0) {
      const float dx = p.x - cam_positions[i - 1].x;
      const float dy = p.y - cam_positions[i - 1].y;
      const float step = hypotf(dx, dy);
      if (step > out->max_step_delta)
        out->max_step_delta = step;
      if ((fabsf(net_x) > 1e-4f && dx * net_x < -1e-4f) ||
          (fabsf(net_y) > 1e-4f && dy * net_y < -1e-4f)) {
        out->reversals++;
      }
    }
    if (targets) {
      if (fabsf(targets[i].x - p.x) > hw + 1e-3f ||
          fabsf(targets[i].y - p.y) > hh + 1e-3f) {
        out->target_always_visible = false;
      }
    }
  }
}

#include "sim_internal.h"
#ifdef MT_GAME_AOT
#include "script2_aot.h"
#endif
#include "staging.h"
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <mathot/editor_rules.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

const SceneEffects studio_default_effects = {.particle_life_ms = 500,
                                             .audio_volume = 0.8f,
                                             .hud_h = MT_ALIGN_START,
                                             .hud_v = MT_ALIGN_START};

bool studio_collides_solid(const MtEditorApp *a, MtVec2 center, MtVec2 scale) {
  const MtVec2 half = {fabsf(scale.x) * 0.45f, fabsf(scale.y) * 0.45f};
  const MtAabb2 player_box = {.min = {center.x - half.x, center.y - half.y},
                              .max = {center.x + half.x, center.y + half.y}};
  if (mt_map_next_collider(a->world_map, player_box, 0) != UINT32_MAX)
    return true;
  static const uint32_t dummy_tiles[MT_EDITOR_TILE_CELLS] = {0};
  const MtTilemap2 map = {
      .tiles = dummy_tiles,
      .columns = MT_EDITOR_TILE_COLS,
      .rows = MT_EDITOR_TILE_ROWS,
      .origin = {-(float)MT_EDITOR_TILE_COLS * 0.5f,
                 -(float)MT_EDITOR_TILE_ROWS * 0.5f},
      .tile_size = {1.0f, 1.0f},
  };
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (a->tiles[i] != 2)
      continue;
    MtAabb2 cell = {0};
    MtHit2 hit = {0};
    const MtTileCoord coord = {.column = i % MT_EDITOR_TILE_COLS,
                               .row = i / MT_EDITOR_TILE_COLS};
    if (mt_tilemap_cell_bounds(map, coord, &cell) == MT_SUCCESS &&
        mt_collide_aabb2(player_box, cell, &hit) == MT_SUCCESS && hit.hit)
      return true;
  }
  return false;
}

bool studio_sim_step(MtEditorApp *a, uint64_t step_ns, int dx, int dy) {
  (void)dx;
  (void)dy;
  if (!a || !a->playing)
    return true;
  if (mt_editor_preview_step(&a->preview, step_ns, (MtVec2){0}) != MT_SUCCESS)
    return false;
  if (!a->rule_count)
    return true;
  MtRuleContext ctx = {
      .rules = a->rules, .count = a->rule_count, .score = a->preview_score};
  if (mt_editor_rules_step(&ctx, &a->preview.runtime, &(MtStep){0}, step_ns) !=
      MT_SUCCESS)
    return false;
  a->preview_score = ctx.score;
  return true;
}

uint32_t studio_tile_palette_color(uint8_t id) {
  static const uint32_t kColors[STUDIO_TILE_PALETTE_COUNT] = {
      0x64748BU, /* 1: Stone */
      0x22C55EU, /* 2: Grass */
      0x925E3BU, /* 3: Dirt */
      0xD9A441U, /* 4: Sand */
      0x0EA5E9U, /* 5: Water */
      0xC2410CU, /* 6: Brick */
      0xA16207U, /* 7: Wood */
      0x94A3B8U  /* 8: Metal */
  };
  if (id < 1 || id > STUDIO_TILE_PALETTE_COUNT)
    return kColors[0];
  return kColors[id - 1];
}

const char *studio_tile_palette_name(uint8_t id) {
  static const char *const kNames[STUDIO_TILE_PALETTE_COUNT] = {
      "Stone", "Grass", "Dirt", "Sand", "Water", "Brick", "Wood", "Metal"};
  if (id < 1 || id > STUDIO_TILE_PALETTE_COUNT)
    return kNames[0];
  return kNames[id - 1];
}

void studio_tiles_sync(Studio *s) {
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (s->tiles.col[i])
      s->app.tiles[i] = 2;
    else if (s->tiles.fg[i] || s->tiles.bg[i])
      s->app.tiles[i] = 1;
    else
      s->app.tiles[i] = 0;
  }
  s->tile_col_rev++;
}

int studio_tiles_load(TileSnap *t, const char *scene_path) {
  if (!t || !scene_path || !scene_path[0])
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.tiles", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return 0;
  char line[128];
  if (!fgets(line, sizeof line, fp)) {
    fclose(fp);
    return -1;
  }
  line[strcspn(line, "\r\n")] = '\0';
  if (SDL_strcmp(line, "mathot-tiles-v1") != 0) {
    fclose(fp);
    return -1;
  }
  TileSnap next = {0};
  while (fgets(line, sizeof line, fp)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0')
      continue;
    int idx = 0;
    unsigned bg = 0, fg = 0, col = 0;
    int consumed = 0;
    if (sscanf(line, "cell %d %u %u %u%n", &idx, &bg, &fg, &col, &consumed) !=
            4 ||
        line[consumed] != '\0' || idx < 0 || idx >= MT_EDITOR_TILE_CELLS ||
        bg > STUDIO_TILE_PALETTE_COUNT || fg > STUDIO_TILE_PALETTE_COUNT ||
        col > 1U) {
      fclose(fp);
      return -1;
    }
    next.bg[idx] = (uint8_t)bg;
    next.fg[idx] = (uint8_t)fg;
    next.col[idx] = (uint8_t)col;
  }
  const bool io_err = ferror(fp) != 0;
  fclose(fp);
  if (io_err)
    return -1;
  *t = next;
  return 1;
}

int studio_fx_load(SceneEffects *fx, const char *scene_path) {
  if (!fx)
    return -1;
  FILE *fp = NULL;
  const int status = sim_open_side(scene_path, ".fx", &fp);
  if (status <= 0)
    return status;
  char hdr[32] = {0};
  uint64_t life, hh, hv;
  float vol = 0.0f;
  const bool ok =
      fscanf(fp, "%31s", hdr) == 1 && SDL_strcmp(hdr, "mathot-fx-v1") == 0 &&
      sim_read_uint(fp, "life_ms=", 5000, &life) && life >= 100 &&
      fscanf(fp, " volume=%f", &vol) == 1 && isfinite(vol) && vol >= 0.0f &&
      vol <= 1.0f && sim_read_uint(fp, "hud_h=", MT_ALIGN_END, &hh) &&
      sim_read_uint(fp, "hud_v=", MT_ALIGN_END, &hv);
  if (!sim_finish_read(fp) || !ok)
    return -1;
  *fx = (SceneEffects){.particle_life_ms = (uint32_t)life,
                       .audio_volume = vol,
                       .hud_h = (MtAlign)hh,
                       .hud_v = (MtAlign)hv};
  return 1;
}

uint64_t studio_rules_checksum(const char *data, size_t len) {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    h ^= (uint64_t)(unsigned char)data[i];
    h *= 1099511628211ULL;
  }
  return h;
}

void studio_rule_to_entry(const StudioRule *rule, MtRuleEntry *out) {
  if (!out)
    return;
  *out = (MtRuleEntry){0};
  if (!rule)
    return;
  out->trigger = rule->trigger;
  out->effect = rule->effect;
  out->source_id = rule->source_id;
  out->target_id = rule->target_id;
  out->speed = rule->speed;
  out->interval_ms = rule->interval_ms;
  out->condition = rule->condition;
  SDL_strlcpy(out->payload, rule->payload, sizeof out->payload);
}

void studio_rule_from_entry(const MtRuleEntry *entry, StudioRule *out) {
  if (!out)
    return;
  *out = (StudioRule){0};
  if (!entry)
    return;
  out->trigger = entry->trigger;
  out->effect = entry->effect;
  out->source_id = entry->source_id;
  out->target_id = entry->target_id;
  out->speed = entry->speed;
  out->interval_ms = entry->interval_ms;
  out->condition = entry->condition;
  SDL_strlcpy(out->payload, entry->payload, sizeof out->payload);
}

int studio_rules_load(StudioRule *rules, int cap, const char *scene_path,
                      int *out_count) {
  if (!rules || cap <= 0 || !scene_path || !scene_path[0] || !out_count)
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.rules", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return errno == ENOENT ? 0 : -1;
  char buf[32769];
  const size_t got = fread(buf, 1, sizeof(buf) - 1, fp);
  const bool complete = feof(fp) && !ferror(fp);
  if (fclose(fp) != 0 || !complete || got == 0U || memchr(buf, 0, got))
    return -1;
  MtRuleEntry parsed[STUDIO_RULES_MAX];
  size_t count = 0U;
  uint32_t version = 0U;
  if (mt_rules_parse_text(buf, got,
                          (MtRuleParseOut){.rules = parsed,
                                           .cap = (size_t)STUDIO_RULES_MAX,
                                           .out_count = &count,
                                           .out_version = &version}) !=
      MT_SUCCESS)
    return -1;
  if (version != 1U && version != 2U && version != 3U)
    return -1;
  MtRuleEntry canonical[STUDIO_RULES_MAX];
  const MtRuleEntry *src = parsed;
  if (version < 3U) {
    size_t up_count = 0U;
    uint32_t up_ver = 0U;
    if (mt_rules_upgrade_v3(parsed, count,
                            (MtRuleParseOut){.rules = canonical,
                                             .cap = (size_t)STUDIO_RULES_MAX,
                                             .out_count = &up_count,
                                             .out_version = &up_ver}) !=
            MT_SUCCESS ||
        up_ver != 3U)
      return -1;
    src = canonical;
    count = up_count;
  }
  if (count > (size_t)cap)
    return -1;
  for (size_t i = 0U; i < count; ++i)
    studio_rule_from_entry(&src[i], &rules[i]);
  *out_count = (int)count;
  return 1;
}

MtEditorNode *studio_sim_find_node_by_id(MtEditorScene *scene, uint64_t id) {
  if (!scene || !id)
    return NULL;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

/* Toplama kuralı bu çalıştırmada hedefi kaldırdıysa nesne etkileşime girmez. */
bool studio_sim_rule_target_removed(const Studio *s, uint64_t id) {
  for (int i = 0; i < s->studio_rule_count; ++i)
    if (s->studio_rules[i].consumed &&
        s->studio_rules[i].effect == SR_ACT_COLLECT &&
        s->studio_rules[i].target_id == id)
      return true;
  return false;
}

bool studio_resolve_scene_path(const Studio *s, const char *payload, char *out,
                               size_t cap) {
  if (!s || !s->has_project || !s->project_dir[0] || !payload || !payload[0] ||
      SDL_strcmp(payload, "restart") == 0 || SDL_strstr(payload, "..") ||
      payload[0] == '/' || payload[0] == '\\' || SDL_strchr(payload, ':'))
    return false;
  for (int i = 0; i < 3; ++i) {
    int n = -1;
    if (i == 0)
      n = SDL_snprintf(out, cap, "%s/%s", s->project_dir, payload);
    else if (i == 1)
      n = SDL_snprintf(out, cap, "%s/scenes/%s", s->project_dir, payload);
    else
      n = SDL_snprintf(out, cap, "%s/scenes/%s.mtscene", s->project_dir,
                       payload);
    if (n >= 0 && n < (int)cap && SDL_GetPathInfo(out, NULL))
      return true;
  }
  return false;
}

static void poly_reverse(MtVec2 *verts, int count) {
  for (int i = 0; i < count / 2; ++i) {
    const MtVec2 tmp = verts[i];
    verts[i] = verts[count - 1 - i];
    verts[count - 1 - i] = tmp;
  }
}

static bool poly_check_orientation(const MtVec2 *verts, int count,
                                   bool *out_cw) {
  if (!verts || count < 3 || count > STUDIO_COLLIDER_MAX_VERTS)
    return false;
  for (int i = 0; i < count; ++i) {
    if (!isfinite(verts[i].x) || !isfinite(verts[i].y) ||
        fabsf(verts[i].x) > 1000.0f || fabsf(verts[i].y) > 1000.0f)
      return false;
  }
  float double_area = 0.0f;
  int pos = 0, neg = 0;
  for (int i = 0; i < count; ++i) {
    const MtVec2 p0 = verts[i];
    const MtVec2 p1 = verts[(i + 1) % count];
    const MtVec2 p2 = verts[(i + 2) % count];
    const float e1x = p1.x - p0.x;
    const float e1y = p1.y - p0.y;
    const float e2x = p2.x - p1.x;
    const float e2y = p2.y - p1.y;
    if (hypotf(e1x, e1y) <= 1e-4f)
      return false;
    double_area += p0.x * p1.y - p1.x * p0.y;
    const float cross = e1x * e2y - e1y * e2x;
    if (cross > 1e-5f)
      ++pos;
    else if (cross < -1e-5f)
      ++neg;
    else
      return false;
  }
  if (fabsf(double_area) <= 1e-4f || (pos > 0 && neg > 0))
    return false;
  if (out_cw)
    *out_cw = neg == count;
  return true;
}

bool studio_polygon_is_convex(const MtVec2 *verts, int count) {
  bool cw = false;
  return poly_check_orientation(verts, count, &cw) && !cw;
}

static bool poly_normalize_ccw(MtVec2 *verts, int count) {
  bool cw = false;
  if (!poly_check_orientation(verts, count, &cw))
    return false;
  if (cw)
    poly_reverse(verts, count);
  return true;
}

void studio_physics_collider_init_polygon(StudioCollider *c) {
  if (!c)
    return;
  if (studio_polygon_is_convex(c->poly_verts, c->poly_count))
    return;
  const float hx = fmaxf(0.1f, c->size.x * 0.5f);
  const float hy = fmaxf(0.1f, c->size.y * 0.5f);
  c->poly_count = 4;
  c->poly_verts[0] = (MtVec2){-hx, -hy};
  c->poly_verts[1] = (MtVec2){hx, -hy};
  c->poly_verts[2] = (MtVec2){hx, hy};
  c->poly_verts[3] = (MtVec2){-hx, hy};
  for (int i = 4; i < STUDIO_COLLIDER_MAX_VERTS; ++i)
    c->poly_verts[i] = (MtVec2){0.0f, 0.0f};
}

static bool parse_strict_float(const char *s, float *out) {
  if (!s || !s[0] || !out || SDL_isspace((unsigned char)s[0]))
    return false;
  errno = 0;
  char *end = NULL;
  const float v = strtof(s, &end);
  if (errno != 0 || !end || *end != '\0' || !isfinite(v))
    return false;
  *out = v;
  return true;
}

static bool parse_strict_int(const char *s, int *out) {
  if (!s || !s[0] || !out || SDL_isspace((unsigned char)s[0]))
    return false;
  errno = 0;
  char *end = NULL;
  const long v = strtol(s, &end, 10);
  if (errno != 0 || !end || *end != '\0' || v < INT_MIN || v > INT_MAX)
    return false;
  *out = (int)v;
  return true;
}

static bool parse_strict_u64(const char *s, unsigned long long *out) {
  if (!s || !s[0] || !out || s[0] < '0' || s[0] > '9')
    return false;
  errno = 0;
  char *end = NULL;
  const unsigned long long v = strtoull(s, &end, 10);
  if (errno != 0 || !end || *end != '\0')
    return false;
  *out = v;
  return true;
}

bool studio_sim_parse_poly_line_delim(
    char *body, char delim, unsigned long long *out_nid, int *out_count,
    MtVec2 out_verts[STUDIO_COLLIDER_MAX_VERTS]) {
  char *p = body;
  if (out_nid) {
    char *sep = SDL_strchr(p, delim);
    if (!sep)
      return false;
    *sep = '\0';
    if (!parse_strict_u64(p, out_nid) || *out_nid == 0ULL)
      return false;
    p = sep + 1;
  }
  char *sep = SDL_strchr(p, delim);
  if (!sep)
    return false;
  *sep = '\0';
  int count = 0;
  if (!parse_strict_int(p, &count) || count < 3 ||
      count > STUDIO_COLLIDER_MAX_VERTS)
    return false;
  p = sep + 1;
  const int total_floats = count * 2;
  for (int i = 0; i < total_floats; ++i) {
    if (i + 1 < total_floats) {
      sep = SDL_strchr(p, delim);
      if (!sep)
        return false;
      *sep = '\0';
    } else if (SDL_strchr(p, delim) != NULL) {
      return false;
    }
    float v = 0.0f;
    if (!parse_strict_float(p, &v))
      return false;
    if (i % 2 == 0)
      out_verts[i / 2].x = v;
    else
      out_verts[i / 2].y = v;
    if (i + 1 < total_floats)
      p = sep + 1;
  }
  for (int i = count; i < STUDIO_COLLIDER_MAX_VERTS; ++i)
    out_verts[i] = (MtVec2){0.0f, 0.0f};
  if (!poly_normalize_ccw(out_verts, count))
    return false;
  *out_count = count;
  return true;
}

bool studio_sim_collider_basic_valid(const StudioCollider *c) {
  if (!c)
    return false;
  if ((int)c->shape < STUDIO_COLLIDER_NONE ||
      (int)c->shape > STUDIO_COLLIDER_POLYGON)
    return false;
  if ((int)c->body_type < STUDIO_BODY_STATIC ||
      (int)c->body_type > STUDIO_BODY_KINEMATIC)
    return false;
  if (!isfinite(c->offset.x) || !isfinite(c->offset.y) ||
      !isfinite(c->size.x) || !isfinite(c->size.y) || !isfinite(c->radius) ||
      !isfinite(c->gravity_scale) || !isfinite(c->friction) ||
      !isfinite(c->restitution))
    return false;
  if (c->size.x <= 0.0f || c->size.y <= 0.0f || c->radius <= 0.0f)
    return false;
  if (c->friction < 0.0f || c->friction > 1.0f || c->restitution < 0.0f ||
      c->restitution > 1.0f)
    return false;
  if ((int)c->char_mode < STUDIO_CHAR_NONE ||
      (int)c->char_mode > STUDIO_CHAR_TOPDOWN)
    return false;
  if (!isfinite(c->move_speed) || c->move_speed < 0.0f ||
      c->move_speed > 100.0f)
    return false;
  return true;
}

bool studio_sim_prefab_physics_valid(const StudioCollider *c) {
  if (!studio_sim_collider_basic_valid(c))
    return false;
  if (c->shape == STUDIO_COLLIDER_POLYGON &&
      !studio_polygon_is_convex(c->poly_verts, c->poly_count))
    return false;
  return true;
}

bool studio_prefab_load(StudioPrefab *pf, const char *path) {
  if (!pf || !path || !path[0])
    return false;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  StudioPrefab tmp = {0};
  tmp.hidden = false;
  bool waiting_poly = false;
  char line[512];
  char child[MT_SCENE_ASSET_PATH_MAX] = {0};
  bool ok = false;
  if (!fgets(line, sizeof line, fp))
    goto done;
  line[strcspn(line, "\r\n")] = '\0';
  if (SDL_strcmp(line, "mathot-prefab-v1") != 0)
    goto done;
  if (!fgets(line, sizeof line, fp) || strncmp(line, "name=", 5) != 0)
    goto done;
  line[strcspn(line, "\r\n")] = '\0';
  if (line[5] == '\0' || SDL_strlen(line + 5) >= sizeof(tmp.name))
    goto done;
  SDL_strlcpy(tmp.name, line + 5, sizeof(tmp.name));

  if (!fgets(line, sizeof line, fp) || strncmp(line, "asset=", 6) != 0)
    goto done;
  line[strcspn(line, "\r\n")] = '\0';
  if (line[6] == '\0' || SDL_strlen(line + 6) >= sizeof(tmp.asset))
    goto done;
  SDL_strlcpy(tmp.asset, line + 6, sizeof(tmp.asset));

  if (!fgets(line, sizeof line, fp) ||
      sscanf(line, "scale=%f %f", &tmp.scale.x, &tmp.scale.y) != 2 ||
      !isfinite(tmp.scale.x) || !isfinite(tmp.scale.y) || tmp.scale.x <= 0.0f ||
      tmp.scale.y <= 0.0f)
    goto done;

  if (!fgets(line, sizeof line, fp) || strncmp(line, "child=", 6) != 0)
    goto done;
  line[strcspn(line, "\r\n")] = '\0';
  if (line[6] == '\0' || SDL_strlen(line + 6) >= sizeof(child))
    goto done;
  SDL_strlcpy(child, line + 6, sizeof(child));

  while (fgets(line, sizeof line, fp)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0')
      continue;
    if (strncmp(line, "rot=", 4) == 0) {
      if (waiting_poly)
        goto done;
      float rad = 0.0f;
      if (sscanf(line + 4, "%f", &rad) != 1 || !isfinite(rad))
        goto done;
      tmp.radians = rad;
    } else if (strncmp(line, "vis=", 4) == 0) {
      if (waiting_poly)
        goto done;
      int vis = 1;
      if (sscanf(line + 4, "%d", &vis) != 1 || (vis != 0 && vis != 1))
        goto done;
      tmp.hidden = vis == 0;
    } else if (strncmp(line, "phys=", 5) == 0) {
      if (waiting_poly)
        goto done;
      int shape = 0, body = 0, trig = 0, char_mode = 0, ccd_i = 0;
      float move_speed = 5.5f;
      unsigned int layer = 1U, mask = 0xFFFFFFFFU;
      StudioCollider col = {0};
      const int parsed = sscanf(
          line + 5, "%d %d %d %f %f %f %f %f %f %f %f %u %u %d %d %f", &shape,
          &body, &trig, &col.offset.x, &col.offset.y, &col.size.x, &col.size.y,
          &col.radius, &col.gravity_scale, &col.friction, &col.restitution,
          &layer, &mask, &char_mode, &ccd_i, &move_speed);
      if ((parsed != 13 && parsed != 16) || (trig != 0 && trig != 1) ||
          (parsed == 16 && ccd_i != 0 && ccd_i != 1))
        goto done;
      col.shape = (StudioColliderShape)shape;
      col.body_type = (StudioBodyType)body;
      col.is_trigger = trig != 0;
      col.layer = layer;
      col.mask = mask;
      col.char_mode =
          parsed == 16 ? (StudioCharMode)char_mode : STUDIO_CHAR_NONE;
      col.ccd = parsed == 16 && ccd_i != 0;
      col.move_speed = parsed == 16 ? move_speed : 5.5f;
      if (!studio_sim_collider_basic_valid(&col))
        goto done;
      tmp.physics = col;
      tmp.has_physics = col.shape != STUDIO_COLLIDER_NONE;
      waiting_poly = col.shape == STUDIO_COLLIDER_POLYGON;
    } else if (strncmp(line, "poly=", 5) == 0) {
      if (!waiting_poly)
        goto done;
      int pcount = 0;
      MtVec2 pverts[STUDIO_COLLIDER_MAX_VERTS] = {0};
      if (!studio_sim_parse_poly_line_delim(line + 5, ' ', NULL, &pcount,
                                            pverts))
        goto done;
      tmp.physics.poly_count = pcount;
      SDL_memcpy(tmp.physics.poly_verts, pverts, sizeof(pverts));
      if (!studio_sim_prefab_physics_valid(&tmp.physics))
        goto done;
      waiting_poly = false;
    } else {
      goto done;
    }
  }
  if (waiting_poly || ferror(fp))
    goto done;
  if (SDL_strcmp(child, "-") != 0)
    SDL_strlcpy(tmp.child_prefab, child, sizeof(tmp.child_prefab));
  *pf = tmp;
  ok = true;
done:
  fclose(fp);
  return ok;
}

StudioPrefabRef *studio_prefab_ref_find(Studio *s, uint64_t node_id) {
  if (!s || node_id == 0U)
    return NULL;
  for (int i = 0; i < s->prefab_ref_count; ++i)
    if (s->prefab_refs[i].node_id == node_id)
      return &s->prefab_refs[i];
  return NULL;
}

const StudioPrefabRef *studio_prefab_ref_find_const(const Studio *s,
                                                    uint64_t node_id) {
  if (!s || node_id == 0U)
    return NULL;
  for (int i = 0; i < s->prefab_ref_count; ++i)
    if (s->prefab_refs[i].node_id == node_id)
      return &s->prefab_refs[i];
  return NULL;
}

static bool runtime_prefab_has_cycle(const char *proj_dir,
                                     const char *start_rel) {
  char visited[16][MT_SCENE_ASSET_PATH_MAX];
  int vcount = 0;
  char cur[MT_SCENE_ASSET_PATH_MAX];
  SDL_strlcpy(cur, start_rel, sizeof(cur));
  while (cur[0] && vcount < 16) {
    for (int i = 0; i < vcount; ++i)
      if (SDL_strcmp(visited[i], cur) == 0)
        return true;
    SDL_strlcpy(visited[vcount++], cur, sizeof(visited[0]));
    char full[1100];
    if (SDL_snprintf(full, sizeof(full), "%s/%s", proj_dir, cur) >=
        (int)sizeof(full))
      return false;
    StudioPrefab pf = {0};
    if (!studio_prefab_load(&pf, full))
      return false;
    SDL_strlcpy(cur, pf.child_prefab, sizeof(cur));
  }
  return false;
}

int studio_prefab_sync_scene_diag(Studio *s, MtEditorScene *scene,
                                  const StudioPrefabRef *refs, int ref_count,
                                  StudioPrefabDiagFn on_diag) {
  if (!s || !scene || !s->has_project || !refs || ref_count <= 0)
    return 0;
  int errors = 0;
  for (int r = 0; r < ref_count; ++r) {
    const StudioPrefabRef *ref = &refs[r];
    char full[1100];
    if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                     ref->prefab_path) >= (int)sizeof(full))
      continue;
    StudioPrefab pf = {0};
    if (!studio_prefab_load(&pf, full)) {
      if (on_diag) {
        char msg[128];
        SDL_snprintf(msg, sizeof(msg), "Broken prefab: %s", ref->prefab_path);
        on_diag(s, ref->node_id, msg);
      }
      ++errors;
      continue;
    }
    if (runtime_prefab_has_cycle(s->project_dir, ref->prefab_path)) {
      if (on_diag) {
        char msg[128];
        SDL_snprintf(msg, sizeof(msg), "Prefab cycle: %s", ref->prefab_path);
        on_diag(s, ref->node_id, msg);
      }
      ++errors;
      continue;
    }
    for (size_t i = 0; i < scene->count; ++i) {
      MtEditorNode *n = &scene->nodes[i];
      if (n->id != ref->node_id)
        continue;
      if (!(ref->override_mask & PREFAB_OVR_NAME))
        SDL_strlcpy(n->name, pf.name, sizeof(n->name));
      if (!(ref->override_mask & PREFAB_OVR_ASSET))
        SDL_strlcpy(n->asset, pf.asset, sizeof(n->asset));
      if (!(ref->override_mask & PREFAB_OVR_SCALE))
        n->transform.scale = pf.scale;
      if (!(ref->override_mask & PREFAB_OVR_ROT))
        n->transform.radians = pf.radians;
      if (!(ref->override_mask & PREFAB_OVR_VISIBLE))
        n->visible = !pf.hidden;
      if (!(ref->override_mask & PREFAB_OVR_PHYSICS)) {
        if (pf.has_physics && pf.physics.shape != STUDIO_COLLIDER_NONE) {
          StudioCollider *c = studio_physics_bank_get_or_add(
              &s->physics_bank, n->id, n->transform.scale);
          if (c) {
            *c = pf.physics;
            c->node_id = n->id;
          }
        } else {
          studio_physics_bank_remove(&s->physics_bank, n->id);
        }
      }
    }
  }
  return errors;
}

int studio_prefab_sync_scene(Studio *s, MtEditorScene *scene) {
  if (!s)
    return 0;
  return studio_prefab_sync_scene_diag(s, scene, s->prefab_refs,
                                       s->prefab_ref_count, NULL);
}

bool studio_prefab_sync_from_file(Studio *s, MtEditorScene *scene,
                                  const char *scene_path) {
  if (!s || !scene || !s->has_project || !scene_path || !scene_path[0])
    return true;
  char path[1100];
  if (SDL_snprintf(path, sizeof path, "%s.prefabs", scene_path) >=
      (int)sizeof path)
    return false;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return errno == ENOENT;
  char line[512];
  StudioPrefabRef *refs = NULL;
  int count = 0;
  size_t cap = 0;
  if (!fgets(line, sizeof line, fp) ||
      strcspn(line, "\r\n") != strlen("mathot-prefab-refs-v1") ||
      strncmp(line, "mathot-prefab-refs-v1", strlen("mathot-prefab-refs-v1"))) {
    fclose(fp);
    return false;
  }
  while (fgets(line, sizeof line, fp)) {
    unsigned long long nid = 0;
    unsigned mask = 0;
    char name[256];
    int consumed = 0;
    if (sscanf(line, "ref|%llu|%u|%255[^\r\n]%n", &nid, &mask, name,
               &consumed) != 3 ||
        !nid || line[consumed + strspn(line + consumed, "\r\n")] ||
        strlen(name) >= sizeof refs[0].prefab_path) {
      SDL_free(refs);
      fclose(fp);
      return false;
    }
    if ((size_t)count == cap) {
      if (cap > INT_MAX / 2) {
        SDL_free(refs);
        fclose(fp);
        return false;
      }
      cap = cap ? cap * 2 : 8;
      StudioPrefabRef *next = SDL_realloc(refs, cap * sizeof *refs);
      if (!next) {
        SDL_free(refs);
        fclose(fp);
        return false;
      }
      refs = next;
    }
    refs[count] = (StudioPrefabRef){.node_id = nid, .override_mask = mask};
    SDL_strlcpy(refs[count].prefab_path, name, sizeof refs[count].prefab_path);
    ++count;
  }
  const bool io_err = ferror(fp) != 0;
  fclose(fp);
  if (!io_err && count > 0)
    (void)studio_prefab_sync_scene_diag(s, scene, refs, count, NULL);
  SDL_free(refs);
  return !io_err;
}

bool studio_sim_switch_runtime_scene(Studio *s, const char *payload) {
  char target[1024] = {0};
  if (!studio_resolve_scene_path(s, payload, target, sizeof(target)))
    return false;
  /* Kural ve arayüz dizileri aşağıda yeniden yüklenecek. */
  char label[sizeof s->switched_scene];
  SDL_strlcpy(label, payload, sizeof label);
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  if (mt_editor_scene_load(target, &next) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  StudioMap *world = NULL;
  if (!studio_map_load(s, target, &world)) {
    mt_editor_scene_free(&next);
    return false;
  }
  StudioGameUiBank next_ui;
  studio_game_ui_init(&next_ui);
  TileSnap next_tiles = {0};
  StudioRule next_rules[STUDIO_RULES_MAX] = {0};
  int next_rule_count = 0;
  MtVarStore next_vars;
  mt_var_store_init(&next_vars);
  const int vars_rc = studio_vars_load(&next_vars, target);
  if (vars_rc < 0 || studio_game_ui_load(&next_ui, target) < 0 ||
      studio_tiles_load(&next_tiles, target) < 0 ||
      studio_rules_load(next_rules, STUDIO_RULES_MAX, target,
                        &next_rule_count) < 0) {
    studio_game_ui_free(&next_ui);
    studio_map_free(world);
    mt_editor_scene_free(&next);
    return false;
  }
  if (!s->runtime_scene_switched && s->before_scene_switch)
    s->before_scene_switch(s);
  studio_map_swap(s, &world);
  studio_map_free(world);
  s->runtime_scene_switched = true;
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.preview.runtime = next;
  s->timeline = (MtEditorTimeline){0};
  studio_anim_bank_clear(&s->anim_bank);
  if (studio_anim_bank_load(&s->timeline, &s->anim_bank, target) < 0) {
    s->timeline = (MtEditorTimeline){0};
    studio_anim_bank_clear(&s->anim_bank);
  }
  studio_anim_runtime_start(s);
  studio_physics_bank_clear(&s->physics_bank);
  if (studio_physics_bank_load(&s->physics_bank, target) < 0)
    studio_physics_bank_clear(&s->physics_bank);
  studio_timeline_bank_clear(&s->timeline_bank);
  SDL_memset(&s->anim_events, 0, sizeof(s->anim_events));
  if (studio_timeline_load_full(&s->timeline_bank, &s->anim_events, target) <
      0) {
    studio_timeline_bank_clear(&s->timeline_bank);
    SDL_memset(&s->anim_events, 0, sizeof(s->anim_events));
  }
  studio_lighting_clear(&s->lighting);
  if (studio_lighting_load(&s->lighting, target) < 0)
    studio_lighting_clear(&s->lighting);
  studio_input_map_defaults(&s->input_map);
  if (studio_input_map_load(&s->input_map, target) < 0)
    studio_input_map_defaults(&s->input_map);
  studio_game_ui_move(&s->game_ui, &next_ui);
  studio_audio_stop_all(s);
  studio_audio_mixer_clear(&s->audio_mixer);
  if (studio_audio_mixer_load(&s->audio_mixer, target) < 0)
    studio_audio_mixer_clear(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);
  if (studio_camera2d_load(&s->camera2d, target) < 0)
    studio_camera2d_init(&s->camera2d);
  studio_particles_clear(&s->particle_bank);
  if (studio_particles_load(&s->particle_bank, target) < 0)
    studio_particles_clear(&s->particle_bank);
  studio_fsm_clear(&s->fsm_bank);
  if (studio_fsm_load(&s->fsm_bank, target) < 0)
    studio_fsm_clear(&s->fsm_bank);
  studio_ai_bank_clear(&s->ai_bank);
  if (studio_ai_bank_load(&s->ai_bank, target) < 0)
    studio_ai_bank_clear(&s->ai_bank);
  (void)studio_prefab_sync_from_file(s, &s->app.preview.runtime, target);
  studio_physics_runtime_start(s);
  studio_timeline_runtime_start(s);
  (void)studio_fx_load(&s->fx, target);
  s->tiles = next_tiles;
  studio_tiles_sync(s);
  s->studio_rule_count = next_rule_count;
  for (int k = 0; k < s->studio_rule_count; ++k) {
    s->studio_rules[k] = next_rules[k];
    s->studio_rules[k].elapsed_ns = 0;
    s->studio_rules[k].contact_latch = false;
    s->studio_rules[k].consumed = false;
  }
  if (vars_rc == 1) {
    /* Carry over live values of matching PROJECT-scoped persistent variables
     * across runtime scene transitions while resetting scene/node vars. */
    for (size_t i = 0U; i < s->var_store.count; ++i) {
      const MtVarEntry *old_e = mt_var_at(&s->var_store, i);
      if (!old_e || !old_e->persistent || old_e->scope != MT_VAR_SCOPE_PROJECT)
        continue;
      const MtVarEntry *new_e = mt_var_get(&next_vars, old_e->id);
      if (new_e && new_e->persistent && new_e->scope == MT_VAR_SCOPE_PROJECT &&
          new_e->type == old_e->type) {
        (void)mt_var_set(&next_vars, new_e->id, old_e->current_value);
      }
    }
    s->var_store = next_vars;
    s->score_var_id = 0U;
  }
  studio_sync_hud_bindings(s);
  ++s->rule_scene_switches;
  SDL_strlcpy(s->switched_scene, label, sizeof(s->switched_scene));
  return true;
}

int64_t studio_var_get(const Studio *s, const char *name) {
  if (!s || !name || !name[0])
    return 0;
  for (int i = 0; i < s->rule_vars.count; ++i) {
    if (SDL_strcmp(s->rule_vars.items[i].name, name) == 0)
      return s->rule_vars.items[i].value;
  }
  if (s->var_store.count > 0U && mt_var_name_valid(name)) {
    const MtVarEntry *e = mt_var_find(
        &s->var_store,
        (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
        name);
    if (!e)
      e = mt_var_find(
          &s->var_store,
          (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
          name);
    if (e) {
      if (e->type == MT_VAR_INT64)
        return e->current_value.as_int64;
      if (e->type == MT_VAR_BOOL)
        return e->current_value.as_bool ? 1 : 0;
      if (e->type == MT_VAR_FLOAT)
        return (int64_t)llroundf(e->current_value.as_float);
    }
  }
  return 0;
}

static void sim_mirror_var_to_store(Studio *s, const char *name,
                                    int64_t value) {
  if (!s || !name || !mt_var_name_valid(name))
    return;
  if (s->var_store.next_id == 0U)
    mt_var_store_init(&s->var_store);
  const MtVarEntry *e = mt_var_find(
      &s->var_store,
      (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U}, name);
  if (!e)
    e = mt_var_find(
        &s->var_store,
        (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
        name);
  if (e) {
    if (e->type == MT_VAR_INT64)
      (void)mt_var_set(&s->var_store, e->id, mt_var_value_int64(value));
    else if (e->type == MT_VAR_BOOL)
      (void)mt_var_set(&s->var_store, e->id, mt_var_value_bool(value != 0));
    else if (e->type == MT_VAR_FLOAT)
      (void)mt_var_set(&s->var_store, e->id, mt_var_value_float((float)value));
    if (e->type == MT_VAR_INT64 &&
        (e->id == s->score_var_id || SDL_strcmp(name, "score") == 0)) {
      if (s->score_var_id == 0U)
        s->score_var_id = e->id;
      s->app.preview_score = value;
      s->last_synced_score = value;
    }
    return;
  }
  uint64_t new_id = 0U;
  if (mt_var_define(&s->var_store,
                    &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                 .type = MT_VAR_INT64,
                                 .name = name,
                                 .initial_value = mt_var_value_int64(0)},
                    &new_id) == MT_SUCCESS) {
    (void)mt_var_set(&s->var_store, new_id, mt_var_value_int64(value));
    if (SDL_strcmp(name, "score") == 0 && s->score_var_id == 0U) {
      s->score_var_id = new_id;
      s->app.preview_score = value;
      s->last_synced_score = value;
    }
  }
}

bool studio_var_set(Studio *s, const char *name, int64_t value) {
  if (!s || !name || !name[0])
    return false;
  for (int i = 0; i < s->rule_vars.count; ++i) {
    if (SDL_strcmp(s->rule_vars.items[i].name, name) == 0) {
      s->rule_vars.items[i].value = value;
      sim_mirror_var_to_store(s, name, value);
      return true;
    }
  }
  if (s->rule_vars.count >= STUDIO_VARS_MAX)
    return false;
  StudioVar *v = &s->rule_vars.items[s->rule_vars.count++];
  SDL_strlcpy(v->name, name, sizeof v->name);
  v->value = value;
  sim_mirror_var_to_store(s, name, value);
  return true;
}

int64_t studio_var_add(Studio *s, const char *name, int64_t delta) {
  const int64_t next = studio_var_get(s, name) + delta;
  (void)studio_var_set(s, name, next);
  return next;
}

static bool rule_apply_var_expr(Studio *s, const char *expr, char *out_trace,
                                size_t cap) {
  if (!s || !expr || !expr[0])
    return false;
  const char *op_add = SDL_strstr(expr, "+=");
  const char *op_sub = SDL_strstr(expr, "-=");
  const char *op_eq = op_add || op_sub ? NULL : SDL_strchr(expr, '=');
  const char *op_pos = op_add ? op_add : (op_sub ? op_sub : op_eq);
  if (!op_pos || op_pos == expr)
    return false;
  const size_t nlen = (size_t)(op_pos - expr);
  if (nlen == 0 || nlen >= 32)
    return false;
  char name[32];
  SDL_memcpy(name, expr, nlen);
  name[nlen] = '\0';
  const char *val_s = op_pos + (op_eq ? 1 : 2);
  char *endp = NULL;
  const int64_t rhs = (int64_t)SDL_strtoll(val_s, &endp, 10);
  if (endp == val_s)
    return false;
  const int64_t old_v = studio_var_get(s, name);
  const int64_t new_v = op_add   ? studio_var_add(s, name, rhs)
                        : op_sub ? studio_var_add(s, name, -rhs)
                                 : (studio_var_set(s, name, rhs) ? rhs : old_v);
  if (out_trace && cap > 0)
    SDL_snprintf(out_trace, cap, "%s:%lld->%lld", name, (long long)old_v,
                 (long long)new_v);
  return true;
}

static bool rule_eval_var_scene(const Studio *s, const char *expr,
                                char *out_scene, size_t scene_cap) {
  if (!s || !expr || !expr[0] || !out_scene || scene_cap == 0)
    return false;
  const char *colon = SDL_strchr(expr, ':');
  if (!colon || colon[1] == '\0')
    return false;
  int op = 0; /* 1:>= 2:<= 3:== 4:> 5:< */
  const char *op_pos = NULL;
  int op_len = 0;
  if ((op_pos = SDL_strstr(expr, ">=")) && op_pos < colon) {
    op = 1;
    op_len = 2;
  } else if ((op_pos = SDL_strstr(expr, "<=")) && op_pos < colon) {
    op = 2;
    op_len = 2;
  } else if ((op_pos = SDL_strstr(expr, "==")) && op_pos < colon) {
    op = 3;
    op_len = 2;
  } else if ((op_pos = SDL_strchr(expr, '>')) && op_pos < colon) {
    op = 4;
    op_len = 1;
  } else if ((op_pos = SDL_strchr(expr, '<')) && op_pos < colon) {
    op = 5;
    op_len = 1;
  } else {
    return false;
  }
  const size_t nlen = (size_t)(op_pos - expr);
  if (nlen == 0 || nlen >= 32)
    return false;
  char name[32];
  SDL_memcpy(name, expr, nlen);
  name[nlen] = '\0';
  char *endp = NULL;
  const int64_t rhs = (int64_t)SDL_strtoll(op_pos + op_len, &endp, 10);
  if (endp != colon)
    return false;
  const int64_t lhs = studio_var_get(s, name);
  const bool matched = op == 1   ? (lhs >= rhs)
                       : op == 2 ? (lhs <= rhs)
                       : op == 3 ? (lhs == rhs)
                       : op == 4 ? (lhs > rhs)
                                 : (lhs < rhs);
  if (!matched)
    return false;
  SDL_strlcpy(out_scene, colon + 1, scene_cap);
  return true;
}

static void push_rule_trace(Studio *s, int rule_index, const char *text);

static bool rule_exec_scene_target(Studio *s, int rule_idx, const char *target,
                                   int *collect_count) {
  if (SDL_strcmp(target, "restart") == 0) {
    studio_audio_stop_all(s);
    ++s->rule_scene_switches;
    SDL_strlcpy(s->switched_scene, target, sizeof(s->switched_scene));
    if (s->rule_trace_enabled) {
      char msg[64];
      SDL_snprintf(msg, sizeof(msg), "#%d scene:restart", rule_idx + 1);
      push_rule_trace(s, rule_idx + 1, msg);
    }
    for (size_t k = 0;
         k < s->app.preview.runtime.count && k < s->app.scene.count; ++k) {
      s->app.preview.runtime.nodes[k].transform =
          s->app.scene.nodes[k].transform;
      s->app.preview.runtime.nodes[k].visible = s->app.scene.nodes[k].visible;
    }
    for (int k = 0; k < s->studio_rule_count; ++k)
      s->studio_rules[k].consumed = false;
    s->rule_vars.count = 0;
    for (size_t vi = 0U; vi < s->var_store.count; ++vi) {
      const MtVarEntry *ve = mt_var_at(&s->var_store, vi);
      if (ve && ve->scope == MT_VAR_SCOPE_SCENE && !ve->persistent &&
          ve->id != s->score_var_id)
        (void)mt_var_set(&s->var_store, ve->id, ve->initial_value);
    }
    s->rule_break_hit = 0;
    if (collect_count)
      *collect_count = 0;
    studio_anim_runtime_reset(s);
    studio_timeline_runtime_start(s);
    return false;
  }
  if (studio_sim_switch_runtime_scene(s, target)) {
    if (s->rule_trace_enabled) {
      char msg[64];
      SDL_snprintf(msg, sizeof(msg), "#%d scene:%s", rule_idx + 1, target);
      push_rule_trace(s, rule_idx + 1, msg);
    }
    return true;
  }
  return false;
}

static void push_rule_trace(Studio *s, int rule_index, const char *text) {
  if (!s || !s->rule_trace_enabled || !text)
    return;
  if (s->rule_trace_count >= 8) {
    SDL_memmove(&s->rule_trace[0], &s->rule_trace[1],
                7 * sizeof(s->rule_trace[0]));
    s->rule_trace_count = 7;
  }
  const int idx = s->rule_trace_count++;
  s->rule_trace[idx].step = s->rule_trace_step;
  s->rule_trace[idx].rule_index = rule_index;
  SDL_strlcpy(s->rule_trace[idx].text, text, sizeof(s->rule_trace[idx].text));
  ++s->rule_trace_total;
}

/** @brief Per-call runtime context handed to the rule host callbacks. */
typedef struct {
  Studio *s; /**< Owning studio session. */
  int dx;    /**< Current input direction on X. */
  int dy;    /**< Current input direction on Y. */
} RuleScriptCtx;

static MtResult rule_host_add_score(void *ud, const int64_t *args, size_t argc,
                                    int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  c->s->app.preview_score += args[0];
  studio_vars_sync_score(c->s);
  *out_ret = c->s->app.preview_score;
  return MT_SUCCESS;
}

static MtResult rule_host_get_score(void *ud, const int64_t *args, size_t argc,
                                    int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  (void)args;
  if (!c || !c->s || argc != 0U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = c->s->app.preview_score;
  return MT_SUCCESS;
}

static MtResult rule_host_move(void *ud, const int64_t *args, size_t argc,
                               int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 4U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  MtEditorNode *n =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[0]);
  if (!n || studio_sim_rule_target_removed(c->s, n->id))
    return MT_SUCCESS;
  const float spd = (float)args[1] / 1e6f;
  const float dt = (float)STUDIO_TICK_NS * 1e-9f;
  MtVec2 cur = n->transform.translation;
  MtVec2 nx = {cur.x + spd * dt * (float)args[2], cur.y};
  if (!studio_collides_solid(&c->s->app, nx, n->transform.scale))
    cur.x = nx.x;
  MtVec2 ny = {cur.x, cur.y + spd * dt * (float)args[3]};
  if (!studio_collides_solid(&c->s->app, ny, n->transform.scale))
    cur.y = ny.y;
  n->transform.translation = cur;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult rule_host_collect(void *ud, const int64_t *args, size_t argc,
                                  int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  MtEditorNode *n =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[0]);
  if (n)
    n->visible = false;
  *out_ret = n ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult rule_host_set_visible(void *ud, const int64_t *args,
                                      size_t argc, int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  MtEditorNode *n =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[0]);
  if (n)
    n->visible = args[1] != 0;
  *out_ret = n ? 1 : 0;
  return MT_SUCCESS;
}

static int64_t rule_host_micro(double v) {
  const double scaled = v * 1e6;
  if (scaled > 9.0e15)
    return INT64_C(9000000000000000);
  if (scaled < -9.0e15)
    return -INT64_C(9000000000000000);
  return (int64_t)scaled;
}

static MtResult rule_host_node_x(void *ud, const int64_t *args, size_t argc,
                                 int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtEditorNode *n =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[0]);
  *out_ret = n ? rule_host_micro((double)n->transform.translation.x) : 0;
  return MT_SUCCESS;
}

static MtResult rule_host_node_y(void *ud, const int64_t *args, size_t argc,
                                 int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtEditorNode *n =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[0]);
  *out_ret = n ? rule_host_micro((double)n->transform.translation.y) : 0;
  return MT_SUCCESS;
}

static MtResult rule_host_set_pos(void *ud, const int64_t *args, size_t argc,
                                  int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 3U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  MtEditorNode *n =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[0]);
  if (n) {
    n->transform.translation.x = (float)args[1] / 1e6f;
    n->transform.translation.y = (float)args[2] / 1e6f;
  }
  *out_ret = n ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult rule_host_var_get(void *ud, const int64_t *args, size_t argc,
                                  int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  if (idx >= 0 && idx < c->s->rule_vars.count) {
    *out_ret = c->s->rule_vars.items[idx].value;
    return MT_SUCCESS;
  }
  if (idx >= 0 && (size_t)idx < c->s->var_store.count) {
    const MtVarEntry *e = mt_var_at(&c->s->var_store, (size_t)idx);
    if (e) {
      if (e->type == MT_VAR_INT64)
        *out_ret = e->current_value.as_int64;
      else if (e->type == MT_VAR_BOOL)
        *out_ret = e->current_value.as_bool ? 1 : 0;
      else if (e->type == MT_VAR_FLOAT)
        *out_ret = (int64_t)llroundf(e->current_value.as_float);
      else
        *out_ret = 0;
      return MT_SUCCESS;
    }
  }
  *out_ret = 0;
  return MT_SUCCESS;
}

static MtResult rule_host_var_set(void *ud, const int64_t *args, size_t argc,
                                  int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  if (idx < 0 || idx >= STUDIO_VARS_MAX) {
    *out_ret = 0;
    return MT_SUCCESS;
  }
  if (idx < c->s->rule_vars.count) {
    c->s->rule_vars.items[idx].value = args[1];
    sim_mirror_var_to_store(c->s, c->s->rule_vars.items[idx].name, args[1]);
    *out_ret = args[1];
    return MT_SUCCESS;
  }
  if ((size_t)idx < c->s->var_store.count) {
    const MtVarEntry *e = mt_var_at(&c->s->var_store, (size_t)idx);
    if (e) {
      if (e->type == MT_VAR_INT64)
        (void)mt_var_set(&c->s->var_store, e->id, mt_var_value_int64(args[1]));
      else if (e->type == MT_VAR_BOOL)
        (void)mt_var_set(&c->s->var_store, e->id,
                         mt_var_value_bool(args[1] != 0));
      else if (e->type == MT_VAR_FLOAT)
        (void)mt_var_set(&c->s->var_store, e->id,
                         mt_var_value_float((float)args[1]));
      if (e->id == c->s->score_var_id && e->type == MT_VAR_INT64) {
        c->s->app.preview_score = args[1];
        c->s->last_synced_score = args[1];
      }
      *out_ret = args[1];
      return MT_SUCCESS;
    }
  }
  for (int k = c->s->rule_vars.count; k <= idx; ++k) {
    SDL_snprintf(c->s->rule_vars.items[k].name,
                 sizeof c->s->rule_vars.items[k].name, "v%d", k);
    c->s->rule_vars.items[k].value = 0;
  }
  c->s->rule_vars.count = idx + 1;
  c->s->rule_vars.items[idx].value = args[1];
  sim_mirror_var_to_store(c->s, c->s->rule_vars.items[idx].name, args[1]);
  *out_ret = args[1];
  return MT_SUCCESS;
}

static MtResult rule_host_play_audio(void *ud, const int64_t *args, size_t argc,
                                     int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  (void)args;
  if (!c || !c->s || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  return MT_SUCCESS;
}

static MtResult rule_host_switch_scene(void *ud, const int64_t *args,
                                       size_t argc, int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  (void)args;
  if (!c || !c->s || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  return MT_SUCCESS;
}

static MtResult rule_host_fsm_trigger(void *ud, const int64_t *args,
                                      size_t argc, int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  (void)args;
  if (!c || !c->s || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  return MT_SUCCESS;
}

static MtResult rule_host_collide_enter(void *ud, const int64_t *args,
                                        size_t argc, int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  if (!c || !c->s || !args || argc != 3U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  const MtEditorNode *a =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[1]);
  const MtEditorNode *b =
      studio_sim_find_node_by_id(&c->s->app.preview.runtime, (uint64_t)args[2]);
  if (a && b)
    *out_ret = studio_physics_nodes_overlap(c->s, a, b) ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult rule_host_timer_tick(void *ud, const int64_t *args, size_t argc,
                                     int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  (void)args;
  if (!c || !c->s || argc != 3U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  return MT_SUCCESS;
}

static MtResult rule_host_call_script(void *ud, const int64_t *args,
                                      size_t argc, int64_t *out_ret) {
  RuleScriptCtx *c = (RuleScriptCtx *)ud;
  (void)args;
  if (!c || !c->s || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 0;
  return MT_SUCCESS;
}

static size_t rule_script_hosts(MtVm2HostBinding *out, size_t cap) {
  static const MtVmHostFn kFns[MT_RULES_BRIDGE_HOST_COUNT] = {
      rule_host_add_score,   rule_host_get_score,     rule_host_move,
      rule_host_collect,     rule_host_set_visible,   rule_host_node_x,
      rule_host_node_y,      rule_host_set_pos,       rule_host_var_get,
      rule_host_var_set,     rule_host_play_audio,    rule_host_switch_scene,
      rule_host_fsm_trigger, rule_host_collide_enter, rule_host_timer_tick,
      rule_host_call_script};
  const size_t n = mt_rules_bridge_host_specs(out, cap);
  if (out) {
    for (size_t i = 0U; i < cap && i < n; ++i)
      out[i].fn = kFns[i];
  }
  return n;
}

static void rule_script_fail(Studio *s, int rule_idx, const char *what) {
  if (!s)
    return;
  ++s->rule_script_errors;
  if (!s->rule_trace_enabled)
    return;
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "#%d script_err:%s", rule_idx + 1,
               what ? what : "?");
  push_rule_trace(s, rule_idx + 1, msg);
}

static void studio_exec_rule_script(Studio *s, const StudioRule *r,
                                    int rule_idx, int dx, int dy) {
  if (!s || !r)
    return;
  MtRuleScriptCall call = {0};
  if (mt_rules_parse_script_call(r->payload, &call) != MT_SUCCESS) {
    rule_script_fail(s, rule_idx, r->payload);
    return;
  }
  char full[1200];
  if (s->has_project && s->project_dir[0]) {
    if (SDL_snprintf(full, sizeof full, "%s/%s", s->project_dir,
                     call.script_path) >= (int)sizeof full) {
      rule_script_fail(s, rule_idx, call.script_path);
      return;
    }
  } else {
    SDL_strlcpy(full, call.script_path, sizeof full);
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(full, &info) || info.type != SDL_PATHTYPE_FILE ||
      info.size > (Uint64)MT_SCRIPT_DOC_MAX_BYTES) {
    rule_script_fail(s, rule_idx, call.script_path);
    return;
  }
  FILE *fp = fopen(full, "rb");
  if (!fp) {
    rule_script_fail(s, rule_idx, call.script_path);
    return;
  }
  const size_t src_cap = (size_t)info.size + 1U;
  char *src = (char *)calloc(src_cap, 1U);
  if (!src) {
    (void)fclose(fp);
    rule_script_fail(s, rule_idx, call.script_path);
    return;
  }
  const size_t got = fread(src, 1, src_cap, fp);
  const bool complete = feof(fp) && !ferror(fp);
  (void)fclose(fp);
  if (!complete || got > (size_t)info.size || memchr(src, 0, got)) {
    free(src);
    rule_script_fail(s, rule_idx, call.script_path);
    return;
  }
  src[got] = '\0';
  bool compile_source = true;
#ifdef MT_GAME_AOT
  const MtScriptAot *native = mt_game_aot_find(src, got);
  compile_source = native == NULL;
#endif
  MtVm2Program *prog = compile_source ? calloc(1U, sizeof *prog) : NULL;
  MtVm2State *vm = (MtVm2State *)calloc(1U, sizeof *vm);
  if ((compile_source && !prog) || !vm) {
    free(prog);
    free(vm);
    free(src);
    rule_script_fail(s, rule_idx, call.script_path);
    return;
  }
  MtVm2HostBinding hosts[MT_RULES_BRIDGE_HOST_COUNT];
  (void)rule_script_hosts(hosts, MT_RULES_BRIDGE_HOST_COUNT);
  MtScript2Error err = {0};
  if (compile_source &&
      mt_script2_compile(src, hosts, MT_RULES_BRIDGE_HOST_COUNT, prog, &err) !=
          MT_SUCCESS) {
    free(prog);
    free(vm);
    free(src);
    rule_script_fail(s, rule_idx, call.script_path);
    return;
  }
  free(src);
  int64_t arg_vals[MT_RULE_SCRIPT_ARGS_MAX];
  MtVm2Type arg_types[MT_RULE_SCRIPT_ARGS_MAX];
  for (size_t i = 0U; i < call.arg_count; ++i) {
    const MtRuleScriptArg *a = &call.args[i];
    arg_types[i] = MT_VM2_TYPE_INT;
    switch (a->kind) {
    case MT_RULE_ARG_BOOL:
      arg_vals[i] = a->value;
      arg_types[i] = MT_VM2_TYPE_BOOL;
      break;
    case MT_RULE_ARG_FIXED:
      arg_vals[i] = a->value;
      arg_types[i] = MT_VM2_TYPE_FIXED;
      break;
    case MT_RULE_ARG_SOURCE_ID:
      arg_vals[i] = (int64_t)r->source_id;
      break;
    case MT_RULE_ARG_TARGET_ID:
      arg_vals[i] = (int64_t)r->target_id;
      break;
    case MT_RULE_ARG_SCORE:
      arg_vals[i] = s->app.preview_score;
      break;
    case MT_RULE_ARG_DX:
      arg_vals[i] = (int64_t)dx;
      break;
    case MT_RULE_ARG_DY:
      arg_vals[i] = (int64_t)dy;
      break;
    case MT_RULE_ARG_VAR:
      arg_vals[i] = studio_var_get(s, a->var_name);
      break;
    default:
      arg_vals[i] = a->value;
      break;
    }
  }
  RuleScriptCtx rc = {.s = s, .dx = dx, .dy = dy};
  const MtVm2Context ctx = {.hosts = hosts,
                            .host_count = MT_RULES_BRIDGE_HOST_COUNT,
                            .user_data = &rc};
  const MtVm2CallSpec spec = {.name = call.func_name,
                              .args = arg_vals,
                              .arg_types = arg_types,
                              .arg_count = call.arg_count};
  MtResult res;
#ifdef MT_GAME_AOT
  if (native) {
    res = mt_aot_call(native, vm, &ctx, mt_vm2_sandbox_default(), spec);
    if (SDL_getenv("MATHOT_AOT_TRACE"))
      SDL_Log("script_aot %s", call.script_path);
  } else
#endif
  {
    res = mt_vm2_call(vm, prog, &ctx, mt_vm2_sandbox_default(), spec);
  }
  if (res == MT_SUCCESS && vm->status != MT_VM2_STATUS_FAULTED) {
    ++s->rule_script_calls;
    s->rule_script_last_result = vm->result;
    if (s->rule_trace_enabled) {
      char msg[96];
      SDL_snprintf(msg, sizeof(msg), "#%d script:%s=%lld", rule_idx + 1,
                   call.script_path, (long long)vm->result);
      push_rule_trace(s, rule_idx + 1, msg);
    }
  } else {
    rule_script_fail(s, rule_idx, call.script_path);
  }
  free(vm);
  free(prog);
}

static int64_t rule_score_delta(const StudioRule *r) {
  if (!r || !r->payload[0])
    return 10;
  char *endp = NULL;
  const long long v = strtoll(r->payload, &endp, 10);
  if (endp == r->payload || *endp != '\0')
    return 10;
  return (int64_t)v;
}

static void rule_apply_add_score(Studio *s, const StudioRule *r, int rule_idx) {
  const int64_t prev = s->app.preview_score;
  s->app.preview_score += rule_score_delta(r);
  studio_vars_sync_score(s);
  if (s->rule_trace_enabled) {
    char msg[64];
    SDL_snprintf(msg, sizeof(msg), "#%d score:%lld->%lld", rule_idx + 1,
                 (long long)prev, (long long)s->app.preview_score);
    push_rule_trace(s, rule_idx + 1, msg);
  }
}

static bool rule_condition_holds(const Studio *s, const MtRuleCondition *cond) {
  if (!cond || cond->kind == MT_RULE_COND_NONE)
    return true;
  if (!s || !mt_rules_condition_valid(cond))
    return false;
  if (cond->kind != MT_RULE_COND_VAR)
    return false;
  int64_t lhs = 0;
  const MtVarEntry *by_id =
      cond->var_id != 0U ? mt_var_get(&s->var_store, cond->var_id) : NULL;
  if (by_id) {
    if (by_id->type == MT_VAR_INT64)
      lhs = by_id->current_value.as_int64;
    else if (by_id->type == MT_VAR_BOOL)
      lhs = by_id->current_value.as_bool ? 1 : 0;
    else if (by_id->type == MT_VAR_FLOAT)
      lhs = (int64_t)llround((double)by_id->current_value.as_float *
                             (double)MT_VM2_FIXED_SCALE);
  } else {
    lhs = studio_var_get(s, cond->var_name);
  }
  if (cond->value_type == MT_VAR_BOOL) {
    const int64_t bval = lhs != 0 ? 1 : 0;
    return cond->op == MT_RULE_CMP_EQ ? (bval == cond->int_value)
                                      : (bval != cond->int_value);
  }
  if (cond->value_type == MT_VAR_INT64) {
    const int64_t rhs = cond->int_value;
    switch (cond->op) {
    case MT_RULE_CMP_EQ:
      return lhs == rhs;
    case MT_RULE_CMP_NE:
      return lhs != rhs;
    case MT_RULE_CMP_LT:
      return lhs < rhs;
    case MT_RULE_CMP_LE:
      return lhs <= rhs;
    case MT_RULE_CMP_GT:
      return lhs > rhs;
    case MT_RULE_CMP_GE:
      return lhs >= rhs;
    }
    return false;
  }
  if (cond->value_type == MT_VAR_FLOAT) {
    const double lhs_f = (double)lhs / (double)MT_VM2_FIXED_SCALE;
    const double rhs_f = (double)cond->float_value;
    switch (cond->op) {
    case MT_RULE_CMP_EQ:
      return lhs_f == rhs_f;
    case MT_RULE_CMP_NE:
      return lhs_f != rhs_f;
    case MT_RULE_CMP_LT:
      return lhs_f < rhs_f;
    case MT_RULE_CMP_LE:
      return lhs_f <= rhs_f;
    case MT_RULE_CMP_GT:
      return lhs_f > rhs_f;
    case MT_RULE_CMP_GE:
      return lhs_f >= rhs_f;
    }
    return false;
  }
  return false;
}

void studio_step_rules(Studio *s, uint64_t step_ns, int dx, int dy) {
  if (!s || !s->app.playing || s->studio_rule_count <= 0)
    return;
  ++s->rule_trace_step;
  int budget = 64;
  const float dt = (float)((double)step_ns * 1e-9);
  /* Toplama kuralları adım sonunda uygulanır; aynı temastaki diğer kurallar
   * sıradan bağımsız çalışır. */
  int collect[STUDIO_RULES_MAX];
  int collect_count = 0;
  for (int i = 0; i < s->studio_rule_count && budget > 0; ++i) {
    StudioRule *r = &s->studio_rules[i];
    if (r->trigger < SR_TRIG_INPUT || r->trigger > SR_TRIG_VAR_CHANGED ||
        r->effect < SR_ACT_MOVE || r->effect > SR_ACT_CALL_SCRIPT)
      continue;
    if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE) {
      MtEditorNode *src =
          studio_sim_find_node_by_id(&s->app.preview.runtime, r->source_id);
      if (src && (dx != 0 || dy != 0) &&
          rule_condition_holds(s, &r->condition) &&
          !studio_sim_rule_target_removed(s, src->id)) {
        const float spd = r->speed > 0.0f ? r->speed : 3.0f;
        const MtVec2 before = src->transform.translation;
        MtVec2 cur = before;
        MtVec2 nx = {cur.x + spd * dt * (float)dx, cur.y};
        if (!studio_collides_solid(&s->app, nx, src->transform.scale))
          cur.x = nx.x;
        MtVec2 ny = {cur.x, cur.y + spd * dt * (float)dy};
        if (!studio_collides_solid(&s->app, ny, src->transform.scale))
          cur.y = ny.y;
        src->transform.translation = cur;
        if (s->rule_trace_enabled && (fabsf(cur.x - before.x) > 1e-5f ||
                                      fabsf(cur.y - before.y) > 1e-5f)) {
          char msg[64];
          if (fabsf(cur.x - before.x) >= fabsf(cur.y - before.y))
            SDL_snprintf(msg, sizeof(msg), "#%d x:%.2f->%.2f", i + 1,
                         (double)before.x, (double)cur.x);
          else
            SDL_snprintf(msg, sizeof(msg), "#%d y:%.2f->%.2f", i + 1,
                         (double)before.y, (double)cur.y);
          push_rule_trace(s, i + 1, msg);
        }
        --budget;
      }
    } else if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_CALL_SCRIPT) {
      if ((dx != 0 || dy != 0) && rule_condition_holds(s, &r->condition)) {
        --budget;
        studio_exec_rule_script(s, r, i, dx, dy);
        if (s->rule_trace_enabled && r->breakpoint) {
          s->rule_break_hit = i + 1;
          s->live_debugger.paused = true;
          char bmsg[32];
          SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
          push_rule_trace(s, i + 1, bmsg);
        }
      }
    } else if (r->trigger == SR_TRIG_COLLIDE) {
      MtEditorNode *src =
          studio_sim_find_node_by_id(&s->app.preview.runtime, r->source_id);
      MtEditorNode *dst =
          studio_sim_find_node_by_id(&s->app.preview.runtime, r->target_id);
      if (!src || !dst)
        continue;
      if (r->effect == SR_ACT_COLLECT && r->consumed)
        continue;
      const bool touching = studio_physics_nodes_overlap(s, src, dst);
      if (touching && !r->contact_latch) {
        r->contact_latch = true;
        if (!rule_condition_holds(s, &r->condition))
          continue;
        --budget;
        (void)studio_fsm_trigger(&s->fsm_bank, (uint32_t)src->id, "collide");
        if (r->effect == SR_ACT_PLAY_AUDIO) {
          Media *m = studio_find(s, r->payload);
          if (m && m->audio && !m->broken) {
            (void)studio_listen(s, m);
            ++s->rule_audio_fires;
            if (s->rule_trace_enabled) {
              char msg[64];
              SDL_snprintf(msg, sizeof(msg), "#%d audio:%s", i + 1, m->name);
              push_rule_trace(s, i + 1, msg);
            }
          }
        } else if (r->effect == SR_ACT_SWITCH_SCENE) {
          const bool switched =
              rule_exec_scene_target(s, i, r->payload, &collect_count);
          if (s->rule_trace_enabled && r->breakpoint) {
            s->rule_break_hit = i + 1;
            s->live_debugger.paused = true;
            char bmsg[32];
            SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
            push_rule_trace(s, i + 1, bmsg);
          }
          if (switched)
            return;
        } else if (r->effect == SR_ACT_ADD_SCORE) {
          rule_apply_add_score(s, r, i);
        } else if (r->effect == SR_ACT_COLLECT &&
                   collect_count < STUDIO_RULES_MAX) {
          collect[collect_count++] = i;
        } else if (r->effect == SR_ACT_SET_VAR) {
          char vmsg[48] = "";
          if (rule_apply_var_expr(s, r->payload, vmsg, sizeof vmsg) &&
              s->rule_trace_enabled) {
            char msg[80];
            SDL_snprintf(msg, sizeof(msg), "#%d var:%s", i + 1, vmsg);
            push_rule_trace(s, i + 1, msg);
          }
        } else if (r->effect == SR_ACT_FSM_TRIGGER) {
          if (r->source_id != 0)
            (void)studio_fsm_trigger(&s->fsm_bank, (uint32_t)r->source_id,
                                     r->payload);
          else
            for (int f = 0; f < s->fsm_bank.count; ++f)
              (void)studio_fsm_trigger(
                  &s->fsm_bank, s->fsm_bank.items[f].node_id, r->payload);
          if (s->rule_trace_enabled) {
            char msg[64];
            SDL_snprintf(msg, sizeof(msg), "#%d fsm:%s", i + 1, r->payload);
            push_rule_trace(s, i + 1, msg);
          }
        } else if (r->effect == SR_ACT_IF_VAR_SCENE) {
          char target_scene[MT_SCENE_ASSET_PATH_MAX] = "";
          if (rule_eval_var_scene(s, r->payload, target_scene,
                                  sizeof target_scene)) {
            if (s->rule_trace_enabled) {
              char msg[80];
              SDL_snprintf(msg, sizeof(msg), "#%d if:%s", i + 1, target_scene);
              push_rule_trace(s, i + 1, msg);
            }
            const bool switched =
                rule_exec_scene_target(s, i, target_scene, &collect_count);
            if (s->rule_trace_enabled && r->breakpoint) {
              s->rule_break_hit = i + 1;
              s->live_debugger.paused = true;
              char bmsg[32];
              SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
              push_rule_trace(s, i + 1, bmsg);
            }
            if (switched)
              return;
          }
        } else if (r->effect == SR_ACT_CALL_SCRIPT) {
          studio_exec_rule_script(s, r, i, dx, dy);
        }
        if (s->rule_trace_enabled && r->breakpoint &&
            r->effect != SR_ACT_IF_VAR_SCENE) {
          s->rule_break_hit = i + 1;
          s->live_debugger.paused = true;
          char bmsg[32];
          SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
          push_rule_trace(s, i + 1, bmsg);
        }
      } else if (!touching) {
        r->contact_latch = false;
      }
    } else if (r->trigger == SR_TRIG_TIMER) {
      if (r->interval_ms == 0)
        continue;
      r->elapsed_ns += step_ns;
      const uint64_t period = (uint64_t)r->interval_ms * UINT64_C(1000000);
      while (r->elapsed_ns >= period && budget > 0) {
        r->elapsed_ns -= period;
        if (!rule_condition_holds(s, &r->condition))
          continue;
        --budget;
        bool fired_timer = false;
        if (r->effect == SR_ACT_SWITCH_SCENE) {
          fired_timer = true;
          if (rule_exec_scene_target(s, i, r->payload, &collect_count)) {
            if (s->rule_trace_enabled && r->breakpoint) {
              s->rule_break_hit = i + 1;
              s->live_debugger.paused = true;
              char bmsg[32];
              SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
              push_rule_trace(s, i + 1, bmsg);
            }
            return;
          }
        } else if (r->effect == SR_ACT_ADD_SCORE) {
          fired_timer = true;
          rule_apply_add_score(s, r, i);
        } else if (r->effect == SR_ACT_SET_VAR) {
          fired_timer = true;
          char vmsg[48] = "";
          if (rule_apply_var_expr(s, r->payload, vmsg, sizeof vmsg) &&
              s->rule_trace_enabled) {
            char msg[80];
            SDL_snprintf(msg, sizeof(msg), "#%d var:%s", i + 1, vmsg);
            push_rule_trace(s, i + 1, msg);
          }
        } else if (r->effect == SR_ACT_FSM_TRIGGER) {
          fired_timer = true;
          if (r->source_id != 0)
            (void)studio_fsm_trigger(&s->fsm_bank, (uint32_t)r->source_id,
                                     r->payload);
          else
            for (int f = 0; f < s->fsm_bank.count; ++f)
              (void)studio_fsm_trigger(
                  &s->fsm_bank, s->fsm_bank.items[f].node_id, r->payload);
          if (s->rule_trace_enabled) {
            char msg[64];
            SDL_snprintf(msg, sizeof(msg), "#%d fsm:%s", i + 1, r->payload);
            push_rule_trace(s, i + 1, msg);
          }
        } else if (r->effect == SR_ACT_IF_VAR_SCENE) {
          char target_scene[MT_SCENE_ASSET_PATH_MAX] = "";
          if (rule_eval_var_scene(s, r->payload, target_scene,
                                  sizeof target_scene)) {
            fired_timer = true;
            if (rule_exec_scene_target(s, i, target_scene, &collect_count)) {
              if (s->rule_trace_enabled && r->breakpoint) {
                s->rule_break_hit = i + 1;
                s->live_debugger.paused = true;
                char bmsg[32];
                SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
                push_rule_trace(s, i + 1, bmsg);
              }
              return;
            }
          }
        } else if (r->effect == SR_ACT_CALL_SCRIPT) {
          fired_timer = true;
          studio_exec_rule_script(s, r, i, dx, dy);
        }
        if (fired_timer && s->rule_trace_enabled && r->breakpoint) {
          s->rule_break_hit = i + 1;
          s->live_debugger.paused = true;
          char bmsg[32];
          SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
          push_rule_trace(s, i + 1, bmsg);
        }
      }
    } else if (r->trigger == SR_TRIG_VAR_CHANGED) {
      const bool holds = r->condition.kind == MT_RULE_COND_VAR &&
                         rule_condition_holds(s, &r->condition);
      if (holds && !r->contact_latch) {
        r->contact_latch = true;
        --budget;
        if (r->effect == SR_ACT_ADD_SCORE) {
          rule_apply_add_score(s, r, i);
        } else if (r->effect == SR_ACT_SWITCH_SCENE) {
          if (rule_exec_scene_target(s, i, r->payload, &collect_count))
            return;
        } else if (r->effect == SR_ACT_SET_VAR) {
          (void)rule_apply_var_expr(s, r->payload, NULL, 0);
        } else if (r->effect == SR_ACT_CALL_SCRIPT) {
          studio_exec_rule_script(s, r, i, dx, dy);
        }
      } else if (!holds) {
        r->contact_latch = false;
      }
    }
  }
  for (int k = 0; k < collect_count; ++k) {
    const int idx = collect[k];
    StudioRule *r = &s->studio_rules[idx];
    r->consumed = true;
    MtEditorNode *dst =
        studio_sim_find_node_by_id(&s->app.preview.runtime, r->target_id);
    if (dst) {
      dst->visible = false;
      if (s->rule_trace_enabled) {
        char msg[64];
        SDL_snprintf(msg, sizeof(msg), "#%d collect:%s", idx + 1, dst->name);
        push_rule_trace(s, idx + 1, msg);
      }
    }
  }
}

uint64_t studio_sim_phys_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

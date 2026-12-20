#include "studio.h"
#include <math.h>
#include <stdio.h>

static uint64_t hash_bytes(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

uint64_t studio_scene_hash(const MtEditorScene *scene) {
  uint64_t h = 14695981039346656037ULL;
  h = hash_bytes(h, &scene->count, sizeof(scene->count));
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    h = hash_bytes(h, &n->id, sizeof(n->id));
    h = hash_bytes(h, &n->parent_id, sizeof(n->parent_id));
    h = hash_bytes(h, &n->visible, sizeof(n->visible));
    h = hash_bytes(h, &n->transform, sizeof(n->transform));
    h = hash_bytes(h, n->name, SDL_strlen(n->name) + 1);
    h = hash_bytes(h, n->asset, SDL_strlen(n->asset) + 1);
  }
  return h;
}

bool studio_dirty(const Studio *s) {
  return studio_scene_hash(&s->app.scene) != s->saved_hash;
}

static bool collides_solid_tile(const MtEditorApp *a, MtVec2 center,
                                MtVec2 scale) {
  const MtVec2 half = {fabsf(scale.x) * 0.45f, fabsf(scale.y) * 0.45f};
  const MtAabb2 player_box = {.min = {center.x - half.x, center.y - half.y},
                              .max = {center.x + half.x, center.y + half.y}};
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
  if (!a->playing)
    return true;
  if (mt_editor_preview_step(&a->preview, step_ns, (MtVec2){0}) != MT_SUCCESS)
    return false;
  const float dt = (float)((double)step_ns * 1e-9);
  for (size_t i = 0; i < a->preview.runtime.count; ++i) {
    MtEditorNode *n = &a->preview.runtime.nodes[i];
    if (SDL_strcmp(n->asset, "sprites/player.png") == 0) {
      MtVec2 cur = n->transform.translation;
      MtVec2 next_x = {cur.x + 3.0f * dt * (float)dx, cur.y};
      if (!collides_solid_tile(a, next_x, n->transform.scale))
        cur.x = next_x.x;
      MtVec2 next_y = {cur.x, cur.y + 3.0f * dt * (float)dy};
      if (!collides_solid_tile(a, next_y, n->transform.scale))
        cur.y = next_y.y;
      n->transform.translation = cur;
    } else if (SDL_strcmp(n->asset, "sprites/goal.png") == 0) {
      n->transform.translation.y =
          a->scene.nodes[i].transform.translation.y +
          .14f * sinf((float)a->preview.elapsed_ns * 3e-9f);
    }
  }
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

bool studio_anim_save(const MtEditorTimeline *tl, const char *scene_path) {
  if (!tl || !scene_path || !scene_path[0])
    return false;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.anim", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = fopen(path, "w");
  if (!fp)
    return false;
  fprintf(fp, "mathot-anim-v1\nmode=%d\ncount=%zu\n", (int)tl->mode, tl->count);
  for (size_t i = 0; i < tl->count; ++i)
    fprintf(fp, "frame %u %llu\n", tl->frames[i].frame_index,
            (unsigned long long)tl->frames[i].duration_ns);
  const bool ok = fflush(fp) == 0 && fclose(fp) == 0;
  return ok;
}

bool studio_anim_load(MtEditorTimeline *tl, const char *scene_path) {
  if (!tl || !scene_path || !scene_path[0])
    return false;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.anim", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = fopen(path, "r");
  if (!fp)
    return false;
  char hdr[32] = {0};
  int mode = 0;
  size_t count = 0;
  if (fscanf(fp, "%31s\nmode=%d\ncount=%zu\n", hdr, &mode, &count) != 3 ||
      SDL_strcmp(hdr, "mathot-anim-v1") != 0 ||
      (mode != MT_ANIM_ONCE && mode != MT_ANIM_LOOP) ||
      count > MT_TIMELINE_MAX_FRAMES) {
    fclose(fp);
    return false;
  }
  MtEditorTimeline next = {.mode = (MtAnimMode)mode};
  for (size_t i = 0; i < count; ++i) {
    unsigned idx = 0;
    unsigned long long ns = 0;
    if (fscanf(fp, "frame %u %llu\n", &idx, &ns) != 2 || ns == 0 ||
        mt_editor_timeline_add(&next, (MtAnimFrame){idx, (uint64_t)ns}) !=
            MT_SUCCESS) {
      fclose(fp);
      return false;
    }
  }
  fclose(fp);
  if (next.count > 0) {
    MtAnimClip clip = {0};
    if (mt_editor_timeline_clip(&next, &clip) != MT_SUCCESS)
      return false;
  }
  *tl = next;
  return true;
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
}

bool studio_tiles_save(const TileSnap *t, const char *scene_path) {
  if (!t || !scene_path || !scene_path[0])
    return false;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.tiles", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = fopen(path, "w");
  if (!fp)
    return false;
  fprintf(fp, "mathot-tiles-v1\n");
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (t->bg[i] || t->fg[i] || t->col[i])
      fprintf(fp, "cell %d %u %u %u\n", i, (unsigned)t->bg[i],
              (unsigned)t->fg[i], (unsigned)t->col[i]);
  }
  return fflush(fp) == 0 && fclose(fp) == 0;
}

bool studio_tiles_load(TileSnap *t, const char *scene_path) {
  if (!t || !scene_path || !scene_path[0])
    return false;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.tiles", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = fopen(path, "r");
  if (!fp)
    return false;
  char hdr[32] = {0};
  if (fscanf(fp, "%31s\n", hdr) != 1 ||
      SDL_strcmp(hdr, "mathot-tiles-v1") != 0) {
    fclose(fp);
    return false;
  }
  TileSnap next = {0};
  int idx = 0;
  unsigned bg = 0, fg = 0, col = 0;
  while (fscanf(fp, "cell %d %u %u %u\n", &idx, &bg, &fg, &col) == 4) {
    if (idx >= 0 && idx < MT_EDITOR_TILE_CELLS) {
      next.bg[idx] = (uint8_t)(bg ? 1 : 0);
      next.fg[idx] = (uint8_t)(fg ? 1 : 0);
      next.col[idx] = (uint8_t)(col ? 1 : 0);
    }
  }
  fclose(fp);
  *t = next;
  return true;
}

bool studio_fx_save(const SceneEffects *fx, const char *scene_path) {
  if (!fx || !scene_path || !scene_path[0])
    return false;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.fx", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = fopen(path, "w");
  if (!fp)
    return false;
  fprintf(fp, "mathot-fx-v1\nlife_ms=%u\nvolume=%.3f\nhud_h=%d\nhud_v=%d\n",
          fx->particle_life_ms, (double)fx->audio_volume, (int)fx->hud_h,
          (int)fx->hud_v);
  return fflush(fp) == 0 && fclose(fp) == 0;
}

bool studio_fx_load(SceneEffects *fx, const char *scene_path) {
  if (!fx || !scene_path || !scene_path[0])
    return false;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.fx", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = fopen(path, "r");
  if (!fp)
    return false;
  char hdr[32] = {0};
  unsigned life = 0;
  float vol = 0.0f;
  int hh = 0, hv = 0;
  const bool ok =
      fscanf(fp, "%31s\nlife_ms=%u\nvolume=%f\nhud_h=%d\nhud_v=%d\n", hdr,
             &life, &vol, &hh, &hv) == 5 &&
      SDL_strcmp(hdr, "mathot-fx-v1") == 0 && life >= 100 && life <= 5000 &&
      isfinite(vol) && vol >= 0.0f && vol <= 1.0f && hh >= MT_ALIGN_START &&
      hh <= MT_ALIGN_END && hv >= MT_ALIGN_START && hv <= MT_ALIGN_END;
  fclose(fp);
  if (!ok)
    return false;
  *fx = (SceneEffects){.particle_life_ms = life,
                       .audio_volume = vol,
                       .hud_h = (MtAlign)hh,
                       .hud_v = (MtAlign)hv};
  return true;
}

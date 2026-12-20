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

bool studio_sim_step(MtEditorApp *a, uint64_t step_ns, int dx, int dy) {
  if (!a->playing)
    return true;
  if (mt_editor_preview_step(&a->preview, step_ns, (MtVec2){0}) != MT_SUCCESS)
    return false;
  const float dt = (float)((double)step_ns * 1e-9);
  for (size_t i = 0; i < a->preview.runtime.count; ++i) {
    MtEditorNode *n = &a->preview.runtime.nodes[i];
    if (SDL_strcmp(n->asset, "sprites/player.png") == 0) {
      n->transform.translation.x += 3.0f * dt * (float)dx;
      n->transform.translation.y += 3.0f * dt * (float)dy;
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

#include "studio.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

const SceneEffects studio_default_effects = {.particle_life_ms = 500,
                                             .audio_volume = 0.8f,
                                             .hud_h = MT_ALIGN_START,
                                             .hud_v = MT_ALIGN_START};

static uint64_t hash_bytes(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

uint64_t studio_edit_hash(const Studio *s) {
  const MtEditorScene *scene = &s->app.scene;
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
  /* Tek bir görünür hücre aynı anda birden fazla katmanı örtebilir. */
  h = hash_bytes(h, s->tiles.bg, sizeof(s->tiles.bg));
  h = hash_bytes(h, s->tiles.fg, sizeof(s->tiles.fg));
  h = hash_bytes(h, s->tiles.col, sizeof(s->tiles.col));
  /* Seçili kare, oynatma saati ve canlı parçacıklar oturuma aittir. */
  h = hash_bytes(h, &s->timeline.mode, sizeof(s->timeline.mode));
  h = hash_bytes(h, &s->timeline.count, sizeof(s->timeline.count));
  for (size_t i = 0; i < s->timeline.count; ++i) {
    const MtAnimFrame *frame = &s->timeline.frames[i];
    h = hash_bytes(h, &frame->frame_index, sizeof(frame->frame_index));
    h = hash_bytes(h, &frame->duration_ns, sizeof(frame->duration_ns));
  }
  /* Nesneye bağlı animasyon klipleri (yalnız kalıcı düzenleme alanları). */
  h = hash_bytes(h, &s->anim_bank.count, sizeof(s->anim_bank.count));
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    h = hash_bytes(h, &clip->node_id, sizeof(clip->node_id));
    h = hash_bytes(h, &clip->mode, sizeof(clip->mode));
    h = hash_bytes(h, &clip->count, sizeof(clip->count));
    for (size_t j = 0; j < clip->count; ++j) {
      const MtAnimFrame *frame = &clip->frames[j];
      const StudioAnimFrameSource *src = &clip->sources[j];
      h = hash_bytes(h, &frame->frame_index, sizeof(frame->frame_index));
      h = hash_bytes(h, &frame->duration_ns, sizeof(frame->duration_ns));
      h = hash_bytes(h, &src->kind, sizeof(src->kind));
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        h = hash_bytes(h, src->data.png.path,
                       SDL_strlen(src->data.png.path) + 1);
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        h = hash_bytes(h, src->data.atlas.atlas_path,
                       SDL_strlen(src->data.atlas.atlas_path) + 1);
        h = hash_bytes(h, src->data.atlas.frame_id,
                       SDL_strlen(src->data.atlas.frame_id) + 1);
      }
    }
  }
  h = hash_bytes(h, &s->fx.particle_life_ms, sizeof(s->fx.particle_life_ms));
  h = hash_bytes(h, &s->fx.audio_volume, sizeof(s->fx.audio_volume));
  h = hash_bytes(h, &s->fx.hud_h, sizeof(s->fx.hud_h));
  h = hash_bytes(h, &s->fx.hud_v, sizeof(s->fx.hud_v));
  /* Yalnız .rules dosyasındaki alanlar. Oynatma süresi ve temas geçicidir. */
  h = hash_bytes(h, &s->studio_rule_count, sizeof(s->studio_rule_count));
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    h = hash_bytes(h, &r->trigger, sizeof(r->trigger));
    h = hash_bytes(h, &r->effect, sizeof(r->effect));
    h = hash_bytes(h, &r->source_id, sizeof(r->source_id));
    h = hash_bytes(h, &r->target_id, sizeof(r->target_id));
    h = hash_bytes(h, &r->speed, sizeof(r->speed));
    h = hash_bytes(h, &r->interval_ms, sizeof(r->interval_ms));
    h = hash_bytes(h, r->payload, SDL_strlen(r->payload) + 1);
  }
  /* Prefab bağlantıları ve yerel farklılık maskeleri (.prefabs). */
  h = hash_bytes(h, &s->prefab_ref_count, sizeof(s->prefab_ref_count));
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    const StudioPrefabRef *ref = &s->prefab_refs[i];
    h = hash_bytes(h, &ref->node_id, sizeof(ref->node_id));
    h = hash_bytes(h, &ref->override_mask, sizeof(ref->override_mask));
    h = hash_bytes(h, ref->prefab_path, SDL_strlen(ref->prefab_path) + 1);
  }
  /* Kilitli nesne kimlikleri (.layers). */
  h = hash_bytes(h, &s->locked_count, sizeof(s->locked_count));
  for (int i = 0; i < s->locked_count; ++i)
    h = hash_bytes(h, &s->locked_ids[i], sizeof(s->locked_ids[i]));
  return h;
}

bool studio_dirty(const Studio *s) {
  return studio_edit_hash(s) != s->saved_hash;
}

bool studio_collides_solid(const MtEditorApp *a, MtVec2 center, MtVec2 scale) {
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
      if (!studio_collides_solid(a, next_x, n->transform.scale))
        cur.x = next_x.x;
      MtVec2 next_y = {cur.x, cur.y + 3.0f * dt * (float)dy};
      if (!studio_collides_solid(a, next_y, n->transform.scale))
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

/* Biçim değişmeden her yazım kendi geçici dosyasında tamamlanır.
 * Başka çalışmaya ait mevcut geçici dosyalara dokunulmaz. */
typedef struct {
  char path[1100];
  char tmp[1128];
  FILE *fp;
} SideWriter;

static bool reserve_stage_file(const char *dst, char *out_tmp, size_t out_cap,
                               FILE **out_fp) {
  if (!dst || !dst[0] || !out_tmp || out_cap < 16)
    return false;
  char base[1128];
  if (SDL_snprintf(base, sizeof(base), "%s.tmp", dst) >= (int)sizeof(base))
    return false;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(base, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    return false;
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0 ? SDL_snprintf(out_tmp, out_cap, "%s", base)
                               : SDL_snprintf(out_tmp, out_cap, "%s.%d", base,
                                              attempt - 1);
    if (n < 0 || (size_t)n >= out_cap)
      return false;
    if (out_fp) {
      FILE *fp = fopen(out_tmp, "wbx");
      if (fp) {
        *out_fp = fp;
        return true;
      }
      if (errno != EEXIST)
        return false;
    } else {
      if (!SDL_GetPathInfo(out_tmp, &info))
        return true;
      if (attempt == 0 && info.type == SDL_PATHTYPE_DIRECTORY)
        return false;
    }
  }
  return false;
}

static bool pick_backup_path(const char *dst, char *out_bak, size_t out_cap) {
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0 ? SDL_snprintf(out_bak, out_cap, "%s.bak", dst)
                               : SDL_snprintf(out_bak, out_cap, "%s.bak.%d",
                                              dst, attempt - 1);
    if (n < 0 || (size_t)n >= out_cap)
      return false;
    if (!SDL_GetPathInfo(out_bak, NULL))
      return true;
  }
  return false;
}

static bool begin_side(SideWriter *out, const char *scene, const char *suffix) {
  if (!scene || !scene[0] ||
      SDL_snprintf(out->path, sizeof(out->path), "%s%s", scene, suffix) >=
          (int)sizeof(out->path))
    return false;
  return reserve_stage_file(out->path, out->tmp, sizeof(out->tmp), &out->fp);
}

static bool finish_side(SideWriter *out, bool written) {
  const bool valid = written && !ferror(out->fp);
  const bool closed = fclose(out->fp) == 0;
  if (valid && closed && SDL_RenamePath(out->tmp, out->path))
    return true;
  (void)SDL_RemovePath(out->tmp);
  return false;
}

/* Dosyasız eski sahne geçerli. Erişim hatasını boş veri sayma. */
static int open_side(const char *scene, const char *suffix, FILE **fp) {
  char path[1100];
  if (!scene || !scene[0] ||
      SDL_snprintf(path, sizeof(path), "%s%s", scene, suffix) >=
          (int)sizeof(path))
    return -1;
  *fp = fopen(path, "rb");
  if (!*fp)
    return errno == ENOENT ? 0 : -1;
  return 1;
}

static int next_nonspace(FILE *fp) {
  int ch;
  do {
    ch = fgetc(fp);
  } while (ch != EOF && SDL_isspace(ch));
  return ch;
}

/* İşaretsiz dönüşüm eksi işaretini kabul edebildiği için her basamağı
 * üst sınırı aşmadan oku. */
static bool read_uint(FILE *fp, const char *prefix, uint64_t max,
                      uint64_t *value) {
  int ch = next_nonspace(fp);
  for (; *prefix; ++prefix) {
    if (ch != *prefix)
      return false;
    ch = fgetc(fp);
  }
  if (ch < '0' || ch > '9')
    return false;
  uint64_t n = 0;
  do {
    const uint64_t digit = (uint64_t)(ch - '0');
    if (n > max / 10 || (n == max / 10 && digit > max % 10))
      return false;
    n = n * 10 + digit;
    ch = fgetc(fp);
  } while (ch >= '0' && ch <= '9');
  if (ch != EOF && !SDL_isspace(ch))
    return false;
  *value = n;
  return true;
}

static bool finish_read(FILE *fp) {
  const bool complete = next_nonspace(fp) == EOF && !ferror(fp);
  return fclose(fp) == 0 && complete;
}

static bool anim_rel_path_base_valid(const char *path, const char **out_last) {
  if (!path || !path[0])
    return false;
  const size_t len = SDL_strlen(path);
  if (len >= MT_SCENE_ASSET_PATH_MAX || path[0] == '/' || path[len - 1] == '/')
    return false;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)path[i];
    if (c < 0x20U || c == 0x7fU || c == '\\' || c == ':' || c == '|')
      return false;
  }
  const char *seg = path;
  const char *last_seg = path;
  for (const char *p = path;; ++p) {
    if (*p == '/' || *p == '\0') {
      const size_t slen = (size_t)(p - seg);
      if (slen == 0 || (slen == 1 && seg[0] == '.') ||
          (slen == 2 && seg[0] == '.' && seg[1] == '.'))
        return false;
      last_seg = seg;
      if (*p == '\0')
        break;
      seg = p + 1;
    }
  }
  *out_last = last_seg;
  return true;
}

bool studio_anim_path_valid(const char *path) {
  const char *last_seg = NULL;
  if (!anim_rel_path_base_valid(path, &last_seg))
    return false;
  const size_t base_len = SDL_strlen(last_seg);
  return base_len > 4 && SDL_strcasecmp(last_seg + base_len - 4, ".png") == 0;
}

bool studio_anim_atlas_path_valid(const char *path) {
  const char *last_seg = NULL;
  if (!anim_rel_path_base_valid(path, &last_seg))
    return false;
  const size_t base_len = SDL_strlen(last_seg);
  if (base_len > 6 && SDL_strcasecmp(last_seg + base_len - 6, ".atlas") == 0)
    return true;
  if (base_len > 11 &&
      SDL_strcasecmp(last_seg + base_len - 11, ".atlas.json") == 0)
    return true;
  return false;
}

bool studio_anim_frame_id_valid(const char *frame_id) {
  if (!frame_id || !frame_id[0])
    return false;
  const size_t len = SDL_strlen(frame_id);
  if (len == 0 || len >= 64)
    return false;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)frame_id[i];
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
    if (!ok)
      return false;
  }
  return true;
}

void studio_anim_bank_clear(StudioAnimBank *bank) {
  if (!bank)
    return;
  SDL_memset(bank, 0, sizeof(*bank));
}

StudioAnimClip *studio_anim_bank_find(StudioAnimBank *bank, uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count && i < STUDIO_ANIM_CLIPS_MAX; ++i)
    if (bank->clips[i].node_id == node_id)
      return &bank->clips[i];
  return NULL;
}

const StudioAnimClip *studio_anim_bank_find_const(const StudioAnimBank *bank,
                                                  uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count && i < STUDIO_ANIM_CLIPS_MAX; ++i)
    if (bank->clips[i].node_id == node_id)
      return &bank->clips[i];
  return NULL;
}

StudioAnimClip *studio_anim_bank_get_or_add(StudioAnimBank *bank,
                                            uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  StudioAnimClip *existing = studio_anim_bank_find(bank, node_id);
  if (existing)
    return existing;
  if (bank->count < 0 || bank->count >= STUDIO_ANIM_CLIPS_MAX)
    return NULL;
  StudioAnimClip *clip = &bank->clips[bank->count++];
  SDL_memset(clip, 0, sizeof(*clip));
  clip->node_id = node_id;
  clip->mode = MT_ANIM_ONCE;
  return clip;
}

bool studio_anim_clip_add_png(StudioAnimClip *clip, const char *png_path,
                              uint64_t duration_ns) {
  if (!clip || clip->node_id == 0 ||
      clip->count >= STUDIO_ANIM_CLIP_MAX_FRAMES || duration_ns == 0 ||
      !studio_anim_path_valid(png_path))
    return false;
  const size_t idx = clip->count;
  clip->frames[idx] =
      (MtAnimFrame){.frame_index = (uint32_t)idx, .duration_ns = duration_ns};
  const MtAnimClip check = {
      .frames = clip->frames, .frame_count = idx + 1, .mode = clip->mode};
  if (mt_anim_validate(check, NULL) != MT_SUCCESS)
    return false;
  SDL_memset(&clip->sources[idx], 0, sizeof(clip->sources[idx]));
  clip->sources[idx].kind = STUDIO_ANIM_SRC_PNG_PATH;
  SDL_strlcpy(clip->sources[idx].data.png.path, png_path,
              sizeof(clip->sources[idx].data.png.path));
  clip->count = idx + 1;
  return true;
}

bool studio_anim_clip_set_png(StudioAnimClip *clip, size_t index,
                              const char *png_path) {
  if (!clip || index >= clip->count || !studio_anim_path_valid(png_path))
    return false;
  SDL_memset(&clip->sources[index], 0, sizeof(clip->sources[index]));
  clip->sources[index].kind = STUDIO_ANIM_SRC_PNG_PATH;
  SDL_strlcpy(clip->sources[index].data.png.path, png_path,
              sizeof(clip->sources[index].data.png.path));
  return true;
}

bool studio_anim_clip_add_atlas(StudioAnimClip *clip, const char *atlas_path,
                                const char *frame_id, uint64_t duration_ns) {
  if (!clip || clip->node_id == 0 ||
      clip->count >= STUDIO_ANIM_CLIP_MAX_FRAMES || duration_ns == 0 ||
      !studio_anim_atlas_path_valid(atlas_path) ||
      !studio_anim_frame_id_valid(frame_id))
    return false;
  const size_t idx = clip->count;
  clip->frames[idx] =
      (MtAnimFrame){.frame_index = (uint32_t)idx, .duration_ns = duration_ns};
  const MtAnimClip check = {
      .frames = clip->frames, .frame_count = idx + 1, .mode = clip->mode};
  if (mt_anim_validate(check, NULL) != MT_SUCCESS)
    return false;
  SDL_memset(&clip->sources[idx], 0, sizeof(clip->sources[idx]));
  clip->sources[idx].kind = STUDIO_ANIM_SRC_ATLAS_ID;
  SDL_strlcpy(clip->sources[idx].data.atlas.atlas_path, atlas_path,
              sizeof(clip->sources[idx].data.atlas.atlas_path));
  SDL_strlcpy(clip->sources[idx].data.atlas.frame_id, frame_id,
              sizeof(clip->sources[idx].data.atlas.frame_id));
  clip->count = idx + 1;
  return true;
}

bool studio_anim_clip_set_atlas(StudioAnimClip *clip, size_t index,
                                const char *atlas_path, const char *frame_id) {
  if (!clip || index >= clip->count ||
      !studio_anim_atlas_path_valid(atlas_path) ||
      !studio_anim_frame_id_valid(frame_id))
    return false;
  SDL_memset(&clip->sources[index], 0, sizeof(clip->sources[index]));
  clip->sources[index].kind = STUDIO_ANIM_SRC_ATLAS_ID;
  SDL_strlcpy(clip->sources[index].data.atlas.atlas_path, atlas_path,
              sizeof(clip->sources[index].data.atlas.atlas_path));
  SDL_strlcpy(clip->sources[index].data.atlas.frame_id, frame_id,
              sizeof(clip->sources[index].data.atlas.frame_id));
  return true;
}

bool studio_anim_clip_delete(StudioAnimClip *clip, size_t index) {
  if (!clip || index >= clip->count)
    return false;
  for (size_t k = index; k + 1 < clip->count; ++k) {
    clip->frames[k] = clip->frames[k + 1];
    clip->sources[k] = clip->sources[k + 1];
  }
  --clip->count;
  SDL_memset(&clip->frames[clip->count], 0, sizeof(clip->frames[clip->count]));
  SDL_memset(&clip->sources[clip->count], 0,
             sizeof(clip->sources[clip->count]));
  return true;
}

bool studio_anim_clip_move(StudioAnimClip *clip, size_t index, int delta) {
  if (!clip || index >= clip->count || (delta != -1 && delta != 1))
    return false;
  if (delta < 0 && index == 0)
    return false;
  if (delta > 0 && index + 1 >= clip->count)
    return false;
  const size_t dst = delta < 0 ? index - 1 : index + 1;
  const MtAnimFrame tf = clip->frames[dst];
  const StudioAnimFrameSource ts = clip->sources[dst];
  clip->frames[dst] = clip->frames[index];
  clip->sources[dst] = clip->sources[index];
  clip->frames[index] = tf;
  clip->sources[index] = ts;
  return true;
}

int studio_active_png_index(const Studio *s) {
  if (!s)
    return -1;
  if (s->selected_asset >= 0 && s->selected_asset < s->count &&
      !s->media[s->selected_asset].audio && !s->media[s->selected_asset].broken)
    return s->selected_asset;
  for (int i = s->builtin_count; i < s->count; ++i)
    if (!s->media[i].audio && !s->media[i].broken)
      return i;
  if (s->app.selected < s->app.scene.count) {
    const char *asset = s->app.scene.nodes[s->app.selected].asset;
    for (int i = 0; i < s->count; ++i)
      if (!s->media[i].audio && !s->media[i].broken &&
          SDL_strcmp(s->media[i].path, asset) == 0)
        return i;
  }
  for (int i = 0; i < s->count; ++i)
    if (!s->media[i].audio && !s->media[i].broken)
      return i;
  return -1;
}

static bool parse_u64_strict(const char *text, uint64_t max, uint64_t *out) {
  if (!text || text[0] < '0' || text[0] > '9')
    return false;
  uint64_t n = 0;
  for (const char *p = text; *p; ++p) {
    if (*p < '0' || *p > '9')
      return false;
    const uint64_t d = (uint64_t)(*p - '0');
    if (n > max / 10 || (n == max / 10 && d > max % 10))
      return false;
    n = n * 10 + d;
  }
  *out = n;
  return true;
}

static bool read_line_exact(FILE *fp, char *buf, size_t cap) {
  if (!fgets(buf, (int)cap, fp))
    return false;
  size_t len = SDL_strlen(buf);
  if (len == 0)
    return false;
  if (buf[len - 1] != '\n' && !feof(fp))
    return false;
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
    buf[--len] = '\0';
  return true;
}

static bool consume_rest_of_line_spaces(FILE *fp) {
  int ch;
  while ((ch = fgetc(fp)) != EOF && ch != '\n') {
    if (ch != ' ' && ch != '\t' && ch != '\r')
      return false;
  }
  return true;
}

static bool write_anim_bank_fp(const MtEditorTimeline *tl,
                               const StudioAnimBank *bank, FILE *fp) {
  MtAnimClip clip;
  if (!tl || tl->count > MT_TIMELINE_MAX_FRAMES ||
      (tl->count && mt_editor_timeline_clip(tl, &clip) != MT_SUCCESS))
    return false;
  const bool has_clips = bank && bank->count > 0;
  if (!has_clips) {
    bool written = fprintf(fp, "mathot-anim-v1\nmode=%d\ncount=%zu\n",
                           (int)tl->mode, tl->count) >= 0;
    for (size_t i = 0; written && i < tl->count; ++i)
      written = fprintf(fp, "frame %u %llu\n", tl->frames[i].frame_index,
                        (unsigned long long)tl->frames[i].duration_ns) >= 0;
    return written;
  }
  if (bank->count > STUDIO_ANIM_CLIPS_MAX)
    return false;
  for (int c = 0; c < bank->count; ++c) {
    const StudioAnimClip *sc = &bank->clips[c];
    if (sc->node_id == 0 ||
        (sc->mode != MT_ANIM_ONCE && sc->mode != MT_ANIM_LOOP) ||
        sc->count > STUDIO_ANIM_CLIP_MAX_FRAMES)
      return false;
    for (int prev = 0; prev < c; ++prev)
      if (bank->clips[prev].node_id == sc->node_id)
        return false;
    if (sc->count > 0) {
      const MtAnimClip check = {
          .frames = sc->frames, .frame_count = sc->count, .mode = sc->mode};
      if (mt_anim_validate(check, NULL) != MT_SUCCESS)
        return false;
    }
    for (size_t j = 0; j < sc->count; ++j) {
      const StudioAnimFrameSource *src = &sc->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        if (!studio_anim_path_valid(src->data.png.path))
          return false;
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        if (!studio_anim_atlas_path_valid(src->data.atlas.atlas_path) ||
            !studio_anim_frame_id_valid(src->data.atlas.frame_id))
          return false;
      } else {
        return false;
      }
    }
  }
  bool written = fprintf(fp, "mathot-anim-v2\nmode=%d\ncount=%zu\n",
                         (int)tl->mode, tl->count) >= 0;
  for (size_t i = 0; written && i < tl->count; ++i)
    written = fprintf(fp, "frame %u %llu\n", tl->frames[i].frame_index,
                      (unsigned long long)tl->frames[i].duration_ns) >= 0;
  written = written && fprintf(fp, "clips=%d\n", bank->count) >= 0;
  for (int c = 0; written && c < bank->count; ++c) {
    const StudioAnimClip *sc = &bank->clips[c];
    written = fprintf(fp, "clip|%llu|%d|%zu\n", (unsigned long long)sc->node_id,
                      (int)sc->mode, sc->count) >= 0;
    for (size_t j = 0; written && j < sc->count; ++j) {
      const StudioAnimFrameSource *src = &sc->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        written =
            fprintf(fp, "cframe|%u|%llu|png|%s\n", sc->frames[j].frame_index,
                    (unsigned long long)sc->frames[j].duration_ns,
                    src->data.png.path) >= 0;
      } else {
        written =
            fprintf(fp, "cframe|%u|%llu|atlas|%s|%s\n",
                    sc->frames[j].frame_index,
                    (unsigned long long)sc->frames[j].duration_ns,
                    src->data.atlas.atlas_path, src->data.atlas.frame_id) >= 0;
      }
    }
  }
  return written;
}

bool studio_anim_bank_save(const MtEditorTimeline *tl,
                           const StudioAnimBank *bank, const char *scene_path) {
  SideWriter out;
  if (!tl || !begin_side(&out, scene_path, ".anim"))
    return false;
  return finish_side(&out, write_anim_bank_fp(tl, bank, out.fp));
}

bool studio_anim_save(const MtEditorTimeline *tl, const char *scene_path) {
  return studio_anim_bank_save(tl, NULL, scene_path);
}

static bool parse_anim_v1_body(FILE *fp, MtEditorTimeline *out_tl) {
  uint64_t mode, count;
  if (!read_uint(fp, "mode=", MT_ANIM_LOOP, &mode) ||
      !read_uint(fp, "count=", MT_TIMELINE_MAX_FRAMES, &count))
    return false;
  MtEditorTimeline next = {.mode = (MtAnimMode)mode};
  for (size_t i = 0; i < count; ++i) {
    uint64_t idx, ns;
    if (!read_uint(fp, "frame ", UINT32_MAX, &idx) ||
        !read_uint(fp, "", UINT64_MAX, &ns) ||
        mt_editor_timeline_add(&next, (MtAnimFrame){(uint32_t)idx, ns}) !=
            MT_SUCCESS)
      return false;
  }
  if (next.count > 0) {
    MtAnimClip clip = {0};
    if (mt_editor_timeline_clip(&next, &clip) != MT_SUCCESS)
      return false;
  }
  *out_tl = next;
  return true;
}

static bool parse_anim_v2_body(FILE *fp, MtEditorTimeline *out_tl,
                               StudioAnimBank *out_bank) {
  char line[512];
  uint64_t mode = 0, count = 0, clips_n = 0;
  if (!consume_rest_of_line_spaces(fp) ||
      !read_line_exact(fp, line, sizeof(line)) ||
      SDL_strncmp(line, "mode=", 5) != 0 ||
      !parse_u64_strict(line + 5, MT_ANIM_LOOP, &mode) ||
      !read_line_exact(fp, line, sizeof(line)) ||
      SDL_strncmp(line, "count=", 6) != 0 ||
      !parse_u64_strict(line + 6, MT_TIMELINE_MAX_FRAMES, &count))
    return false;
  MtEditorTimeline next_tl = {.mode = (MtAnimMode)mode};
  for (size_t i = 0; i < count; ++i) {
    if (!read_line_exact(fp, line, sizeof(line)) ||
        SDL_strncmp(line, "frame ", 6) != 0)
      return false;
    char *sp = SDL_strchr(line + 6, ' ');
    if (!sp)
      return false;
    *sp = '\0';
    uint64_t idx = 0, ns = 0;
    if (!parse_u64_strict(line + 6, UINT32_MAX, &idx) ||
        !parse_u64_strict(sp + 1, UINT64_MAX, &ns) || ns == 0 ||
        mt_editor_timeline_add(&next_tl, (MtAnimFrame){(uint32_t)idx, ns}) !=
            MT_SUCCESS)
      return false;
  }
  if (next_tl.count > 0) {
    MtAnimClip clip = {0};
    if (mt_editor_timeline_clip(&next_tl, &clip) != MT_SUCCESS)
      return false;
  }
  if (!read_line_exact(fp, line, sizeof(line)) ||
      SDL_strncmp(line, "clips=", 6) != 0 ||
      !parse_u64_strict(line + 6, STUDIO_ANIM_CLIPS_MAX, &clips_n))
    return false;
  studio_anim_bank_clear(out_bank);
  for (size_t c = 0; c < clips_n; ++c) {
    if (!read_line_exact(fp, line, sizeof(line)) ||
        SDL_strncmp(line, "clip|", 5) != 0)
      return false;
    char *p1 = line + 5;
    char *p2 = SDL_strchr(p1, '|');
    if (!p2)
      return false;
    *p2++ = '\0';
    char *p3 = SDL_strchr(p2, '|');
    if (!p3 || SDL_strchr(p3 + 1, '|') != NULL)
      return false;
    *p3++ = '\0';
    uint64_t node_id = 0, cmode = 0, fcount = 0;
    if (!parse_u64_strict(p1, UINT64_MAX, &node_id) || node_id == 0 ||
        !parse_u64_strict(p2, MT_ANIM_LOOP, &cmode) ||
        !parse_u64_strict(p3, STUDIO_ANIM_CLIP_MAX_FRAMES, &fcount) ||
        studio_anim_bank_find(out_bank, node_id) != NULL)
      return false;
    StudioAnimClip *sc = studio_anim_bank_get_or_add(out_bank, node_id);
    if (!sc)
      return false;
    sc->mode = (MtAnimMode)cmode;
    for (size_t f = 0; f < fcount; ++f) {
      if (!read_line_exact(fp, line, sizeof(line)) ||
          SDL_strncmp(line, "cframe|", 7) != 0)
        return false;
      char *a1 = line + 7;
      char *a2 = SDL_strchr(a1, '|');
      if (!a2)
        return false;
      *a2++ = '\0';
      char *a3 = SDL_strchr(a2, '|');
      if (!a3)
        return false;
      *a3++ = '\0';
      char *a4 = SDL_strchr(a3, '|');
      if (!a4)
        return false;
      *a4++ = '\0';
      uint64_t fidx = 0, fns = 0;
      if (!parse_u64_strict(a1, UINT32_MAX, &fidx) ||
          !parse_u64_strict(a2, UINT64_MAX, &fns) || fns == 0)
        return false;
      if (SDL_strcmp(a3, "png") == 0) {
        if (SDL_strchr(a4, '|') != NULL || !studio_anim_path_valid(a4))
          return false;
        sc->frames[f] =
            (MtAnimFrame){.frame_index = (uint32_t)fidx, .duration_ns = fns};
        SDL_memset(&sc->sources[f], 0, sizeof(sc->sources[f]));
        sc->sources[f].kind = STUDIO_ANIM_SRC_PNG_PATH;
        SDL_strlcpy(sc->sources[f].data.png.path, a4,
                    sizeof(sc->sources[f].data.png.path));
      } else if (SDL_strcmp(a3, "atlas") == 0) {
        char *a5 = SDL_strchr(a4, '|');
        if (!a5)
          return false;
        *a5++ = '\0';
        if (SDL_strchr(a5, '|') != NULL || !studio_anim_atlas_path_valid(a4) ||
            !studio_anim_frame_id_valid(a5))
          return false;
        sc->frames[f] =
            (MtAnimFrame){.frame_index = (uint32_t)fidx, .duration_ns = fns};
        SDL_memset(&sc->sources[f], 0, sizeof(sc->sources[f]));
        sc->sources[f].kind = STUDIO_ANIM_SRC_ATLAS_ID;
        SDL_strlcpy(sc->sources[f].data.atlas.atlas_path, a4,
                    sizeof(sc->sources[f].data.atlas.atlas_path));
        SDL_strlcpy(sc->sources[f].data.atlas.frame_id, a5,
                    sizeof(sc->sources[f].data.atlas.frame_id));
      } else {
        return false;
      }
      sc->count = f + 1;
    }
    if (sc->count > 0) {
      const MtAnimClip check = {
          .frames = sc->frames, .frame_count = sc->count, .mode = sc->mode};
      if (mt_anim_validate(check, NULL) != MT_SUCCESS)
        return false;
    }
  }
  *out_tl = next_tl;
  return true;
}

int studio_anim_bank_load(MtEditorTimeline *tl, StudioAnimBank *bank,
                          const char *scene_path) {
  if (!tl)
    return -1;
  FILE *fp = NULL;
  const int status = open_side(scene_path, ".anim", &fp);
  if (status == 0) {
    *tl = (MtEditorTimeline){0};
    if (bank)
      studio_anim_bank_clear(bank);
    return 0;
  }
  if (status < 0)
    return -1;
  char hdr[32] = {0};
  if (fscanf(fp, "%31s", hdr) != 1) {
    fclose(fp);
    return -1;
  }
  MtEditorTimeline next_tl = {0};
  if (SDL_strcmp(hdr, "mathot-anim-v1") == 0) {
    const bool parsed = parse_anim_v1_body(fp, &next_tl);
    const bool eof_ok = parsed && finish_read(fp);
    if (!parsed)
      fclose(fp);
    if (!eof_ok)
      return -1;
    *tl = next_tl;
    if (bank)
      studio_anim_bank_clear(bank);
    return 1;
  }
  if (SDL_strcmp(hdr, "mathot-anim-v2") == 0) {
    StudioAnimBank *next_bank =
        (StudioAnimBank *)SDL_calloc(1, sizeof(*next_bank));
    if (!next_bank) {
      fclose(fp);
      return -1;
    }
    const bool parsed = parse_anim_v2_body(fp, &next_tl, next_bank);
    const bool eof_ok = parsed && finish_read(fp);
    if (!parsed)
      fclose(fp);
    if (!eof_ok) {
      SDL_free(next_bank);
      return -1;
    }
    *tl = next_tl;
    if (bank)
      *bank = *next_bank;
    SDL_free(next_bank);
    return 1;
  }
  fclose(fp);
  return -1;
}

int studio_anim_load(MtEditorTimeline *tl, const char *scene_path) {
  return studio_anim_bank_load(tl, NULL, scene_path);
}

static const StudioAnimClip *runtime_clip_const(const Studio *s,
                                                const StudioAnimRuntime *rt) {
  if (!s || !rt)
    return NULL;
  if (rt->clip_index >= 0 && rt->clip_index < s->anim_bank.count &&
      s->anim_bank.clips[rt->clip_index].node_id == rt->node_id)
    return &s->anim_bank.clips[rt->clip_index];
  return studio_anim_bank_find_const(&s->anim_bank, rt->node_id);
}

void studio_anim_runtime_start(Studio *s) {
  if (!s)
    return;
  s->anim_runtime_count = 0;
  s->anim_min_node_id = UINT64_MAX;
  s->anim_max_node_id = 0;
  for (int i = 0;
       i < s->anim_bank.count && s->anim_runtime_count < STUDIO_ANIM_CLIPS_MAX;
       ++i) {
    const StudioAnimClip *clip = &s->anim_bank.clips[i];
    if (clip->node_id == 0 || clip->count == 0 ||
        clip->count > STUDIO_ANIM_CLIP_MAX_FRAMES)
      continue;
    const MtAnimClip mc = {
        .frames = clip->frames, .frame_count = clip->count, .mode = clip->mode};
    StudioAnimRuntime rt = {
        .node_id = clip->node_id, .clip_index = i, .active = false};
    if (mt_anim_init(mc, &rt.state) == MT_SUCCESS) {
      rt.active = true;
      s->anim_runtime[s->anim_runtime_count++] = rt;
      if (clip->node_id < s->anim_min_node_id)
        s->anim_min_node_id = clip->node_id;
      if (clip->node_id > s->anim_max_node_id)
        s->anim_max_node_id = clip->node_id;
    }
  }
}

void studio_anim_runtime_reset(Studio *s) { studio_anim_runtime_start(s); }

void studio_anim_runtime_step(Studio *s, uint64_t step_ns) {
  if (!s || step_ns == 0)
    return;
  for (int i = 0; i < s->anim_runtime_count; ++i) {
    StudioAnimRuntime *rt = &s->anim_runtime[i];
    if (!rt->active)
      continue;
    const StudioAnimClip *clip = runtime_clip_const(s, rt);
    if (!clip || clip->count == 0) {
      rt->active = false;
      continue;
    }
    const MtAnimClip mc = {
        .frames = clip->frames, .frame_count = clip->count, .mode = clip->mode};
    (void)mt_anim_step(mc, &rt->state, step_ns);
  }
}

void studio_anim_runtime_stop(Studio *s) {
  if (!s)
    return;
  s->anim_runtime_count = 0;
  s->anim_min_node_id = UINT64_MAX;
  s->anim_max_node_id = 0;
}

const char *studio_anim_node_asset(const Studio *s, const MtEditorNode *node) {
  if (!s || !node)
    return "";
  if (s->app.playing) {
    if (s->anim_runtime_count == 0 || node->id < s->anim_min_node_id ||
        node->id > s->anim_max_node_id)
      return node->asset;
    for (int i = 0; i < s->anim_runtime_count; ++i) {
      const StudioAnimRuntime *rt = &s->anim_runtime[i];
      if (rt->node_id != node->id || !rt->active)
        continue;
      const StudioAnimClip *clip = runtime_clip_const(s, rt);
      if (clip && clip->count > 0 && rt->state.current < clip->count) {
        const StudioAnimFrameSource *src = &clip->sources[rt->state.current];
        if (src->kind == STUDIO_ANIM_SRC_PNG_PATH)
          return src->data.png.path;
        if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID)
          return "";
      }
      break;
    }
    return node->asset;
  }
  if (s->anim_playing && s->anim_preview_node_id == node->id) {
    const StudioAnimClip *clip =
        studio_anim_bank_find_const(&s->anim_bank, node->id);
    if (clip && clip->count > 0 && s->anim_state.current < clip->count) {
      const StudioAnimFrameSource *src = &clip->sources[s->anim_state.current];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH)
        return src->data.png.path;
      if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID)
        return "";
    }
  }
  return node->asset;
}

static const StudioAnimFrameSource *
active_node_anim_source(const Studio *s, const MtEditorNode *node) {
  if (!s || !node)
    return NULL;
  if (s->app.playing) {
    if (s->anim_runtime_count == 0 || node->id < s->anim_min_node_id ||
        node->id > s->anim_max_node_id)
      return NULL;
    for (int i = 0; i < s->anim_runtime_count; ++i) {
      const StudioAnimRuntime *rt = &s->anim_runtime[i];
      if (rt->node_id != node->id || !rt->active)
        continue;
      const StudioAnimClip *clip = runtime_clip_const(s, rt);
      if (clip && clip->count > 0 && rt->state.current < clip->count)
        return &clip->sources[rt->state.current];
      return NULL;
    }
    return NULL;
  }
  if (s->anim_playing && s->anim_preview_node_id == node->id) {
    const StudioAnimClip *clip =
        studio_anim_bank_find_const(&s->anim_bank, node->id);
    if (clip && clip->count > 0 && s->anim_state.current < clip->count)
      return &clip->sources[s->anim_state.current];
  }
  return NULL;
}

static const Media *find_media_const(const Studio *s, const char *path) {
  if (!s || !path || !path[0])
    return NULL;
  const char c0 = path[0];
  for (int i = 0; i < s->count; ++i)
    if (s->media[i].path[0] == c0 && SDL_strcmp(path, s->media[i].path) == 0)
      return &s->media[i];
  return NULL;
}

bool studio_anim_resolve_node(const Studio *s, const MtEditorNode *node,
                              StudioAnimResolved *out) {
  if (!out)
    return false;
  SDL_memset(out, 0, sizeof(*out));
  if (!s || !node)
    return false;
  const StudioAnimFrameSource *src = active_node_anim_source(s, node);
  if (src) {
    if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
      const Media *m = find_media_const(s, src->data.png.path);
      if (m && !m->broken && !m->audio && m->texture.id) {
        out->texture = m->texture;
        out->aspect = m->aspect;
        out->is_atlas = false;
        out->valid = true;
        return true;
      }
      return false;
    }
    if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
      const StudioAtlasFrame *af = studio_atlas_find_frame(
          s, src->data.atlas.atlas_path, src->data.atlas.frame_id);
      if (af && af->texture.id) {
        out->texture = af->texture;
        out->src_x = af->x;
        out->src_y = af->y;
        out->src_w = af->w;
        out->src_h = af->h;
        out->aspect = af->aspect;
        out->is_atlas = true;
        out->valid = true;
        return true;
      }
      return false;
    }
    return false;
  }
  const Media *m = find_media_const(s, node->asset);
  if (m && !m->broken && !m->audio && m->texture.id) {
    out->texture = m->texture;
    out->aspect = m->aspect;
    out->is_atlas = false;
    out->valid = true;
    return true;
  }
  return false;
}

void studio_anim_format_trace_line(const Studio *s, int frame,
                                   const StudioAnimRuntime *rt, char *out,
                                   size_t cap) {
  if (!out || cap == 0)
    return;
  out[0] = '\0';
  if (!s || !rt)
    return;
  const StudioAnimClip *clip =
      studio_anim_bank_find_const(&s->anim_bank, rt->node_id);
  if (clip && rt->state.current < clip->count &&
      clip->sources[rt->state.current].kind == STUDIO_ANIM_SRC_ATLAS_ID) {
    const StudioAnimFrameSource *src = &clip->sources[rt->state.current];
    const StudioAtlasFrame *af = studio_atlas_find_frame(
        s, src->data.atlas.atlas_path, src->data.atlas.frame_id);
    if (af) {
      SDL_snprintf(out, cap,
                   "frame=%d node=%llu current=%zu elapsed_ns=%llu finished=%d "
                   "atlas=%s#%s rect=%d,%d,%d,%d",
                   frame, (unsigned long long)rt->node_id, rt->state.current,
                   (unsigned long long)rt->state.frame_elapsed_ns,
                   rt->state.finished ? 1 : 0, src->data.atlas.atlas_path,
                   src->data.atlas.frame_id, af->x, af->y, af->w, af->h);
    } else {
      SDL_snprintf(out, cap,
                   "frame=%d node=%llu current=%zu elapsed_ns=%llu finished=%d "
                   "atlas=%s#%s rect=missing",
                   frame, (unsigned long long)rt->node_id, rt->state.current,
                   (unsigned long long)rt->state.frame_elapsed_ns,
                   rt->state.finished ? 1 : 0, src->data.atlas.atlas_path,
                   src->data.atlas.frame_id);
    }
    return;
  }
  MtEditorNode dummy = {.id = rt->node_id};
  const char *asset = studio_anim_node_asset(s, &dummy);
  SDL_snprintf(out, cap,
               "frame=%d node=%llu current=%zu elapsed_ns=%llu finished=%d "
               "asset=%s",
               frame, (unsigned long long)rt->node_id, rt->state.current,
               (unsigned long long)rt->state.frame_elapsed_ns,
               rt->state.finished ? 1 : 0, asset);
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

static bool write_tiles_fp(const TileSnap *t, FILE *fp) {
  if (!t)
    return false;
  if (fprintf(fp, "mathot-tiles-v1\n") < 0)
    return false;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (t->bg[i] || t->fg[i] || t->col[i]) {
      if (fprintf(fp, "cell %d %u %u %u\n", i, (unsigned)t->bg[i],
                  (unsigned)t->fg[i], (unsigned)t->col[i]) < 0)
        return false;
    }
  }
  return true;
}

bool studio_tiles_save(const TileSnap *t, const char *scene_path) {
  SideWriter out;
  if (!t || !begin_side(&out, scene_path, ".tiles"))
    return false;
  return finish_side(&out, write_tiles_fp(t, out.fp));
}

/* Dönüş: 1 = yüklendi, 0 = dosya yok, -1 = desteklenmeyen sürüm veya bozuk. */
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
  char hdr[32] = {0};
  if (fscanf(fp, "%31s\n", hdr) != 1 ||
      SDL_strcmp(hdr, "mathot-tiles-v1") != 0) {
    fclose(fp);
    return -1;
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
  return 1;
}

static bool write_fx_fp(const SceneEffects *fx, FILE *fp) {
  return fx &&
         fprintf(fp,
                 "mathot-fx-v1\nlife_ms=%u\nvolume=%.3f\nhud_h=%d\nhud_v=%d\n",
                 fx->particle_life_ms, (double)fx->audio_volume, (int)fx->hud_h,
                 (int)fx->hud_v) >= 0;
}

bool studio_fx_save(const SceneEffects *fx, const char *scene_path) {
  SideWriter out;
  if (!fx || !begin_side(&out, scene_path, ".fx"))
    return false;
  return finish_side(&out, write_fx_fp(fx, out.fp));
}

int studio_fx_load(SceneEffects *fx, const char *scene_path) {
  if (!fx)
    return -1;
  FILE *fp = NULL;
  const int status = open_side(scene_path, ".fx", &fp);
  if (status <= 0)
    return status;
  char hdr[32] = {0};
  uint64_t life, hh, hv;
  float vol = 0.0f;
  const bool ok =
      fscanf(fp, "%31s", hdr) == 1 && SDL_strcmp(hdr, "mathot-fx-v1") == 0 &&
      read_uint(fp, "life_ms=", 5000, &life) && life >= 100 &&
      fscanf(fp, " volume=%f", &vol) == 1 && isfinite(vol) && vol >= 0.0f &&
      vol <= 1.0f && read_uint(fp, "hud_h=", MT_ALIGN_END, &hh) &&
      read_uint(fp, "hud_v=", MT_ALIGN_END, &hv);
  if (!finish_read(fp) || !ok)
    return -1;
  *fx = (SceneEffects){.particle_life_ms = (uint32_t)life,
                       .audio_volume = vol,
                       .hud_h = (MtAlign)hh,
                       .hud_v = (MtAlign)hv};
  return 1;
}

static uint64_t rules_fnv1a(const char *data, size_t len) {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    h ^= (uint64_t)(unsigned char)data[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static bool write_rules_fp(const StudioRule *rules, int count, FILE *fp) {
  if (!rules || count < 0 || count > STUDIO_RULES_MAX)
    return false;
  char body[8192];
  size_t pos = 0;
  body[0] = '\0';
  for (int i = 0; i < count; ++i) {
    const StudioRule *r = &rules[i];
    int n = SDL_snprintf(body + pos, sizeof(body) - pos,
                         "rule|%d|%d|%llu|%llu|%.4f|%u|%s\n", r->trigger,
                         r->effect, (unsigned long long)r->source_id,
                         (unsigned long long)r->target_id, (double)r->speed,
                         r->interval_ms, r->payload);
    if (n < 0 || pos + (size_t)n >= sizeof(body))
      return false;
    pos += (size_t)n;
  }
  const uint64_t sum = rules_fnv1a(body, pos);
  return fprintf(fp, "mathot-rules-v1\nchecksum=%016llx\n%s",
                 (unsigned long long)sum, body) >= 0;
}

bool studio_rules_save(const StudioRule *rules, int count,
                       const char *scene_path) {
  SideWriter out;
  if (!rules || count < 0 || count > STUDIO_RULES_MAX ||
      !begin_side(&out, scene_path, ".rules"))
    return false;
  return finish_side(&out, write_rules_fp(rules, count, out.fp));
}

static bool write_prefab_refs_fp(const StudioPrefabRef *refs, int count,
                                 FILE *fp) {
  if (!refs || !fp || count < 0 || count > STUDIO_PREFAB_REFS_MAX)
    return false;
  if (fprintf(fp, "mathot-prefab-refs-v1\n") < 0)
    return false;
  for (int i = 0; i < count; ++i) {
    if (fprintf(fp, "ref|%llu|%u|%s\n", (unsigned long long)refs[i].node_id,
                refs[i].override_mask, refs[i].prefab_path) < 0)
      return false;
  }
  return true;
}

static bool write_layers_fp(const Studio *s, FILE *fp) {
  if (fprintf(fp, "mathot-layers-v1\nlayers=%d\n", s->layer_count) < 0)
    return false;
  for (int i = 0; i < s->layer_count; ++i) {
    const StudioLayer *l = &s->layers[i];
    if (fprintf(fp, "layer|%d|%d|%d|%s\n", l->order, l->visible ? 1 : 0,
                l->locked ? 1 : 0, l->name) < 0)
      return false;
  }
  for (int i = 0; i < s->locked_count; ++i) {
    if (fprintf(fp, "locked=%llu\n", (unsigned long long)s->locked_ids[i]) < 0)
      return false;
  }
  return true;
}

/* Sahne dosyalarını (ve varsa .prefabs / .layers yan dosyalarını) önce ayrı
 * geçici yollara yazar, ardından hedefe taşır. Taşımada hata oluşursa taşınan
 * dosyalar yedekten geri alınır. */
StudioSaveStatus studio_save_bundle(const Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return STUDIO_SAVE_FAILED;
  static const char *const base_suffixes[5] = {"", ".tiles", ".rules", ".anim",
                                               ".fx"};
  char dst[7][1100];
  char stage[7][1128];
  char bak[7][1128];
  int kind[7] = {0, 1, 2, 3, 4, 0, 0};
  bool staged[7] = {false};
  bool had_orig[7] = {false};
  bool backed_up[7] = {false};
  bool committed[7] = {false};

  int file_count = 5;
  for (int i = 0; i < 5; ++i) {
    if (SDL_snprintf(dst[i], sizeof(dst[i]), "%s%s", scene_path,
                     base_suffixes[i]) >= (int)sizeof(dst[i]))
      return STUDIO_SAVE_FAILED;
  }
  if (s->has_project) {
    char prefabs_path[1100];
    if (SDL_snprintf(prefabs_path, sizeof(prefabs_path), "%s.prefabs",
                     scene_path) >= (int)sizeof(prefabs_path))
      return STUDIO_SAVE_FAILED;
    if (s->prefab_ref_count > 0 || SDL_GetPathInfo(prefabs_path, NULL)) {
      SDL_strlcpy(dst[file_count], prefabs_path, sizeof(dst[file_count]));
      kind[file_count++] = 5;
    }
    char layers_path[1100];
    if (SDL_snprintf(layers_path, sizeof(layers_path), "%s.layers",
                     scene_path) >= (int)sizeof(layers_path))
      return STUDIO_SAVE_FAILED;
    if (s->layer_count > 0 || s->locked_count > 0 ||
        SDL_GetPathInfo(layers_path, NULL)) {
      SDL_strlcpy(dst[file_count], layers_path, sizeof(dst[file_count]));
      kind[file_count++] = 6;
    }
  }

  /* 1. Hazırlık: tüm dosyaları hedefe dokunmadan ayrı geçici yollara yaz. */
  bool stage_ok =
      reserve_stage_file(dst[0], stage[0], sizeof(stage[0]), NULL) &&
      mt_editor_scene_save(&s->app.scene, stage[0]) == MT_SUCCESS;
  if (stage_ok)
    staged[0] = true;

  for (int i = 1; stage_ok && i < file_count; ++i) {
    FILE *fp = NULL;
    if (!reserve_stage_file(dst[i], stage[i], sizeof(stage[i]), &fp)) {
      stage_ok = false;
      break;
    }
    staged[i] = true;
    bool written = false;
    if (kind[i] == 1)
      written = write_tiles_fp(&s->tiles, fp);
    else if (kind[i] == 2)
      written = write_rules_fp(s->studio_rules, s->studio_rule_count, fp);
    else if (kind[i] == 3)
      written = write_anim_bank_fp(&s->timeline, &s->anim_bank, fp);
    else if (kind[i] == 4)
      written = write_fx_fp(&s->fx, fp);
    else if (kind[i] == 5)
      written = write_prefab_refs_fp(s->prefab_refs, s->prefab_ref_count, fp);
    else
      written = write_layers_fp(s, fp);
    const bool valid = written && !ferror(fp);
    const bool closed = fclose(fp) == 0;
    if (!valid || !closed)
      stage_ok = false;
  }

  if (!stage_ok) {
    for (int i = 0; i < file_count; ++i)
      if (staged[i])
        (void)SDL_RemovePath(stage[i]);
    return STUDIO_SAVE_FAILED;
  }

  /* 2. Hedefe taşıma: mevcut dosyaları yedekleyip yenilerini yerleştir. */
  bool commit_ok = true;
  for (int i = 0; i < file_count; ++i) {
    SDL_PathInfo info;
    const bool exists = SDL_GetPathInfo(dst[i], &info);
    if (exists && info.type != SDL_PATHTYPE_FILE) {
      commit_ok = false;
      break;
    }
    had_orig[i] = exists;
    if (s->save_fail_commit == i + 1) {
      commit_ok = false;
      break;
    }
    if (had_orig[i]) {
      if (!pick_backup_path(dst[i], bak[i], sizeof(bak[i])) ||
          !SDL_RenamePath(dst[i], bak[i])) {
        commit_ok = false;
        break;
      }
      backed_up[i] = true;
    }
    if (!SDL_RenamePath(stage[i], dst[i])) {
      commit_ok = false;
      break;
    }
    staged[i] = false;
    committed[i] = true;
  }

  if (commit_ok) {
    for (int i = 0; i < file_count; ++i)
      if (backed_up[i])
        (void)SDL_RemovePath(bak[i]);
    return STUDIO_SAVE_OK;
  }

  /* 3. Geri alma: taşınmamış geçicileri sil, önceki dosyaları geri koy. */
  for (int i = 0; i < file_count; ++i)
    if (staged[i])
      (void)SDL_RemovePath(stage[i]);

  bool rollback_ok = true;
  for (int i = file_count - 1; i >= 0; --i) {
    if (!committed[i] && !backed_up[i])
      continue;
    if (s->save_fail_rollback == i + 1) {
      rollback_ok = false;
      continue;
    }
    if (backed_up[i]) {
      if (SDL_RenamePath(bak[i], dst[i]))
        backed_up[i] = false;
      else
        rollback_ok = false;
    } else if (committed[i] && !had_orig[i]) {
      if (!SDL_RemovePath(dst[i]))
        rollback_ok = false;
    }
  }
  return rollback_ok ? STUDIO_SAVE_FAILED : STUDIO_SAVE_ROLLBACK_FAILED;
}

/* Dönüş: 1 = yüklendi, 0 = dosya yok, -1 = desteklenmeyen sürüm veya bozuk. */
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
    return 0;
  char buf[9216];
  const size_t got = fread(buf, 1, sizeof(buf) - 1, fp);
  fclose(fp);
  buf[got] = '\0';
  if (SDL_strncmp(buf, "mathot-rules-v1\nchecksum=", 25) != 0)
    return -1;
  unsigned long long expected_sum = 0;
  if (sscanf(buf + 25, "%16llx", &expected_sum) != 1)
    return -1;
  const char *nl = SDL_strchr(buf + 25, '\n');
  if (!nl)
    return -1;
  const char *body = nl + 1;
  const size_t body_len = got - (size_t)(body - buf);
  if (rules_fnv1a(body, body_len) != (uint64_t)expected_sum)
    return -1;
  StudioRule next[STUDIO_RULES_MAX] = {0};
  int count = 0;
  const char *p = body;
  while (*p && count < cap && count < STUDIO_RULES_MAX) {
    const char *end = SDL_strchr(p, '\n');
    if (!end)
      break;
    char line[512];
    const size_t len = (size_t)(end - p);
    if (len >= sizeof(line))
      return -1;
    SDL_memcpy(line, p, len);
    line[len] = '\0';
    StudioRule r = {0};
    unsigned long long sid = 0, tid = 0;
    unsigned iv = 0;
    int scanned =
        sscanf(line, "rule|%d|%d|%llu|%llu|%f|%u|%255[^\n]", &r.trigger,
               &r.effect, &sid, &tid, &r.speed, &iv, r.payload);
    if (scanned < 6)
      return -1;
    r.source_id = (uint64_t)sid;
    r.target_id = (uint64_t)tid;
    r.interval_ms = iv;
    next[count++] = r;
    p = end + 1;
  }
  for (int i = 0; i < count; ++i)
    rules[i] = next[i];
  *out_count = count;
  return 1;
}

static bool autosave_path_for(const char *scene_path, char *out, size_t cap) {
  if (!scene_path || !scene_path[0])
    return false;
  return SDL_snprintf(out, cap, "%s.autosave", scene_path) < (int)cap;
}

bool studio_autosave_write(const Studio *s) {
  if (!s || !s->has_project || !s->scene_path[0])
    return false;
  char path[1100];
  if (!autosave_path_for(s->scene_path, path, sizeof(path)))
    return false;
  return mt_editor_scene_save(&s->app.scene, path) == MT_SUCCESS;
}

bool studio_autosave_exists(const char *scene_path) {
  char path[1100];
  if (!autosave_path_for(scene_path, path, sizeof(path)))
    return false;
  MtEditorScene probe = {0};
  mt_editor_scene_init(&probe);
  const bool ok = mt_editor_scene_load(path, &probe) == MT_SUCCESS;
  mt_editor_scene_free(&probe);
  return ok;
}

bool studio_autosave_apply(Studio *s) {
  if (!s || !s->has_project || !s->scene_path[0])
    return false;
  char path[1100];
  if (!autosave_path_for(s->scene_path, path, sizeof(path)))
    return false;
  MtEditorScene recovered = {0};
  mt_editor_scene_init(&recovered);
  if (mt_editor_scene_load(path, &recovered) != MT_SUCCESS) {
    mt_editor_scene_free(&recovered);
    return false;
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = recovered;
  s->app.selected = s->app.scene.count > 0 ? 0 : SIZE_MAX;
  uint64_t max_id = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (s->app.scene.nodes[i].id > max_id)
      max_id = s->app.scene.nodes[i].id;
  s->app.next_id = max_id == UINT64_MAX ? 1 : max_id + 1;
  (void)remove(path);
  s->has_recovery = false;
  return true;
}

void studio_autosave_discard(Studio *s) {
  if (!s)
    return;
  if (s->scene_path[0]) {
    char path[1100];
    if (autosave_path_for(s->scene_path, path, sizeof(path)))
      (void)remove(path);
  }
  s->has_recovery = false;
}

float studio_drawer_nav_width(float bottom_w) {
  return bottom_w >= 680.0f ? 196.0f : 176.0f;
}

static float layout_bottom_max_h(float body_h) {
  const float min_bh = (float)STUDIO_BOTTOM_MIN_H;
  const float by_vp = body_h - (float)STUDIO_VIEWPORT_MIN_H;
  const float by_ratio = body_h * 0.62f;
  return fmaxf(min_bh, floorf(fminf(by_vp, by_ratio)));
}

void studio_layout_drag_bounds(const Studio *s, int split, float *out_min,
                               float *out_max) {
  float lo = 0.0f;
  float hi = 0.0f;
  if (!s) {
    if (out_min)
      *out_min = lo;
    if (out_max)
      *out_max = hi;
    return;
  }
  const float w = (float)s->app.width;
  const float top = s->layout.toolbar.y + s->layout.toolbar.height;
  const float body_h = fmaxf(0.0f, s->layout.statusbar.y - top);
  const float eff_lw = s->hide_left ? 0.0f : s->layout.hierarchy.width;
  const float eff_rw = s->hide_right ? 0.0f : s->layout.inspector.width;
  const float ratio_max_w = floorf(w * 0.45f);

  if (split == 1) {
    lo = (float)STUDIO_LEFT_MIN_W;
    float cap = fminf(ratio_max_w, w - eff_rw - (float)STUDIO_VIEWPORT_MIN_W);
    if (s->swap_sides && !s->hide_bottom)
      cap = fminf(cap, w - (float)STUDIO_BOTTOM_MIN_W);
    hi = fmaxf(lo, floorf(cap));
  } else if (split == 2) {
    lo = (float)STUDIO_RIGHT_MIN_W;
    float cap = fminf(ratio_max_w, w - eff_lw - (float)STUDIO_VIEWPORT_MIN_W);
    if (!s->swap_sides && !s->hide_bottom)
      cap = fminf(cap, w - (float)STUDIO_BOTTOM_MIN_W);
    hi = fmaxf(lo, floorf(cap));
  } else if (split == 3) {
    lo = (float)STUDIO_BOTTOM_MIN_H;
    hi = layout_bottom_max_h(body_h);
  }
  if (out_min)
    *out_min = lo;
  if (out_max)
    *out_max = hi;
}

void studio_apply_layout(Studio *s) {
  if (!s)
    return;
  mt_editor_app_layout(s->app.width, s->app.height, &s->layout);
  s->layout_overflow = false;
  const float w = (float)s->app.width;
  const float top = s->layout.toolbar.y + s->layout.toolbar.height;
  const float body_h = s->layout.statusbar.y - top;
  const float default_bh = s->layout.statusbar.y -
                           (s->layout.viewport.y + s->layout.viewport.height);
  if (!s->layout_custom && !s->hide_left && !s->hide_right && !s->hide_bottom &&
      !s->swap_sides) {
    /* İkinci üst şerit kaldırıldı; viewport doğrudan tek araç çubuğu altından
     * başlar. */
    s->layout.viewport.y = top;
    s->layout.viewport.height = fmaxf(0.0f, body_h - default_bh);
    return;
  }
  const float def_lw = s->layout.hierarchy.width;
  const float def_rw = s->layout.inspector.width;
  const float min_lw = (float)STUDIO_LEFT_MIN_W;
  const float min_rw = (float)STUDIO_RIGHT_MIN_W;
  const float min_bh = (float)STUDIO_BOTTOM_MIN_H;
  const float max_bh = layout_bottom_max_h(body_h);
  const float max_side = fmaxf(min_rw, floorf(w * 0.45f));

  float lw = s->layout_custom ? s->panel_left_w : def_lw;
  float rw = s->layout_custom ? s->panel_right_w : def_rw;
  float bh = s->layout_custom ? s->panel_bottom_h : default_bh;

  if (s->layout_custom) {
    const bool finite_ok = isfinite(lw) && isfinite(rw) && isfinite(bh);
    const float raw_eff_lw = s->hide_left ? 0.0f : lw;
    const float raw_eff_rw = s->hide_right ? 0.0f : rw;
    const float raw_eff_bh = s->hide_bottom ? 0.0f : bh;
    const float raw_adj = s->swap_sides ? raw_eff_lw : raw_eff_rw;
    const bool min_bad =
        (!s->hide_left && lw < min_lw) || (!s->hide_right && rw < min_rw) ||
        (!s->hide_bottom && bh < min_bh) || (s->hide_left && lw < 0.0f) ||
        (s->hide_right && rw < 0.0f) || (s->hide_bottom && bh < 0.0f);
    const bool max_bad =
        (raw_eff_lw + raw_eff_rw + (float)STUDIO_VIEWPORT_MIN_W > w + 0.5f) ||
        (!s->hide_bottom &&
         (raw_eff_bh > max_bh + 0.5f ||
          raw_eff_bh + (float)STUDIO_VIEWPORT_MIN_H > body_h + 0.5f ||
          w - raw_adj < (float)STUDIO_BOTTOM_MIN_W - 0.5f));
    if (!finite_ok || min_bad || max_bad)
      s->layout_overflow = true;
  }

  /* Kullanıcı tercihleri (panel_*) korunur; yalnız anlık çizim dikdörtgenleri
   * güvenli min/max sınırlarına sıkıştırılır (küçültme/geri yükleme uyumu). */
  lw = isfinite(lw) ? lw : def_lw;
  rw = isfinite(rw) ? rw : def_rw;
  bh = isfinite(bh) ? bh : default_bh;
  lw = fminf(fmaxf(lw, min_lw), fmaxf(min_lw, max_side));
  rw = fminf(fmaxf(rw, min_rw), max_side);
  bh = fminf(fmaxf(bh, min_bh), max_bh);

  if (!s->hide_bottom) {
    const float max_adj =
        fmaxf(s->swap_sides ? min_lw : min_rw, w - (float)STUDIO_BOTTOM_MIN_W);
    if (!s->swap_sides && !s->hide_right && rw > max_adj)
      rw = max_adj;
    if (s->swap_sides && !s->hide_left && lw > max_adj)
      lw = max_adj;
  }

  const float avail_sides = fmaxf(0.0f, w - (float)STUDIO_VIEWPORT_MIN_W);
  if (!s->hide_left && !s->hide_right && lw + rw > avail_sides) {
    const float min_sum = min_lw + min_rw;
    if (avail_sides <= min_sum) {
      lw = min_lw;
      rw = min_rw;
    } else {
      const float extra_l = fmaxf(0.0f, lw - min_lw);
      const float extra_r = fmaxf(0.0f, rw - min_rw);
      const float extra_sum = extra_l + extra_r;
      const float budget = avail_sides - min_sum;
      if (extra_sum > 0.0f) {
        const float k = budget / extra_sum;
        lw = floorf(min_lw + extra_l * k);
        rw = floorf(min_rw + extra_r * k);
      }
    }
  } else if (!s->hide_left && s->hide_right && lw > avail_sides) {
    lw = fmaxf(min_lw, avail_sides);
  } else if (s->hide_left && !s->hide_right && rw > avail_sides) {
    rw = fmaxf(min_rw, avail_sides);
  }

  const float eff_lw = s->hide_left ? 0.0f : lw;
  const float eff_rw = s->hide_right ? 0.0f : rw;
  const float eff_bh = s->hide_bottom ? 0.0f : bh;
  const float vp_y = top;
  const float vp_h = fmaxf(0.0f, body_h - eff_bh);
  if (s->swap_sides) {
    s->layout.inspector = (MtRect){0.0f, top, eff_rw, body_h - eff_bh};
    s->layout.viewport = (MtRect){eff_rw, vp_y, w - eff_lw - eff_rw, vp_h};
    s->layout.hierarchy = (MtRect){w - eff_lw, top, eff_lw, body_h};
  } else {
    s->layout.hierarchy = (MtRect){0.0f, top, eff_lw, body_h - eff_bh};
    s->layout.viewport = (MtRect){eff_lw, vp_y, w - eff_lw - eff_rw, vp_h};
    s->layout.inspector = (MtRect){w - eff_rw, top, eff_rw, body_h};
  }
}

bool studio_splitter_rect(const Studio *s, int split, MtRect *out) {
  if (!s || !out)
    return false;
  const MtRect v = s->layout.viewport;
  const MtRect insp = s->layout.inspector;
  const MtRect hier = s->layout.hierarchy;
  if (split == 1) {
    if (s->hide_left || hier.width <= 0.0f || hier.height <= 0.0f)
      return false;
    const float h_edge = s->swap_sides ? hier.x : v.x;
    *out = (MtRect){h_edge, hier.y, 1.0f, hier.height};
    return true;
  }
  if (split == 2) {
    if (s->hide_right || insp.width <= 0.0f || insp.height <= 0.0f)
      return false;
    const float i_edge = s->swap_sides ? v.x : insp.x;
    *out = (MtRect){i_edge, insp.y, 1.0f, insp.height};
    return true;
  }
  if (split == 3) {
    if (s->hide_bottom)
      return false;
    const float b_right = s->swap_sides ? hier.x : insp.x;
    const float split_y = v.y + v.height;
    if (b_right <= 0.0f || split_y >= s->layout.statusbar.y)
      return false;
    *out = (MtRect){0.0f, split_y, b_right, 1.0f};
    return true;
  }
  return false;
}

int studio_splitter_hit(const Studio *s, MtVec2 pt) {
  if (!s || s->shell_menu != 0 || s->pending != PENDING_NONE)
    return 0;
  /* Tüm UI yerleşimi, görünür 3 px ayırıcı şeritleri, viewport kapsülleri
   * (v.x + 8) ve alt panel sekmeleri (split_y + 4) ham piksel uzayında sabit
   * ölçülüdür; tutma payı yoğunlukla çarpılmaz. */
  const float v_pad = 5.0f;
  const float h_pad_up = 5.0f;
  const float h_pad_down = 3.5f;
  MtRect sr = {0};
  if (studio_splitter_rect(s, 1, &sr) && fabsf(pt.x - sr.x) <= v_pad &&
      pt.y >= sr.y && pt.y <= sr.y + sr.height)
    return 1;
  if (studio_splitter_rect(s, 2, &sr) && fabsf(pt.x - sr.x) <= v_pad &&
      pt.y >= sr.y && pt.y <= sr.y + sr.height)
    return 2;
  if (studio_splitter_rect(s, 3, &sr) && pt.y >= sr.y - h_pad_up &&
      pt.y <= sr.y + h_pad_down && pt.x >= sr.x && pt.x <= sr.x + sr.width)
    return 3;
  return 0;
}

void studio_layout_reset(Studio *s) {
  if (!s)
    return;
  s->layout_custom = false;
  s->layout_overflow = false;
  s->hide_left = false;
  s->hide_right = false;
  s->hide_bottom = false;
  s->swap_sides = false;
  s->show_log = false;
  s->panel_left_w = 0.0f;
  s->panel_right_w = 0.0f;
  s->panel_bottom_h = 0.0f;
  studio_apply_layout(s);
}

bool studio_layout_save(const Studio *s, const char *path) {
  if (!s || !path || !path[0])
    return false;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    return false;
  char tmp[1128];
  FILE *fp = NULL;
  if (!reserve_stage_file(path, tmp, sizeof(tmp), &fp))
    return false;
  const bool written =
      fprintf(fp,
              "mathot-layout-v1\ncustom=%d\nleft_w=%.2f\nright_w=%.2f\n"
              "bottom_h=%.2f\nhide=%d,%d,%d\nswap=%d\nconsole=%d\n",
              s->layout_custom ? 1 : 0, (double)s->panel_left_w,
              (double)s->panel_right_w, (double)s->panel_bottom_h,
              s->hide_left ? 1 : 0, s->hide_right ? 1 : 0,
              s->hide_bottom ? 1 : 0, s->swap_sides ? 1 : 0,
              s->show_log ? 1 : 0) > 0 &&
      !ferror(fp) && fflush(fp) == 0;
  const bool closed = fclose(fp) == 0;
  if (written && closed && SDL_RenamePath(tmp, path))
    return true;
  (void)SDL_RemovePath(tmp);
  return false;
}

static bool read_line_trimmed(FILE *fp, char *buf, size_t cap) {
  if (!fgets(buf, (int)cap, fp))
    return false;
  size_t len = SDL_strlen(buf);
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
    buf[--len] = '\0';
  return true;
}

int studio_layout_load(Studio *s, const char *path) {
  if (!s || !path || !path[0])
    return -1;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info))
    return 0;
  if (info.type != SDL_PATHTYPE_FILE) {
    s->layout_overflow = true;
    return -1;
  }
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    s->layout_overflow = true;
    return -1;
  }
  char line[128];
  int custom = 0;
  float lw = 0.0f, rw = 0.0f, bh = 0.0f;
  int hl = 0, hr = 0, hb = 0, swap = 0, console = 0;
  char extra = '\0';

  bool ok = read_line_trimmed(fp, line, sizeof(line)) &&
            SDL_strcmp(line, "mathot-layout-v1") == 0;
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "custom=%d%c", &custom, &extra) == 1 &&
       (custom == 0 || custom == 1);
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "left_w=%f%c", &lw, &extra) == 1 && isfinite(lw) &&
       lw >= 0.0f;
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "right_w=%f%c", &rw, &extra) == 1 && isfinite(rw) &&
       rw >= 0.0f;
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "bottom_h=%f%c", &bh, &extra) == 1 && isfinite(bh) &&
       bh >= 0.0f;
  if (ok && custom == 1 && (lw <= 0.0f || rw <= 0.0f || bh <= 0.0f))
    ok = false;

  if (ok) {
    while (read_line_trimmed(fp, line, sizeof(line))) {
      if (!line[0])
        continue;
      if (SDL_strncmp(line, "hide=", 5) == 0) {
        if (sscanf(line, "hide=%d,%d,%d%c", &hl, &hr, &hb, &extra) != 3 ||
            (hl != 0 && hl != 1) || (hr != 0 && hr != 1) ||
            (hb != 0 && hb != 1)) {
          ok = false;
          break;
        }
      } else if (SDL_strncmp(line, "swap=", 5) == 0) {
        if (sscanf(line, "swap=%d%c", &swap, &extra) != 1 ||
            (swap != 0 && swap != 1)) {
          ok = false;
          break;
        }
      } else if (SDL_strncmp(line, "console=", 8) == 0) {
        if (sscanf(line, "console=%d%c", &console, &extra) != 1 ||
            (console != 0 && console != 1)) {
          ok = false;
          break;
        }
      } else {
        ok = false;
        break;
      }
    }
  }
  fclose(fp);
  if (!ok) {
    s->layout_overflow = true;
    return -1;
  }
  s->layout_custom = custom != 0;
  s->panel_left_w = lw;
  s->panel_right_w = rw;
  s->panel_bottom_h = bh;
  s->hide_left = hl != 0;
  s->hide_right = hr != 0;
  s->hide_bottom = hb != 0;
  s->swap_sides = swap != 0;
  s->show_log = console != 0;
  studio_apply_layout(s);
  return 1;
}

bool studio_is_locked(const Studio *s, uint64_t id) {
  if (!s || id == 0)
    return false;
  for (int i = 0; i < s->locked_count; ++i)
    if (s->locked_ids[i] == id)
      return true;
  return false;
}

bool studio_tree_is_collapsed(const Studio *s, uint64_t id) {
  if (!s || id == 0)
    return false;
  for (int i = 0; i < s->tree_collapsed_count; ++i)
    if (s->tree_collapsed[i] == id)
      return true;
  return false;
}

void studio_tree_toggle_collapse(Studio *s, uint64_t id) {
  if (!s || id == 0)
    return;
  for (int i = 0; i < s->tree_collapsed_count; ++i) {
    if (s->tree_collapsed[i] == id) {
      for (int j = i + 1; j < s->tree_collapsed_count; ++j)
        s->tree_collapsed[j - 1] = s->tree_collapsed[j];
      s->tree_collapsed_count--;
      return;
    }
  }
  if (s->tree_collapsed_count < STUDIO_SEL_MAX)
    s->tree_collapsed[s->tree_collapsed_count++] = id;
}

void studio_set_locked(Studio *s, uint64_t id, bool locked) {
  if (!s || id == 0)
    return;
  for (int i = 0; i < s->locked_count; ++i) {
    if (s->locked_ids[i] == id) {
      if (!locked) {
        for (int j = i + 1; j < s->locked_count; ++j)
          s->locked_ids[j - 1] = s->locked_ids[j];
        --s->locked_count;
      }
      return;
    }
  }
  if (locked && s->locked_count < STUDIO_SEL_MAX) {
    int pos = s->locked_count;
    while (pos > 0 && s->locked_ids[pos - 1] > id) {
      s->locked_ids[pos] = s->locked_ids[pos - 1];
      --pos;
    }
    s->locked_ids[pos] = id;
    ++s->locked_count;
  }
}

bool studio_is_selected(const Studio *s, uint64_t id) {
  if (!s || id == 0)
    return false;
  for (int i = 0; i < s->multi_sel_count; ++i)
    if (s->multi_sel[i] == id)
      return true;
  return false;
}

void studio_sel_clear(Studio *s) {
  if (s)
    s->multi_sel_count = 0;
}

static bool sim_node_locked(const Studio *s, uint64_t id) {
  return studio_is_locked(s, id) || studio_node_layer_locked(s, id);
}

static void sim_mark_prefab_override(Studio *s, uint64_t node_id,
                                     uint32_t mask) {
  if (!s || node_id == 0U)
    return;
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == node_id)
      s->prefab_refs[i].override_mask |= mask;
  }
}

static int sim_nearest_selected_ancestor(const Studio *s, size_t idx) {
  const MtEditorScene *sc = &s->app.scene;
  if (idx >= sc->count)
    return -1;
  uint64_t pid = sc->nodes[idx].parent_id;
  size_t hops = 0;
  while (pid != 0U && hops < sc->count) {
    int found = -1;
    for (size_t i = 0; i < sc->count; ++i) {
      if (sc->nodes[i].id == pid) {
        found = (int)i;
        break;
      }
    }
    if (found < 0)
      break;
    const MtEditorNode *p = &sc->nodes[found];
    if (p->visible && !sim_node_locked(s, p->id) &&
        studio_is_selected(s, p->id))
      return found;
    pid = p->parent_id;
    ++hops;
  }
  return -1;
}

void studio_sel_toggle(Studio *s, uint64_t id) {
  if (!s || id == 0)
    return;
  for (int i = 0; i < s->multi_sel_count; ++i) {
    if (s->multi_sel[i] == id) {
      for (int j = i + 1; j < s->multi_sel_count; ++j)
        s->multi_sel[j - 1] = s->multi_sel[j];
      --s->multi_sel_count;
      return;
    }
  }
  if (sim_node_locked(s, id) || s->multi_sel_count >= STUDIO_SEL_MAX)
    return;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == id && s->app.scene.nodes[i].visible) {
      s->multi_sel[s->multi_sel_count++] = id;
      return;
    }
  }
}

int studio_sel_box(Studio *s, MtRect screen_box, bool additive) {
  if (!s)
    return 0;
  if (!additive)
    s->multi_sel_count = 0;
  const MtRect v = s->layout.viewport;
  if (v.width <= 0.0f || v.height <= 0.0f)
    return s->multi_sel_count;
  const float ox =
      v.x + v.width * 0.5f - s->app.camera.position.x * s->app.camera.zoom;
  const float oy =
      v.y + v.height * 0.5f + s->app.camera.position.y * s->app.camera.zoom;
  const float z = s->app.camera.zoom;
  const float x0 =
      fmaxf(v.x, fminf(screen_box.x, screen_box.x + screen_box.width));
  const float x1 = fminf(v.x + v.width,
                         fmaxf(screen_box.x, screen_box.x + screen_box.width));
  const float y0 =
      fmaxf(v.y, fminf(screen_box.y, screen_box.y + screen_box.height));
  const float y1 = fminf(v.y + v.height,
                         fmaxf(screen_box.y, screen_box.y + screen_box.height));
  if (x1 < x0 || y1 < y0)
    return s->multi_sel_count;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible || sim_node_locked(s, n->id))
      continue;
    float nmin_x = 0.0f, nmax_x = 0.0f, nmin_y = 0.0f, nmax_y = 0.0f;
    for (int c = 0; c < 4; ++c) {
      const MtVec2 lc = {(c == 0 || c == 3) ? -0.5f : 0.5f,
                         c < 2 ? 0.5f : -0.5f};
      const MtVec2 wp = mt_transform2_point(n->transform, lc);
      const float sx = ox + wp.x * z;
      const float sy = oy - wp.y * z;
      if (c == 0) {
        nmin_x = nmax_x = sx;
        nmin_y = nmax_y = sy;
      } else {
        if (sx < nmin_x)
          nmin_x = sx;
        if (sx > nmax_x)
          nmax_x = sx;
        if (sy < nmin_y)
          nmin_y = sy;
        if (sy > nmax_y)
          nmax_y = sy;
      }
    }
    if (nmax_x >= x0 && nmin_x <= x1 && nmax_y >= y0 && nmin_y <= y1 &&
        !studio_is_selected(s, n->id) && s->multi_sel_count < STUDIO_SEL_MAX) {
      s->multi_sel[s->multi_sel_count++] = n->id;
    }
  }
  return s->multi_sel_count;
}

int studio_selected_movable_count(const Studio *s) {
  if (!s || s->multi_sel_count <= 0)
    return 0;
  int count = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (n->visible && !sim_node_locked(s, n->id) &&
        studio_is_selected(s, n->id))
      ++count;
  }
  return count;
}

bool studio_align_selected(Studio *s, int mode) {
  if (!s || s->app.playing || s->multi_sel_count < 2 || mode < 0 || mode > 5)
    return false;
  const bool horiz = mode == 0 || mode == 2 || mode == 4;
  float min_v = 0.0f, max_v = 0.0f;
  int eligible = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible || sim_node_locked(s, n->id) ||
        !studio_is_selected(s, n->id))
      continue;
    const float val =
        horiz ? n->transform.translation.x : n->transform.translation.y;
    if (eligible == 0) {
      min_v = max_v = val;
    } else {
      if (val < min_v)
        min_v = val;
      if (val > max_v)
        max_v = val;
    }
    ++eligible;
  }
  if (eligible < 2)
    return false;
  float target = min_v;
  if (mode == 1 || mode == 2)
    target = max_v;
  else if (mode == 4 || mode == 5)
    target = (min_v + max_v) * 0.5f;
  if (fabsf(target) < 1e-7f)
    target = 0.0f;

  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  bool changed = false;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode node = s->app.scene.nodes[i];
    if (node.visible && !sim_node_locked(s, node.id)) {
      if (studio_is_selected(s, node.id)) {
        const float prev =
            horiz ? node.transform.translation.x : node.transform.translation.y;
        if (fabsf(target - prev) > 1e-5f) {
          if (horiz)
            node.transform.translation.x = target;
          else
            node.transform.translation.y = target;
          changed = true;
        }
      } else {
        const int anc = sim_nearest_selected_ancestor(s, i);
        if (anc >= 0) {
          const MtEditorNode *an = &s->app.scene.nodes[anc];
          const float aprev =
              horiz ? an->transform.translation.x : an->transform.translation.y;
          const float delta = target - aprev;
          if (fabsf(delta) > 1e-5f) {
            if (horiz) {
              node.transform.translation.x += delta;
              if (fabsf(node.transform.translation.x) < 1e-7f)
                node.transform.translation.x = 0.0f;
            } else {
              node.transform.translation.y += delta;
              if (fabsf(node.transform.translation.y) < 1e-7f)
                node.transform.translation.y = 0.0f;
            }
            changed = true;
          }
        }
      }
    }
    if (mt_editor_scene_add(&next, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      return false;
    }
  }
  if (!changed ||
      mt_editor_history_push(s->app.history, &next, 0) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  for (size_t i = 0; i < next.count && i < s->app.scene.count; ++i) {
    const MtVec2 a = s->app.scene.nodes[i].transform.translation;
    const MtVec2 b = next.nodes[i].transform.translation;
    if (fabsf(a.x - b.x) > 1e-5f || fabsf(a.y - b.y) > 1e-5f)
      sim_mark_prefab_override(s, next.nodes[i].id, PREFAB_OVR_POS);
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  return true;
}

bool studio_move_selected(Studio *s, MtVec2 delta) {
  if (!s || s->app.playing || s->multi_sel_count <= 0 || !isfinite(delta.x) ||
      !isfinite(delta.y))
    return false;
  if (fabsf(delta.x) <= 1e-5f && fabsf(delta.y) <= 1e-5f)
    return false;
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  bool moved = false;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode node = s->app.scene.nodes[i];
    const bool direct = studio_is_selected(s, node.id);
    const bool child = !direct && sim_nearest_selected_ancestor(s, i) >= 0;
    if (node.visible && !sim_node_locked(s, node.id) && (direct || child)) {
      node.transform.translation.x += delta.x;
      node.transform.translation.y += delta.y;
      if (fabsf(node.transform.translation.x) < 1e-7f)
        node.transform.translation.x = 0.0f;
      if (fabsf(node.transform.translation.y) < 1e-7f)
        node.transform.translation.y = 0.0f;
      moved = true;
    }
    if (mt_editor_scene_add(&next, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      return false;
    }
  }
  if (!moved ||
      mt_editor_history_push(s->app.history, &next, 0) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  for (size_t i = 0; i < next.count && i < s->app.scene.count; ++i) {
    const MtVec2 a = s->app.scene.nodes[i].transform.translation;
    const MtVec2 b = next.nodes[i].transform.translation;
    if (fabsf(a.x - b.x) > 1e-5f || fabsf(a.y - b.y) > 1e-5f)
      sim_mark_prefab_override(s, next.nodes[i].id, PREFAB_OVR_POS);
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  return true;
}

static bool compute_reorder_perm(const Studio *s, StudioZOrderOp op,
                                 size_t *perm, bool *out_changed) {
  if (out_changed)
    *out_changed = false;
  if (!s || s->app.playing || s->app.scene.count < 2 ||
      op < STUDIO_ZORDER_BACK || op > STUDIO_ZORDER_FRONT)
    return false;
  const MtEditorScene *sc = &s->app.scene;
  const size_t n = sc->count;
  bool stack_mov[256] = {0};
  bool *mov = n <= 256 ? stack_mov : (bool *)SDL_calloc(n, sizeof(bool));
  if (!mov)
    return false;

  int mov_count = 0;
  if (s->multi_sel_count > 1) {
    for (size_t i = 0; i < n; ++i) {
      const MtEditorNode *nd = &sc->nodes[i];
      if (nd->visible && !sim_node_locked(s, nd->id) &&
          studio_is_selected(s, nd->id)) {
        mov[i] = true;
        ++mov_count;
      }
    }
  } else if (s->app.selected < n) {
    const MtEditorNode *nd = &sc->nodes[s->app.selected];
    if (!sim_node_locked(s, nd->id)) {
      mov[s->app.selected] = true;
      mov_count = 1;
    }
  }

  if (mov_count <= 0 || mov_count == (int)n) {
    if (mov != stack_mov)
      SDL_free(mov);
    return false;
  }

  size_t stack_perm[256];
  size_t *p =
      perm ? perm
           : (n <= 256 ? stack_perm : (size_t *)SDL_calloc(n, sizeof(size_t)));
  if (!p) {
    if (mov != stack_mov)
      SDL_free(mov);
    return false;
  }
  for (size_t i = 0; i < n; ++i)
    p[i] = i;

  if (op == STUDIO_ZORDER_BACK) {
    size_t dst = 0;
    for (size_t i = 0; i < n; ++i)
      if (mov[i])
        p[dst++] = i;
    for (size_t i = 0; i < n; ++i)
      if (!mov[i])
        p[dst++] = i;
  } else if (op == STUDIO_ZORDER_FRONT) {
    size_t dst = 0;
    for (size_t i = 0; i < n; ++i)
      if (!mov[i])
        p[dst++] = i;
    for (size_t i = 0; i < n; ++i)
      if (mov[i])
        p[dst++] = i;
  } else if (op == STUDIO_ZORDER_BACKWARD) {
    for (size_t i = 1; i < n; ++i) {
      if (mov[p[i]] && !mov[p[i - 1]]) {
        const size_t tmp = p[i];
        p[i] = p[i - 1];
        p[i - 1] = tmp;
      }
    }
  } else {
    for (size_t i = n - 1; i > 0; --i) {
      if (mov[p[i - 1]] && !mov[p[i]]) {
        const size_t tmp = p[i];
        p[i] = p[i - 1];
        p[i - 1] = tmp;
      }
    }
  }

  bool changed = false;
  for (size_t i = 0; i < n; ++i) {
    if (p[i] != i) {
      changed = true;
      break;
    }
  }
  if (out_changed)
    *out_changed = changed;
  if (p != perm && p != stack_perm)
    SDL_free(p);
  if (mov != stack_mov)
    SDL_free(mov);
  return true;
}

bool studio_can_reorder_selected(const Studio *s, StudioZOrderOp op) {
  bool changed = false;
  return compute_reorder_perm(s, op, NULL, &changed) && changed;
}

bool studio_reorder_selected(Studio *s, StudioZOrderOp op) {
  if (!s || s->app.scene.count < 2)
    return false;
  const size_t n = s->app.scene.count;
  size_t stack_perm[256];
  size_t *perm =
      n <= 256 ? stack_perm : (size_t *)SDL_calloc(n, sizeof(size_t));
  if (!perm)
    return false;
  bool changed = false;
  const bool ok = compute_reorder_perm(s, op, perm, &changed);
  if (!ok || !changed) {
    if (perm != stack_perm)
      SDL_free(perm);
    return false;
  }
  const uint64_t primary_id =
      s->app.selected < n ? s->app.scene.nodes[s->app.selected].id : 0U;
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  for (size_t i = 0; i < n; ++i) {
    if (mt_editor_scene_add(&next, s->app.scene.nodes[perm[i]]) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      if (perm != stack_perm)
        SDL_free(perm);
      return false;
    }
  }
  if (perm != stack_perm)
    SDL_free(perm);
  if (mt_editor_history_push(s->app.history, &next, 0U) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  if (primary_id != 0U) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (s->app.scene.nodes[i].id == primary_id) {
        s->app.selected = i;
        break;
      }
    }
  }
  return true;
}

bool studio_prefab_save(const StudioPrefab *pf, const char *path) {
  if (!pf || !path || !path[0])
    return false;
  char tmp[1100];
  if (SDL_snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  fprintf(fp,
          "mathot-prefab-v1\nname=%s\nasset=%s\nscale=%.4f %.4f\nchild=%s\n",
          pf->name, pf->asset, (double)pf->scale.x, (double)pf->scale.y,
          pf->child_prefab[0] ? pf->child_prefab : "-");
  const bool ok =
      fflush(fp) == 0 && fclose(fp) == 0 && SDL_RenamePath(tmp, path);
  if (!ok)
    (void)remove(tmp);
  return ok;
}

bool studio_prefab_load(StudioPrefab *pf, const char *path) {
  if (!pf || !path || !path[0])
    return false;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  StudioPrefab tmp = {0};
  char hdr[32] = {0}, child[MT_SCENE_ASSET_PATH_MAX] = {0};
  const bool ok = fscanf(fp,
                         "%31s\nname=%95[^\n]\nasset=%255[^\n]\nscale=%f %f\n"
                         "child=%255[^\n]\n",
                         hdr, tmp.name, tmp.asset, &tmp.scale.x, &tmp.scale.y,
                         child) == 6 &&
                  SDL_strcmp(hdr, "mathot-prefab-v1") == 0 &&
                  isfinite(tmp.scale.x) && isfinite(tmp.scale.y) &&
                  tmp.scale.x > 0.0f && tmp.scale.y > 0.0f;
  fclose(fp);
  if (!ok)
    return false;
  if (SDL_strcmp(child, "-") != 0)
    SDL_strlcpy(tmp.child_prefab, child, sizeof(tmp.child_prefab));
  *pf = tmp;
  return true;
}

bool studio_prefab_refs_save(const StudioPrefabRef *refs, int count,
                             const char *scene_path) {
  SideWriter out = {0};
  if (!refs || count < 0 || count > STUDIO_PREFAB_REFS_MAX ||
      !begin_side(&out, scene_path, ".prefabs"))
    return false;
  return finish_side(&out, write_prefab_refs_fp(refs, count, out.fp));
}

int studio_prefab_refs_load(StudioPrefabRef *refs, int cap,
                            const char *scene_path, int *out_count) {
  if (!refs || cap <= 0 || !scene_path || !scene_path[0] || !out_count)
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.prefabs", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    *out_count = 0;
    return 0;
  }
  char hdr[32] = {0};
  if (fscanf(fp, "%31s\n", hdr) != 1 ||
      SDL_strcmp(hdr, "mathot-prefab-refs-v1") != 0) {
    fclose(fp);
    return -1;
  }
  int count = 0;
  unsigned long long nid = 0;
  unsigned mask = 0;
  char ppath[MT_SCENE_ASSET_PATH_MAX] = {0};
  while (count < cap &&
         fscanf(fp, "ref|%llu|%u|%255[^\n]\n", &nid, &mask, ppath) == 3) {
    refs[count].node_id = (uint64_t)nid;
    refs[count].override_mask = mask;
    SDL_strlcpy(refs[count].prefab_path, ppath,
                sizeof(refs[count].prefab_path));
    ++count;
  }
  fclose(fp);
  *out_count = count;
  return 1;
}

static bool prefab_has_cycle(const char *proj_dir, const char *start_rel) {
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

static void add_prefab_diag(Studio *s, uint64_t nid, const char *msg) {
  if (s->diag_count < DIAG_MAX) {
    s->diags[s->diag_count].node_id = nid;
    SDL_strlcpy(s->diags[s->diag_count].message, msg,
                sizeof(s->diags[0].message));
    ++s->diag_count;
  }
}

int studio_prefab_sync(Studio *s) {
  if (!s || !s->has_project)
    return 0;
  int errors = 0;
  for (int r = 0; r < s->prefab_ref_count; ++r) {
    const StudioPrefabRef *ref = &s->prefab_refs[r];
    char full[1100];
    if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                     ref->prefab_path) >= (int)sizeof(full))
      continue;
    StudioPrefab pf = {0};
    if (!studio_prefab_load(&pf, full)) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Broken prefab: %s", ref->prefab_path);
      add_prefab_diag(s, ref->node_id, msg);
      ++errors;
      continue;
    }
    if (prefab_has_cycle(s->project_dir, ref->prefab_path)) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Prefab cycle: %s", ref->prefab_path);
      add_prefab_diag(s, ref->node_id, msg);
      ++errors;
      continue;
    }
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      MtEditorNode *n = &s->app.scene.nodes[i];
      if (n->id != ref->node_id)
        continue;
      if (!(ref->override_mask & PREFAB_OVR_NAME))
        SDL_strlcpy(n->name, pf.name, sizeof(n->name));
      if (!(ref->override_mask & PREFAB_OVR_ASSET))
        SDL_strlcpy(n->asset, pf.asset, sizeof(n->asset));
      if (!(ref->override_mask & PREFAB_OVR_SCALE))
        n->transform.scale = pf.scale;
    }
  }
  return errors;
}

bool studio_layers_save(const Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return false;
  char path[1100], tmp[1128];
  if (SDL_snprintf(path, sizeof(path), "%s.layers", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = NULL;
  if (!reserve_stage_file(path, tmp, sizeof(tmp), &fp))
    return false;
  const bool written = write_layers_fp(s, fp) && !ferror(fp);
  const bool closed = fclose(fp) == 0;
  const bool ok = written && closed && SDL_RenamePath(tmp, path);
  if (!ok)
    (void)SDL_RemovePath(tmp);
  return ok;
}

int studio_layers_load(Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.layers", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    s->layer_count = 0;
    s->locked_count = 0;
    return 0;
  }
  char hdr[32] = {0};
  int count = 0;
  if (fscanf(fp, "%31s\nlayers=%d\n", hdr, &count) != 2 ||
      SDL_strcmp(hdr, "mathot-layers-v1") != 0 || count < 0 ||
      count > STUDIO_LAYERS_MAX) {
    fclose(fp);
    return -1;
  }
  StudioLayer next_layers[STUDIO_LAYERS_MAX] = {0};
  for (int i = 0; i < count; ++i) {
    int ord = 0, vis = 1, lck = 0;
    char nm[32] = {0};
    if (fscanf(fp, "layer|%d|%d|%d|%31[^\n]\n", &ord, &vis, &lck, nm) != 4) {
      fclose(fp);
      return -1;
    }
    StudioLayer *l = &next_layers[i];
    l->order = ord;
    l->visible = vis != 0;
    l->locked = lck != 0;
    l->prev_visible = l->visible;
    SDL_strlcpy(l->name, nm, sizeof(l->name));
  }
  uint64_t next_locked[STUDIO_SEL_MAX] = {0};
  int next_locked_count = 0;
  char line[128];
  while (fgets(line, sizeof(line), fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '\0')
      continue;
    if (SDL_strncmp(line, "locked=", 7) != 0) {
      fclose(fp);
      return -1;
    }
    char *end = NULL;
    const unsigned long long id = SDL_strtoull(line + 7, &end, 10);
    if (id == 0 || end == line + 7 ||
        (*end != '\n' && *end != '\r' && *end != '\0')) {
      fclose(fp);
      return -1;
    }
    if (next_locked_count < STUDIO_SEL_MAX)
      next_locked[next_locked_count++] = (uint64_t)id;
  }
  fclose(fp);
  s->layer_count = count;
  for (int i = 0; i < count; ++i)
    s->layers[i] = next_layers[i];
  s->locked_count = 0;
  for (int i = 0; i < next_locked_count; ++i)
    studio_set_locked(s, next_locked[i], true);
  return 1;
}

bool studio_node_layer_locked(const Studio *s, uint64_t node_id) {
  if (!s)
    return false;
  for (int i = 0; i < s->node_meta_count; ++i) {
    if (s->node_meta[i].node_id == node_id) {
      const int li = s->node_meta[i].layer_index;
      return li >= 0 && li < s->layer_count && s->layers[li].locked;
    }
  }
  return false;
}

void studio_layer_solo(Studio *s, int layer_index) {
  if (!s || s->layer_count <= 0)
    return;
  if (layer_index < 0) {
    if (!s->solo_active)
      return;
    for (int i = 0; i < s->layer_count; ++i)
      s->layers[i].visible = s->layers[i].prev_visible;
    s->solo_active = false;
    return;
  }
  if (!s->solo_active) {
    for (int i = 0; i < s->layer_count; ++i)
      s->layers[i].prev_visible = s->layers[i].visible;
    s->solo_active = true;
  }
  for (int i = 0; i < s->layer_count; ++i)
    s->layers[i].visible = (i == layer_index);
}

int studio_search_nodes(const Studio *s, const char *name_q, const char *tag_q,
                        uint64_t *out_ids, int cap) {
  if (!s || !out_ids || cap <= 0)
    return 0;
  int found = 0;
  for (size_t i = 0; i < s->app.scene.count && found < cap; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (name_q && name_q[0] && !SDL_strstr(n->name, name_q))
      continue;
    if (tag_q && tag_q[0]) {
      bool tag_ok = false;
      for (int m = 0; m < s->node_meta_count; ++m) {
        if (s->node_meta[m].node_id == n->id &&
            SDL_strstr(s->node_meta[m].tag, tag_q)) {
          tag_ok = true;
          break;
        }
      }
      if (!tag_ok)
        continue;
    }
    out_ids[found++] = n->id;
  }
  return found;
}

uint64_t studio_pick_overlap_next(Studio *s, MtVec2 world_pos) {
  if (!s)
    return 0;
  uint64_t hits[64];
  int hcount = 0;
  for (size_t i = 0; i < s->app.scene.count && hcount < 64; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible)
      continue;
    const float hx = fabsf(n->transform.scale.x) * 0.5f;
    const float hy = fabsf(n->transform.scale.y) * 0.5f;
    if (fabsf(world_pos.x - n->transform.translation.x) <= hx &&
        fabsf(world_pos.y - n->transform.translation.y) <= hy) {
      hits[hcount++] = n->id;
    }
  }
  if (hcount == 0)
    return 0;
  const uint64_t pick = hits[s->overlap_cursor % hcount];
  s->overlap_cursor = (s->overlap_cursor + 1) % hcount;
  return pick;
}

static MtEditorNode *sim_find_node_by_id(MtEditorScene *scene, uint64_t id) {
  if (!scene || !id)
    return NULL;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

static bool resolve_runtime_scene_path(const Studio *s, const char *payload,
                                       char *out, size_t cap) {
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

static bool switch_runtime_scene(Studio *s, const char *payload) {
  char target[1024] = {0};
  if (!resolve_runtime_scene_path(s, payload, target, sizeof(target)))
    return false;
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  if (mt_editor_scene_load(target, &next) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  if (!s->runtime_scene_switched) {
    s->play_backup_rules.count = s->studio_rule_count;
    if (s->studio_rule_count > 0)
      SDL_memcpy(s->play_backup_rules.items, s->studio_rules,
                 (size_t)s->studio_rule_count * sizeof(StudioRule));
    s->play_backup_tiles = s->tiles;
    s->play_backup_fx = s->fx;
    s->play_backup_timeline = s->timeline;
    s->play_backup_anim_bank = s->anim_bank;
    s->runtime_scene_switched = true;
  }
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.preview.runtime = next;
  s->timeline = (MtEditorTimeline){0};
  studio_anim_bank_clear(&s->anim_bank);
  if (studio_anim_bank_load(&s->timeline, &s->anim_bank, target) < 0) {
    s->timeline = (MtEditorTimeline){0};
    studio_anim_bank_clear(&s->anim_bank);
  }
  studio_anim_runtime_start(s);
  (void)studio_fx_load(&s->fx, target);
  if (studio_tiles_load(&s->tiles, target) == -1)
    SDL_memset(&s->tiles, 0, sizeof(s->tiles));
  studio_tiles_sync(s);
  if (studio_rules_load(s->studio_rules, STUDIO_RULES_MAX, target,
                        &s->studio_rule_count) == -1)
    s->studio_rule_count = 0;
  for (int k = 0; k < s->studio_rule_count; ++k) {
    s->studio_rules[k].elapsed_ns = 0;
    s->studio_rules[k].contact_latch = false;
  }
  ++s->rule_scene_switches;
  SDL_strlcpy(s->switched_scene, payload, sizeof(s->switched_scene));
  return true;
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

void studio_step_rules(Studio *s, uint64_t step_ns, int dx, int dy) {
  if (!s || !s->app.playing || s->studio_rule_count <= 0)
    return;
  ++s->rule_trace_step;
  int budget = 64;
  const float dt = (float)((double)step_ns * 1e-9);
  for (int i = 0; i < s->studio_rule_count && budget > 0; ++i) {
    StudioRule *r = &s->studio_rules[i];
    if (r->trigger < SR_TRIG_INPUT || r->trigger > SR_TRIG_TIMER ||
        r->effect < SR_ACT_MOVE || r->effect > SR_ACT_ADD_SCORE)
      continue;
    if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE) {
      MtEditorNode *src =
          sim_find_node_by_id(&s->app.preview.runtime, r->source_id);
      if (src && (dx != 0 || dy != 0)) {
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
    } else if (r->trigger == SR_TRIG_COLLIDE) {
      MtEditorNode *src =
          sim_find_node_by_id(&s->app.preview.runtime, r->source_id);
      MtEditorNode *dst =
          sim_find_node_by_id(&s->app.preview.runtime, r->target_id);
      if (!src || !dst)
        continue;
      const MtAabb2 a = {.min = {src->transform.translation.x -
                                     fabsf(src->transform.scale.x) * 0.5f,
                                 src->transform.translation.y -
                                     fabsf(src->transform.scale.y) * 0.5f},
                         .max = {src->transform.translation.x +
                                     fabsf(src->transform.scale.x) * 0.5f,
                                 src->transform.translation.y +
                                     fabsf(src->transform.scale.y) * 0.5f}};
      const MtAabb2 b = {.min = {dst->transform.translation.x -
                                     fabsf(dst->transform.scale.x) * 0.5f,
                                 dst->transform.translation.y -
                                     fabsf(dst->transform.scale.y) * 0.5f},
                         .max = {dst->transform.translation.x +
                                     fabsf(dst->transform.scale.x) * 0.5f,
                                 dst->transform.translation.y +
                                     fabsf(dst->transform.scale.y) * 0.5f}};
      MtHit2 hit = {0};
      const bool touching =
          mt_collide_aabb2(a, b, &hit) == MT_SUCCESS && hit.hit;
      if (touching && !r->contact_latch) {
        r->contact_latch = true;
        --budget;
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
        } else if (r->effect == SR_ACT_ADD_SCORE) {
          const int64_t prev = s->app.preview_score;
          s->app.preview_score += 10;
          if (s->rule_trace_enabled) {
            char msg[64];
            SDL_snprintf(msg, sizeof(msg), "#%d score:%lld->%lld", i + 1,
                         (long long)prev, (long long)s->app.preview_score);
            push_rule_trace(s, i + 1, msg);
          }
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
        --budget;
        if (r->effect == SR_ACT_SWITCH_SCENE) {
          if (SDL_strcmp(r->payload, "restart") == 0) {
            ++s->rule_scene_switches;
            SDL_strlcpy(s->switched_scene, r->payload,
                        sizeof(s->switched_scene));
            if (s->rule_trace_enabled) {
              char msg[64];
              SDL_snprintf(msg, sizeof(msg), "#%d scene:restart", i + 1);
              push_rule_trace(s, i + 1, msg);
            }
            for (size_t k = 0;
                 k < s->app.preview.runtime.count && k < s->app.scene.count;
                 ++k)
              s->app.preview.runtime.nodes[k].transform =
                  s->app.scene.nodes[k].transform;
            studio_anim_runtime_reset(s);
          } else if (switch_runtime_scene(s, r->payload)) {
            if (s->rule_trace_enabled) {
              char msg[64];
              SDL_snprintf(msg, sizeof(msg), "#%d scene:%s", i + 1, r->payload);
              push_rule_trace(s, i + 1, msg);
            }
            return;
          }
        } else if (r->effect == SR_ACT_ADD_SCORE) {
          const int64_t prev = s->app.preview_score;
          s->app.preview_score += 10;
          if (s->rule_trace_enabled) {
            char msg[64];
            SDL_snprintf(msg, sizeof(msg), "#%d score:%lld->%lld", i + 1,
                         (long long)prev, (long long)s->app.preview_score);
            push_rule_trace(s, i + 1, msg);
          }
        }
      }
    }
  }
}

bool studio_project_step(Studio *s, uint64_t step_ns, int dx, int dy) {
  if (!studio_sim_step(&s->app, step_ns, dx, dy))
    return false;
  studio_anim_runtime_step(s, step_ns);
  studio_step_rules(s, step_ns, dx, dy);
  return true;
}

bool studio_project_advance(Studio *s, uint64_t elapsed_ns, int dx, int dy) {
  if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PLAYING)
    return true;
  /* Duraklayan pencerenin biriktirdiği süreyi tek karede tüketme. */
  const uint64_t limit = STUDIO_MAX_TICKS * STUDIO_TICK_NS;
  s->tick_remainder_ns += elapsed_ns < limit ? elapsed_ns : limit;
  while (s->tick_remainder_ns >= STUDIO_TICK_NS) {
    s->tick_remainder_ns -= STUDIO_TICK_NS;
    if (!studio_project_step(s, STUDIO_TICK_NS, dx, dy))
      return false;
  }
  return true;
}

uint64_t studio_test_frame_duration(int frame) {
  /* Dört sunumda 0, 3, 2 ve 1 adım. Kesirli süre kaybolmamalı. */
  static const uint64_t durations[] = {STUDIO_TICK_NS / 2,
                                       STUDIO_TICK_NS * 3 - STUDIO_TICK_NS / 2,
                                       STUDIO_TICK_NS * 2, STUDIO_TICK_NS};
  return frame >= 0 ? durations[frame % 4] : 0;
}

void studio_trace_frame(const Studio *s) {
  const MtEditorPreview *preview = &s->app.preview;
  if (!preview->runtime.count)
    return;
  const MtVec2 pos = preview->runtime.nodes[0].transform.translation;
  printf("project_frame=%llu ns=%llu x=%.6f y=%.6f audio=%d score=%lld "
         "restarts=%d\n",
         (unsigned long long)preview->step_count,
         (unsigned long long)preview->elapsed_ns, (double)pos.x, (double)pos.y,
         s->rule_audio_fires, (long long)s->app.preview_score,
         s->rule_scene_switches);
}

typedef struct {
  const char *src_root;
  const char *dst_root;
  const char *skip_name;
  bool ok;
} TreeCopyCtx;

static bool copy_file_mode(const char *src, const char *dst, bool exec_bit) {
  if (!SDL_CopyFile(src, dst))
    return false;
#ifndef _WIN32
  if (exec_bit)
    (void)chmod(dst, 0755);
#else
  (void)exec_bit;
#endif
  return true;
}

static SDL_EnumerationResult SDLCALL copy_tree_cb(void *userdata,
                                                  const char *dirname,
                                                  const char *fname) {
  TreeCopyCtx *ctx = (TreeCopyCtx *)userdata;
  if (!ctx->ok)
    return SDL_ENUM_FAILURE;
  if (ctx->skip_name && SDL_strcmp(fname, ctx->skip_name) == 0)
    return SDL_ENUM_CONTINUE;
  char src[1280], dst[1280];
  if (SDL_snprintf(src, sizeof(src), "%s/%s", dirname, fname) >=
          (int)sizeof(src) ||
      SDL_snprintf(dst, sizeof(dst), "%s/%s", ctx->dst_root, fname) >=
          (int)sizeof(dst)) {
    ctx->ok = false;
    return SDL_ENUM_FAILURE;
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(src, &info)) {
    ctx->ok = false;
    return SDL_ENUM_FAILURE;
  }
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    if (!SDL_CreateDirectory(dst)) {
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
    TreeCopyCtx sub = {
        .src_root = src, .dst_root = dst, .skip_name = NULL, .ok = true};
    if (!SDL_EnumerateDirectory(src, copy_tree_cb, &sub) || !sub.ok) {
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
  } else if (info.type == SDL_PATHTYPE_FILE) {
    if (!copy_file_mode(src, dst, false)) {
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
  }
  return SDL_ENUM_CONTINUE;
}

static bool copy_tree(const char *src, const char *dst, const char *skip_name) {
  if (!SDL_CreateDirectory(dst))
    return false;
  TreeCopyCtx ctx = {
      .src_root = src, .dst_root = dst, .skip_name = skip_name, .ok = true};
  return SDL_EnumerateDirectory(src, copy_tree_cb, &ctx) && ctx.ok;
}

static SDL_EnumerationResult SDLCALL rm_tree_cb(void *userdata,
                                                const char *dirname,
                                                const char *fname) {
  bool *ok = (bool *)userdata;
  char p[1280];
  if (SDL_snprintf(p, sizeof(p), "%s/%s", dirname, fname) >= (int)sizeof(p)) {
    *ok = false;
    return SDL_ENUM_FAILURE;
  }
  SDL_PathInfo info;
  if (SDL_GetPathInfo(p, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
    if (!SDL_EnumerateDirectory(p, rm_tree_cb, ok))
      *ok = false;
  }
  if (!SDL_RemovePath(p))
    *ok = false;
  return SDL_ENUM_CONTINUE;
}

static void remove_tree(const char *path) {
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info))
    return;
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    bool ok = true;
    (void)SDL_EnumerateDirectory(path, rm_tree_cb, &ok);
  }
  (void)SDL_RemovePath(path);
}

static void trim_trailing_sep(char *path) {
  size_t len = SDL_strlen(path);
  while (len > 1 && (path[len - 1] == '/' || path[len - 1] == '\\'))
    path[--len] = '\0';
}

bool studio_export_game(Studio *s, const char *out_dir) {
  if (!s || !s->has_project || !s->project_dir[0]) {
    if (s)
      studio_status(s, "Open or create a project before packaging.");
    return false;
  }
  char base[1024];
  const char *raw_base =
      s->export_base_override[0] ? s->export_base_override : SDL_GetBasePath();
  if (!raw_base || !raw_base[0]) {
    studio_status(s, "Packaging failed: application directory not found.");
    return false;
  }
  SDL_strlcpy(base, raw_base, sizeof(base));
  trim_trailing_sep(base);

#ifdef _WIN32
  const char *player_name = "mathot-player.exe";
  const char *target_name = "windows";
#else
  const char *player_name = "mathot-player";
  const char *target_name = "linux";
#endif
  char player_src[1280], data_src[1280], proj_file[1280];
  SDL_snprintf(player_src, sizeof(player_src), "%s/%s", base, player_name);
  SDL_snprintf(data_src, sizeof(data_src), "%s/editor-data", base);
  SDL_snprintf(proj_file, sizeof(proj_file), "%s/project.mtproj",
               s->project_dir);

  SDL_PathInfo info;
  if (!SDL_GetPathInfo(player_src, &info) || info.type != SDL_PATHTYPE_FILE) {
    char msg[160];
    SDL_snprintf(msg, sizeof(msg), "Packaging failed: %s is missing.",
                 player_name);
    studio_status(s, msg);
    return false;
  }
  if (!SDL_GetPathInfo(data_src, &info) ||
      info.type != SDL_PATHTYPE_DIRECTORY) {
    studio_status(s, "Packaging failed: editor-data folder is missing.");
    return false;
  }
  if (!SDL_GetPathInfo(proj_file, &info) || info.type != SDL_PATHTYPE_FILE) {
    studio_status(s, "Packaging failed: project.mtproj is missing.");
    return false;
  }
#ifdef _WIN32
  char sdl_src[1280];
  SDL_snprintf(sdl_src, sizeof(sdl_src), "%s/SDL3.dll", base);
  if (!SDL_GetPathInfo(sdl_src, &info) || info.type != SDL_PATHTYPE_FILE) {
    studio_status(s, "Packaging failed: SDL3.dll is missing.");
    return false;
  }
#endif

  char target[1152], stage[1200], bak[1200];
  if (out_dir && out_dir[0]) {
    SDL_strlcpy(target, out_dir, sizeof(target));
  } else {
    char dist_dir[1100];
    SDL_snprintf(dist_dir, sizeof(dist_dir), "%s/dist", s->project_dir);
    (void)SDL_CreateDirectory(dist_dir);
    SDL_snprintf(target, sizeof(target), "%s/%s", dist_dir, target_name);
  }
  trim_trailing_sep(target);
  if (SDL_snprintf(stage, sizeof(stage), "%s.tmp", target) >=
          (int)sizeof(stage) ||
      SDL_snprintf(bak, sizeof(bak), "%s.bak", target) >= (int)sizeof(bak)) {
    studio_status(s, "Packaging failed: output path is too long.");
    return false;
  }

  remove_tree(stage);
  char p_player[1280], p_data[1280], p_proj[1280], p_lic_dir[1280];
  char p_lic[1280], p_ver[1280], p_launch[1280];
  SDL_snprintf(p_player, sizeof(p_player), "%s/%s", stage, player_name);
  SDL_snprintf(p_data, sizeof(p_data), "%s/editor-data", stage);
  SDL_snprintf(p_proj, sizeof(p_proj), "%s/project", stage);
  SDL_snprintf(p_lic_dir, sizeof(p_lic_dir), "%s/LICENSES", stage);
  SDL_snprintf(p_lic, sizeof(p_lic), "%s/third_party.md", p_lic_dir);
  SDL_snprintf(p_ver, sizeof(p_ver), "%s/VERSION.txt", stage);

  bool ok = SDL_CreateDirectory(stage) &&
            copy_file_mode(player_src, p_player, true) &&
            copy_tree(data_src, p_data, NULL) &&
            copy_tree(s->project_dir, p_proj, "dist") &&
            SDL_CreateDirectory(p_lic_dir);
#ifdef _WIN32
  if (ok) {
    char p_sdl[1280];
    SDL_snprintf(p_sdl, sizeof(p_sdl), "%s/SDL3.dll", stage);
    ok = copy_file_mode(sdl_src, p_sdl, false);
  }
#endif
  if (ok) {
    char lic_cand1[1280], lic_cand2[1280];
    SDL_snprintf(lic_cand1, sizeof(lic_cand1), "%s/LICENSES/third_party.md",
                 base);
    SDL_snprintf(lic_cand2, sizeof(lic_cand2), "%s/../third_party/README.md",
                 base);
    if (SDL_GetPathInfo(lic_cand1, NULL))
      ok = copy_file_mode(lic_cand1, p_lic, false);
    else if (SDL_GetPathInfo(lic_cand2, NULL))
      ok = copy_file_mode(lic_cand2, p_lic, false);
    else {
      const char *fallback = "mathot third-party licenses: SDL3, stb, "
                             "miniaudio, DejaVu Sans.\n";
      ok = SDL_SaveFile(p_lic, fallback, SDL_strlen(fallback));
    }
  }
  if (ok) {
    char ver_txt[256];
    SDL_snprintf(ver_txt, sizeof(ver_txt), "game=%s\nmathot=%s\ntarget=%s\n",
                 s->project.name, mt_version(), target_name);
    ok = SDL_SaveFile(p_ver, ver_txt, SDL_strlen(ver_txt));
  }
  if (ok) {
#ifdef _WIN32
    SDL_snprintf(p_launch, sizeof(p_launch), "%s/oyna.bat", stage);
    const char *bat =
        "@echo off\r\nsetlocal\r\nset \"DIR=%~dp0\"\r\n"
        "if not exist \"%DIR%mathot-player.exe\" (\r\n"
        "  echo Hata: mathot-player.exe eksik.\r\n  exit /b 2\r\n)\r\n"
        "if not exist \"%DIR%SDL3.dll\" (\r\n"
        "  echo Hata: SDL3.dll eksik.\r\n  exit /b 3\r\n)\r\n"
        "if not exist \"%DIR%editor-data\" (\r\n"
        "  echo Hata: editor-data klasoru eksik.\r\n  exit /b 4\r\n)\r\n"
        "cd /d \"%DIR%\"\r\n"
        "\"%DIR%mathot-player.exe\" --project \"%DIR%project\" %*\r\n";
    ok = SDL_SaveFile(p_launch, bat, SDL_strlen(bat));
#else
    SDL_snprintf(p_launch, sizeof(p_launch), "%s/oyna.sh", stage);
    const char *sh =
        "#!/usr/bin/env sh\nset -eu\n"
        "DIR=\"$(CDPATH= cd -- \"$(dirname -- \"$0\")\" && pwd)\"\n"
        "if [ ! -x \"$DIR/mathot-player\" ]; then\n"
        "  echo \"Hata: mathot-player eksik.\" >&2\n  exit 2\nfi\n"
        "if [ ! -d \"$DIR/editor-data\" ] || "
        "[ ! -f \"$DIR/project/project.mtproj\" ]; then\n"
        "  echo \"Hata: editor-data veya project.mtproj eksik.\" >&2\n"
        "  exit 3\nfi\n"
        "cd \"$DIR\"\n"
        "exec ./mathot-player --project \"$DIR/project\" \"$@\"\n";
    ok = SDL_SaveFile(p_launch, sh, SDL_strlen(sh));
    if (ok)
      (void)chmod(p_launch, 0755);
#endif
  }

  if (!ok) {
    remove_tree(stage);
    studio_status(s, "Packaging failed. Existing output preserved.");
    return false;
  }

  const bool had_old = SDL_GetPathInfo(target, NULL);
  if (had_old) {
    remove_tree(bak);
    if (!SDL_RenamePath(target, bak)) {
      remove_tree(stage);
      studio_status(s, "Packaging failed: could not update target folder.");
      return false;
    }
  }
  if (!SDL_RenamePath(stage, target)) {
    remove_tree(stage);
    if (had_old)
      (void)SDL_RenamePath(bak, target);
    studio_status(s, "Packaging failed. Existing output preserved.");
    return false;
  }
  if (had_old)
    remove_tree(bak);
  studio_status(s, "Standalone game package created.");
  return true;
}

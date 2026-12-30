#include "staging.h"
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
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

static void anim_clip_free(StudioAnimClip *clip) {
  if (!clip)
    return;
  SDL_free(clip->frames);
  SDL_free(clip->sources);
  SDL_memset(clip, 0, sizeof(*clip));
}

static bool anim_clip_reserve(StudioAnimClip *clip, size_t needed) {
  if (!clip)
    return false;
  if (needed <= clip->capacity)
    return true;
  if (needed > INT_MAX || needed > SIZE_MAX / sizeof(StudioAnimFrameSource) ||
      needed > SIZE_MAX / sizeof(MtAnimFrame))
    return false;
  size_t next = clip->capacity ? clip->capacity : 8;
  while (next < needed) {
    if (next > SIZE_MAX / 2) {
      next = needed;
      break;
    }
    next *= 2;
  }
  if (next > INT_MAX || next > SIZE_MAX / sizeof(StudioAnimFrameSource) ||
      next > SIZE_MAX / sizeof(MtAnimFrame))
    next = needed;
  MtAnimFrame *nf =
      (MtAnimFrame *)SDL_realloc(clip->frames, next * sizeof(MtAnimFrame));
  if (!nf)
    return false;
  clip->frames = nf;
  StudioAnimFrameSource *ns = (StudioAnimFrameSource *)SDL_realloc(
      clip->sources, next * sizeof(StudioAnimFrameSource));
  if (!ns)
    return false;
  clip->sources = ns;
  SDL_memset(clip->frames + clip->capacity, 0,
             (next - clip->capacity) * sizeof(MtAnimFrame));
  SDL_memset(clip->sources + clip->capacity, 0,
             (next - clip->capacity) * sizeof(StudioAnimFrameSource));
  clip->capacity = next;
  return true;
}

static bool anim_bank_reserve(StudioAnimBank *bank, int needed) {
  if (!bank || needed < 0)
    return false;
  if (needed <= bank->capacity)
    return true;
  size_t next = bank->capacity > 0 ? (size_t)bank->capacity : 8;
  while (next < (size_t)needed) {
    if (next > (size_t)INT_MAX / 2) {
      next = (size_t)needed;
      break;
    }
    next *= 2;
  }
  if (next > (size_t)INT_MAX || next > SIZE_MAX / sizeof(StudioAnimClip))
    next = (size_t)needed;
  if (next > SIZE_MAX / sizeof(StudioAnimClip))
    return false;
  StudioAnimClip *nc =
      (StudioAnimClip *)SDL_realloc(bank->clips, next * sizeof(StudioAnimClip));
  if (!nc)
    return false;
  SDL_memset(nc + bank->capacity, 0,
             (next - (size_t)bank->capacity) * sizeof(StudioAnimClip));
  bank->clips = nc;
  bank->capacity = (int)next;
  return true;
}

void studio_anim_bank_free(StudioAnimBank *bank) {
  if (!bank)
    return;
  for (int i = 0; i < bank->count; ++i)
    anim_clip_free(&bank->clips[i]);
  SDL_free(bank->clips);
  SDL_memset(bank, 0, sizeof(*bank));
}

void studio_anim_bank_clear(StudioAnimBank *bank) {
  studio_anim_bank_free(bank);
}

bool studio_anim_bank_copy(StudioAnimBank *dst, const StudioAnimBank *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  StudioAnimBank tmp = {0};
  if (src->count > 0) {
    if (!anim_bank_reserve(&tmp, src->count))
      return false;
    for (int i = 0; i < src->count; ++i) {
      const StudioAnimClip *sc = &src->clips[i];
      StudioAnimClip *dc = &tmp.clips[i];
      dc->node_id = sc->node_id;
      dc->mode = sc->mode;
      if (sc->count > 0) {
        if (!anim_clip_reserve(dc, sc->count)) {
          tmp.count = i + 1;
          studio_anim_bank_free(&tmp);
          return false;
        }
        SDL_memcpy(dc->frames, sc->frames, sc->count * sizeof(MtAnimFrame));
        SDL_memcpy(dc->sources, sc->sources,
                   sc->count * sizeof(StudioAnimFrameSource));
        dc->count = sc->count;
      }
      tmp.count = i + 1;
    }
  }
  studio_anim_bank_free(dst);
  *dst = tmp;
  return true;
}

void studio_anim_bank_move(StudioAnimBank *dst, StudioAnimBank *src) {
  if (!dst || !src || dst == src)
    return;
  studio_anim_bank_free(dst);
  *dst = *src;
  SDL_memset(src, 0, sizeof(*src));
}

StudioAnimClip *studio_anim_bank_find(StudioAnimBank *bank, uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count; ++i)
    if (bank->clips[i].node_id == node_id)
      return &bank->clips[i];
  return NULL;
}

const StudioAnimClip *studio_anim_bank_find_const(const StudioAnimBank *bank,
                                                  uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count; ++i)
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
  if (bank->count < 0 || bank->count == INT_MAX ||
      !anim_bank_reserve(bank, bank->count + 1))
    return NULL;
  StudioAnimClip *clip = &bank->clips[bank->count++];
  SDL_memset(clip, 0, sizeof(*clip));
  clip->node_id = node_id;
  clip->mode = MT_ANIM_ONCE;
  return clip;
}

bool studio_anim_clip_add_png(StudioAnimClip *clip, const char *png_path,
                              uint64_t duration_ns) {
  if (!clip || clip->node_id == 0 || duration_ns == 0 ||
      !studio_anim_path_valid(png_path) ||
      !anim_clip_reserve(clip, clip->count + 1))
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
  if (!clip || clip->node_id == 0 || duration_ns == 0 ||
      !studio_anim_atlas_path_valid(atlas_path) ||
      !studio_anim_frame_id_valid(frame_id) ||
      !anim_clip_reserve(clip, clip->count + 1))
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
      !parse_u64_strict(line + 6, (uint64_t)INT_MAX, &clips_n))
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
        !parse_u64_strict(p3, (uint64_t)INT_MAX, &fcount) ||
        studio_anim_bank_find(out_bank, node_id) != NULL)
      return false;
    StudioAnimClip *sc = studio_anim_bank_get_or_add(out_bank, node_id);
    if (!sc || (fcount > 0 && !anim_clip_reserve(sc, (size_t)fcount)))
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
      studio_anim_bank_free(next_bank);
      SDL_free(next_bank);
      return -1;
    }
    *tl = next_tl;
    if (bank)
      studio_anim_bank_move(bank, next_bank);
    else
      studio_anim_bank_free(next_bank);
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

void studio_anim_runtime_free(Studio *s) {
  if (!s)
    return;
  SDL_free(s->anim_runtime);
  s->anim_runtime = NULL;
  s->anim_runtime_count = 0;
  s->anim_runtime_capacity = 0;
  s->anim_min_node_id = UINT64_MAX;
  s->anim_max_node_id = 0;
}

void studio_anim_runtime_start(Studio *s) {
  if (!s)
    return;
  s->anim_runtime_count = 0;
  s->anim_min_node_id = UINT64_MAX;
  s->anim_max_node_id = 0;
  if (s->anim_bank.count > s->anim_runtime_capacity) {
    if ((size_t)s->anim_bank.count > SIZE_MAX / sizeof(StudioAnimRuntime))
      return;
    StudioAnimRuntime *nr = (StudioAnimRuntime *)SDL_realloc(
        s->anim_runtime,
        (size_t)s->anim_bank.count * sizeof(StudioAnimRuntime));
    if (!nr)
      return;
    s->anim_runtime = nr;
    s->anim_runtime_capacity = s->anim_bank.count;
  }
  for (int i = 0; i < s->anim_bank.count; ++i) {
    const StudioAnimClip *clip = &s->anim_bank.clips[i];
    if (clip->node_id == 0 || clip->count == 0)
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
        out->uv_min = (MtVec2){0.0f, 0.0f};
        out->uv_max = (MtVec2){1.0f, 1.0f};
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
        out->uv_min = af->uv_min;
        out->uv_max = af->uv_max;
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
    out->uv_min = (MtVec2){0.0f, 0.0f};
    out->uv_max = (MtVec2){1.0f, 1.0f};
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

uint64_t studio_rules_checksum(const char *data, size_t len) {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    h ^= (uint64_t)(unsigned char)data[i];
    h *= 1099511628211ULL;
  }
  return h;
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
  char buf[9216];
  const size_t got = fread(buf, 1, sizeof(buf) - 1, fp);
  const bool complete = feof(fp) && !ferror(fp);
  if (fclose(fp) != 0 || !complete || memchr(buf, 0, got))
    return -1;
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
  if (studio_rules_checksum(body, body_len) != (uint64_t)expected_sum)
    return -1;
  StudioRule next[STUDIO_RULES_MAX] = {0};
  int count = 0;
  const char *p = body;
  while (*p) {
    const char *end = SDL_strchr(p, '\n');
    if (!end || count >= cap || count >= STUDIO_RULES_MAX)
      return -1;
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

static MtEditorNode *sim_find_node_by_id(MtEditorScene *scene, uint64_t id) {
  if (!scene || !id)
    return NULL;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

/* Toplama kuralı bu çalıştırmada hedefi kaldırdıysa nesne etkileşime girmez. */
static bool rule_target_removed(const Studio *s, uint64_t id) {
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

static bool parse_poly_line_delim(char *body, char delim,
                                  unsigned long long *out_nid, int *out_count,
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

static bool collider_basic_valid(const StudioCollider *c) {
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

static bool prefab_physics_valid(const StudioCollider *c) {
  if (!collider_basic_valid(c))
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
      if (!collider_basic_valid(&col))
        goto done;
      tmp.physics = col;
      tmp.has_physics = col.shape != STUDIO_COLLIDER_NONE;
      waiting_poly = col.shape == STUDIO_COLLIDER_POLYGON;
    } else if (strncmp(line, "poly=", 5) == 0) {
      if (!waiting_poly)
        goto done;
      int pcount = 0;
      MtVec2 pverts[STUDIO_COLLIDER_MAX_VERTS] = {0};
      if (!parse_poly_line_delim(line + 5, ' ', NULL, &pcount, pverts))
        goto done;
      tmp.physics.poly_count = pcount;
      SDL_memcpy(tmp.physics.poly_verts, pverts, sizeof(pverts));
      if (!prefab_physics_valid(&tmp.physics))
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

static bool switch_runtime_scene(Studio *s, const char *payload) {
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
  if (!s->runtime_scene_switched && s->before_scene_switch)
    s->before_scene_switch(s);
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
  studio_game_ui_clear(&s->game_ui);
  if (studio_game_ui_load(&s->game_ui, target) < 0)
    studio_game_ui_clear(&s->game_ui);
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
  if (studio_tiles_load(&s->tiles, target) == -1)
    SDL_memset(&s->tiles, 0, sizeof(s->tiles));
  studio_tiles_sync(s);
  if (studio_rules_load(s->studio_rules, STUDIO_RULES_MAX, target,
                        &s->studio_rule_count) == -1)
    s->studio_rule_count = 0;
  for (int k = 0; k < s->studio_rule_count; ++k) {
    s->studio_rules[k].elapsed_ns = 0;
    s->studio_rules[k].contact_latch = false;
    s->studio_rules[k].consumed = false;
  }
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
  return 0;
}

bool studio_var_set(Studio *s, const char *name, int64_t value) {
  if (!s || !name || !name[0])
    return false;
  for (int i = 0; i < s->rule_vars.count; ++i) {
    if (SDL_strcmp(s->rule_vars.items[i].name, name) == 0) {
      s->rule_vars.items[i].value = value;
      return true;
    }
  }
  if (s->rule_vars.count >= STUDIO_VARS_MAX)
    return false;
  StudioVar *v = &s->rule_vars.items[s->rule_vars.count++];
  SDL_strlcpy(v->name, name, sizeof v->name);
  v->value = value;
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
    s->rule_break_hit = 0;
    if (collect_count)
      *collect_count = 0;
    studio_anim_runtime_reset(s);
    studio_timeline_runtime_start(s);
    return false;
  }
  if (switch_runtime_scene(s, target)) {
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
    if (r->trigger < SR_TRIG_INPUT || r->trigger > SR_TRIG_TIMER ||
        r->effect < SR_ACT_MOVE || r->effect > SR_ACT_FSM_TRIGGER)
      continue;
    if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE) {
      MtEditorNode *src =
          sim_find_node_by_id(&s->app.preview.runtime, r->source_id);
      if (src && (dx != 0 || dy != 0) && !rule_target_removed(s, src->id)) {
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
      if (r->effect == SR_ACT_COLLECT && r->consumed)
        continue;
      const bool touching = studio_physics_nodes_overlap(s, src, dst);
      if (touching && !r->contact_latch) {
        r->contact_latch = true;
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
        } else if (r->effect == SR_ACT_ADD_SCORE) {
          const int64_t prev = s->app.preview_score;
          s->app.preview_score += 10;
          if (s->rule_trace_enabled) {
            char msg[64];
            SDL_snprintf(msg, sizeof(msg), "#%d score:%lld->%lld", i + 1,
                         (long long)prev, (long long)s->app.preview_score);
            push_rule_trace(s, i + 1, msg);
          }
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
          const int64_t prev = s->app.preview_score;
          s->app.preview_score += 10;
          if (s->rule_trace_enabled) {
            char msg[64];
            SDL_snprintf(msg, sizeof(msg), "#%d score:%lld->%lld", i + 1,
                         (long long)prev, (long long)s->app.preview_score);
            push_rule_trace(s, i + 1, msg);
          }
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
        }
        if (fired_timer && s->rule_trace_enabled && r->breakpoint) {
          s->rule_break_hit = i + 1;
          s->live_debugger.paused = true;
          char bmsg[32];
          SDL_snprintf(bmsg, sizeof bmsg, "#%d BREAK", i + 1);
          push_rule_trace(s, i + 1, bmsg);
        }
      }
    }
  }
  for (int k = 0; k < collect_count; ++k) {
    const int idx = collect[k];
    StudioRule *r = &s->studio_rules[idx];
    r->consumed = true;
    MtEditorNode *dst =
        sim_find_node_by_id(&s->app.preview.runtime, r->target_id);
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

static uint64_t phys_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

bool studio_collider_equal(const StudioCollider *a, const StudioCollider *b) {
  if (!a || !b)
    return a == b;
  if (a->node_id != b->node_id || a->shape != b->shape ||
      a->body_type != b->body_type || a->is_trigger != b->is_trigger ||
      a->offset.x != b->offset.x || a->offset.y != b->offset.y ||
      a->size.x != b->size.x || a->size.y != b->size.y ||
      a->radius != b->radius || a->gravity_scale != b->gravity_scale ||
      a->friction != b->friction || a->restitution != b->restitution ||
      a->layer != b->layer || a->mask != b->mask ||
      a->char_mode != b->char_mode || a->move_speed != b->move_speed ||
      a->ccd != b->ccd)
    return false;
  if (a->shape == STUDIO_COLLIDER_POLYGON) {
    if (a->poly_count != b->poly_count)
      return false;
    for (int i = 0; i < a->poly_count; ++i) {
      if (a->poly_verts[i].x != b->poly_verts[i].x ||
          a->poly_verts[i].y != b->poly_verts[i].y)
        return false;
    }
  }
  return true;
}

uint64_t studio_physics_bank_hash(const StudioPhysicsBank *bank, uint64_t h) {
  const int count = bank ? bank->count : 0;
  h = phys_fnv(h, &count, sizeof(count));
  if (!bank)
    return h;
  for (int i = 0; i < bank->count; ++i) {
    const StudioCollider *c = &bank->items[i];
    h = phys_fnv(h, &c->node_id, sizeof(c->node_id));
    h = phys_fnv(h, &c->shape, sizeof(c->shape));
    h = phys_fnv(h, &c->body_type, sizeof(c->body_type));
    h = phys_fnv(h, &c->is_trigger, sizeof(c->is_trigger));
    h = phys_fnv(h, &c->offset, sizeof(c->offset));
    h = phys_fnv(h, &c->size, sizeof(c->size));
    h = phys_fnv(h, &c->radius, sizeof(c->radius));
    h = phys_fnv(h, &c->gravity_scale, sizeof(c->gravity_scale));
    h = phys_fnv(h, &c->friction, sizeof(c->friction));
    h = phys_fnv(h, &c->restitution, sizeof(c->restitution));
    h = phys_fnv(h, &c->layer, sizeof(c->layer));
    h = phys_fnv(h, &c->mask, sizeof(c->mask));
    h = phys_fnv(h, &c->char_mode, sizeof(c->char_mode));
    h = phys_fnv(h, &c->move_speed, sizeof(c->move_speed));
    h = phys_fnv(h, &c->ccd, sizeof(c->ccd));
    if (c->shape == STUDIO_COLLIDER_POLYGON) {
      h = phys_fnv(h, &c->poly_count, sizeof(c->poly_count));
      for (int k = 0; k < c->poly_count && k < STUDIO_COLLIDER_MAX_VERTS; ++k)
        h = phys_fnv(h, &c->poly_verts[k], sizeof(c->poly_verts[k]));
    }
  }
  return h;
}

StudioCollider studio_physics_collider_defaults(uint64_t node_id,
                                                MtVec2 scale) {
  const float sx = fmaxf(0.1f, fabsf(scale.x));
  const float sy = fmaxf(0.1f, fabsf(scale.y));
  const float hx = sx * 0.5f;
  const float hy = sy * 0.5f;
  return (StudioCollider){
      .node_id = node_id,
      .shape = STUDIO_COLLIDER_BOX,
      .body_type = STUDIO_BODY_STATIC,
      .is_trigger = false,
      .offset = {0.0f, 0.0f},
      .size = {sx, sy},
      .radius = fmaxf(0.1f, fminf(sx, sy) * 0.5f),
      .gravity_scale = 1.0f,
      .friction = 0.2f,
      .restitution = 0.0f,
      .layer = 1U,
      .mask = 0xFFFFU,
      .char_mode = STUDIO_CHAR_NONE,
      .move_speed = 5.5f,
      .ccd = false,
      .poly_count = 4,
      .poly_verts = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}},
  };
}

void studio_physics_bank_clear(StudioPhysicsBank *bank) {
  if (!bank)
    return;
  bank->count = 0;
}

void studio_physics_bank_free(StudioPhysicsBank *bank) {
  if (!bank)
    return;
  SDL_free(bank->items);
  bank->items = NULL;
  bank->count = 0;
  bank->capacity = 0;
}

static bool physics_bank_reserve(StudioPhysicsBank *bank, int need) {
  if (!bank || need < 0)
    return false;
  if (need <= bank->capacity)
    return true;
  int cap = bank->capacity > 0 ? bank->capacity : 8;
  while (cap < need) {
    if (cap > INT_MAX / 2) {
      cap = need;
      break;
    }
    cap *= 2;
  }
  StudioCollider *next =
      SDL_realloc(bank->items, (size_t)cap * sizeof(StudioCollider));
  if (!next)
    return false;
  bank->items = next;
  bank->capacity = cap;
  return true;
}

bool studio_physics_bank_copy(StudioPhysicsBank *dst,
                              const StudioPhysicsBank *src) {
  if (!dst)
    return false;
  if (!src || src->count <= 0) {
    dst->count = 0;
    return true;
  }
  if (!physics_bank_reserve(dst, src->count))
    return false;
  SDL_memcpy(dst->items, src->items,
             (size_t)src->count * sizeof(StudioCollider));
  dst->count = src->count;
  return true;
}

void studio_physics_bank_move(StudioPhysicsBank *dst, StudioPhysicsBank *src) {
  if (!dst || !src || dst == src)
    return;
  studio_physics_bank_free(dst);
  *dst = *src;
  *src = (StudioPhysicsBank){0};
}

StudioCollider *studio_physics_bank_find(StudioPhysicsBank *bank,
                                         uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  }
  return NULL;
}

const StudioCollider *
studio_physics_bank_find_const(const StudioPhysicsBank *bank,
                               uint64_t node_id) {
  if (!bank || node_id == 0)
    return NULL;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  }
  return NULL;
}

StudioCollider *studio_physics_bank_get_or_add(StudioPhysicsBank *bank,
                                               uint64_t node_id, MtVec2 scale) {
  if (!bank || node_id == 0)
    return NULL;
  StudioCollider *existing = studio_physics_bank_find(bank, node_id);
  if (existing)
    return existing;
  if (!physics_bank_reserve(bank, bank->count + 1))
    return NULL;
  StudioCollider *out = &bank->items[bank->count++];
  *out = studio_physics_collider_defaults(node_id, scale);
  return out;
}

bool studio_physics_bank_remove(StudioPhysicsBank *bank, uint64_t node_id) {
  if (!bank || node_id == 0)
    return false;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id) {
      if (i + 1 < bank->count)
        SDL_memmove(&bank->items[i], &bank->items[i + 1],
                    (size_t)(bank->count - i - 1) * sizeof(StudioCollider));
      --bank->count;
      return true;
    }
  }
  return false;
}

static bool collider_valid(const StudioCollider *c) {
  if (!c || c->node_id == 0)
    return false;
  return prefab_physics_valid(c);
}

int studio_physics_bank_load(StudioPhysicsBank *bank, const char *scene_path) {
  if (!bank || !scene_path || !scene_path[0])
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.physics", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "r");
  if (!fp)
    return errno == ENOENT ? 0 : -1;

  char line[512];
  if (!fgets(line, sizeof(line), fp) ||
      SDL_strncmp(line, "mathot-physics-v1", 17) != 0 ||
      (line[17] != '\n' && line[17] != '\r' && line[17] != '\0')) {
    fclose(fp);
    return -1;
  }

  StudioPhysicsBank tmp = {0};
  int pending_poly_idx = -1;
  bool ok = true;
  while (ok && fgets(line, sizeof(line), fp)) {
    char *nl = line + SDL_strlen(line);
    while (nl > line && (nl[-1] == '\n' || nl[-1] == '\r'))
      *--nl = '\0';
    if (!line[0])
      continue;
    if (SDL_strncmp(line, "collider|", 9) == 0) {
      if (pending_poly_idx >= 0) {
        ok = false;
        break;
      }
      unsigned long long nid = 0;
      int shape = 0, body = 0, trig = 0, char_mode = 0, ccd_i = 0;
      float ox = 0.0f, oy = 0.0f, sx = 1.0f, sy = 1.0f, rad = 0.5f;
      float grav = 1.0f, fric = 0.2f, rest = 0.0f, move_speed = 5.5f;
      unsigned int layer = 1U, mask = 0xFFFFU;
      const int parsed = sscanf(
          line + 9, "%llu|%d|%d|%d|%f|%f|%f|%f|%f|%f|%f|%f|%u|%u|%d|%d|%f",
          &nid, &shape, &body, &trig, &ox, &oy, &sx, &sy, &rad, &grav, &fric,
          &rest, &layer, &mask, &char_mode, &ccd_i, &move_speed);
      if ((parsed != 14 && parsed != 17) ||
          (parsed == 17 && ccd_i != 0 && ccd_i != 1)) {
        ok = false;
        break;
      }
      StudioCollider item = {
          .node_id = (uint64_t)nid,
          .shape = (StudioColliderShape)shape,
          .body_type = (StudioBodyType)body,
          .is_trigger = trig != 0,
          .offset = {ox, oy},
          .size = {sx, sy},
          .radius = rad,
          .gravity_scale = grav,
          .friction = fric,
          .restitution = rest,
          .layer = (uint32_t)layer,
          .mask = (uint32_t)mask,
          .char_mode =
              parsed == 17 ? (StudioCharMode)char_mode : STUDIO_CHAR_NONE,
          .move_speed = parsed == 17 ? move_speed : 5.5f,
          .ccd = parsed == 17 && ccd_i != 0,
      };
      if (item.node_id == 0 || !collider_basic_valid(&item)) {
        ok = false;
        break;
      }
      if (item.shape == STUDIO_COLLIDER_NONE)
        continue;
      StudioCollider *existing = studio_physics_bank_find(&tmp, item.node_id);
      if (existing) {
        *existing = item;
        if (item.shape == STUDIO_COLLIDER_POLYGON)
          pending_poly_idx = (int)(existing - tmp.items);
      } else {
        if (!physics_bank_reserve(&tmp, tmp.count + 1)) {
          ok = false;
          break;
        }
        tmp.items[tmp.count] = item;
        if (item.shape == STUDIO_COLLIDER_POLYGON)
          pending_poly_idx = tmp.count;
        ++tmp.count;
      }
    } else if (SDL_strncmp(line, "poly|", 5) == 0) {
      if (pending_poly_idx < 0 || pending_poly_idx >= tmp.count) {
        ok = false;
        break;
      }
      unsigned long long nid = 0;
      int pcount = 0;
      MtVec2 pverts[STUDIO_COLLIDER_MAX_VERTS] = {0};
      if (!parse_poly_line_delim(line + 5, '|', &nid, &pcount, pverts) ||
          (uint64_t)nid != tmp.items[pending_poly_idx].node_id) {
        ok = false;
        break;
      }
      tmp.items[pending_poly_idx].poly_count = pcount;
      SDL_memcpy(tmp.items[pending_poly_idx].poly_verts, pverts,
                 sizeof(pverts));
      if (!collider_valid(&tmp.items[pending_poly_idx])) {
        ok = false;
        break;
      }
      pending_poly_idx = -1;
    } else {
      ok = false;
      break;
    }
  }
  fclose(fp);
  if (!ok || pending_poly_idx >= 0) {
    studio_physics_bank_free(&tmp);
    return -1;
  }
  studio_physics_bank_move(bank, &tmp);
  return 1;
}

static bool layers_match(const StudioCollider *a, const StudioCollider *b) {
  const uint32_t la = a ? a->layer : 1U;
  const uint32_t ma = a ? a->mask : 0xFFFFU;
  const uint32_t lb = b ? b->layer : 1U;
  const uint32_t mb = b ? b->mask : 0xFFFFU;
  return ((la & mb) != 0U) && ((lb & ma) != 0U);
}

static MtAabb2 collider_aabb(const MtEditorNode *n, const StudioCollider *c) {
  const MtVec2 pos = n->transform.translation;
  if (c && c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
    const float ox = pos.x + c->offset.x;
    const float oy = pos.y + c->offset.y;
    float min_x = ox + c->poly_verts[0].x;
    float max_x = min_x;
    float min_y = oy + c->poly_verts[0].y;
    float max_y = min_y;
    for (int i = 1; i < c->poly_count && i < STUDIO_COLLIDER_MAX_VERTS; ++i) {
      const float vx = ox + c->poly_verts[i].x;
      const float vy = oy + c->poly_verts[i].y;
      if (vx < min_x)
        min_x = vx;
      if (vx > max_x)
        max_x = vx;
      if (vy < min_y)
        min_y = vy;
      if (vy > max_y)
        max_y = vy;
    }
    return (MtAabb2){.min = {min_x, min_y}, .max = {max_x, max_y}};
  }
  if (c && c->shape == STUDIO_COLLIDER_BOX) {
    const MtVec2 ctr = {pos.x + c->offset.x, pos.y + c->offset.y};
    const MtVec2 half = {fmaxf(0.05f, c->size.x * 0.5f),
                         fmaxf(0.05f, c->size.y * 0.5f)};
    return (MtAabb2){.min = {ctr.x - half.x, ctr.y - half.y},
                     .max = {ctr.x + half.x, ctr.y + half.y}};
  }
  const MtVec2 half = {fabsf(n->transform.scale.x) * 0.5f,
                       fabsf(n->transform.scale.y) * 0.5f};
  return (MtAabb2){.min = {pos.x - half.x, pos.y - half.y},
                   .max = {pos.x + half.x, pos.y + half.y}};
}

static int collider_world_poly(const MtEditorNode *n, const StudioCollider *c,
                               MtVec2 out[STUDIO_COLLIDER_MAX_VERTS]) {
  if (c && c->shape == STUDIO_COLLIDER_POLYGON &&
      studio_polygon_is_convex(c->poly_verts, c->poly_count)) {
    const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                        n->transform.translation.y + c->offset.y};
    for (int i = 0; i < c->poly_count; ++i)
      out[i] = (MtVec2){ctr.x + c->poly_verts[i].x, ctr.y + c->poly_verts[i].y};
    return c->poly_count;
  }
  const MtAabb2 b = collider_aabb(n, c);
  out[0] = (MtVec2){b.min.x, b.min.y};
  out[1] = (MtVec2){b.max.x, b.min.y};
  out[2] = (MtVec2){b.max.x, b.max.y};
  out[3] = (MtVec2){b.min.x, b.max.y};
  return 4;
}

static MtVec2 poly_centroid(const MtVec2 *verts, int count) {
  float sx = 0.0f, sy = 0.0f;
  for (int i = 0; i < count; ++i) {
    sx += verts[i].x;
    sy += verts[i].y;
  }
  const float inv = count > 0 ? 1.0f / (float)count : 0.0f;
  return (MtVec2){sx * inv, sy * inv};
}

static void poly_project(const MtVec2 *verts, int count, MtVec2 axis,
                         float *out_min, float *out_max) {
  float mn = verts[0].x * axis.x + verts[0].y * axis.y;
  float mx = mn;
  for (int i = 1; i < count; ++i) {
    const float d = verts[i].x * axis.x + verts[i].y * axis.y;
    if (d < mn)
      mn = d;
    if (d > mx)
      mx = d;
  }
  *out_min = mn;
  *out_max = mx;
}

static bool sat_test_axis(const MtVec2 *a, int na, const MtVec2 *b, int nb,
                          MtVec2 axis, float *min_overlap, MtVec2 *best_axis) {
  float min_a = 0.0f, max_a = 0.0f, min_b = 0.0f, max_b = 0.0f;
  poly_project(a, na, axis, &min_a, &max_a);
  poly_project(b, nb, axis, &min_b, &max_b);
  const float overlap = fminf(max_a, max_b) - fmaxf(min_a, min_b);
  if (overlap < -1e-6f)
    return false;
  if (overlap < *min_overlap) {
    *min_overlap = overlap;
    *best_axis = axis;
  }
  return true;
}

static bool collide_poly_poly(const MtVec2 *a, int na, const MtVec2 *b, int nb,
                              MtHit2 *out) {
  float min_overlap = INFINITY;
  MtVec2 best = {0.0f, 1.0f};
  for (int s = 0; s < 2; ++s) {
    const MtVec2 *p = s == 0 ? a : b;
    const int n = s == 0 ? na : nb;
    for (int i = 0; i < n; ++i) {
      const MtVec2 p0 = p[i];
      const MtVec2 p1 = p[(i + 1) % n];
      const float ex = p1.x - p0.x;
      const float ey = p1.y - p0.y;
      const float len = hypotf(ex, ey);
      if (len <= 1e-6f)
        continue;
      const MtVec2 axis = {ey / len, -ex / len};
      if (!sat_test_axis(a, na, b, nb, axis, &min_overlap, &best))
        return false;
    }
  }
  const MtVec2 ca = poly_centroid(a, na);
  const MtVec2 cb = poly_centroid(b, nb);
  if ((ca.x - cb.x) * best.x + (ca.y - cb.y) * best.y < 0.0f) {
    best.x = -best.x;
    best.y = -best.y;
  }
  if (out) {
    *out = (MtHit2){.hit = true,
                    .touching = min_overlap <= 1e-6f,
                    .normal = best,
                    .depth = fmaxf(0.0f, min_overlap)};
  }
  return true;
}

static bool collide_poly_circle(const MtVec2 *poly, int n, MtCircle2 circ,
                                MtHit2 *out) {
  float min_overlap = INFINITY;
  MtVec2 best = {0.0f, 1.0f};
  for (int i = 0; i < n; ++i) {
    const MtVec2 p0 = poly[i];
    const MtVec2 p1 = poly[(i + 1) % n];
    const float ex = p1.x - p0.x;
    const float ey = p1.y - p0.y;
    const float len = hypotf(ex, ey);
    if (len <= 1e-6f)
      continue;
    const MtVec2 axis = {ey / len, -ex / len};
    float min_p = 0.0f, max_p = 0.0f;
    poly_project(poly, n, axis, &min_p, &max_p);
    const float cc = circ.center.x * axis.x + circ.center.y * axis.y;
    const float overlap =
        fminf(max_p, cc + circ.radius) - fmaxf(min_p, cc - circ.radius);
    if (overlap < -1e-6f)
      return false;
    if (overlap < min_overlap) {
      min_overlap = overlap;
      best = axis;
    }
  }
  int closest = 0;
  float best_d2 = INFINITY;
  for (int i = 0; i < n; ++i) {
    const float dx = circ.center.x - poly[i].x;
    const float dy = circ.center.y - poly[i].y;
    const float d2 = dx * dx + dy * dy;
    if (d2 < best_d2) {
      best_d2 = d2;
      closest = i;
    }
  }
  if (best_d2 > 1e-12f) {
    const float len = sqrtf(best_d2);
    const MtVec2 axis = {(circ.center.x - poly[closest].x) / len,
                         (circ.center.y - poly[closest].y) / len};
    float min_p = 0.0f, max_p = 0.0f;
    poly_project(poly, n, axis, &min_p, &max_p);
    const float cc = circ.center.x * axis.x + circ.center.y * axis.y;
    const float overlap =
        fminf(max_p, cc + circ.radius) - fmaxf(min_p, cc - circ.radius);
    if (overlap < -1e-6f)
      return false;
    if (overlap < min_overlap) {
      min_overlap = overlap;
      best = axis;
    }
  }
  const MtVec2 cp = poly_centroid(poly, n);
  if ((cp.x - circ.center.x) * best.x + (cp.y - circ.center.y) * best.y <
      0.0f) {
    best.x = -best.x;
    best.y = -best.y;
  }
  if (out) {
    *out = (MtHit2){.hit = true,
                    .touching = min_overlap <= 1e-6f,
                    .normal = best,
                    .depth = fmaxf(0.0f, min_overlap)};
  }
  return true;
}

static MtCircle2 collider_circle(const MtEditorNode *n,
                                 const StudioCollider *c) {
  const MtVec2 pos = n->transform.translation;
  return (MtCircle2){
      .center = {pos.x + c->offset.x, pos.y + c->offset.y},
      .radius = fmaxf(0.05f, c->radius),
  };
}

static bool collide_pair(const MtEditorNode *na, const StudioCollider *ca,
                         const MtEditorNode *nb, const StudioCollider *cb,
                         MtHit2 *out) {
  const bool a_circ = ca && ca->shape == STUDIO_COLLIDER_CIRCLE;
  const bool b_circ = cb && cb->shape == STUDIO_COLLIDER_CIRCLE;
  const bool a_poly = ca && ca->shape == STUDIO_COLLIDER_POLYGON;
  const bool b_poly = cb && cb->shape == STUDIO_COLLIDER_POLYGON;
  MtHit2 hit = {0};
  if (a_circ && b_circ) {
    if (mt_collide_circle2(collider_circle(na, ca), collider_circle(nb, cb),
                           &hit) != MT_SUCCESS)
      return false;
  } else if (a_poly || b_poly) {
    if (a_poly && b_circ) {
      MtVec2 pa[STUDIO_COLLIDER_MAX_VERTS];
      const int np = collider_world_poly(na, ca, pa);
      if (!collide_poly_circle(pa, np, collider_circle(nb, cb), &hit))
        return false;
    } else if (b_poly && a_circ) {
      MtVec2 pb[STUDIO_COLLIDER_MAX_VERTS];
      const int np = collider_world_poly(nb, cb, pb);
      if (!collide_poly_circle(pb, np, collider_circle(na, ca), &hit))
        return false;
      hit.normal.x = -hit.normal.x;
      hit.normal.y = -hit.normal.y;
    } else {
      MtVec2 pa[STUDIO_COLLIDER_MAX_VERTS];
      MtVec2 pb[STUDIO_COLLIDER_MAX_VERTS];
      const int na_cnt = collider_world_poly(na, ca, pa);
      const int nb_cnt = collider_world_poly(nb, cb, pb);
      if (!collide_poly_poly(pa, na_cnt, pb, nb_cnt, &hit))
        return false;
    }
  } else if (!a_circ && !b_circ) {
    if (mt_collide_aabb2(collider_aabb(na, ca), collider_aabb(nb, cb), &hit) !=
        MT_SUCCESS)
      return false;
  } else if (!a_circ && b_circ) {
    if (mt_collide_aabb2_circle2(collider_aabb(na, ca), collider_circle(nb, cb),
                                 &hit) != MT_SUCCESS)
      return false;
  } else {
    if (mt_collide_aabb2_circle2(collider_aabb(nb, cb), collider_circle(na, ca),
                                 &hit) != MT_SUCCESS)
      return false;
    hit.normal.x = -hit.normal.x;
    hit.normal.y = -hit.normal.y;
  }
  if (out)
    *out = hit;
  return hit.hit;
}

bool studio_physics_nodes_overlap(const Studio *s, const MtEditorNode *a,
                                  const MtEditorNode *b) {
  if (!s || !a || !b)
    return false;
  if (rule_target_removed(s, a->id) || rule_target_removed(s, b->id))
    return false;
  const StudioCollider *ca =
      studio_physics_bank_find_const(&s->physics_bank, a->id);
  const StudioCollider *cb =
      studio_physics_bank_find_const(&s->physics_bank, b->id);
  if (ca && ca->shape == STUDIO_COLLIDER_NONE)
    ca = NULL;
  if (cb && cb->shape == STUDIO_COLLIDER_NONE)
    cb = NULL;
  if ((ca || cb) && !layers_match(ca, cb))
    return false;
  return collide_pair(a, ca, b, cb, NULL);
}

void studio_physics_runtime_free(Studio *s) {
  if (!s)
    return;
  SDL_free(s->physics_runtime);
  s->physics_runtime = NULL;
  s->physics_runtime_count = 0;
  s->physics_runtime_capacity = 0;
}

void studio_physics_runtime_stop(Studio *s) {
  if (!s)
    return;
  s->physics_runtime_count = 0;
  s->debug_contact_count = 0;
}

void studio_physics_runtime_start(Studio *s) {
  if (!s)
    return;
  s->physics_runtime_count = 0;
  s->debug_contact_count = 0;
  const int n = s->physics_bank.count;
  if (n <= 0)
    return;
  if (n > s->physics_runtime_capacity) {
    StudioPhysicsRuntime *next = SDL_realloc(
        s->physics_runtime, (size_t)n * sizeof(StudioPhysicsRuntime));
    if (!next)
      return;
    s->physics_runtime = next;
    s->physics_runtime_capacity = n;
  }
  for (int i = 0; i < n; ++i) {
    s->physics_runtime[i] = (StudioPhysicsRuntime){
        .node_id = s->physics_bank.items[i].node_id,
        .velocity = {0.0f, 0.0f},
        .grounded = false,
        .hit_last_step = false,
    };
  }
  s->physics_runtime_count = n;
}

static StudioPhysicsRuntime *physics_rt_find(Studio *s, uint64_t node_id) {
  for (int i = 0; i < s->physics_runtime_count; ++i) {
    if (s->physics_runtime[i].node_id == node_id)
      return &s->physics_runtime[i];
  }
  return NULL;
}

static void record_debug_contact(Studio *s, MtVec2 point, MtVec2 normal,
                                 bool is_trigger) {
  if (!s || s->debug_contact_count >= STUDIO_DEBUG_CONTACTS_MAX)
    return;
  s->debug_contacts[s->debug_contact_count++] = (StudioPhysicsContact){
      .point = point,
      .normal = normal,
      .is_trigger = is_trigger,
  };
}

static MtVec2 collider_center(const MtEditorNode *n, const StudioCollider *c) {
  if (!c)
    return n->transform.translation;
  return (MtVec2){n->transform.translation.x + c->offset.x,
                  n->transform.translation.y + c->offset.y};
}

static MtVec2 collider_contact_point(const MtEditorNode *na,
                                     const StudioCollider *ca,
                                     MtVec2 target_center, MtVec2 normal) {
  if (ca && ca->shape == STUDIO_COLLIDER_CIRCLE) {
    const MtVec2 ctr = collider_center(na, ca);
    const float r = fmaxf(0.05f, ca->radius);
    return (MtVec2){ctr.x - normal.x * r, ctr.y - normal.y * r};
  }
  const MtAabb2 b = collider_aabb(na, ca);
  return (MtVec2){SDL_clamp(target_center.x, b.min.x, b.max.x),
                  SDL_clamp(target_center.y, b.min.y, b.max.y)};
}

static void resolve_tilemap_body(Studio *s, const MtEditorApp *a,
                                 MtEditorNode *n, const StudioCollider *c,
                                 StudioPhysicsRuntime *rt,
                                 StudioPhysMaterialKind s_mat_kind,
                                 bool apply_fric) {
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
    if (mt_tilemap_cell_bounds(map, coord, &cell) != MT_SUCCESS)
      continue;
    bool collided = false;
    if (c->shape == STUDIO_COLLIDER_CIRCLE) {
      if (mt_collide_aabb2_circle2(cell, collider_circle(n, c), &hit) ==
              MT_SUCCESS &&
          hit.hit) {
        hit.normal.x = -hit.normal.x;
        hit.normal.y = -hit.normal.y;
        collided = true;
      }
    } else if (c->shape == STUDIO_COLLIDER_POLYGON) {
      MtVec2 poly[STUDIO_COLLIDER_MAX_VERTS];
      const int np = collider_world_poly(n, c, poly);
      const MtVec2 cell_poly[4] = {{cell.min.x, cell.min.y},
                                   {cell.max.x, cell.min.y},
                                   {cell.max.x, cell.max.y},
                                   {cell.min.x, cell.max.y}};
      if (collide_poly_poly(poly, np, cell_poly, 4, &hit) && hit.hit)
        collided = true;
    } else {
      if (mt_collide_aabb2(collider_aabb(n, c), cell, &hit) == MT_SUCCESS &&
          hit.hit)
        collided = true;
    }
    if (!collided || hit.depth <= 0.0f)
      continue;
    n->transform.translation.x += hit.normal.x * hit.depth;
    n->transform.translation.y += hit.normal.y * hit.depth;
    rt->hit_last_step = true;
    const MtVec2 cell_ctr = {0.5f * (cell.min.x + cell.max.x),
                             0.5f * (cell.min.y + cell.max.y)};
    record_debug_contact(s, collider_contact_point(n, c, cell_ctr, hit.normal),
                         hit.normal, false);
    const float vn =
        rt->velocity.x * hit.normal.x + rt->velocity.y * hit.normal.y;
    if (vn < 0.0f) {
      const StudioPhysMaterial mat = studio_phys_material_preset(s_mat_kind);
      const float eff_rest =
          s_mat_kind != STUDIO_PMAT_DEFAULT ? mat.restitution : c->restitution;
      const float bounce = 1.0f + eff_rest;
      rt->velocity.x -= bounce * vn * hit.normal.x;
      rt->velocity.y -= bounce * vn * hit.normal.y;
    }
    if (hit.normal.y > 0.5f) {
      rt->grounded = true;
      if (apply_fric) {
        const StudioPhysMaterial mat = studio_phys_material_preset(s_mat_kind);
        const float eff_fric =
            s_mat_kind != STUDIO_PMAT_DEFAULT ? mat.friction : c->friction;
        rt->velocity.x *= fmaxf(0.0f, 1.0f - eff_fric * 0.25f);
      }
    }
  }
}

static void resolve_body_vs_statics(Studio *s, MtEditorScene *scene,
                                    int body_idx, MtEditorNode *n,
                                    const StudioCollider *c,
                                    StudioPhysicsRuntime *rt) {
  for (int j = 0; j < s->physics_bank.count; ++j) {
    if (j == body_idx)
      continue;
    const StudioCollider *cb = &s->physics_bank.items[j];
    if (cb->shape == STUDIO_COLLIDER_NONE || cb->is_trigger ||
        cb->body_type == STUDIO_BODY_DYNAMIC)
      continue;
    if (!layers_match(c, cb))
      continue;
    MtEditorNode *nb = sim_find_node_by_id(scene, cb->node_id);
    if (!nb || rule_target_removed(s, nb->id))
      continue;
    MtHit2 hit = {0};
    if (!collide_pair(n, c, nb, cb, &hit) || hit.depth <= 0.0f)
      continue;
    n->transform.translation.x += hit.normal.x * hit.depth;
    n->transform.translation.y += hit.normal.y * hit.depth;
    rt->hit_last_step = true;
    record_debug_contact(
        s, collider_contact_point(n, c, collider_center(nb, cb), hit.normal),
        hit.normal, false);
    const float rest = fmaxf(c->restitution, cb->restitution);
    const float vn =
        rt->velocity.x * hit.normal.x + rt->velocity.y * hit.normal.y;
    if (vn < 0.0f) {
      const float bounce = 1.0f + rest;
      rt->velocity.x -= bounce * vn * hit.normal.x;
      rt->velocity.y -= bounce * vn * hit.normal.y;
    }
    if (hit.normal.y > 0.5f)
      rt->grounded = true;
  }
}

void studio_physics_runtime_step(Studio *s, uint64_t step_ns) {
  if (!s || !s->app.playing || s->physics_bank.count <= 0)
    return;
  const float dt = (float)((double)step_ns * 1e-9);
  if (dt <= 0.0f)
    return;
  MtEditorScene *scene = &s->app.preview.runtime;
  s->debug_contact_count = 0;

  const bool jump_pressed = studio_input_map_pressed(&s->input_map, "Jump");
  const MtVec2 move_axis = studio_input_map_axis2d(
      &s->input_map, "MoveLeft", "MoveRight", "MoveDown", "MoveUp");
  const float move_len = hypotf(move_axis.x, move_axis.y);
  /* 1. Dinamik gövdeleri kontrolcü kipi, yerçekimi ve süpürmeli CCD alt
   * adımlarıyla ilerlet. */
  const StudioPhysMaterial mat = studio_phys_material_preset(s->phys_material);
  for (int i = 0; i < s->physics_bank.count; ++i) {
    const StudioCollider *c = &s->physics_bank.items[i];
    if (c->shape == STUDIO_COLLIDER_NONE || c->body_type != STUDIO_BODY_DYNAMIC)
      continue;
    MtEditorNode *n = sim_find_node_by_id(scene, c->node_id);
    StudioPhysicsRuntime *rt = physics_rt_find(s, c->node_id);
    if (!n || !rt || rule_target_removed(s, n->id))
      continue;
    const float eff_fric =
        s->phys_material != STUDIO_PMAT_DEFAULT ? mat.friction : c->friction;
    const float eff_speed = c->move_speed > 0.0f ? c->move_speed : 5.5f;
    if (c->char_mode == STUDIO_CHAR_TOPDOWN) {
      rt->coyote_timer = 0.0f;
      rt->jump_buffer_timer = 0.0f;
      rt->grounded = false;
      rt->hit_last_step = false;
      if (move_len > 0.01f) {
        rt->velocity.x = move_axis.x * eff_speed;
        rt->velocity.y = move_axis.y * eff_speed;
      } else {
        const float td_damp =
            fmaxf(0.0f, 1.0f - (0.35f + eff_fric) * 18.0f * dt);
        rt->velocity.x *= td_damp;
        rt->velocity.y *= td_damp;
      }
    } else {
      if (rt->grounded)
        rt->coyote_timer = 0.12f;
      else if (rt->coyote_timer > 0.0f)
        rt->coyote_timer = fmaxf(0.0f, rt->coyote_timer - dt);
      if (jump_pressed)
        rt->jump_buffer_timer = 0.12f;
      else if (rt->jump_buffer_timer > 0.0f)
        rt->jump_buffer_timer = fmaxf(0.0f, rt->jump_buffer_timer - dt);
      if (rt->jump_buffer_timer > 0.0f && rt->coyote_timer > 0.0f) {
        rt->velocity.y = 8.5f;
        rt->coyote_timer = 0.0f;
        rt->jump_buffer_timer = 0.0f;
        rt->grounded = false;
        (void)studio_play_spatial_cue(s, "Jump", n->transform.translation,
                                      true);
        if (s->particle_bank.emitter_count > 0)
          studio_particles_burst(&s->particle_bank, 0, 6);
      }
      rt->grounded = false;
      rt->hit_last_step = false;
      rt->velocity.y -= 9.8f * c->gravity_scale * dt;
      if (c->char_mode == STUDIO_CHAR_PLATFORMER) {
        if (fabsf(move_axis.x) > 0.01f) {
          rt->velocity.x = move_axis.x * eff_speed;
        } else {
          const float pf_k = SDL_clamp(0.45f + eff_fric * 0.55f, 0.45f, 1.0f);
          rt->velocity.x *= fmaxf(0.0f, 1.0f - pf_k * 20.0f * dt);
        }
      } else {
        const float damp = fmaxf(0.0f, 1.0f - eff_fric * 0.05f * dt);
        rt->velocity.x *= damp;
      }
    }
    float min_dim = 0.1f;
    if (c->shape == STUDIO_COLLIDER_CIRCLE) {
      min_dim = fmaxf(0.1f, c->radius * 2.0f);
    } else if (c->shape == STUDIO_COLLIDER_POLYGON) {
      const MtAabb2 ab = collider_aabb(n, c);
      min_dim = fmaxf(0.1f, fminf(ab.max.x - ab.min.x, ab.max.y - ab.min.y));
    } else {
      min_dim = fmaxf(0.1f, fminf(c->size.x, c->size.y));
    }
    const float step_dist = hypotf(rt->velocity.x * dt, rt->velocity.y * dt);
    int substeps = 1;
    if (c->ccd || step_dist > min_dim * 0.45f) {
      const int need = (int)ceilf(step_dist / fmaxf(0.05f, min_dim * 0.35f));
      substeps = SDL_clamp(need, 1, 8);
    }
    const float sdt = dt / (float)substeps;
    const bool apply_ground_fric =
        !(c->char_mode == STUDIO_CHAR_PLATFORMER &&
          fabsf(move_axis.x) > 0.01f) &&
        !(c->char_mode == STUDIO_CHAR_TOPDOWN && move_len > 0.01f);
    for (int st = 0; st < substeps; ++st) {
      n->transform.translation.x += rt->velocity.x * sdt;
      n->transform.translation.y += rt->velocity.y * sdt;
      if (!c->is_trigger) {
        resolve_tilemap_body(s, &s->app, n, c, rt, s->phys_material, false);
        if (substeps > 1 || c->ccd)
          resolve_body_vs_statics(s, scene, i, n, c, rt);
      }
    }
    if (rt->grounded && apply_ground_fric)
      rt->velocity.x *= fmaxf(0.0f, 1.0f - eff_fric * 0.25f);
  }

  /* 2. Katı collider çiftlerini deterministik sırada çöz. */
  for (int i = 0; i < s->physics_bank.count; ++i) {
    const StudioCollider *ca = &s->physics_bank.items[i];
    if (ca->shape == STUDIO_COLLIDER_NONE || ca->is_trigger)
      continue;
    MtEditorNode *na = sim_find_node_by_id(scene, ca->node_id);
    if (!na || rule_target_removed(s, na->id))
      continue;
    for (int j = i + 1; j < s->physics_bank.count; ++j) {
      const StudioCollider *cb = &s->physics_bank.items[j];
      if (cb->shape == STUDIO_COLLIDER_NONE || cb->is_trigger)
        continue;
      if (ca->body_type != STUDIO_BODY_DYNAMIC &&
          cb->body_type != STUDIO_BODY_DYNAMIC)
        continue;
      if (!layers_match(ca, cb))
        continue;
      MtEditorNode *nb = sim_find_node_by_id(scene, cb->node_id);
      if (!nb || rule_target_removed(s, nb->id))
        continue;
      MtHit2 hit = {0};
      if (!collide_pair(na, ca, nb, cb, &hit) || hit.depth <= 0.0f)
        continue;
      record_debug_contact(
          s,
          collider_contact_point(na, ca, collider_center(nb, cb), hit.normal),
          hit.normal, false);
      StudioPhysicsRuntime *ra = physics_rt_find(s, ca->node_id);
      StudioPhysicsRuntime *rb = physics_rt_find(s, cb->node_id);
      const bool a_dyn = ca->body_type == STUDIO_BODY_DYNAMIC && ra != NULL;
      const bool b_dyn = cb->body_type == STUDIO_BODY_DYNAMIC && rb != NULL;
      const float rest = fmaxf(ca->restitution, cb->restitution);
      const float fric = fmaxf(ca->friction, cb->friction);
      if (a_dyn && b_dyn) {
        const float half = hit.depth * 0.5f;
        na->transform.translation.x += hit.normal.x * half;
        na->transform.translation.y += hit.normal.y * half;
        nb->transform.translation.x -= hit.normal.x * half;
        nb->transform.translation.y -= hit.normal.y * half;
        ra->hit_last_step = true;
        rb->hit_last_step = true;
        const float rvx = ra->velocity.x - rb->velocity.x;
        const float rvy = ra->velocity.y - rb->velocity.y;
        const float vn = rvx * hit.normal.x + rvy * hit.normal.y;
        if (vn < 0.0f) {
          const float imp = -(1.0f + rest) * vn * 0.5f;
          ra->velocity.x += imp * hit.normal.x;
          ra->velocity.y += imp * hit.normal.y;
          rb->velocity.x -= imp * hit.normal.x;
          rb->velocity.y -= imp * hit.normal.y;
        }
        if (hit.normal.y > 0.5f)
          ra->grounded = true;
        if (hit.normal.y < -0.5f)
          rb->grounded = true;
      } else if (a_dyn) {
        na->transform.translation.x += hit.normal.x * hit.depth;
        na->transform.translation.y += hit.normal.y * hit.depth;
        ra->hit_last_step = true;
        const float vn =
            ra->velocity.x * hit.normal.x + ra->velocity.y * hit.normal.y;
        if (vn < 0.0f) {
          const float bounce = 1.0f + rest;
          ra->velocity.x -= bounce * vn * hit.normal.x;
          ra->velocity.y -= bounce * vn * hit.normal.y;
        }
        if (hit.normal.y > 0.5f) {
          ra->grounded = true;
          if (!(ca->char_mode == STUDIO_CHAR_PLATFORMER &&
                fabsf(move_axis.x) > 0.01f))
            ra->velocity.x *= fmaxf(0.0f, 1.0f - fric * 0.25f);
        }
      } else if (b_dyn) {
        nb->transform.translation.x -= hit.normal.x * hit.depth;
        nb->transform.translation.y -= hit.normal.y * hit.depth;
        rb->hit_last_step = true;
        const float nx = -hit.normal.x;
        const float ny = -hit.normal.y;
        const float vn = rb->velocity.x * nx + rb->velocity.y * ny;
        if (vn < 0.0f) {
          const float bounce = 1.0f + rest;
          rb->velocity.x -= bounce * vn * nx;
          rb->velocity.y -= bounce * vn * ny;
        }
        if (ny > 0.5f) {
          rb->grounded = true;
          if (!(cb->char_mode == STUDIO_CHAR_PLATFORMER &&
                fabsf(move_axis.x) > 0.01f))
            rb->velocity.x *= fmaxf(0.0f, 1.0f - fric * 0.25f);
        }
      }
    }
  }

  /* 3. Tetikleyici (trigger) örtüşmelerini canlı hata çizimi için kaydet. */
  for (int i = 0; i < s->physics_bank.count &&
                  s->debug_contact_count < STUDIO_DEBUG_CONTACTS_MAX;
       ++i) {
    const StudioCollider *ca = &s->physics_bank.items[i];
    if (ca->shape == STUDIO_COLLIDER_NONE)
      continue;
    MtEditorNode *na = sim_find_node_by_id(scene, ca->node_id);
    if (!na || rule_target_removed(s, na->id))
      continue;
    for (int j = i + 1; j < s->physics_bank.count &&
                        s->debug_contact_count < STUDIO_DEBUG_CONTACTS_MAX;
         ++j) {
      const StudioCollider *cb = &s->physics_bank.items[j];
      if (cb->shape == STUDIO_COLLIDER_NONE ||
          (!ca->is_trigger && !cb->is_trigger))
        continue;
      if (!layers_match(ca, cb))
        continue;
      MtEditorNode *nb = sim_find_node_by_id(scene, cb->node_id);
      if (!nb || rule_target_removed(s, nb->id))
        continue;
      MtHit2 hit = {0};
      if (!collide_pair(na, ca, nb, cb, &hit))
        continue;
      const MtVec2 ca_ctr = collider_center(na, ca);
      const MtVec2 cb_ctr = collider_center(nb, cb);
      const MtVec2 mid = {0.5f * (ca_ctr.x + cb_ctr.x),
                          0.5f * (ca_ctr.y + cb_ctr.y)};
      record_debug_contact(s, mid, hit.normal, true);
    }
  }
}

static void studio_step_engine_systems(Studio *s, uint64_t step_ns) {
  const float dt = (float)((double)step_ns * 1e-9);
  if (dt <= 0.0f)
    return;
  /* Stage 11: 2D audio bus fades & listener sync. */
  s->audio_mixer.listener_pos = s->app.camera.position;
  studio_audio_mixer_step(&s->audio_mixer, dt);

  /* Stage 12: 2D camera follow, bounds, shake & pixel-perfect sync. */
  if (s->camera2d.follow_node_id != 0 || s->camera2d.shake_trauma > 0.0001f ||
      s->camera2d.use_bounds) {
    MtVec2 target = s->camera2d.pos;
    bool has_target = false;
    if (s->camera2d.follow_node_id != 0) {
      const MtEditorNode *fn = sim_find_node_by_id(&s->app.preview.runtime,
                                                   s->camera2d.follow_node_id);
      if (fn) {
        target = fn->transform.translation;
        has_target = true;
      }
    }
    studio_camera2d_step(&s->camera2d, target, has_target, dt);
    s->app.camera.position =
        studio_camera2d_render_pos(&s->camera2d, s->app.camera.zoom);
  }

  /* Stage 14: 2D particle emitters (sync to bound node + step). */
  for (int i = 0; i < s->particle_bank.emitter_count; ++i) {
    StudioParticleEmitter *em = &s->particle_bank.emitters[i];
    if (em->node_id != 0) {
      const MtEditorNode *en =
          sim_find_node_by_id(&s->app.preview.runtime, em->node_id);
      if (en)
        em->pos = en->transform.translation;
    }
  }
  studio_particles_step(&s->particle_bank, dt);

  /* Stage 15: Timers -> FSM triggers + audio cue. */
  int prev_fired[32] = {0};
  const int tcount = s->timer_bank.count < 32 ? s->timer_bank.count : 32;
  for (int i = 0; i < tcount; ++i)
    prev_fired[i] = s->timer_bank.items[i].fired_count;
  if (studio_timers_step(&s->timer_bank, dt) > 0) {
    for (int i = 0; i < tcount; ++i) {
      if (s->timer_bank.items[i].fired_count > prev_fired[i]) {
        for (int f = 0; f < s->fsm_bank.count; ++f) {
          if (studio_fsm_trigger(&s->fsm_bank, s->fsm_bank.items[f].node_id,
                                 s->timer_bank.items[i].name)) {
            (void)studio_play_spatial_cue(s, s->timer_bank.items[i].name,
                                          s->app.camera.position, false);
          }
        }
      }
    }
  }

  /* Stage 10: Bind score widgets dynamically during Play. */
  for (int i = 0; i < s->game_ui.count; ++i) {
    StudioUiWidget *w = &s->game_ui.items[i];
    if (SDL_strcmp(w->action, "bind:score") == 0) {
      w->value = SDL_clamp((float)s->app.preview_score, 0.0f,
                           w->max_value > 0.0f ? w->max_value : 100.0f);
      SDL_snprintf(w->text, sizeof w->text, "%s %lld",
                   studio_game_ui_resolve_text(&s->game_ui, "@menu.score"),
                   (long long)s->app.preview_score);
    }
  }

  /* Stage 16: A* navigation agent step. */
  if (s->nav_active && s->nav_agent_id && s->nav_target_id) {
    MtEditorNode *agent =
        sim_find_node_by_id(&s->app.preview.runtime, s->nav_agent_id);
    const MtEditorNode *target =
        sim_find_node_by_id(&s->app.preview.runtime, s->nav_target_id);
    if (agent && target) {
      const int hw = MT_EDITOR_TILE_COLS / 2;
      const int hh = MT_EDITOR_TILE_ROWS / 2;
      if ((s->nav_step_counter++ % 12U) == 0U ||
          s->nav_last_col_rev != s->tile_col_rev) {
        uint8_t blocked[MT_EDITOR_TILE_CELLS];
        for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
          blocked[i] = (s->tiles.col[i] != 0 || s->app.tiles[i] == 2) ? 1U : 0U;
        const StudioGridCell start = {
            SDL_clamp((int)floorf(agent->transform.translation.x) + hw, 0,
                      MT_EDITOR_TILE_COLS - 1),
            SDL_clamp((int)floorf(agent->transform.translation.y) + hh, 0,
                      MT_EDITOR_TILE_ROWS - 1)};
        const StudioGridCell goal = {
            SDL_clamp((int)floorf(target->transform.translation.x) + hw, 0,
                      MT_EDITOR_TILE_COLS - 1),
            SDL_clamp((int)floorf(target->transform.translation.y) + hh, 0,
                      MT_EDITOR_TILE_ROWS - 1)};
        s->nav_path_len = studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS,
                                                 MT_EDITOR_TILE_ROWS, start,
                                                 goal, s->nav_path, 64);
        s->nav_last_col_rev = s->tile_col_rev;
      }
      if (s->nav_path_len > 1) {
        const MtVec2 wp = {(float)(s->nav_path[1].x - hw) + 0.5f,
                           (float)(s->nav_path[1].y - hh) + 0.5f};
        const float dx = wp.x - agent->transform.translation.x;
        const float dy = wp.y - agent->transform.translation.y;
        const float d = hypotf(dx, dy);
        if (d > 0.05f) {
          const float step = fminf(d, 2.2f * dt);
          agent->transform.translation.x += (dx / d) * step;
          agent->transform.translation.y += (dy / d) * step;
        }
      }
    }
  }

  /* Wave 4 (D4.2): Multi-agent AI/pathfinding bank step. */
  if (s->ai_bank.count > 0) {
    const bool ai_map_changed = (s->ai_last_col_rev != s->tile_col_rev);
    uint8_t blocked[MT_EDITOR_TILE_CELLS];
    for (int bi = 0; bi < MT_EDITOR_TILE_CELLS; ++bi)
      blocked[bi] = (s->tiles.col[bi] != 0 || s->app.tiles[bi] == 2) ? 1U : 0U;
    const int hw = MT_EDITOR_TILE_COLS / 2;
    const int hh = MT_EDITOR_TILE_ROWS / 2;
    for (int k = 0; k < s->ai_bank.count && k < STUDIO_AI_AGENTS_MAX; ++k) {
      StudioAiAgent *ai = &s->ai_bank.items[k];
      MtEditorNode *agent =
          sim_find_node_by_id(&s->app.preview.runtime, ai->node_id);
      if (!agent)
        continue;
      const MtEditorNode *target = NULL;
      if (ai->target_id != 0U) {
        target = sim_find_node_by_id(&s->app.preview.runtime, ai->target_id);
      } else {
        for (size_t ni = 0; ni < s->app.preview.runtime.count; ++ni) {
          if (s->app.preview.runtime.nodes[ni].id != ai->node_id) {
            target = &s->app.preview.runtime.nodes[ni];
            break;
          }
        }
      }
      const float spd =
          (isfinite(ai->speed) && ai->speed > 0.0f) ? ai->speed : 2.2f;
      MtVec2 cur = agent->transform.translation;
      if (ai->mode == STUDIO_AI_CHASE && target) {
        const float dx_t = target->transform.translation.x - cur.x;
        const float dy_t = target->transform.translation.y - cur.y;
        const float dist_t = hypotf(dx_t, dy_t);
        if (ai->aggro_radius <= 0.0f || dist_t <= ai->aggro_radius) {
          if ((ai->replan_tick++ % 12U) == 0U || ai_map_changed) {
            const StudioGridCell start = {
                SDL_clamp((int)floorf(cur.x) + hw, 0, MT_EDITOR_TILE_COLS - 1),
                SDL_clamp((int)floorf(cur.y) + hh, 0, MT_EDITOR_TILE_ROWS - 1)};
            const StudioGridCell goal = {
                SDL_clamp((int)floorf(target->transform.translation.x) + hw, 0,
                          MT_EDITOR_TILE_COLS - 1),
                SDL_clamp((int)floorf(target->transform.translation.y) + hh, 0,
                          MT_EDITOR_TILE_ROWS - 1)};
            ai->path_len = studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS,
                                                  MT_EDITOR_TILE_ROWS, start,
                                                  goal, ai->path, 64);
          }
          MtVec2 wp = target->transform.translation;
          if (ai->path_len > 1) {
            wp = (MtVec2){(float)(ai->path[1].x - hw) + 0.5f,
                          (float)(ai->path[1].y - hh) + 0.5f};
          }
          const float wx = wp.x - cur.x;
          const float wy = wp.y - cur.y;
          const float wd = hypotf(wx, wy);
          if (wd > 0.05f) {
            const float step = fminf(wd, spd * dt);
            const MtVec2 nx = {cur.x + (wx / wd) * step, cur.y};
            if (!studio_collides_solid(&s->app, nx, agent->transform.scale))
              cur.x = nx.x;
            const MtVec2 ny = {cur.x, cur.y + (wy / wd) * step};
            if (!studio_collides_solid(&s->app, ny, agent->transform.scale))
              cur.y = ny.y;
            agent->transform.translation = cur;
          }
        }
      } else if (ai->mode == STUDIO_AI_PATROL) {
        MtVec2 goal = ai->patrol_to_b ? ai->patrol_b : ai->patrol_a;
        float gx = goal.x - cur.x;
        float gy = goal.y - cur.y;
        float gd = hypotf(gx, gy);
        if (gd < 0.35f) {
          ai->patrol_to_b = !ai->patrol_to_b;
          goal = ai->patrol_to_b ? ai->patrol_b : ai->patrol_a;
          gx = goal.x - cur.x;
          gy = goal.y - cur.y;
          gd = hypotf(gx, gy);
        }
        if (gd > 0.02f) {
          const float step = fminf(gd, spd * dt);
          const MtVec2 nx = {cur.x + (gx / gd) * step, cur.y};
          if (!studio_collides_solid(&s->app, nx, agent->transform.scale))
            cur.x = nx.x;
          const MtVec2 ny = {cur.x, cur.y + (gy / gd) * step};
          if (!studio_collides_solid(&s->app, ny, agent->transform.scale))
            cur.y = ny.y;
          agent->transform.translation = cur;
        }
      } else if (ai->mode == STUDIO_AI_FLEE && target) {
        const float fx = cur.x - target->transform.translation.x;
        const float fy = cur.y - target->transform.translation.y;
        const float fd = hypotf(fx, fy);
        if (ai->aggro_radius <= 0.0f || fd <= ai->aggro_radius) {
          const float ux = fd < 1e-4f ? 1.0f : (fx / fd);
          const float uy = fd < 1e-4f ? 0.0f : (fy / fd);
          const float step = spd * dt;
          const MtVec2 nx = {cur.x + ux * step, cur.y};
          if (!studio_collides_solid(&s->app, nx, agent->transform.scale))
            cur.x = nx.x;
          const MtVec2 ny = {cur.x, cur.y + uy * step};
          if (!studio_collides_solid(&s->app, ny, agent->transform.scale))
            cur.y = ny.y;
          agent->transform.translation = cur;
        }
      }
    }
    s->ai_last_col_rev = s->tile_col_rev;
  }

  /* Stage 16: 2D skeleton forward kinematics solve. */
  if (s->skeleton.count > 0 && s->app.preview.runtime.count > 0) {
    const MtEditorNode *root =
        s->app.selected < s->app.preview.runtime.count
            ? &s->app.preview.runtime.nodes[s->app.selected]
            : &s->app.preview.runtime.nodes[0];
    studio_skeleton2d_solve_fk(&s->skeleton, root->transform.translation,
                               root->transform.radians);
  }

  /* Stage 17: Unified hot-reload poll (C23 + .mtvm) & script step. */
  const bool poll_due = (s->hot_poll_counter++ % 30U) == 0U;
  if (s->hot_watch_enabled && poll_due) {
    if (s->script_vm.loaded && studio_vm_poll_reload(&s->script_vm))
      studio_status(s, "VM script hot-reloaded live.");
    if (s->has_project && s->project_dir[0] && s->hot_module.loaded) {
      char c23_src[1150];
      if (SDL_snprintf(c23_src, sizeof c23_src, "%s/scripts/game_module.c",
                       s->project_dir) < (int)sizeof c23_src) {
        bool src_changed = false;
        if (mt_hotreload_check(c23_src, &s->c23_src_stamp, &src_changed) ==
                MT_SUCCESS &&
            src_changed) {
          (void)studio_c23_build_and_reload_project(s);
        }
      }
    }
  }
  if (s->hot_module.loaded) {
    studio_sdk2d_bind_host(s);
    if (poll_due && studio_hot_module_needs_reload(&s->hot_module)) {
      char path_copy[512];
      SDL_strlcpy(path_copy, s->hot_module.module_path, sizeof path_copy);
      (void)studio_hot_module_load_so(&s->hot_module, path_copy,
                                      &s->sdk2d_host);
      studio_status(s, "C23 module hot-reloaded live.");
    }
    if (s->hot_module.api.on_step)
      s->hot_module.api.on_step(&s->sdk2d_host, dt);
  }
  if (s->script_vm.loaded) {
    int64_t iv[8] = {0};
    iv[0] = s->app.preview_score;
    if (s->app.preview.runtime.count > 0) {
      const size_t ni =
          s->app.selected < s->app.preview.runtime.count ? s->app.selected : 0U;
      const MtVec2 pos = s->app.preview.runtime.nodes[ni].transform.translation;
      iv[1] = (int64_t)llroundf(pos.x * 1000.0f);
      iv[2] = (int64_t)llroundf(pos.y * 1000.0f);
    }
    iv[3] = (int64_t)s->hot_poll_counter;
    for (int vi = 0; vi < s->rule_vars.count; ++vi) {
      if (SDL_strcmp(s->rule_vars.items[vi].name, "keys") == 0) {
        iv[6] = s->rule_vars.items[vi].value;
        break;
      }
    }
    if (studio_vm_exec(&s->script_vm, iv, 256) == MT_SUCCESS) {
      int64_t delta = s->script_vm.last_result.vars[7];
      if (delta > 1000)
        delta = 1000;
      if (delta < -1000)
        delta = -1000;
      if (delta != 0) {
        int64_t next_score = s->app.preview_score + delta;
        if (next_score < 0)
          next_score = 0;
        s->app.preview_score = next_score;
      }
    }
  }
}

bool studio_project_step(Studio *s, uint64_t step_ns, int dx, int dy) {
  if (!studio_sim_step(&s->app, step_ns, dx, dy))
    return false;
  studio_anim_runtime_step(s, step_ns);
  studio_timeline_runtime_step(s, step_ns);
  studio_physics_runtime_step(s, step_ns);
  studio_step_rules(s, step_ns, dx, dy);
  studio_step_engine_systems(s, step_ns);
  return true;
}

bool studio_write_runtime_state(const Studio *s, int frames, const char *path) {
  if (!s || !path || !path[0])
    return false;
  FILE *fp = fopen(path, "w");
  if (!fp)
    return false;
  bool ok = fprintf(fp, "frames %d\nscore %lld\nrules_audio %d\n", frames,
                    (long long)s->app.preview_score, s->rule_audio_fires) >= 0;
  const MtEditorScene *sc = &s->app.preview.runtime;
  for (size_t i = 0; ok && i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    ok = fprintf(fp, "node %llu %.4f %.4f %.4f %.4f %.4f %d\n",
                 (unsigned long long)n->id, (double)n->transform.translation.x,
                 (double)n->transform.translation.y,
                 (double)n->transform.scale.x, (double)n->transform.scale.y,
                 (double)n->transform.radians, n->visible ? 1 : 0) >= 0;
  }
  for (int i = 0; ok && i < s->physics_runtime_count; ++i) {
    const StudioPhysicsRuntime *rt = &s->physics_runtime[i];
    ok = fprintf(fp, "phys %llu %d %d %.4f %.4f\n",
                 (unsigned long long)rt->node_id, rt->grounded ? 1 : 0,
                 rt->hit_last_step ? 1 : 0, (double)rt->velocity.x,
                 (double)rt->velocity.y) >= 0;
  }
  if (ok &&
      (s->anim_events_fired_total > 0U || s->cam_shake_start_frame > 0U ||
       s->particle_burst_start_frame > 0U ||
       s->particle_bank.active_count > 0 || s->camera2d.shake_trauma > 0.0f)) {
    ok =
        fprintf(fp,
                "anim_fx fired=%u ev_frame=%u cam_frame=%u pt_frame=%u "
                "particles=%d shake=%.4f shake_off=%.4f %.4f\n",
                s->anim_events_fired_total, s->anim_event_first_frame,
                s->cam_shake_start_frame, s->particle_burst_start_frame,
                s->particle_bank.active_count, (double)s->camera2d.shake_trauma,
                (double)s->camera2d.shake_offset.x,
                (double)s->camera2d.shake_offset.y) >= 0;
  }
  if (ok && (s->audio_mixer.cues_triggered > 0U ||
             s->audio_mixer.cue_count > 0 || s->rule_scene_switches > 0)) {
    ok =
        fprintf(fp,
                "audio_rt cues=%u stream=%d switched=%d last_l=%.4f "
                "last_r=%.4f bus_sfx=%.4f bus_mus=%.4f\n",
                s->audio_mixer.cues_triggered, s->sound != NULL ? 1 : 0,
                s->rule_scene_switches, (double)s->audio_mixer.last_stereo.left,
                (double)s->audio_mixer.last_stereo.right,
                (double)s->audio_mixer.bus_activity[STUDIO_BUS_SFX],
                (double)s->audio_mixer.bus_activity[STUDIO_BUS_MUSIC]) >= 0;
  }
  if (ok &&
      (s->game_ui.count > 0 || !studio_input_map_is_default(&s->input_map))) {
    ok =
        fprintf(fp,
                "input_ui_rt input_hash=%016llx ui_count=%d focused=%u "
                "ui_acts=%u last_act=%s ui_overflow=%d locale=%s scale=%.2f\n",
                (unsigned long long)studio_input_map_hash(
                    &s->input_map, 14695981039346656037ULL),
                s->game_ui.count, s->game_ui.focused_id, s->game_ui_activations,
                s->game_ui_last_action[0] ? s->game_ui_last_action : "-",
                s->game_ui_overflow_count,
                s->game_ui.i18n.active_locale[0] ? s->game_ui.i18n.active_locale
                                                 : "en",
                (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale
                                                      : 1.0f)) >= 0;
  }
  if (ok && (s->fsm_bank.count > 0 || s->rule_vars.count > 0 ||
             s->hot_module.loaded)) {
    ok = fprintf(fp, "logic_rt hot=%d fsm=%d vars=%d",
                 s->hot_module.loaded ? 1 : 0, s->fsm_bank.count,
                 s->rule_vars.count) >= 0;
    for (int i = 0; ok && i < s->fsm_bank.count; ++i) {
      ok = fprintf(fp, " f%u=%s", s->fsm_bank.items[i].node_id,
                   s->fsm_bank.items[i].current_state) >= 0;
    }
    for (int i = 0; ok && i < s->rule_vars.count; ++i) {
      ok = fprintf(fp, " v:%s=%lld", s->rule_vars.items[i].name,
                   (long long)s->rule_vars.items[i].value) >= 0;
    }
    if (ok)
      ok = fprintf(fp, "\n") >= 0;
  }
  if (ok && (ferror(fp) || fflush(fp) != 0))
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  return ok;
}

bool studio_project_advance(Studio *s, uint64_t elapsed_ns, int dx, int dy) {
  if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PLAYING)
    return true;
  if (s->live_debugger.paused &&
      !studio_debug_should_advance(&s->live_debugger))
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

bool studio_runtime_start_play(Studio *s) {
  if (!s)
    return false;
  if (!s->app.playing) {
    if (mt_editor_preview_start(&s->app.scene, &s->app.preview) != MT_SUCCESS)
      return false;
    s->app.playing = true;
    s->app.dragging = false;
    s->app.preview_score = 0;
    s->rule_vars.count = 0;
    s->rule_break_hit = 0;
    for (int ri = 0; ri < s->studio_rule_count; ++ri) {
      s->studio_rules[ri].consumed = false;
      s->studio_rules[ri].contact_latch = false;
    }
    for (int fi = 0; fi < s->fsm_bank.count; ++fi) {
      SDL_strlcpy(s->fsm_bank.items[fi].current_state,
                  s->fsm_bank.items[fi].initial_state,
                  sizeof s->fsm_bank.items[fi].current_state);
    }
    s->hot_poll_counter = 0U;
    if (s->hot_module.loaded && s->hot_module.api.on_init) {
      studio_sdk2d_bind_host(s);
      (void)s->hot_module.api.on_init(&s->sdk2d_host);
    }
    for (size_t i = 0; i < s->app.rule_count; ++i)
      s->app.rules[i].elapsed_ns = 0;
    s->camera2d.shake_seed = 0x5A17C2D1U;
    s->camera2d.shake_offset = (MtVec2){0.0f, 0.0f};
    s->audio_mixer.cues_triggered = 0U;
    s->audio_mixer.last_stereo = (StudioStereoGain){0.0f, 0.0f};
    SDL_memset(s->audio_mixer.bus_activity, 0,
               sizeof s->audio_mixer.bus_activity);
    s->particle_bank.rng_state = 0x13579BDFU;
    s->particle_bank.active_count = 0;
    if (s->particle_bank.pool && s->particle_bank.pool_capacity > 0) {
      SDL_memset(s->particle_bank.pool, 0,
                 (size_t)s->particle_bank.pool_capacity *
                     sizeof(StudioParticle));
    }
    for (int ei = 0; ei < s->particle_bank.emitter_count; ++ei)
      s->particle_bank.emitters[ei].spawn_accum = 0.0f;
  }
  studio_anim_runtime_start(s);
  studio_timeline_runtime_start(s);
  studio_physics_runtime_start(s);
  studio_input_map_reset_runtime(&s->input_map);
  s->game_ui.focused_id = 0U;
  s->game_ui_activations = 0U;
  s->game_ui_last_action[0] = '\0';
  s->game_ui_overflow_count = 0;
  s->nav_step_counter = 0U;
  s->nav_last_col_rev = s->tile_col_rev - 1U;
  s->ai_last_col_rev = s->tile_col_rev - 1U;
  if (s->camera2d.follow_node_id == 0)
    s->camera2d.pos = s->app.camera.position;
  studio_debug_set_paused(&s->live_debugger, false);
  return true;
}

/* --- Anahtar kare zaman çizelgesi (StudioTimelineBank & Runtime) --- */

static void timeline_node_free(StudioNodeTimeline *nt) {
  if (!nt)
    return;
  for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
    SDL_free(nt->tracks[p].keys);
    nt->tracks[p] = (StudioKeyTrack){0};
  }
}

void studio_timeline_bank_clear(StudioTimelineBank *bank) {
  if (!bank)
    return;
  for (int i = 0; i < bank->count; ++i)
    timeline_node_free(&bank->items[i]);
  bank->count = 0;
}

void studio_timeline_bank_free(StudioTimelineBank *bank) {
  if (!bank)
    return;
  studio_timeline_bank_clear(bank);
  SDL_free(bank->items);
  bank->items = NULL;
  bank->capacity = 0;
}

bool studio_timeline_bank_copy(StudioTimelineBank *dst,
                               const StudioTimelineBank *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  StudioTimelineBank tmp = {0};
  if (src->count > 0) {
    tmp.items = SDL_calloc((size_t)src->count, sizeof(StudioNodeTimeline));
    if (!tmp.items)
      return false;
    tmp.capacity = src->count;
    for (int i = 0; i < src->count; ++i) {
      const StudioNodeTimeline *snt = &src->items[i];
      StudioNodeTimeline *dnt = &tmp.items[i];
      dnt->node_id = snt->node_id;
      dnt->duration_ms = snt->duration_ms;
      dnt->loop = snt->loop;
      tmp.count = i + 1;
      for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
        const StudioKeyTrack *st = &snt->tracks[p];
        if (st->count > 0) {
          dnt->tracks[p].keys =
              SDL_malloc((size_t)st->count * sizeof(StudioKeyframe));
          if (!dnt->tracks[p].keys) {
            studio_timeline_bank_free(&tmp);
            return false;
          }
          SDL_memcpy(dnt->tracks[p].keys, st->keys,
                     (size_t)st->count * sizeof(StudioKeyframe));
          dnt->tracks[p].count = st->count;
          dnt->tracks[p].capacity = st->count;
        }
      }
    }
  }
  studio_timeline_bank_free(dst);
  *dst = tmp;
  return true;
}

void studio_timeline_bank_move(StudioTimelineBank *dst,
                               StudioTimelineBank *src) {
  if (!dst || !src || dst == src)
    return;
  studio_timeline_bank_free(dst);
  *dst = *src;
  *src = (StudioTimelineBank){0};
}

StudioNodeTimeline *studio_timeline_bank_find(StudioTimelineBank *bank,
                                              uint64_t node_id) {
  if (!bank || !node_id)
    return NULL;
  for (int i = 0; i < bank->count; ++i)
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  return NULL;
}

const StudioNodeTimeline *
studio_timeline_bank_find_const(const StudioTimelineBank *bank,
                                uint64_t node_id) {
  if (!bank || !node_id)
    return NULL;
  for (int i = 0; i < bank->count; ++i)
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  return NULL;
}

StudioNodeTimeline *studio_timeline_bank_get_or_add(StudioTimelineBank *bank,
                                                    uint64_t node_id) {
  if (!bank || !node_id)
    return NULL;
  StudioNodeTimeline *existing = studio_timeline_bank_find(bank, node_id);
  if (existing)
    return existing;
  if (bank->count >= bank->capacity) {
    const int next_cap = bank->capacity > 0 ? bank->capacity * 2 : 8;
    StudioNodeTimeline *next =
        SDL_realloc(bank->items, (size_t)next_cap * sizeof(StudioNodeTimeline));
    if (!next)
      return NULL;
    bank->items = next;
    bank->capacity = next_cap;
  }
  StudioNodeTimeline *nt = &bank->items[bank->count++];
  *nt = (StudioNodeTimeline){
      .node_id = node_id, .duration_ms = 2000U, .loop = true};
  return nt;
}

bool studio_timeline_bank_remove(StudioTimelineBank *bank, uint64_t node_id) {
  if (!bank || !node_id)
    return false;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id) {
      timeline_node_free(&bank->items[i]);
      for (int j = i + 1; j < bank->count; ++j)
        bank->items[j - 1] = bank->items[j];
      --bank->count;
      return true;
    }
  }
  return false;
}

int studio_timeline_track_set_key(StudioKeyTrack *track, uint32_t time_ms,
                                  float value, StudioEaseKind ease) {
  if (!track || !isfinite(value))
    return -1;
  if ((int)ease < 0 || ease >= STUDIO_EASE_COUNT)
    ease = STUDIO_EASE_LINEAR;
  int insert_at = 0;
  while (insert_at < track->count && track->keys[insert_at].time_ms < time_ms)
    ++insert_at;
  if (insert_at < track->count && track->keys[insert_at].time_ms == time_ms) {
    track->keys[insert_at].value = value;
    track->keys[insert_at].ease = ease;
    return insert_at;
  }
  if (track->count >= track->capacity) {
    const int next_cap = track->capacity > 0 ? track->capacity * 2 : 8;
    StudioKeyframe *next =
        SDL_realloc(track->keys, (size_t)next_cap * sizeof(StudioKeyframe));
    if (!next)
      return -1;
    track->keys = next;
    track->capacity = next_cap;
  }
  for (int j = track->count; j > insert_at; --j)
    track->keys[j] = track->keys[j - 1];
  track->keys[insert_at] =
      (StudioKeyframe){.time_ms = time_ms, .value = value, .ease = ease};
  ++track->count;
  return insert_at;
}

bool studio_timeline_track_remove_key(StudioKeyTrack *track, int index) {
  if (!track || index < 0 || index >= track->count)
    return false;
  for (int j = index + 1; j < track->count; ++j)
    track->keys[j - 1] = track->keys[j];
  --track->count;
  return true;
}

int studio_timeline_track_move_key(StudioKeyTrack *track, int index,
                                   uint32_t new_time_ms) {
  if (!track || index < 0 || index >= track->count)
    return -1;
  const StudioKeyframe kf = track->keys[index];
  if (kf.time_ms == new_time_ms)
    return index;
  studio_timeline_track_remove_key(track, index);
  return studio_timeline_track_set_key(track, new_time_ms, kf.value, kf.ease);
}

static float eval_ease(StudioEaseKind ease, float t) {
  t = SDL_clamp(t, 0.0f, 1.0f);
  switch (ease) {
  case STUDIO_EASE_EASE_IN:
    return t * t;
  case STUDIO_EASE_EASE_OUT:
    return 1.0f - (1.0f - t) * (1.0f - t);
  case STUDIO_EASE_EASE_IN_OUT:
    return t * t * (3.0f - 2.0f * t);
  case STUDIO_EASE_STEP:
    return 0.0f;
  case STUDIO_EASE_LINEAR:
  default:
    return t;
  }
}

bool studio_timeline_eval_track(const StudioKeyTrack *track,
                                StudioTrackProp prop, uint32_t time_ms,
                                float *out_value) {
  if (!track || track->count <= 0 || !out_value)
    return false;
  if (time_ms <= track->keys[0].time_ms) {
    *out_value = track->keys[0].value;
    return true;
  }
  const int last = track->count - 1;
  if (time_ms >= track->keys[last].time_ms) {
    *out_value = track->keys[last].value;
    return true;
  }
  for (int i = 0; i < last; ++i) {
    const StudioKeyframe *a = &track->keys[i];
    const StudioKeyframe *b = &track->keys[i + 1];
    if (time_ms >= a->time_ms && time_ms <= b->time_ms) {
      if (time_ms == b->time_ms) {
        *out_value = b->value;
        return true;
      }
      if (prop == STUDIO_PROP_VISIBLE || a->ease == STUDIO_EASE_STEP ||
          b->time_ms <= a->time_ms) {
        *out_value = a->value;
        return true;
      }
      const float t =
          (float)(time_ms - a->time_ms) / (float)(b->time_ms - a->time_ms);
      const float e = eval_ease(a->ease, t);
      *out_value = a->value + (b->value - a->value) * e;
      return true;
    }
  }
  *out_value = track->keys[last].value;
  return true;
}

float studio_timeline_read_node_prop(const MtEditorNode *node,
                                     StudioTrackProp prop) {
  if (!node)
    return 0.0f;
  switch (prop) {
  case STUDIO_PROP_POS_X:
    return node->transform.translation.x;
  case STUDIO_PROP_POS_Y:
    return node->transform.translation.y;
  case STUDIO_PROP_ROT:
    return node->transform.radians;
  case STUDIO_PROP_SCALE_X:
    return node->transform.scale.x;
  case STUDIO_PROP_SCALE_Y:
    return node->transform.scale.y;
  case STUDIO_PROP_VISIBLE:
    return node->visible ? 1.0f : 0.0f;
  default:
    return 0.0f;
  }
}

void studio_timeline_apply_node(const StudioNodeTimeline *nt, uint32_t time_ms,
                                MtEditorNode *node) {
  if (!nt || !node)
    return;
  float v = 0.0f;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_POS_X],
                                 STUDIO_PROP_POS_X, time_ms, &v))
    node->transform.translation.x = v;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_POS_Y],
                                 STUDIO_PROP_POS_Y, time_ms, &v))
    node->transform.translation.y = v;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_ROT], STUDIO_PROP_ROT,
                                 time_ms, &v))
    node->transform.radians = v;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_SCALE_X],
                                 STUDIO_PROP_SCALE_X, time_ms, &v))
    node->transform.scale.x = fmaxf(0.05f, v);
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_SCALE_Y],
                                 STUDIO_PROP_SCALE_Y, time_ms, &v))
    node->transform.scale.y = fmaxf(0.05f, v);
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_VISIBLE],
                                 STUDIO_PROP_VISIBLE, time_ms, &v))
    node->visible = v >= 0.5f;
}

int studio_timeline_load_full(StudioTimelineBank *bank,
                              StudioAnimEventTrack *events,
                              const char *scene_path) {
  if (!bank || !scene_path || !scene_path[0])
    return -1;
  char path[1024];
  if (SDL_snprintf(path, sizeof(path), "%s.timeline", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof(line), fp) ||
      SDL_strncmp(line, "mathot-timeline-v1", 18) != 0 ||
      (line[18] != '\n' && line[18] != '\r' && line[18] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioTimelineBank loaded = {0};
  StudioAnimEventTrack loaded_events = {0};
  int expected_items = -1;
  StudioNodeTimeline *cur = NULL;
  bool ok = true;
  while (ok && fgets(line, sizeof(line), fp)) {
    size_t len = SDL_strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      line[--len] = '\0';
    if (len == 0)
      continue;
    if (SDL_strncmp(line, "items=", 6) == 0) {
      if (expected_items >= 0) {
        ok = false;
        break;
      }
      int n = -1;
      int used = 0;
      if (sscanf(line + 6, "%d%n", &n, &used) != 1 || line[6 + used] != '\0' ||
          n < 0 || n > 100000) {
        ok = false;
        break;
      }
      expected_items = n;
    } else if (SDL_strncmp(line, "node|", 5) == 0) {
      unsigned long long nid = 0;
      unsigned dur = 0;
      int loop_i = 0;
      int used = 0;
      if (sscanf(line + 5, "%llu|%u|%d%n", &nid, &dur, &loop_i, &used) != 3 ||
          line[5 + used] != '\0' || nid == 0 || dur < 100U || dur > 60000U ||
          (loop_i != 0 && loop_i != 1) ||
          studio_timeline_bank_find(&loaded, (uint64_t)nid) != NULL) {
        ok = false;
        break;
      }
      cur = studio_timeline_bank_get_or_add(&loaded, (uint64_t)nid);
      if (!cur) {
        ok = false;
        break;
      }
      cur->duration_ms = (uint32_t)dur;
      cur->loop = loop_i != 0;
    } else if (SDL_strncmp(line, "key|", 4) == 0) {
      if (!cur) {
        ok = false;
        break;
      }
      int prop_i = -1, ease_i = -1;
      unsigned t_ms = 0;
      float val = 0.0f;
      int used = 0;
      if (sscanf(line + 4, "%d|%u|%f|%d%n", &prop_i, &t_ms, &val, &ease_i,
                 &used) != 4 ||
          line[4 + used] != '\0' || prop_i < 0 || prop_i >= STUDIO_PROP_COUNT ||
          ease_i < 0 || ease_i >= STUDIO_EASE_COUNT || !isfinite(val) ||
          t_ms > 60000U) {
        ok = false;
        break;
      }
      if (studio_timeline_track_set_key(&cur->tracks[prop_i], (uint32_t)t_ms,
                                        val, (StudioEaseKind)ease_i) < 0) {
        ok = false;
        break;
      }
    } else if (SDL_strncmp(line, "event|", 6) == 0) {
      const char *p1 = line + 6;
      const char *bar1 = strchr(p1, '|');
      const char *bar2 = bar1 ? strchr(bar1 + 1, '|') : NULL;
      if (!bar1 || !bar2) {
        ok = false;
        break;
      }
      char *endp = NULL;
      const unsigned long t_ms = SDL_strtoul(p1, &endp, 10);
      const size_t nlen = (size_t)(bar2 - (bar1 + 1));
      const char *pay = bar2 + 1;
      if (endp != bar1 || t_ms > 60000UL || nlen == 0 || nlen >= 32 ||
          SDL_strlen(pay) >= 64) {
        ok = false;
        break;
      }
      char ev_name[32];
      SDL_memcpy(ev_name, bar1 + 1, nlen);
      ev_name[nlen] = '\0';
      const char *ev_pay = SDL_strcmp(pay, "-") == 0 ? "" : pay;
      if (!studio_anim_events_add(&loaded_events, (uint32_t)t_ms, ev_name,
                                  ev_pay)) {
        ok = false;
        break;
      }
    } else {
      ok = false;
      break;
    }
  }
  fclose(fp);
  if (!ok || (expected_items >= 0 && loaded.count != expected_items)) {
    studio_timeline_bank_free(&loaded);
    return -1;
  }
  studio_timeline_bank_move(bank, &loaded);
  if (events)
    *events = loaded_events;
  return 1;
}

int studio_timeline_bank_load(StudioTimelineBank *bank,
                              const char *scene_path) {
  return studio_timeline_load_full(bank, NULL, scene_path);
}

void studio_timeline_runtime_free(Studio *s) {
  if (!s)
    return;
  SDL_free(s->timeline_runtime);
  s->timeline_runtime = NULL;
  s->timeline_runtime_count = 0;
  s->timeline_runtime_capacity = 0;
}

void studio_timeline_runtime_stop(Studio *s) {
  if (!s)
    return;
  s->timeline_runtime_count = 0;
}

static void dispatch_anim_event_payload(Studio *s, const StudioAnimEvent *ev) {
  if (!s || !ev || !ev->payload[0])
    return;
  const char *p = ev->payload;
  while (*p) {
    while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';')
      ++p;
    if (!*p)
      break;
    const char *start = p;
    while (*p && *p != ',' && *p != ';')
      ++p;
    const size_t tok_len = (size_t)(p - start);
    if (tok_len == 0 || tok_len >= 64)
      continue;
    char tok[64];
    SDL_memcpy(tok, start, tok_len);
    tok[tok_len] = '\0';
    if (SDL_strncmp(tok, "shake=", 6) == 0) {
      char *endp = NULL;
      const float trauma = strtof(tok + 6, &endp);
      if (endp && *endp == '\0' && isfinite(trauma) && trauma > 0.0f &&
          trauma <= 1.0f) {
        studio_camera2d_add_trauma(&s->camera2d, trauma);
        if (s->cam_shake_start_frame == 0U)
          s->cam_shake_start_frame = (uint32_t)s->app.preview.step_count;
      }
    } else if (SDL_strncmp(tok, "burst=", 6) == 0) {
      int em_idx = 0;
      long cnt = 0;
      const char *colon = SDL_strchr(tok + 6, ':');
      if (colon) {
        char *end_a = NULL;
        char *end_b = NULL;
        const long parsed_idx = strtol(tok + 6, &end_a, 10);
        cnt = strtol(colon + 1, &end_b, 10);
        if (end_a != colon || !end_b || *end_b != '\0' || parsed_idx < 0 ||
            parsed_idx >= s->particle_bank.emitter_count || cnt <= 0)
          continue;
        em_idx = (int)parsed_idx;
      } else {
        char *end_b = NULL;
        cnt = strtol(tok + 6, &end_b, 10);
        if (!end_b || *end_b != '\0' || cnt <= 0 ||
            s->particle_bank.emitter_count <= 0)
          continue;
      }
      const int burst_n = cnt > 64 ? 64 : (int)cnt;
      StudioParticleEmitter *em = &s->particle_bank.emitters[em_idx];
      if (em->node_id != 0) {
        const MtEditorNode *en =
            sim_find_node_by_id(&s->app.preview.runtime, em->node_id);
        if (en)
          em->pos = en->transform.translation;
      }
      studio_particles_burst(&s->particle_bank, em_idx, burst_n);
      if (s->particle_burst_start_frame == 0U)
        s->particle_burst_start_frame = (uint32_t)s->app.preview.step_count;
    }
  }
}

void studio_timeline_runtime_start(Studio *s) {
  if (!s)
    return;
  s->timeline_runtime_count = 0;
  s->last_anim_ms = 0;
  s->tl_playhead_ms = 0;
  s->anim_events_fired_total = 0U;
  s->anim_event_first_frame = 0U;
  s->cam_shake_start_frame = 0U;
  s->particle_burst_start_frame = 0U;
  s->last_anim_event_name[0] = '\0';
  if (s->timeline_bank.count <= 0)
    return;
  if (s->timeline_bank.count > s->timeline_runtime_capacity) {
    StudioTimelineRuntime *next = SDL_realloc(
        s->timeline_runtime, (size_t)s->timeline_bank.count * sizeof(*next));
    if (!next)
      return;
    s->timeline_runtime = next;
    s->timeline_runtime_capacity = s->timeline_bank.count;
  }
  MtEditorScene *scene = &s->app.preview.runtime;
  for (int i = 0; i < s->timeline_bank.count; ++i) {
    const StudioNodeTimeline *nt = &s->timeline_bank.items[i];
    bool has_keys = false;
    for (int p = 0; p < STUDIO_PROP_COUNT; ++p)
      if (nt->tracks[p].count > 0)
        has_keys = true;
    if (!has_keys && !(i == 0 && s->anim_events.count > 0))
      continue;
    s->timeline_runtime[s->timeline_runtime_count++] =
        (StudioTimelineRuntime){.node_id = nt->node_id,
                                .elapsed_ns = 0,
                                .item_index = i,
                                .event_fired_mask = 0U,
                                .active = true,
                                .finished = false};
    for (size_t k = 0; k < scene->count; ++k) {
      if (scene->nodes[k].id == nt->node_id) {
        studio_timeline_apply_node(nt, 0U, &scene->nodes[k]);
        break;
      }
    }
  }
}

void studio_timeline_runtime_step(Studio *s, uint64_t step_ns) {
  if (!s || s->timeline_runtime_count <= 0)
    return;
  MtEditorScene *scene = &s->app.preview.runtime;
  for (int i = 0; i < s->timeline_runtime_count; ++i) {
    StudioTimelineRuntime *rt = &s->timeline_runtime[i];
    if (!rt->active || rt->item_index < 0 ||
        rt->item_index >= s->timeline_bank.count)
      continue;
    const StudioNodeTimeline *nt = &s->timeline_bank.items[rt->item_index];
    const uint32_t dur_ms = SDL_max(100U, nt->duration_ms);
    const uint64_t dur_ns = (uint64_t)dur_ms * UINT64_C(1000000);
    const bool was_finished = rt->finished;
    const uint64_t prev_elapsed_ns = rt->elapsed_ns;
    const uint32_t prev_ms = (uint32_t)(prev_elapsed_ns / UINT64_C(1000000));
    bool wrapped = false;
    if (!rt->finished) {
      rt->elapsed_ns += step_ns;
      if (nt->loop) {
        if (rt->elapsed_ns >= dur_ns) {
          wrapped = true;
          rt->elapsed_ns %= dur_ns;
        }
      } else if (rt->elapsed_ns >= dur_ns) {
        rt->elapsed_ns = dur_ns;
        rt->finished = true;
      }
    }
    const uint32_t time_ms = (uint32_t)(rt->elapsed_ns / UINT64_C(1000000));
    MtVec2 ev_pos = s->app.camera.position;
    for (size_t k = 0; k < scene->count; ++k) {
      if (scene->nodes[k].id == nt->node_id) {
        studio_timeline_apply_node(nt, time_ms, &scene->nodes[k]);
        ev_pos = scene->nodes[k].transform.translation;
        break;
      }
    }
    if (i == 0) {
      s->tl_playhead_ms = time_ms;
      if (!was_finished && s->anim_events.count > 0) {
        int fired[16];
        const StudioAnimEventQuery query = {
            .prev_ms = prev_ms,
            .curr_ms = time_ms,
            .duration_ms = dur_ms,
            .first_step = (prev_elapsed_ns == 0U && step_ns > 0U),
            .looped = wrapped,
        };
        const int nfired = studio_anim_events_collect_cycle(
            &s->anim_events, query, &rt->event_fired_mask, fired, 16);
        for (int e = 0; e < nfired; ++e) {
          const StudioAnimEvent *ev = &s->anim_events.items[fired[e]];
          s->anim_events_fired_total++;
          if (s->anim_event_first_frame == 0U)
            s->anim_event_first_frame = (uint32_t)s->app.preview.step_count;
          SDL_strlcpy(s->last_anim_event_name, ev->event_name,
                      sizeof(s->last_anim_event_name));
          dispatch_anim_event_payload(s, ev);
          const int cidx =
              studio_audio_mixer_find_cue(&s->audio_mixer, ev->event_name);
          const bool cue_spatial =
              cidx >= 0 && s->audio_mixer.cues[cidx].spatial_radius > 0.0f;
          (void)studio_play_spatial_cue(
              s, ev->event_name, cue_spatial ? ev_pos : s->app.camera.position,
              cue_spatial);
          for (int f = 0; f < s->fsm_bank.count; ++f)
            (void)studio_fsm_trigger(&s->fsm_bank, s->fsm_bank.items[f].node_id,
                                     ev->event_name);
        }
      }
      s->last_anim_ms = time_ms;
    }
  }
}

/* --- 2D Işıklandırma, Gölgeler ve Shader Araçları (StudioLightingState) --- */

StudioLightingState studio_lighting_defaults(void) {
  return (StudioLightingState){.enabled = false,
                               .ambient = 0.35f,
                               .ambient_hex = 0xB8C8E8U,
                               .shadows_enabled = true,
                               .shadow_strength = 0.65f,
                               .shader_preset = STUDIO_SHADER_NONE,
                               .shader_strength = 0.75f,
                               .gpu_post_fx = false,
                               .lights = NULL,
                               .count = 0,
                               .capacity = 0};
}

void studio_lighting_clear(StudioLightingState *st) {
  if (!st)
    return;
  StudioLight *buf = st->lights;
  const int cap = st->capacity;
  *st = studio_lighting_defaults();
  st->lights = buf;
  st->capacity = cap;
  st->count = 0;
}

void studio_lighting_free(StudioLightingState *st) {
  if (!st)
    return;
  SDL_free(st->lights);
  *st = studio_lighting_defaults();
}

bool studio_lighting_copy(StudioLightingState *dst,
                          const StudioLightingState *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  StudioLightingState tmp = *src;
  tmp.lights = NULL;
  tmp.capacity = 0;
  if (src->count > 0) {
    tmp.lights = SDL_malloc((size_t)src->count * sizeof(StudioLight));
    if (!tmp.lights)
      return false;
    SDL_memcpy(tmp.lights, src->lights,
               (size_t)src->count * sizeof(StudioLight));
    tmp.capacity = src->count;
  }
  studio_lighting_free(dst);
  *dst = tmp;
  return true;
}

void studio_lighting_move(StudioLightingState *dst, StudioLightingState *src) {
  if (!dst || !src || dst == src)
    return;
  studio_lighting_free(dst);
  *dst = *src;
  *src = studio_lighting_defaults();
}

int studio_lighting_add(StudioLightingState *st, StudioLight light) {
  if (!st || !isfinite(light.position.x) || !isfinite(light.position.y) ||
      !isfinite(light.radius) || !isfinite(light.intensity))
    return -1;
  if (light.radius < 0.25f)
    light.radius = 0.25f;
  if (light.radius > 50.0f)
    light.radius = 50.0f;
  light.intensity = SDL_clamp(light.intensity, 0.0f, 3.0f);
  if (st->count >= st->capacity) {
    const int next_cap = st->capacity > 0 ? st->capacity * 2 : 8;
    StudioLight *next =
        SDL_realloc(st->lights, (size_t)next_cap * sizeof(StudioLight));
    if (!next)
      return -1;
    st->lights = next;
    st->capacity = next_cap;
  }
  const int idx = st->count++;
  st->lights[idx] = light;
  return idx;
}

bool studio_lighting_remove(StudioLightingState *st, int index) {
  if (!st || index < 0 || index >= st->count)
    return false;
  for (int j = index + 1; j < st->count; ++j)
    st->lights[j - 1] = st->lights[j];
  --st->count;
  return true;
}

MtVec2 studio_light_world_pos(const StudioLight *light,
                              const MtEditorScene *scene) {
  if (!light)
    return (MtVec2){0.0f, 0.0f};
  if (light->node_id != 0 && scene) {
    for (size_t i = 0; i < scene->count; ++i) {
      if (scene->nodes[i].id == light->node_id) {
        return (MtVec2){
            scene->nodes[i].transform.translation.x + light->position.x,
            scene->nodes[i].transform.translation.y + light->position.y};
      }
    }
  }
  return light->position;
}

size_t studio_lighting_build_occluders(const Studio *s,
                                       const MtEditorScene *scene,
                                       MtOccluder2 *out, size_t cap) {
  if (!s || !scene || !out || cap == 0)
    return 0;
  size_t count = 0;
  for (int i = 0; i < s->physics_bank.count && count + 4 <= cap; ++i) {
    const StudioCollider *c = &s->physics_bank.items[i];
    if (c->shape == STUDIO_COLLIDER_NONE || c->is_trigger ||
        c->body_type == STUDIO_BODY_DYNAMIC)
      continue;
    const MtEditorNode *n = NULL;
    for (size_t k = 0; k < scene->count; ++k) {
      if (scene->nodes[k].id == c->node_id && scene->nodes[k].visible) {
        n = &scene->nodes[k];
        break;
      }
    }
    if (!n)
      continue;
    if (c->shape == STUDIO_COLLIDER_POLYGON &&
        studio_polygon_is_convex(c->poly_verts, c->poly_count)) {
      if (count + (size_t)c->poly_count > cap)
        break;
      const float cx = n->transform.translation.x + c->offset.x;
      const float cy = n->transform.translation.y + c->offset.y;
      for (int k = 0; k < c->poly_count; ++k) {
        const MtVec2 a = c->poly_verts[k];
        const MtVec2 b = c->poly_verts[(k + 1) % c->poly_count];
        out[count++] =
            (MtOccluder2){{cx + a.x, cy + a.y}, {cx + b.x, cy + b.y}};
      }
      continue;
    }
    const float cx = n->transform.translation.x + c->offset.x;
    const float cy = n->transform.translation.y + c->offset.y;
    const float hx = c->shape == STUDIO_COLLIDER_CIRCLE
                         ? fmaxf(0.1f, c->radius)
                         : fmaxf(0.1f, c->size.x * 0.5f);
    const float hy = c->shape == STUDIO_COLLIDER_CIRCLE
                         ? fmaxf(0.1f, c->radius)
                         : fmaxf(0.1f, c->size.y * 0.5f);
    const MtVec2 p0 = {cx - hx, cy - hy};
    const MtVec2 p1 = {cx + hx, cy - hy};
    const MtVec2 p2 = {cx + hx, cy + hy};
    const MtVec2 p3 = {cx - hx, cy + hy};
    out[count++] = (MtOccluder2){p0, p1};
    out[count++] = (MtOccluder2){p1, p2};
    out[count++] = (MtOccluder2){p2, p3};
    out[count++] = (MtOccluder2){p3, p0};
  }
  for (int i = 0; i < MT_EDITOR_TILE_CELLS && count + 4 <= cap; ++i) {
    if (!s->tiles.col[i])
      continue;
    const float x0 = (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2);
    const float y0 = (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2);
    const MtVec2 p0 = {x0, y0};
    const MtVec2 p1 = {x0 + 1.0f, y0};
    const MtVec2 p2 = {x0 + 1.0f, y0 + 1.0f};
    const MtVec2 p3 = {x0, y0 + 1.0f};
    out[count++] = (MtOccluder2){p0, p1};
    out[count++] = (MtOccluder2){p1, p2};
    out[count++] = (MtOccluder2){p2, p3};
    out[count++] = (MtOccluder2){p3, p0};
  }
  return count;
}

static MtColor hex_to_linear_rgb(uint32_t hex) {
  return (MtColor){(float)((hex >> 16) & 0xFFU) / 255.0f,
                   (float)((hex >> 8) & 0xFFU) / 255.0f,
                   (float)(hex & 0xFFU) / 255.0f, 1.0f};
}

MtColor studio_shader_grade_color(MtColor in, StudioShaderPreset preset,
                                  float strength) {
  const float st = SDL_clamp(strength, 0.0f, 1.0f);
  if (preset == STUDIO_SHADER_NONE || st <= 0.001f)
    return in;
  MtColor graded = in;
  const float luma = in.r * 0.299f + in.g * 0.587f + in.b * 0.114f;
  switch (preset) {
  case STUDIO_SHADER_VIGNETTE:
    graded.r = SDL_clamp((in.r - 0.5f) * 1.12f + 0.5f, 0.0f, 1.0f);
    graded.g = SDL_clamp((in.g - 0.5f) * 1.12f + 0.5f, 0.0f, 1.0f);
    graded.b = SDL_clamp((in.b - 0.5f) * 1.14f + 0.5f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_SUNSET:
    graded.r = SDL_clamp(in.r * 1.18f + 0.04f, 0.0f, 1.0f);
    graded.g = SDL_clamp(in.g * 0.94f + 0.02f, 0.0f, 1.0f);
    graded.b = SDL_clamp(in.b * 0.74f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_NIGHT:
    graded.r = SDL_clamp(in.r * 0.68f, 0.0f, 1.0f);
    graded.g = SDL_clamp(in.g * 0.80f, 0.0f, 1.0f);
    graded.b = SDL_clamp(in.b * 1.18f + 0.05f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_SEPIA:
    graded.r = SDL_clamp(luma * 1.12f + 0.06f, 0.0f, 1.0f);
    graded.g = SDL_clamp(luma * 0.96f + 0.02f, 0.0f, 1.0f);
    graded.b = SDL_clamp(luma * 0.72f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_NOIR: {
    const float c = SDL_clamp((luma - 0.5f) * 1.35f + 0.5f, 0.0f, 1.0f);
    graded.r = c;
    graded.g = c;
    graded.b = c;
    break;
  }
  case STUDIO_SHADER_BLOOM:
    graded.r =
        SDL_clamp(in.r * 1.12f + (luma > 0.65f ? 0.14f : 0.0f), 0.0f, 1.0f);
    graded.g =
        SDL_clamp(in.g * 1.12f + (luma > 0.65f ? 0.14f : 0.0f), 0.0f, 1.0f);
    graded.b =
        SDL_clamp(in.b * 1.12f + (luma > 0.65f ? 0.14f : 0.0f), 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_CRT:
    graded.r = SDL_clamp(in.r * 0.94f, 0.0f, 1.0f);
    graded.g = SDL_clamp(in.g * 0.96f, 0.0f, 1.0f);
    graded.b = SDL_clamp(in.b * 0.98f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_NONE:
  default:
    return in;
  }
  return (MtColor){in.r + (graded.r - in.r) * st, in.g + (graded.g - in.g) * st,
                   in.b + (graded.b - in.b) * st, in.a};
}

MtColor studio_lighting_sample_point(const Studio *s,
                                     const MtEditorScene *scene, MtVec2 point,
                                     const MtOccluder2 *occluders,
                                     size_t occ_count) {
  if (!s)
    return (MtColor){1.0f, 1.0f, 1.0f, 1.0f};
  const StudioLightingState *st = &s->lighting;
  MtColor acc = {1.0f, 1.0f, 1.0f, 1.0f};
  if (st->enabled) {
    const MtColor amb_col = hex_to_linear_rgb(st->ambient_hex);
    const float amb = SDL_clamp(st->ambient, 0.05f, 1.0f);
    acc.r = amb_col.r * amb;
    acc.g = amb_col.g * amb;
    acc.b = amb_col.b * amb;
    for (int i = 0; i < st->count; ++i) {
      const StudioLight *l = &st->lights[i];
      if (!l->enabled || l->intensity <= 0.001f)
        continue;
      const MtColor lc = hex_to_linear_rgb(l->color_hex);
      float level = 0.0f;
      if (l->kind == STUDIO_LIGHT_DIRECTIONAL) {
        level = l->intensity * 0.75f;
      } else {
        const MtLight2 ml = {.position = studio_light_world_pos(l, scene),
                             .radius = fmaxf(0.25f, l->radius),
                             .intensity = l->intensity};
        const bool use_occ = st->shadows_enabled && l->cast_shadows &&
                             occluders && occ_count > 0;
        if (mt_light2_sample(ml, point, use_occ ? occluders : NULL,
                             use_occ ? occ_count : 0, &level) != MT_SUCCESS)
          level = 0.0f;
        if (use_occ && level <= 0.0001f && st->shadow_strength < 0.999f) {
          float unocc = 0.0f;
          if (mt_light2_sample(ml, point, NULL, 0, &unocc) == MT_SUCCESS)
            level = unocc * (1.0f - SDL_clamp(st->shadow_strength, 0.0f, 1.0f));
        }
        if (level > 0.0001f) {
          const StudioSpriteMaterial mat = {
              .roughness = 0.65f, .metallic = 0.1f, .emissive = 0.0f};
          const MtColor nsh = studio_light2d_normal_shade(
              (MtColor){1.0f, 1.0f, 1.0f, 1.0f},
              (StudioNormal3){0.0f, 0.12f, 0.99f},
              point, ml.position, 1.2f, ml.radius, lc, level, &mat);
          acc.r += nsh.r;
          acc.g += nsh.g;
          acc.b += nsh.b;
          continue;
        }
      }
      acc.r += lc.r * level;
      acc.g += lc.g * level;
      acc.b += lc.b * level;
    }
    acc.r = SDL_clamp(acc.r, 0.04f, 1.0f);
    acc.g = SDL_clamp(acc.g, 0.04f, 1.0f);
    acc.b = SDL_clamp(acc.b, 0.04f, 1.0f);
  }
  return studio_shader_grade_color(acc, st->shader_preset, st->shader_strength);
}

int studio_lighting_load(StudioLightingState *st, const char *scene_path) {
  if (!st || !scene_path || !scene_path[0])
    return -1;
  char path[1024];
  if (SDL_snprintf(path, sizeof(path), "%s.lighting", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof(line), fp) ||
      SDL_strncmp(line, "mathot-lighting-v1", 18) != 0 ||
      (line[18] != '\n' && line[18] != '\r' && line[18] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioLightingState loaded = studio_lighting_defaults();
  int expected_lights = -1;
  bool ok = true;
  while (ok && fgets(line, sizeof(line), fp)) {
    size_t len = SDL_strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      line[--len] = '\0';
    if (len == 0)
      continue;
    if (SDL_strncmp(line, "enabled=", 8) == 0) {
      int v = -1;
      if (sscanf(line + 8, "%d", &v) != 1 || (v != 0 && v != 1)) {
        ok = false;
        break;
      }
      loaded.enabled = v != 0;
    } else if (SDL_strncmp(line, "ambient=", 8) == 0) {
      float a = 0.0f;
      unsigned hex = 0;
      if (sscanf(line + 8, "%f %x", &a, &hex) != 2 || !isfinite(a) ||
          a < 0.05f || a > 1.0f || hex > 0xFFFFFFU) {
        ok = false;
        break;
      }
      loaded.ambient = a;
      loaded.ambient_hex = (uint32_t)hex;
    } else if (SDL_strncmp(line, "shadows=", 8) == 0) {
      int en = -1;
      float s_str = 0.0f;
      if (sscanf(line + 8, "%d %f", &en, &s_str) != 2 || (en != 0 && en != 1) ||
          !isfinite(s_str) || s_str < 0.0f || s_str > 1.0f) {
        ok = false;
        break;
      }
      loaded.shadows_enabled = en != 0;
      loaded.shadow_strength = s_str;
    } else if (SDL_strncmp(line, "shader=", 7) == 0) {
      int pr = -1, gpu = -1;
      float s_str = 0.0f;
      if (sscanf(line + 7, "%d %f %d", &pr, &s_str, &gpu) != 3 || pr < 0 ||
          pr >= STUDIO_SHADER_COUNT || !isfinite(s_str) || s_str < 0.0f ||
          s_str > 1.0f || (gpu != 0 && gpu != 1)) {
        ok = false;
        break;
      }
      loaded.shader_preset = (StudioShaderPreset)pr;
      loaded.shader_strength = s_str;
      loaded.gpu_post_fx = gpu != 0;
    } else if (SDL_strncmp(line, "lights=", 7) == 0) {
      int n = -1;
      if (expected_lights >= 0 || sscanf(line + 7, "%d", &n) != 1 || n < 0 ||
          n > 10000) {
        ok = false;
        break;
      }
      expected_lights = n;
    } else if (SDL_strncmp(line, "light|", 6) == 0) {
      unsigned long long nid = 0;
      int kind_i = -1, cast_i = -1, en_i = -1;
      float px = 0.0f, py = 0.0f, rad = 0.0f, inten = 0.0f;
      unsigned hex = 0;
      if (sscanf(line + 6, "%llu|%d|%f|%f|%f|%f|%x|%d|%d", &nid, &kind_i, &px,
                 &py, &rad, &inten, &hex, &cast_i, &en_i) != 9 ||
          (kind_i != 0 && kind_i != 1) || !isfinite(px) || !isfinite(py) ||
          !isfinite(rad) || !isfinite(inten) || rad < 0.25f || rad > 50.0f ||
          inten < 0.0f || inten > 3.0f || hex > 0xFFFFFFU ||
          (cast_i != 0 && cast_i != 1) || (en_i != 0 && en_i != 1)) {
        ok = false;
        break;
      }
      StudioLight l = {.node_id = (uint64_t)nid,
                       .kind = (StudioLightKind)kind_i,
                       .position = {px, py},
                       .radius = rad,
                       .intensity = inten,
                       .color_hex = (uint32_t)hex,
                       .cast_shadows = cast_i != 0,
                       .enabled = en_i != 0};
      if (studio_lighting_add(&loaded, l) < 0) {
        ok = false;
        break;
      }
    } else {
      ok = false;
      break;
    }
  }
  fclose(fp);
  if (!ok || (expected_lights >= 0 && loaded.count != expected_lights)) {
    studio_lighting_free(&loaded);
    return -1;
  }
  studio_lighting_move(st, &loaded);
  return 1;
}

static MtEditorScene *sdk_scene(MtSdk2D *sdk) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s)
    return NULL;
  return s->app.playing ? &s->app.preview.runtime : &s->app.scene;
}

static const MtEditorScene *sdk_scene_const(const MtSdk2D *sdk) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s)
    return NULL;
  return s->app.playing ? &s->app.preview.runtime : &s->app.scene;
}

static size_t sdk_node_count(const MtSdk2D *sdk) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  return sc ? sc->count : 0;
}

static uint64_t sdk_node_id_at(const MtSdk2D *sdk, size_t index) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  return (sc && index < sc->count) ? sc->nodes[index].id : 0ULL;
}

static uint64_t sdk_node_find(const MtSdk2D *sdk, const char *name) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc || !name || !name[0])
    return 0ULL;
  for (size_t i = 0; i < sc->count; ++i) {
    if (SDL_strcmp(sc->nodes[i].name, name) == 0)
      return sc->nodes[i].id;
  }
  return 0ULL;
}

static MtSdkVec2 sdk_node_get_pos(const MtSdk2D *sdk, uint64_t id) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc)
    return (MtSdkVec2){0.0f, 0.0f};
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return (MtSdkVec2){sc->nodes[i].transform.translation.x,
                         sc->nodes[i].transform.translation.y};
  }
  return (MtSdkVec2){0.0f, 0.0f};
}

static bool sdk_node_set_pos(MtSdk2D *sdk, uint64_t id, MtSdkVec2 pos) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? sim_find_node_by_id(sc, id) : NULL;
  if (!n || !isfinite(pos.x) || !isfinite(pos.y))
    return false;
  n->transform.translation = (MtVec2){pos.x, pos.y};
  return true;
}

static MtSdkVec2 sdk_node_get_scale(const MtSdk2D *sdk, uint64_t id) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc)
    return (MtSdkVec2){1.0f, 1.0f};
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return (MtSdkVec2){sc->nodes[i].transform.scale.x,
                         sc->nodes[i].transform.scale.y};
  }
  return (MtSdkVec2){1.0f, 1.0f};
}

static bool sdk_node_set_scale(MtSdk2D *sdk, uint64_t id, MtSdkVec2 scale) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? sim_find_node_by_id(sc, id) : NULL;
  if (!n || !isfinite(scale.x) || !isfinite(scale.y) || scale.x == 0.0f ||
      scale.y == 0.0f)
    return false;
  n->transform.scale = (MtVec2){scale.x, scale.y};
  return true;
}

static float sdk_node_get_rot(const MtSdk2D *sdk, uint64_t id) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc)
    return 0.0f;
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return sc->nodes[i].transform.radians;
  }
  return 0.0f;
}

static bool sdk_node_set_rot(MtSdk2D *sdk, uint64_t id, float radians) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? sim_find_node_by_id(sc, id) : NULL;
  if (!n || !isfinite(radians))
    return false;
  n->transform.radians = radians;
  return true;
}

static bool sdk_node_set_visible(MtSdk2D *sdk, uint64_t id, bool visible) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? sim_find_node_by_id(sc, id) : NULL;
  if (!n)
    return false;
  n->visible = visible;
  return true;
}

static bool sdk_input_held(const MtSdk2D *sdk, const char *action) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_input_map_held(&s->input_map, action) : false;
}

static bool sdk_input_pressed(const MtSdk2D *sdk, const char *action) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_input_map_pressed(&s->input_map, action) : false;
}

static bool sdk_input_released(const MtSdk2D *sdk, const char *action) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_input_map_released(&s->input_map, action) : false;
}

static MtSdkVec2 sdk_input_axis2d(const MtSdk2D *sdk, const char *nx,
                                  const char *px, const char *ny,
                                  const char *py) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s)
    return (MtSdkVec2){0.0f, 0.0f};
  const MtVec2 v = studio_input_map_axis2d(&s->input_map, nx, px, ny, py);
  return (MtSdkVec2){v.x, v.y};
}

static bool sdk_tile_is_solid(const MtSdk2D *sdk, float wx, float wy) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s)
    return false;
  const int col = (int)floorf(wx) + MT_EDITOR_TILE_COLS / 2;
  const int row = (int)floorf(wy) + MT_EDITOR_TILE_ROWS / 2;
  if (col < 0 || row < 0 || col >= MT_EDITOR_TILE_COLS ||
      row >= MT_EDITOR_TILE_ROWS)
    return false;
  const int idx = row * MT_EDITOR_TILE_COLS + col;
  return s->tiles.col[idx] != 0 || s->app.tiles[idx] == 2;
}

static bool sdk_nav_step_towards(MtSdk2D *sdk, uint64_t agent_id,
                                 uint64_t target_id, float speed, float dt) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  MtEditorScene *sc = sdk_scene(sdk);
  if (!s || !sc || dt <= 0.0f || speed <= 0.0f)
    return false;
  MtEditorNode *ag = sim_find_node_by_id(sc, agent_id);
  const MtEditorNode *tg = sim_find_node_by_id(sc, target_id);
  if (!ag || !tg)
    return false;
  const int hw = MT_EDITOR_TILE_COLS / 2;
  const int hh = MT_EDITOR_TILE_ROWS / 2;
  uint8_t blocked[MT_EDITOR_TILE_CELLS];
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    blocked[i] = (s->tiles.col[i] != 0 || s->app.tiles[i] == 2) ? 1U : 0U;
  const StudioGridCell start = {
      SDL_clamp((int)floorf(ag->transform.translation.x) + hw, 0,
                MT_EDITOR_TILE_COLS - 1),
      SDL_clamp((int)floorf(ag->transform.translation.y) + hh, 0,
                MT_EDITOR_TILE_ROWS - 1)};
  const StudioGridCell goal = {
      SDL_clamp((int)floorf(tg->transform.translation.x) + hw, 0,
                MT_EDITOR_TILE_COLS - 1),
      SDL_clamp((int)floorf(tg->transform.translation.y) + hh, 0,
                MT_EDITOR_TILE_ROWS - 1)};
  const int len =
      studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS, MT_EDITOR_TILE_ROWS,
                             start, goal, s->nav_path, 64);
  s->nav_path_len = len;
  if (len <= 1)
    return false;
  const MtVec2 wp = {(float)(s->nav_path[1].x - hw) + 0.5f,
                     (float)(s->nav_path[1].y - hh) + 0.5f};
  const float dx = wp.x - ag->transform.translation.x;
  const float dy = wp.y - ag->transform.translation.y;
  const float d = hypotf(dx, dy);
  if (d > 0.001f) {
    const float st = fminf(d, speed * dt);
    ag->transform.translation.x += (dx / d) * st;
    ag->transform.translation.y += (dy / d) * st;
  }
  return true;
}

static void sdk_camera_shake(MtSdk2D *sdk, float trauma) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    studio_camera2d_add_trauma(&s->camera2d, trauma);
}

static void sdk_camera_follow(MtSdk2D *sdk, uint64_t node_id) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    s->camera2d.follow_node_id = (uint32_t)node_id;
}

static void sdk_particles_burst(MtSdk2D *sdk, int emitter_idx, int count) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    studio_particles_burst(&s->particle_bank, emitter_idx, count);
}

static bool sdk_audio_cue(MtSdk2D *sdk, const char *event_name, MtSdkVec2 pos,
                          bool spatial) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return s ? studio_play_spatial_cue(s, event_name, (MtVec2){pos.x, pos.y},
                                     spatial)
           : false;
}

static bool sdk_fsm_trigger(MtSdk2D *sdk, uint32_t node_id,
                            const char *event_name) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return s ? studio_fsm_trigger(&s->fsm_bank, node_id, event_name) : false;
}

static const char *sdk_fsm_state(const MtSdk2D *sdk, uint32_t node_id) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_fsm_state(&s->fsm_bank, node_id) : NULL;
}

static bool sdk_ui_set_text(MtSdk2D *sdk, const char *widget_name,
                            const char *text) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s || !widget_name || !text)
    return false;
  for (int i = 0; i < s->game_ui.count; ++i) {
    if (SDL_strcmp(s->game_ui.items[i].name, widget_name) == 0) {
      SDL_strlcpy(s->game_ui.items[i].text, text,
                  sizeof s->game_ui.items[i].text);
      return true;
    }
  }
  return false;
}

static bool sdk_ui_set_value(MtSdk2D *sdk, const char *widget_name, float val) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s || !widget_name || !isfinite(val))
    return false;
  for (int i = 0; i < s->game_ui.count; ++i) {
    if (SDL_strcmp(s->game_ui.items[i].name, widget_name) == 0) {
      s->game_ui.items[i].value = val;
      return true;
    }
  }
  return false;
}

static void sdk_score_add(MtSdk2D *sdk, int64_t delta) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    s->app.preview_score += delta;
}

static int64_t sdk_score_get(const MtSdk2D *sdk) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? s->app.preview_score : 0;
}

static bool sdk_switch_scene(MtSdk2D *sdk, const char *scene_name) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return (s && scene_name && scene_name[0])
             ? switch_runtime_scene(s, scene_name)
             : false;
}

static void sdk_log_info(MtSdk2D *sdk, const char *message) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s && message)
    studio_status(s, message);
}

void studio_sdk2d_bind_host(Studio *s) {
  if (!s)
    return;
  s->sdk2d_host = (MtSdk2D){.abi_version = MT_SDK2D_ABI_V1,
                            .host_priv = s,
                            .node_count = sdk_node_count,
                            .node_id_at = sdk_node_id_at,
                            .node_find = sdk_node_find,
                            .node_get_pos = sdk_node_get_pos,
                            .node_set_pos = sdk_node_set_pos,
                            .node_get_scale = sdk_node_get_scale,
                            .node_set_scale = sdk_node_set_scale,
                            .node_get_rot = sdk_node_get_rot,
                            .node_set_rot = sdk_node_set_rot,
                            .node_set_visible = sdk_node_set_visible,
                            .input_held = sdk_input_held,
                            .input_pressed = sdk_input_pressed,
                            .input_released = sdk_input_released,
                            .input_axis2d = sdk_input_axis2d,
                            .tile_is_solid = sdk_tile_is_solid,
                            .nav_step_towards = sdk_nav_step_towards,
                            .camera_shake = sdk_camera_shake,
                            .camera_follow = sdk_camera_follow,
                            .particles_burst = sdk_particles_burst,
                            .audio_cue = sdk_audio_cue,
                            .fsm_trigger = sdk_fsm_trigger,
                            .fsm_state = sdk_fsm_state,
                            .ui_set_text = sdk_ui_set_text,
                            .ui_set_value = sdk_ui_set_value,
                            .score_add = sdk_score_add,
                            .score_get = sdk_score_get,
                            .switch_scene = sdk_switch_scene,
                            .log_info = sdk_log_info};
}

static bool quick_save_path(const Studio *s, char *out, size_t cap) {
  if (s && s->has_project && s->project_dir[0]) {
    char saves_dir[1100];
    if (SDL_snprintf(saves_dir, sizeof saves_dir, "%s/saves", s->project_dir) <
        (int)sizeof saves_dir)
      (void)SDL_CreateDirectory(saves_dir);
    return SDL_snprintf(out, cap, "%s/saves/quick.mtsave", s->project_dir) <
           (int)cap;
  }
  return SDL_snprintf(out, cap, "/tmp/mathot_quicksave.mtsave") < (int)cap;
}

bool studio_save_slot_capture(const Studio *s, StudioSaveSlot *out) {
  if (!s || !out)
    return false;
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  StudioSaveSlot slot;
  studio_save_slot_init(&slot);
  slot.version = STUDIO_SAVE_VERSION_V2;
  SDL_strlcpy(slot.scene_name, s->scene_path[0] ? s->scene_path : "sample",
              sizeof slot.scene_name);
  if (sc->count > 0)
    slot.player_pos = sc->nodes[sc->count - 1].transform.translation;
  char val[64];
  SDL_snprintf(val, sizeof val, "%lld", (long long)s->app.preview_score);
  (void)studio_save_slot_set(&slot, "score", val);
  for (int i = 0; i < s->fsm_bank.count && i < 8; ++i) {
    char key[32];
    SDL_snprintf(key, sizeof key, "fsm_%u", s->fsm_bank.items[i].node_id);
    (void)studio_save_slot_set(&slot, key, s->fsm_bank.items[i].current_state);
  }
  for (int i = 0; i < s->rule_vars.count && i < 8; ++i) {
    char key[32];
    SDL_snprintf(key, sizeof key, "rv_%s", s->rule_vars.items[i].name);
    SDL_snprintf(val, sizeof val, "%lld",
                 (long long)s->rule_vars.items[i].value);
    (void)studio_save_slot_set(&slot, key, val);
  }
  for (size_t i = 0; i < sc->count && i < 8U; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    char key[32];
    SDL_snprintf(key, sizeof key, "n_%llu", (unsigned long long)n->id);
    SDL_snprintf(val, sizeof val, "%.6f %.6f %d",
                 (double)n->transform.translation.x,
                 (double)n->transform.translation.y, n->visible ? 1 : 0);
    (void)studio_save_slot_set(&slot, key, val);
  }
  *out = slot;
  return true;
}

bool studio_save_slot_apply(Studio *s, const StudioSaveSlot *slot) {
  if (!s || !slot)
    return false;
  MtEditorScene *sc = s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  if (sc->count > 0)
    sc->nodes[sc->count - 1].transform.translation = slot->player_pos;
  for (int vi = 0; vi < slot->var_count; ++vi) {
    const char *k = slot->vars[vi].key;
    const char *v = slot->vars[vi].value;
    if (SDL_strncmp(k, "n_", 2) == 0) {
      char *endp = NULL;
      const unsigned long long id = SDL_strtoull(k + 2, &endp, 10);
      if (endp == k + 2 || *endp != '\0' || id == 0ULL)
        return false;
      float nx = 0.0f;
      float ny = 0.0f;
      int vis = 1;
      int nread = 0;
      if (sscanf(v, "%f %f %d%n", &nx, &ny, &vis, &nread) != 3 ||
          v[nread] != '\0' || !isfinite(nx) || !isfinite(ny) ||
          (vis != 0 && vis != 1)) {
        return false;
      }
      MtEditorNode *n = sim_find_node_by_id(sc, (uint64_t)id);
      if (n) {
        n->transform.translation = (MtVec2){nx, ny};
        n->visible = vis != 0;
      }
    } else if (SDL_strncmp(k, "vis_", 4) == 0) {
      char *endp = NULL;
      const unsigned long long id = SDL_strtoull(k + 4, &endp, 10);
      if (endp == k + 4 || *endp != '\0' || id == 0ULL)
        return false;
      const int vis = (int)SDL_strtol(v, NULL, 10);
      MtEditorNode *n = sim_find_node_by_id(sc, (uint64_t)id);
      if (n)
        n->visible = vis != 0;
    }
  }
  for (int ri = 0; ri < s->studio_rule_count; ++ri) {
    if (s->studio_rules[ri].target_id != 0U) {
      const MtEditorNode *tn =
          sim_find_node_by_id(sc, (uint64_t)s->studio_rules[ri].target_id);
      if (tn && !tn->visible) {
        s->studio_rules[ri].consumed = true;
        s->studio_rules[ri].contact_latch = true;
      }
    }
  }
  for (int pi = 0; pi < s->physics_runtime_count; ++pi) {
    s->physics_runtime[pi].velocity = (MtVec2){0.0f, 0.0f};
    s->physics_runtime[pi].hit_last_step = false;
  }
  const char *score_str = studio_save_slot_get(slot, "score");
  if (score_str)
    s->app.preview_score = SDL_strtoll(score_str, NULL, 10);
  for (int i = 0; i < s->fsm_bank.count; ++i) {
    char key[32];
    SDL_snprintf(key, sizeof key, "fsm_%u", s->fsm_bank.items[i].node_id);
    const char *st = studio_save_slot_get(slot, key);
    if (st && st[0])
      SDL_strlcpy(s->fsm_bank.items[i].current_state, st,
                  sizeof s->fsm_bank.items[i].current_state);
  }
  bool has_rv = false;
  for (int vi = 0; vi < slot->var_count; ++vi) {
    if (SDL_strncmp(slot->vars[vi].key, "rv_", 3) == 0 &&
        slot->vars[vi].key[3] != '\0') {
      has_rv = true;
      break;
    }
  }
  if (has_rv) {
    s->rule_vars.count = 0;
    for (int vi = 0; vi < slot->var_count; ++vi) {
      if (SDL_strncmp(slot->vars[vi].key, "rv_", 3) == 0 &&
          slot->vars[vi].key[3] != '\0') {
        (void)studio_var_set(s, slot->vars[vi].key + 3,
                             SDL_strtoll(slot->vars[vi].value, NULL, 10));
      }
    }
  }
  return true;
}

bool studio_quick_save_game(Studio *s) {
  if (!s)
    return false;
  StudioSaveSlot slot;
  if (!studio_save_slot_capture(s, &slot))
    return false;
  char path[1150];
  if (!quick_save_path(s, path, sizeof path))
    return false;
  if (!studio_save_slot_write_versioned(&slot, STUDIO_SAVE_VERSION_V2, path)) {
    studio_status(s, "Quick save failed.");
    return false;
  }
  s->quick_save = slot;
  s->quick_save_valid = true;
  studio_status(s, "Quick save written (F5).");
  return true;
}

bool studio_quick_load_game(Studio *s) {
  if (!s)
    return false;
  char path[1150];
  if (!quick_save_path(s, path, sizeof path))
    return false;
  StudioSaveSlot slot;
  studio_save_slot_init(&slot);
  if (studio_save_slot_read_migrated(&slot, path, STUDIO_SAVE_VERSION_V2) !=
      1) {
    studio_status(s, "No valid quick save found (press F5 first).");
    return false;
  }
  if (!studio_save_slot_apply(s, &slot)) {
    studio_status(s, "Quick save data invalid.");
    return false;
  }
  s->quick_save = slot;
  s->quick_save_valid = true;
  studio_status(s, "Quick save loaded (F6).");
  return true;
}

bool studio_execute_ui_action(Studio *s, const char *action) {
  if (!s || !action || !action[0])
    return false;
  /* Sahne geçişi düğmeyi ve içindeki eylem metnini serbest bırakabilir. */
  char saved_action[sizeof s->game_ui_last_action];
  if (SDL_strlcpy(saved_action, action, sizeof saved_action) >=
      sizeof saved_action)
    return false;
  action = saved_action;
  bool ok = false;
  if (SDL_strcmp(action, "restart") == 0) {
    if (s->app.playing && s->scene_path[0]) {
      const char *relative = s->scene_path;
      const size_t len = SDL_strlen(s->project_dir);
      if (s->runtime_scene_switched && s->switched_scene[0] &&
          SDL_strcmp(s->switched_scene, "restart") != 0)
        relative = s->switched_scene;
      else if (len && SDL_strncmp(relative, s->project_dir, len) == 0 &&
               (relative[len] == '/' || relative[len] == '\\'))
        relative += len + 1;
      ok = switch_runtime_scene(s, relative);
    } else {
      s->app.preview_score = 0;
      ok = true;
    }
  } else if (SDL_strncmp(action, "scene:", 6) == 0 && s->app.playing) {
    ok = switch_runtime_scene(s, action + 6);
  } else if (SDL_strncmp(action, "fsm:", 4) == 0) {
    for (int i = 0; i < s->fsm_bank.count; ++i)
      ok = studio_fsm_trigger(&s->fsm_bank, s->fsm_bank.items[i].node_id,
                              action + 4) ||
           ok;
  } else if (SDL_strncmp(action, "audio:", 6) == 0) {
    ok = studio_play_spatial_cue(s, action + 6, s->app.camera.position, false);
  } else if (SDL_strcmp(action, "save_slot") == 0) {
    ok = studio_quick_save_game(s);
  } else if (SDL_strcmp(action, "load_slot") == 0) {
    ok = studio_quick_load_game(s);
  } else if (SDL_strcmp(action, "shake") == 0) {
    studio_camera2d_add_trauma(&s->camera2d, 0.7f);
    ok = true;
  } else if (SDL_strcmp(action, "pause") == 0) {
    studio_debug_set_paused(&s->live_debugger, !s->live_debugger.paused);
    ok = true;
  } else if (SDL_strcmp(action, "continue") == 0) {
    studio_debug_set_paused(&s->live_debugger, false);
    studio_status(s, "HUD action: Continue");
    ok = true;
  } else {
    studio_status(s, action);
    ok = true;
  }
  if (ok) {
    s->game_ui_activations++;
    SDL_strlcpy(s->game_ui_last_action, action, sizeof s->game_ui_last_action);
  }
  return ok;
}

bool studio_c23_init_project_script(Studio *s) {
  if (!s || !s->has_project || !s->project_dir[0]) {
    if (s)
      studio_status(s, "Open or create a project to initialize C23 SDK.");
    return false;
  }
  char hdr_src[1150] = {0};
  const char *base = SDL_GetBasePath();
  if (base) {
    SDL_snprintf(hdr_src, sizeof hdr_src, "%seditor-data/mathot_sdk2d.h", base);
    if (!SDL_GetPathInfo(hdr_src, NULL))
      SDL_snprintf(hdr_src, sizeof hdr_src, "examples/studio/mathot_sdk2d.h");
  }
  char script_path[1150];
  if (!studio_c23_init_script(s->project_dir, hdr_src, script_path,
                              sizeof script_path)) {
    studio_status(s, "Failed to initialize C23 game_module.c template.");
    return false;
  }
  studio_status(s, "Initialized scripts/game_module.c (C23 SDK).");
  return true;
}

bool studio_c23_build_and_reload_project(Studio *s) {
  if (!s || !s->has_project || !s->project_dir[0]) {
    if (s)
      studio_status(s, "Open or create a project before building C23 module.");
    return false;
  }
  char scripts_dir[1100], script_path[1150], out_so[1150], err_buf[256];
#ifdef _WIN32
  const char *so_name = "game_module.dll";
#else
  const char *so_name = "game_module.so";
#endif
  if (SDL_snprintf(scripts_dir, sizeof scripts_dir, "%s/scripts",
                   s->project_dir) >= (int)sizeof scripts_dir ||
      SDL_snprintf(script_path, sizeof script_path, "%s/game_module.c",
                   scripts_dir) >= (int)sizeof script_path ||
      SDL_snprintf(out_so, sizeof out_so, "%s/%s", scripts_dir, so_name) >=
          (int)sizeof out_so)
    return false;
  if (!SDL_GetPathInfo(script_path, NULL) && !studio_c23_init_project_script(s))
    return false;
  if (!studio_c23_compile_so(script_path, scripts_dir, out_so, err_buf,
                             sizeof err_buf)) {
    studio_status(s, err_buf[0] ? err_buf : "C23 compile failed.");
    return false;
  }
  studio_sdk2d_bind_host(s);
  if (!studio_hot_module_load_so(&s->hot_module, out_so, &s->sdk2d_host)) {
    studio_status(s, "C23 module compiled but failed to hot-load.");
    return false;
  }
  char msg[128];
  SDL_snprintf(msg, sizeof msg, "C23 module loaded (gen=%u).",
               (unsigned)s->hot_module.reload_generation);
  studio_status(s, msg);
  return true;
}

void studio_runtime_shutdown(Studio *s) {
  if (!s)
    return;
  if (s->app.playing) {
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }
  studio_replay_free(&s->replay);
  studio_asset_reg_free(&s->asset_registry);
  studio_hot_module_unload(&s->hot_module);
  studio_fsm_free(&s->fsm_bank);
  studio_particles_free(&s->particle_bank);
  studio_audio_stop_all(s);
  studio_audio_mixer_free(&s->audio_mixer);
  studio_game_ui_free(&s->game_ui);
  studio_input_map_free(&s->input_map);
  studio_lighting_free(&s->lighting);
  studio_timeline_runtime_free(s);
  studio_timeline_bank_free(&s->timeline_bank);
  studio_physics_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  mt_editor_scene_free(&s->app.scene);
}

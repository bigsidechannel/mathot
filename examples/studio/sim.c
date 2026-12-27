#include "staging.h"
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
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
  if (studio_rules_checksum(body, body_len) != (uint64_t)expected_sum)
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

bool studio_runtime_start_play(Studio *s) {
  if (!s)
    return false;
  if (!s->app.playing) {
    if (mt_editor_preview_start(&s->app.scene, &s->app.preview) != MT_SUCCESS)
      return false;
    s->app.playing = true;
    s->app.dragging = false;
    s->app.preview_score = 0;
    for (size_t i = 0; i < s->app.rule_count; ++i)
      s->app.rules[i].elapsed_ns = 0;
  }
  studio_anim_runtime_start(s);
  return true;
}

void studio_runtime_shutdown(Studio *s) {
  if (!s)
    return;
  if (s->app.playing) {
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }
  mt_editor_scene_free(&s->app.scene);
}

#include "sim_internal.h"
#include <limits.h>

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
  if (!sim_read_uint(fp, "mode=", MT_ANIM_LOOP, &mode) ||
      !sim_read_uint(fp, "count=", MT_TIMELINE_MAX_FRAMES, &count))
    return false;
  MtEditorTimeline next = {.mode = (MtAnimMode)mode};
  for (size_t i = 0; i < count; ++i) {
    uint64_t idx, ns;
    if (!sim_read_uint(fp, "frame ", UINT32_MAX, &idx) ||
        !sim_read_uint(fp, "", UINT64_MAX, &ns) ||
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
  const int status = sim_open_side(scene_path, ".anim", &fp);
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
    const bool eof_ok = parsed && sim_finish_read(fp);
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
    const bool eof_ok = parsed && sim_finish_read(fp);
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
  out->import_meta = mt_asset_import_meta_legacy();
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
        out->import_meta = m->import_meta;
        out->is_atlas = false;
        out->valid = true;
        return true;
      }
      return false;
    }
    if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
      const StudioAtlas *at = studio_atlas_find(s, src->data.atlas.atlas_path);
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
        out->import_meta = at ? at->import_meta : mt_asset_import_meta_legacy();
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
    out->import_meta = m->import_meta;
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

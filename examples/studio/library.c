#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint64_t extract_node_id_from_msg(const Studio *s, const char *msg) {
  if (!s || !msg)
    return 0U;
  for (size_t i = 0; msg[i] != '\0'; ++i) {
    if (msg[i] != '#' || msg[i + 1] < '0' || msg[i + 1] > '9')
      continue;
    if (i >= 5U && SDL_strncasecmp(msg + i - 5, "Rule ", 5) == 0)
      continue;
    char *endp = NULL;
    const unsigned long long val =
        (unsigned long long)SDL_strtoull(msg + i + 1, &endp, 10);
    if (endp == msg + i + 1 || val == 0ULL)
      continue;
    const uint64_t id = (uint64_t)val;
    for (size_t k = 0; k < s->app.scene.count; ++k) {
      if (s->app.scene.nodes[k].id == id)
        return id;
    }
  }
  return 0U;
}

void studio_status_node(Studio *s, uint64_t node_id, const char *text) {
  const char *msg = text ? text : "";
  SDL_strlcpy(s->app.status, msg, sizeof(s->app.status));
  if (!msg[0])
    return;
  const uint64_t resolved =
      node_id != 0U ? node_id : extract_node_id_from_msg(s, msg);
  const int cap = (int)(sizeof(s->log_lines) / sizeof(s->log_lines[0]));
  if (s->log_count < 0)
    s->log_count = 0;
  if (s->log_count > cap)
    s->log_count = cap;
  if (s->log_count > 0 && SDL_strcmp(s->log_lines[0], msg) == 0) {
    if (s->log_node_ids[0] == 0U && resolved != 0U)
      s->log_node_ids[0] = resolved;
    return;
  }
  const int last = s->log_count < cap ? s->log_count : cap - 1;
  for (int i = last; i > 0; --i) {
    SDL_strlcpy(s->log_lines[i], s->log_lines[i - 1], sizeof(s->log_lines[i]));
    s->log_node_ids[i] = s->log_node_ids[i - 1];
  }
  SDL_strlcpy(s->log_lines[0], msg, sizeof(s->log_lines[0]));
  s->log_node_ids[0] = resolved;
  if (s->log_count < cap)
    s->log_count++;
}

void studio_status(Studio *s, const char *text) {
  studio_status_node(s, 0U, text);
}

static bool lib_contains_icase(const char *hay, const char *needle) {
  if (!needle || !needle[0])
    return true;
  if (!hay || !hay[0])
    return false;
  const size_t nlen = SDL_strlen(needle);
  for (const char *p = hay; *p != '\0'; ++p) {
    size_t k = 0;
    while (k < nlen && p[k] != '\0') {
      unsigned char a = (unsigned char)p[k];
      unsigned char b = (unsigned char)needle[k];
      if (a >= 'A' && a <= 'Z')
        a = (unsigned char)(a + 32);
      if (b >= 'A' && b <= 'Z')
        b = (unsigned char)(b + 32);
      if (a != b)
        break;
      ++k;
    }
    if (k == nlen)
      return true;
  }
  return false;
}

static bool lib_id_is_locked(const Studio *s, uint64_t id) {
  if (!s || !s->locked_ids || s->locked_count <= 0 || id == 0U)
    return false;
  int lo = 0;
  int hi = s->locked_count - 1;
  while (lo <= hi) {
    const int mid = lo + (hi - lo) / 2;
    const uint64_t mid_id = s->locked_ids[mid];
    if (mid_id == id)
      return true;
    if (mid_id < id)
      lo = mid + 1;
    else
      hi = mid - 1;
  }
  return false;
}

const StudioNodeMeta *studio_node_meta_find_const(const Studio *s,
                                                  uint64_t node_id) {
  if (!s || !s->node_meta || s->node_meta_count <= 0 || node_id == 0U)
    return NULL;
  const int count = s->node_meta_count;
  if (node_id - 1U < (uint64_t)count &&
      s->node_meta[node_id - 1U].node_id == node_id)
    return &s->node_meta[node_id - 1U];
  int lo = 0;
  int hi = count - 1;
  while (lo <= hi) {
    const int mid = lo + (hi - lo) / 2;
    const uint64_t mid_id = s->node_meta[mid].node_id;
    if (mid_id == node_id)
      return &s->node_meta[mid];
    if (mid_id < node_id)
      lo = mid + 1;
    else
      hi = mid - 1;
  }
  if (count <= 128 ||
      s->node_meta[0].node_id > s->node_meta[count - 1].node_id) {
    for (int i = 0; i < count; ++i) {
      if (s->node_meta[i].node_id == node_id)
        return &s->node_meta[i];
    }
  }
  return NULL;
}

bool studio_node_layer_visible(const Studio *s, uint64_t node_id) {
  if (!s || s->layer_count <= 0)
    return true;
  const StudioNodeMeta *m = studio_node_meta_find_const(s, node_id);
  if (m && m->layer_index >= 0 && m->layer_index < s->layer_count)
    return s->layers[m->layer_index].visible;
  return true;
}

bool studio_node_matches_query(const Studio *s, const MtEditorNode *n,
                               const char *query, int layer_filter) {
  if (!s || !n)
    return false;
  const StudioNodeMeta *m = studio_node_meta_find_const(s, n->id);
  if (layer_filter >= 0 && layer_filter < s->layer_count) {
    if (!m || m->layer_index != layer_filter)
      return false;
  }
  if (!query || !query[0])
    return true;
  const char *layer_name =
      (m && m->layer_index >= 0 && m->layer_index < s->layer_count)
          ? s->layers[m->layer_index].name
          : NULL;
  if (SDL_strncasecmp(query, "tag:", 4) == 0)
    return m && lib_contains_icase(m->tag, query + 4);
  if (query[0] == '#')
    return m && lib_contains_icase(m->tag, query + 1);
  if (SDL_strncasecmp(query, "layer:", 6) == 0)
    return layer_name && lib_contains_icase(layer_name, query + 6);
  if (query[0] == '@')
    return layer_name && lib_contains_icase(layer_name, query + 1);
  if (SDL_strncasecmp(query, "locked:", 7) == 0 ||
      SDL_strncasecmp(query, "lock:", 5) == 0) {
    const bool layer_lk = m && m->layer_index >= 0 &&
                          m->layer_index < s->layer_count &&
                          s->layers[m->layer_index].locked;
    return lib_id_is_locked(s, n->id) || layer_lk;
  }
  if (lib_contains_icase(n->name, query))
    return true;
  if (m && lib_contains_icase(m->tag, query))
    return true;
  if (layer_name && lib_contains_icase(layer_name, query))
    return true;
  return false;
}

uint32_t studio_estimate_memory_kb(const Studio *s) {
  if (!s)
    return 0U;
  size_t bytes = sizeof(*s);
  bytes += s->app.scene.capacity * sizeof(MtEditorNode);
  bytes += s->app.preview.runtime.capacity * sizeof(MtEditorNode);
  bytes += (size_t)(s->anim_bank.capacity > 0 ? s->anim_bank.capacity : 0) *
           sizeof(StudioAnimClip);
  bytes +=
      (size_t)(s->physics_bank.capacity > 0 ? s->physics_bank.capacity : 0) *
      sizeof(StudioCollider);
  bytes +=
      (size_t)(s->timeline_bank.capacity > 0 ? s->timeline_bank.capacity : 0) *
      sizeof(StudioNodeTimeline);
  bytes += (size_t)(s->lighting.capacity > 0 ? s->lighting.capacity : 0) *
           sizeof(StudioLight);
  bytes += (size_t)(s->game_ui.capacity > 0 ? s->game_ui.capacity : 0) *
           sizeof(StudioUiWidget);
  bytes +=
      (size_t)(s->audio_mixer.cue_capacity > 0 ? s->audio_mixer.cue_capacity
                                               : 0) *
      sizeof(StudioAudioCue);
  bytes += (size_t)(s->particle_bank.emitter_capacity > 0
                        ? s->particle_bank.emitter_capacity
                        : 0) *
           sizeof(StudioParticleEmitter);
  bytes += (size_t)(s->particle_bank.pool_capacity > 0
                        ? s->particle_bank.pool_capacity
                        : 0) *
           sizeof(StudioParticle);
  bytes += (size_t)(s->fsm_bank.capacity > 0 ? s->fsm_bank.capacity : 0) *
           sizeof(StudioNodeFsm);
  bytes += (size_t)(s->asset_registry.capacity > 0 ? s->asset_registry.capacity
                                                   : 0) *
           sizeof(StudioAssetRecord);
  bytes += s->replay.log.capacity * sizeof(MtKeyEvent);
  bytes += s->tree_capacity * 32U;
  bytes += s->multi_sel_capacity * sizeof(uint64_t);
  bytes += s->locked_ids_capacity * sizeof(uint64_t);
  bytes += s->tree_collapsed_capacity * sizeof(uint64_t);
  bytes += s->prefab_refs_capacity * sizeof(StudioPrefabRef);
  bytes += s->layers_capacity * sizeof(StudioLayer);
  bytes += s->node_meta_capacity * sizeof(StudioNodeMeta);
  const size_t kb = (bytes + 1023U) / 1024U;
  return kb > 0U ? (uint32_t)kb : 1U;
}

int studio_glyph(Uint32 ch) {
  if (ch >= 32 && ch < 127)
    return (int)ch - 32;
  const char *p = "çğıöşüÇĞİÖŞÜ°×·…";
  for (int n = 95; *p; ++n)
    if (SDL_StepUTF8(&p, NULL) == ch)
      return n;
  return '?' - 32;
}

static SDL_Surface *read_png(const char *path) {
  SDL_Surface *src = SDL_LoadPNG(path);
  if (!src)
    return NULL;
  SDL_Surface *rgba = SDL_ConvertSurface(src, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(src);
  return rgba;
}

static bool upload(Studio *s, SDL_Surface *src, MtTexture *out) {
  return src && src->pitch == src->w * 4 &&
         mt_texture_create(
             s->renderer,
             (MtImage){(unsigned)src->w, (unsigned)src->h, src->pixels},
             out) == MT_SUCCESS;
}

static SDL_Surface *builtin(const char *name) {
  char path[4096];
  const char *root = SDL_GetBasePath();
  if (!root || SDL_snprintf(path, sizeof(path), "%seditor-data/%s.png", root,
                            name) >= (int)sizeof(path))
    return NULL;
  return read_png(path);
}

// Her hücreyi bir kez yükle. Oyun çalışırken dosya erişimi gerekmez.
static bool sheet(Studio *s, bool icons) {
  SDL_Surface *src = builtin(icons ? "icons" : "type");
  const int h = icons ? 24 : 26, cols = icons ? ICONS : 16;
  if (!src || src->w != cols * 24 || src->h != (icons ? 24 : 624)) {
    SDL_DestroySurface(src);
    return false;
  }
  SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
  SDL_Surface *cell = SDL_CreateSurface(24, h, SDL_PIXELFORMAT_RGBA32);
  bool ok = cell != NULL;
  for (int i = 0; ok && i < (icons ? ICONS : 3 * GLYPHS); ++i) {
    const SDL_Rect r = {i % cols * 24, i / cols * h, 24, h};
    ok = SDL_BlitSurface(src, &r, cell, NULL);
    if (!ok)
      break;
    if (icons)
      ok = upload(s, cell, &s->icons[i]);
    else {
      Uint8 *pixel = cell->pixels;
      s->advances[i / GLYPHS][i % GLYPHS] = pixel[3];
      if (!pixel[3] || i % GLYPHS == 0)
        continue;
      pixel[3] = 0;
      ok = upload(s, cell, &s->glyph[i / GLYPHS][i % GLYPHS]);
    }
  }
  SDL_DestroySurface(cell);
  SDL_DestroySurface(src);
  return ok;
}

Media *studio_find(Studio *s, const char *path) {
  for (int i = 0; i < s->count; ++i)
    if (SDL_strcmp(path, s->media[i].path) == 0)
      return &s->media[i];
  return NULL;
}

static bool extension(const char *path, const char *suffix) {
  const char *dot = SDL_strrchr(path, '.');
  return dot && SDL_strcasecmp(dot, suffix) == 0;
}

static bool decode(Studio *s, Media *m, const char *path) {
  if (m->audio) {
    SDL_AudioSpec spec;
    Uint8 *buf = NULL;
    Uint32 len = 0;
    bool ok = SDL_LoadWAV(path, &spec, &buf, &len) && len > 0;
    SDL_free(buf);
    return ok;
  }
  SDL_Surface *image = read_png(path);
  bool ok = upload(s, image, &m->texture);
  if (ok)
    m->aspect = (float)image->w / (float)image->h;
  SDL_DestroySurface(image);
  return ok;
}

static bool full_path(const Studio *s, const char *rel, char *out, size_t cap) {
  if (s->has_project && s->project_dir[0])
    return SDL_snprintf(out, cap, "%s/%s", s->project_dir, rel) < (int)cap;
  return SDL_snprintf(out, cap, "%s", rel) < (int)cap;
}

static void add_file(Studio *s, const char *file, const char *src) {
  if (s->count >= LIB_MAX) {
    studio_status(s, "Asset library limit reached.");
    return;
  }
  Media m = {.audio = extension(file, ".wav")};
  if (!m.audio && !extension(file, ".png")) {
    studio_status(s, "Select a PNG or WAV file.");
    return;
  }
  if (SDL_snprintf(m.path, sizeof(m.path), "assets/%s", file) >=
          (int)sizeof(m.path) ||
      SDL_strpbrk(file, "|\r\n") != NULL) {
    studio_status(s, "Invalid file name.");
    return;
  }
  const char *base = file;
  for (const char *p = file; *p; ++p)
    if (*p == '/' || *p == '\\')
      base = p + 1;
  SDL_strlcpy(m.name, base, sizeof(m.name));
  char *dot = SDL_strrchr(m.name, '.');
  if (dot)
    *dot = '\0';
  if (studio_find(s, m.path)) {
    studio_status(s, "Asset name is already in use.");
    return;
  }
  char dst[1280];
  char dir[1280];
  if (!full_path(s, m.path, dst, sizeof(dst)) ||
      !full_path(s, "assets", dir, sizeof(dir))) {
    studio_status(s, "Asset path is too long.");
    return;
  }
  m.broken = !decode(s, &m, src ? src : dst);
  if (src) {
    if (m.broken) {
      studio_status(s, "Failed to decode file.");
      return;
    }
    SDL_PathInfo info;
    if (!SDL_CreateDirectory(dir) || SDL_GetPathInfo(dst, &info) ||
        !SDL_CopyFile(src, dst)) {
      if (m.texture.id)
        mt_texture_release(s->renderer, m.texture);
      studio_status(s, "Failed to copy file. Check name or folder.");
      return;
    }
    s->filter = 0;
    s->offset =
        s->has_project ? SDL_max(0, s->count - s->builtin_count) : s->count;
    if (!m.audio && !m.broken)
      s->selected_asset = s->count;
    studio_status(s, "Asset added to assets folder.");
  }
  s->media[s->count++] = m;
  if (src) {
    studio_refresh_folders(s);
    (void)studio_asset_sync_registry(s);
  }
}

void studio_import(Studio *s, const char *path) {
  if (!s || !path || !path[0])
    return;
  const size_t len = SDL_strlen(path);
  if ((len > 6 && SDL_strcasecmp(path + len - 6, ".atlas") == 0) ||
      (len > 11 && SDL_strcasecmp(path + len - 11, ".atlas.json") == 0)) {
    (void)studio_atlas_import(s, path);
    return;
  }
  const char *file = path;
  for (const char *p = path; *p; ++p)
    if (*p == '/' || *p == '\\')
      file = p + 1;
  add_file(s, file, path);
}

void studio_audio_stop_all(Studio *s) {
  if (!s)
    return;
  SDL_DestroyAudioStream(s->sound);
  s->sound = NULL;
  SDL_memset(s->audio_mixer.bus_activity, 0,
             sizeof s->audio_mixer.bus_activity);
  s->audio_mixer.last_stereo = (StudioStereoGain){0.0f, 0.0f};
}

bool studio_listen(Studio *s, const Media *m) {
  SDL_DestroyAudioStream(s->sound);
  s->sound = NULL;
  char full[1280];
  if (!full_path(s, m->path, full, sizeof(full)))
    return false;
  SDL_AudioSpec spec;
  Uint8 *buf = NULL;
  Uint32 len = 0;
  if (!SDL_LoadWAV(full, &spec, &buf, &len))
    return false;
  if (len <= INT_MAX &&
      (SDL_WasInit(SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO)))
    s->sound = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                         &spec, NULL, NULL);
  const float mix_gain =
      s->fx.audio_volume *
      studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX);
  bool ok = s->sound && SDL_SetAudioStreamGain(s->sound, mix_gain) &&
            SDL_PutAudioStreamData(s->sound, buf, (int)len) &&
            SDL_FlushAudioStream(s->sound) &&
            SDL_ResumeAudioStreamDevice(s->sound);
  SDL_free(buf);
  return ok;
}

bool studio_play_spatial_cue(Studio *s, const char *event_name, MtVec2 pos,
                             bool spatial) {
  if (!s || !event_name || !event_name[0])
    return false;
  const int cidx = studio_audio_mixer_find_cue(&s->audio_mixer, event_name);
  StudioAudioBusId bus = STUDIO_BUS_SFX;
  float base_vol = 1.0f;
  float pitch = 1.0f;
  float radius = spatial ? 14.0f : 0.0f;
  const char *asset_path = NULL;
  if (cidx >= 0) {
    const StudioAudioCue *cue = &s->audio_mixer.cues[cidx];
    bus = cue->bus;
    base_vol = cue->volume;
    pitch = cue->pitch > 0.25f ? cue->pitch : 1.0f;
    radius = spatial ? cue->spatial_radius : 0.0f;
    asset_path = cue->asset_path;
  } else {
    for (int i = 0; i < s->count; ++i) {
      if (s->media[i].audio && !s->media[i].broken) {
        asset_path = s->media[i].path;
        break;
      }
    }
  }
  if (!asset_path || !asset_path[0])
    return false;
  const StudioStereoGain sg =
      spatial
          ? studio_audio_mixer_spatial_gain(&s->audio_mixer, bus, base_vol, pos,
                                            radius)
          : (StudioStereoGain){
                studio_audio_mixer_bus_gain(&s->audio_mixer, bus) * base_vol,
                studio_audio_mixer_bus_gain(&s->audio_mixer, bus) * base_vol};
  s->audio_mixer.last_stereo = sg;
  s->audio_mixer.cues_triggered++;
  const float peak = fmaxf(sg.left, sg.right);
  if (peak > s->audio_mixer.bus_activity[bus])
    s->audio_mixer.bus_activity[bus] = fminf(1.0f, peak);
  if (sg.left <= 0.0005f && sg.right <= 0.0005f)
    return true;
  char full[1280];
  if (!full_path(s, asset_path, full, sizeof(full)))
    return false;
  SDL_AudioSpec spec;
  Uint8 *buf = NULL;
  Uint32 len = 0;
  if (!SDL_LoadWAV(full, &spec, &buf, &len) || len == 0) {
    SDL_free(buf);
    return false;
  }
  const int out_freq =
      (int)SDL_clamp(roundf((float)spec.freq * pitch), 8000.0f, 96000.0f);
  const SDL_AudioSpec f32_stereo = {
      .format = SDL_AUDIO_F32, .channels = 2, .freq = out_freq};
  Uint8 *conv = NULL;
  int conv_len = 0;
  if (!SDL_ConvertAudioSamples(&spec, buf, (int)len, &f32_stereo, &conv,
                               &conv_len) ||
      conv_len < 8) {
    SDL_free(buf);
    SDL_free(conv);
    return false;
  }
  SDL_free(buf);
  float *samples = (float *)conv;
  const int frames = conv_len / (int)(2 * sizeof(float));
  const float master_fx = SDL_clamp(s->fx.audio_volume, 0.0f, 1.0f);
  const float gl = sg.left * master_fx;
  const float gr = sg.right * master_fx;
  for (int i = 0; i < frames; ++i) {
    samples[i * 2] = SDL_clamp(samples[i * 2] * gl, -1.0f, 1.0f);
    samples[i * 2 + 1] = SDL_clamp(samples[i * 2 + 1] * gr, -1.0f, 1.0f);
  }
  SDL_DestroyAudioStream(s->sound);
  s->sound = NULL;
  if (SDL_WasInit(SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO))
    s->sound = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                         &f32_stereo, NULL, NULL);
  const bool ok =
      s->sound && SDL_PutAudioStreamData(s->sound, conv, conv_len) &&
      SDL_FlushAudioStream(s->sound) && SDL_ResumeAudioStreamDevice(s->sound);
  SDL_free(conv);
  return ok;
}

typedef struct {
  Studio *s;
  const char *root;
  const char *sub;
  int depth;
} AssetScanCtx;

static void scan_assets_dir(Studio *s, const char *root, const char *sub,
                            int depth);

static size_t read_chunk(SDL_IOStream *io, Uint8 *buf, size_t cap,
                         bool *io_err) {
  size_t got = 0;
  while (got < cap) {
    const size_t n = SDL_ReadIO(io, buf + got, cap - got);
    if (n == 0) {
      if (SDL_GetIOStatus(io) != SDL_IO_STATUS_EOF)
        *io_err = true;
      break;
    }
    got += n;
  }
  return got;
}

static bool files_identical(const char *path_a, const char *path_b,
                            Sint64 expected_size) {
  if (expected_size < 0)
    return false;
  SDL_IOStream *fa = SDL_IOFromFile(path_a, "rb");
  SDL_IOStream *fb = SDL_IOFromFile(path_b, "rb");
  if (!fa || !fb) {
    if (fa)
      SDL_CloseIO(fa);
    if (fb)
      SDL_CloseIO(fb);
    return false;
  }
  Uint8 ba[4096], bb[4096];
  Sint64 total = 0;
  bool equal = true;
  bool io_err = false;
  for (;;) {
    const size_t ra = read_chunk(fa, ba, sizeof(ba), &io_err);
    const size_t rb = read_chunk(fb, bb, sizeof(bb), &io_err);
    if (io_err || ra != rb) {
      equal = false;
      break;
    }
    if (ra == 0)
      break;
    if (SDL_memcmp(ba, bb, ra) != 0) {
      equal = false;
      break;
    }
    total += (Sint64)ra;
  }
  SDL_CloseIO(fa);
  SDL_CloseIO(fb);
  return equal && total == expected_size;
}

/**
 * @brief Verilen dosyanın dağıtılan editor-data içindeki aynı adlı dahili
 *        motor dosyasıyla bayt-bayt eşleşip eşleşmediğini sınar.
 * @param cand_path İncelenen dosyanın disk üzerindeki tam yolu.
 * @param fname Dosyanın temel adı (dizin ayracı içermez).
 * @return Dağıtılan motor dosyasıyla birebir aynı içerikliyse true.
 */
static bool is_bundled_editor_file(const char *cand_path, const char *fname) {
  if (!cand_path || !cand_path[0] || !fname || !fname[0] ||
      SDL_strchr(fname, '/') != NULL || SDL_strchr(fname, '\\') != NULL ||
      SDL_strcmp(fname, ".") == 0 || SDL_strcmp(fname, "..") == 0)
    return false;
  const char *root = SDL_GetBasePath();
  char ref[4096];
  if (!root || SDL_snprintf(ref, sizeof(ref), "%seditor-data/%s", root,
                            fname) >= (int)sizeof(ref))
    return false;
  SDL_PathInfo cand_info, ref_info;
  if (!SDL_GetPathInfo(cand_path, &cand_info) ||
      cand_info.type != SDL_PATHTYPE_FILE || !SDL_GetPathInfo(ref, &ref_info) ||
      ref_info.type != SDL_PATHTYPE_FILE || cand_info.size != ref_info.size)
    return false;
  return files_identical(cand_path, ref, cand_info.size);
}

typedef struct {
  int engine_count;
  bool has_user_entry;
} EditorDirInspect;

static SDL_EnumerationResult SDLCALL inspect_editor_dir_cb(void *userdata,
                                                           const char *dirname,
                                                           const char *fname) {
  EditorDirInspect *ctx = (EditorDirInspect *)userdata;
  if (SDL_strcmp(fname, ".") == 0 || SDL_strcmp(fname, "..") == 0)
    return SDL_ENUM_CONTINUE;
  char full[2048];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full)) {
    ctx->has_user_entry = true;
    return SDL_ENUM_SUCCESS;
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(full, &info) || info.type != SDL_PATHTYPE_FILE ||
      !is_bundled_editor_file(full, fname)) {
    ctx->has_user_entry = true;
    return SDL_ENUM_SUCCESS;
  }
  ctx->engine_count++;
  return SDL_ENUM_CONTINUE;
}

/**
 * @brief Verilen klasörün yalnızca dağıtılan dahili motor dosyalarını içerip
 *        içermediğini sınar; boş klasörler, alt klasörler, ek dosyalar veya
 *        farklı içerikli dosyalar varsa false döner.
 * @param full_dir Disk üzerindeki tam klasör yolu.
 * @return En az bir dahili dosya içerip hiç kullanıcı girişi yoksa true.
 */
static bool dir_only_engine_editor_files(const char *full_dir) {
  if (!full_dir || !full_dir[0])
    return false;
  EditorDirInspect ctx = {0};
  if (!SDL_EnumerateDirectory(full_dir, inspect_editor_dir_cb, &ctx))
    return false;
  return !ctx.has_user_entry && ctx.engine_count > 0;
}

static SDL_EnumerationResult SDLCALL scan_assets_cb(void *userdata,
                                                    const char *dirname,
                                                    const char *fname) {
  AssetScanCtx *ctx = (AssetScanCtx *)userdata;
  if (ctx->s->count >= LIB_MAX)
    return SDL_ENUM_SUCCESS;
  if (SDL_strcmp(fname, ".") == 0 || SDL_strcmp(fname, "..") == 0)
    return SDL_ENUM_CONTINUE;
  char full[1280], rel[256];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full))
    return SDL_ENUM_CONTINUE;
  if (ctx->sub[0]) {
    if (SDL_snprintf(rel, sizeof(rel), "%s/%s", ctx->sub, fname) >=
        (int)sizeof(rel))
      return SDL_ENUM_CONTINUE;
  } else {
    SDL_strlcpy(rel, fname, sizeof(rel));
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(full, &info))
    return SDL_ENUM_CONTINUE;
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    if (ctx->depth < 4)
      scan_assets_dir(ctx->s, ctx->root, rel, ctx->depth + 1);
  } else if (info.type == SDL_PATHTYPE_FILE &&
             (extension(fname, ".png") || extension(fname, ".wav"))) {
    if (ctx->depth == 1 && SDL_strcasecmp(ctx->sub, "editor") == 0 &&
        is_bundled_editor_file(full, fname))
      return SDL_ENUM_CONTINUE;
    add_file(ctx->s, rel, NULL);
  }
  return SDL_ENUM_CONTINUE;
}

static void scan_assets_dir(Studio *s, const char *root, const char *sub,
                            int depth) {
  char dir[1280];
  if (sub[0]) {
    if (SDL_snprintf(dir, sizeof(dir), "%s/%s", root, sub) >= (int)sizeof(dir))
      return;
  } else {
    SDL_strlcpy(dir, root, sizeof(dir));
  }
  AssetScanCtx ctx = {.s = s, .root = root, .sub = sub, .depth = depth};
  (void)SDL_EnumerateDirectory(dir, scan_assets_cb, &ctx);
}

typedef struct {
  char paths[STUDIO_FOLDERS_MAX][MT_SCENE_ASSET_PATH_MAX];
  int count;
} FolderSet;

static void folder_set_add(FolderSet *set, const char *path) {
  if (!set || !path || !path[0] || set->count >= STUDIO_FOLDERS_MAX)
    return;
  for (int i = 0; i < set->count; ++i)
    if (SDL_strcmp(set->paths[i], path) == 0)
      return;
  SDL_strlcpy(set->paths[set->count++], path, sizeof(set->paths[0]));
}

static void folder_set_add_ancestors(FolderSet *set, const char *rel_file) {
  if (!rel_file || !rel_file[0])
    return;
  char buf[MT_SCENE_ASSET_PATH_MAX];
  SDL_strlcpy(buf, rel_file, sizeof(buf));
  for (char *p = buf; *p; ++p) {
    if (*p == '/') {
      *p = '\0';
      folder_set_add(set, buf);
      *p = '/';
    }
  }
}

typedef struct {
  FolderSet *set;
  const char *sub;
  int depth;
} FolderScanCtx;

static void scan_dirs_only(FolderSet *set, const char *root, const char *sub,
                           int depth);

static SDL_EnumerationResult SDLCALL scan_dirs_cb(void *userdata,
                                                  const char *dirname,
                                                  const char *fname) {
  FolderScanCtx *ctx = (FolderScanCtx *)userdata;
  if (ctx->set->count >= STUDIO_FOLDERS_MAX)
    return SDL_ENUM_SUCCESS;
  if (SDL_strcmp(fname, ".") == 0 || SDL_strcmp(fname, "..") == 0)
    return SDL_ENUM_CONTINUE;
  char full[1280], rel[MT_SCENE_ASSET_PATH_MAX];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full))
    return SDL_ENUM_CONTINUE;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(full, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
    return SDL_ENUM_CONTINUE;
  if (ctx->depth == 1 && SDL_strcasecmp(fname, "editor") == 0 &&
      dir_only_engine_editor_files(full))
    return SDL_ENUM_CONTINUE;
  if (ctx->sub[0]) {
    if (SDL_snprintf(rel, sizeof(rel), "%s/%s", ctx->sub, fname) >=
        (int)sizeof(rel))
      return SDL_ENUM_CONTINUE;
  } else {
    if (SDL_snprintf(rel, sizeof(rel), "assets/%s", fname) >= (int)sizeof(rel))
      return SDL_ENUM_CONTINUE;
  }
  folder_set_add(ctx->set, rel);
  if (ctx->depth < 4)
    scan_dirs_only(ctx->set, full, rel, ctx->depth + 1);
  return SDL_ENUM_CONTINUE;
}

static void scan_dirs_only(FolderSet *set, const char *root, const char *sub,
                           int depth) {
  FolderScanCtx ctx = {.set = set, .sub = sub, .depth = depth};
  (void)SDL_EnumerateDirectory(root, scan_dirs_cb, &ctx);
}

static bool folder_parent_path(const char *path, char *out, size_t cap) {
  const char *slash = SDL_strrchr(path, '/');
  if (!slash || slash == path)
    return false;
  const size_t n = (size_t)(slash - path);
  if (n >= cap)
    return false;
  SDL_memcpy(out, path, n);
  out[n] = '\0';
  return true;
}

static void folder_append_tree(
    StudioFolder *out, int max_out, int *out_count, const FolderSet *set,
    const char *parent_path, int parent_idx, int depth,
    const char collapsed_prev[STUDIO_FOLDERS_MAX][MT_SCENE_ASSET_PATH_MAX],
    int collapsed_n) {
  int matches[STUDIO_FOLDERS_MAX];
  int mcount = 0;
  for (int i = 0; i < set->count; ++i) {
    char pbuf[MT_SCENE_ASSET_PATH_MAX] = "";
    const bool has_p = folder_parent_path(set->paths[i], pbuf, sizeof(pbuf));
    const bool match = parent_path[0] == '\0'
                           ? !has_p
                           : (has_p && SDL_strcmp(pbuf, parent_path) == 0);
    if (match)
      matches[mcount++] = i;
  }
  for (int i = 0; i < mcount; ++i) {
    for (int j = i + 1; j < mcount; ++j) {
      if (SDL_strcasecmp(set->paths[matches[i]], set->paths[matches[j]]) > 0) {
        const int tmp = matches[i];
        matches[i] = matches[j];
        matches[j] = tmp;
      }
    }
  }
  for (int m = 0; m < mcount && *out_count < max_out; ++m) {
    const char *p = set->paths[matches[m]];
    const int idx = (*out_count)++;
    StudioFolder *f = &out[idx];
    SDL_memset(f, 0, sizeof(*f));
    SDL_strlcpy(f->path, p, sizeof(f->path));
    const char *slash = SDL_strrchr(p, '/');
    SDL_strlcpy(f->name, slash ? slash + 1 : p, sizeof(f->name));
    f->depth = depth;
    f->parent = parent_idx;
    if (parent_idx >= 0)
      out[parent_idx].has_children = true;
    for (int c = 0; c < collapsed_n; ++c) {
      if (SDL_strcmp(collapsed_prev[c], p) == 0) {
        f->collapsed = true;
        break;
      }
    }
    if (depth < 4)
      folder_append_tree(out, max_out, out_count, set, p, idx, depth + 1,
                         collapsed_prev, collapsed_n);
  }
}

bool studio_asset_in_folder(const char *asset_path, const char *folder_path) {
  if (!folder_path || !folder_path[0])
    return true;
  if (!asset_path || !asset_path[0])
    return false;
  const size_t flen = SDL_strlen(folder_path);
  return SDL_strncmp(asset_path, folder_path, flen) == 0 &&
         asset_path[flen] == '/';
}

void studio_fill_folders(Studio *s, StudioFolder *out, int max_out,
                         int *out_count) {
  if (!s || !out || !out_count || max_out <= 0)
    return;
  char prev_collapsed[STUDIO_FOLDERS_MAX][MT_SCENE_ASSET_PATH_MAX];
  int prev_n = 0;
  for (int i = 0; i < *out_count && prev_n < STUDIO_FOLDERS_MAX; ++i) {
    if (out[i].collapsed)
      SDL_strlcpy(prev_collapsed[prev_n++], out[i].path,
                  sizeof(prev_collapsed[0]));
  }
  FolderSet set = {0};
  for (int i = 0; i < s->count; ++i)
    folder_set_add_ancestors(&set, s->media[i].path);
  char dir[1280];
  SDL_PathInfo info;
  if (full_path(s, "assets", dir, sizeof(dir)) && SDL_GetPathInfo(dir, &info) &&
      info.type == SDL_PATHTYPE_DIRECTORY) {
    const int before_dirs = set.count;
    if (s->has_project)
      folder_set_add(&set, "assets");
    scan_dirs_only(&set, dir, "", 1);
    if (!s->has_project && set.count > before_dirs)
      folder_set_add(&set, "assets");
  }
  *out_count = 0;
  folder_append_tree(out, max_out, out_count, &set, "", -1, 0, prev_collapsed,
                     prev_n);
  if (s->asset_folder[0]) {
    bool exists = false;
    for (int i = 0; i < *out_count; ++i) {
      if (SDL_strcmp(out[i].path, s->asset_folder) == 0) {
        exists = true;
        break;
      }
    }
    if (!exists)
      s->asset_folder[0] = '\0';
  }
}

void studio_refresh_folders(Studio *s) {
  if (s && s->refresh_folders)
    s->refresh_folders(s);
}

static bool is_safe_user_asset_rel(const char *rel) {
  if (!rel || SDL_strncmp(rel, "assets/", 7) != 0 || !rel[7])
    return false;
  if (SDL_strlen(rel) >= MT_SCENE_ASSET_PATH_MAX ||
      SDL_strpbrk(rel, "|\\\r\n") != NULL)
    return false;
  const char *p = rel + 7;
  while (*p) {
    const char *sl = SDL_strchr(p, '/');
    const size_t len = sl ? (size_t)(sl - p) : SDL_strlen(p);
    if (len == 0u || (len == 1u && p[0] == '.') ||
        (len == 2u && p[0] == '.' && p[1] == '.'))
      return false;
    if (!sl)
      break;
    p = sl + 1;
  }
  return true;
}

static bool ensure_asset_parent_dirs(const Studio *s, const char *rel_path) {
  if (!s || !s->has_project || !s->project_dir[0] || !rel_path)
    return false;
  char rel_buf[MT_SCENE_ASSET_PATH_MAX];
  SDL_strlcpy(rel_buf, rel_path, sizeof rel_buf);
  for (char *p = rel_buf; *p; ++p) {
    if (*p != '/')
      continue;
    *p = '\0';
    char dir[1280];
    if (!full_path(s, rel_buf, dir, sizeof dir) || !SDL_CreateDirectory(dir))
      return false;
    *p = '/';
  }
  return true;
}

static bool atomic_replace_asset_file(const char *src_path,
                                      const char *dst_path) {
  char stage[1440] = {0};
  bool staged = false;
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0
                      ? SDL_snprintf(stage, sizeof stage, "%s.tmp", dst_path)
                      : SDL_snprintf(stage, sizeof stage, "%s.tmp.%d", dst_path,
                                     attempt - 1);
    if (n < 0 || (size_t)n >= sizeof stage)
      return false;
    FILE *fp = fopen(stage, "wbx");
    if (!fp) {
      if (errno == EEXIST)
        continue;
      return false;
    }
    FILE *in = fopen(src_path, "rb");
    if (!in) {
      fclose(fp);
      (void)SDL_RemovePath(stage);
      return false;
    }
    unsigned char chunk[4096];
    bool copy_ok = true;
    for (;;) {
      const size_t r = fread(chunk, 1, sizeof chunk, in);
      if (r > 0 && fwrite(chunk, 1, r, fp) != r) {
        copy_ok = false;
        break;
      }
      if (r < sizeof chunk) {
        if (ferror(in))
          copy_ok = false;
        break;
      }
    }
    fclose(in);
    const bool closed = fclose(fp) == 0;
    if (!copy_ok || !closed) {
      (void)SDL_RemovePath(stage);
      return false;
    }
    staged = true;
    break;
  }
  if (!staged)
    return false;
  SDL_PathInfo info;
  const bool had_orig = SDL_GetPathInfo(dst_path, &info);
  char bak[1440] = {0};
  bool backed = false;
  if (had_orig) {
    if (info.type != SDL_PATHTYPE_FILE) {
      (void)SDL_RemovePath(stage);
      return false;
    }
    for (int attempt = 0; attempt <= 32; ++attempt) {
      const int n = attempt == 0
                        ? SDL_snprintf(bak, sizeof bak, "%s.bak", dst_path)
                        : SDL_snprintf(bak, sizeof bak, "%s.bak.%d", dst_path,
                                       attempt - 1);
      if (n < 0 || (size_t)n >= sizeof bak) {
        (void)SDL_RemovePath(stage);
        return false;
      }
      if (!SDL_GetPathInfo(bak, NULL))
        break;
      bak[0] = '\0';
    }
    if (!bak[0] || !SDL_RenamePath(dst_path, bak)) {
      (void)SDL_RemovePath(stage);
      return false;
    }
    backed = true;
  }
  if (!SDL_RenamePath(stage, dst_path)) {
    (void)SDL_RemovePath(stage);
    if (backed)
      (void)SDL_RenamePath(bak, dst_path);
    return false;
  }
  if (backed)
    (void)SDL_RemovePath(bak);
  return true;
}

static void media_set_name_from_path(Media *m) {
  const char *base = m->path;
  for (const char *p = m->path; *p; ++p)
    if (*p == '/' || *p == '\\')
      base = p + 1;
  SDL_strlcpy(m->name, base, sizeof m->name);
  char *dot = SDL_strrchr(m->name, '.');
  if (dot)
    *dot = '\0';
}

void studio_reload_assets(Studio *s) {
  if (!s)
    return;
  studio_audio_stop_all(s);
  Media prev_media[LIB_MAX];
  const int prev_count = (s->count > s->builtin_count && s->builtin_count >= 0)
                             ? SDL_min(s->count - s->builtin_count, LIB_MAX)
                             : 0;
  for (int k = 0; k < prev_count; ++k)
    prev_media[k] = s->media[s->builtin_count + k];
  s->count = s->builtin_count;
  s->filter = 0;
  s->offset = 0;
  s->drag_asset = -1;
  s->selected_asset = -1;
  char dir[1280];
  if (full_path(s, "assets", dir, sizeof(dir)))
    scan_assets_dir(s, dir, "", 0);
  /* Bozuk yerinde yeniden içe aktarmada önceki geçerli önizlemeyi koru. */
  bool preserved_any = false;
  for (int i = s->builtin_count; i < s->count; ++i) {
    Media *cur = &s->media[i];
    if (!cur->broken || cur->audio)
      continue;
    for (int p = 0; p < prev_count; ++p) {
      Media *pr = &prev_media[p];
      if (!pr->audio && !pr->broken && pr->texture.id != 0 &&
          SDL_strcmp(pr->path, cur->path) == 0) {
        cur->texture = pr->texture;
        cur->aspect = pr->aspect;
        cur->broken = false;
        cur->stale_preview = true;
        pr->texture = (MtTexture){0};
        preserved_any = true;
        break;
      }
    }
  }
  for (int p = 0; p < prev_count; ++p) {
    if (prev_media[p].texture.id && s->renderer)
      (void)mt_texture_release(s->renderer, prev_media[p].texture);
  }
  if (preserved_any)
    studio_status(s,
                  "Broken asset reimport ignored; previous preview preserved.");
  /* Proje varlıklarını dosya sistemi sırasından bağımsız deterministik sırala.
   */
  for (int i = s->builtin_count; i < s->count; ++i) {
    for (int j = i + 1; j < s->count; ++j) {
      if (SDL_strcasecmp(s->media[i].path, s->media[j].path) > 0) {
        const Media tmp = s->media[i];
        s->media[i] = s->media[j];
        s->media[j] = tmp;
      }
    }
  }
  studio_atlases_reload(s);
  studio_refresh_folders(s);
  (void)studio_asset_sync_registry(s);
}

int studio_relink_asset_path(Studio *s, const char *old_path,
                             const char *new_path) {
  if (!s || !old_path || !old_path[0] || !new_path || !new_path[0] ||
      SDL_strcmp(old_path, new_path) == 0)
    return 0;
  int relinked = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode *n = &s->app.scene.nodes[i];
    if (SDL_strcmp(n->asset, old_path) == 0) {
      SDL_strlcpy(n->asset, new_path, sizeof n->asset);
      relinked++;
    }
  }
  for (int c = 0; c < s->anim_bank.count; ++c) {
    StudioAnimClip *clip = &s->anim_bank.clips[c];
    for (size_t j = 0; j < clip->count; ++j) {
      StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH &&
          SDL_strcmp(src->data.png.path, old_path) == 0) {
        SDL_strlcpy(src->data.png.path, new_path, sizeof src->data.png.path);
        relinked++;
      }
    }
  }
  for (int r = 0; r < s->studio_rule_count; ++r) {
    StudioRule *rule = &s->studio_rules[r];
    if (rule->effect == SR_ACT_PLAY_AUDIO &&
        SDL_strcmp(rule->payload, old_path) == 0) {
      SDL_strlcpy(rule->payload, new_path, sizeof rule->payload);
      relinked++;
    }
  }
  for (int q = 0; q < s->audio_mixer.cue_count; ++q) {
    StudioAudioCue *cue = &s->audio_mixer.cues[q];
    if (SDL_strcmp(cue->asset_path, old_path) == 0) {
      SDL_strlcpy(cue->asset_path, new_path, sizeof cue->asset_path);
      relinked++;
    }
  }
  for (int u = 0; u < s->game_ui.count; ++u) {
    StudioUiWidget *w = &s->game_ui.items[u];
    if (w->kind == STUDIO_UI_IMAGE && SDL_strcmp(w->text, old_path) == 0) {
      SDL_strlcpy(w->text, new_path, sizeof w->text);
      relinked++;
    }
  }
  return relinked;
}

bool studio_rename_asset(Studio *s, StudioAssetRename spec) {
  if (!s || !s->has_project || !s->project_dir[0] ||
      !is_safe_user_asset_rel(spec.old_path) ||
      !is_safe_user_asset_rel(spec.new_path) ||
      SDL_strcmp(spec.old_path, spec.new_path) == 0) {
    return false;
  }
  const bool old_wav = extension(spec.old_path, ".wav");
  const bool old_png = extension(spec.old_path, ".png");
  const bool new_wav = extension(spec.new_path, ".wav");
  const bool new_png = extension(spec.new_path, ".png");
  if ((old_wav && !new_wav) || (old_png && !new_png) || (!old_wav && !old_png))
    return false;
  int idx = -1;
  for (int i = s->builtin_count; i < s->count; ++i) {
    if (SDL_strcmp(s->media[i].path, spec.old_path) == 0) {
      idx = i;
      break;
    }
  }
  if (idx < 0)
    return false;
  for (int i = s->builtin_count; i < s->count; ++i) {
    if (i != idx && SDL_strcasecmp(s->media[i].path, spec.new_path) == 0)
      return false;
  }
  char old_disk[1280], new_disk[1280], meta_path[1100];
  if (!full_path(s, spec.old_path, old_disk, sizeof old_disk) ||
      !full_path(s, spec.new_path, new_disk, sizeof new_disk) ||
      SDL_snprintf(meta_path, sizeof meta_path, "%s/project.meta",
                   s->project_dir) >= (int)sizeof meta_path) {
    return false;
  }
  if (SDL_GetPathInfo(new_disk, NULL) || !SDL_GetPathInfo(old_disk, NULL))
    return false;
  if (!ensure_asset_parent_dirs(s, spec.new_path) ||
      !SDL_RenamePath(old_disk, new_disk)) {
    return false;
  }
  SDL_strlcpy(s->media[idx].path, spec.new_path, sizeof s->media[idx].path);
  media_set_name_from_path(&s->media[idx]);
  const int reg_idx =
      studio_asset_reg_find_path(&s->asset_registry, spec.old_path);
  if (reg_idx >= 0) {
    const uint64_t aid = s->asset_registry.items[reg_idx].asset_id;
    if (studio_asset_reg_relocate(&s->asset_registry, aid, spec.new_path))
      (void)studio_asset_reg_save(&s->asset_registry, meta_path);
  }
  (void)studio_relink_asset_path(s, spec.old_path, spec.new_path);
  studio_refresh_folders(s);
  return true;
}

bool studio_reimport_asset(Studio *s, StudioAssetReimport spec) {
  if (!s || !s->has_project || !s->project_dir[0] ||
      !is_safe_user_asset_rel(spec.rel_path) || !spec.src_path ||
      !spec.src_path[0]) {
    return false;
  }
  int idx = -1;
  for (int i = s->builtin_count; i < s->count; ++i) {
    if (SDL_strcmp(s->media[i].path, spec.rel_path) == 0) {
      idx = i;
      break;
    }
  }
  if (idx < 0)
    return false;
  Media *existing = &s->media[idx];
  const bool want_wav = existing->audio;
  if (want_wav ? !extension(spec.src_path, ".wav")
               : !extension(spec.src_path, ".png")) {
    studio_status(s, "Reimport rejected; previous preview preserved.");
    return false;
  }
  Media cand = {.audio = want_wav};
  if (!decode(s, &cand, spec.src_path)) {
    if (cand.texture.id && s->renderer)
      (void)mt_texture_release(s->renderer, cand.texture);
    studio_status(s, "Reimport rejected; previous preview preserved.");
    return false;
  }
  char dst_disk[1280];
  if (!full_path(s, spec.rel_path, dst_disk, sizeof dst_disk) ||
      !atomic_replace_asset_file(spec.src_path, dst_disk)) {
    if (cand.texture.id && s->renderer)
      (void)mt_texture_release(s->renderer, cand.texture);
    studio_status(s, "Failed to replace asset atomically; previous kept.");
    return false;
  }
  if (existing->texture.id && s->renderer)
    (void)mt_texture_release(s->renderer, existing->texture);
  existing->texture = cand.texture;
  existing->aspect = cand.aspect;
  existing->broken = false;
  existing->stale_preview = false;
  (void)studio_asset_sync_registry(s);
  return true;
}

bool studio_delete_asset(Studio *s, const char *rel_path) {
  if (!s || !s->has_project || !s->project_dir[0] ||
      !is_safe_user_asset_rel(rel_path)) {
    return false;
  }
  int idx = -1;
  for (int i = s->builtin_count; i < s->count; ++i) {
    if (SDL_strcmp(s->media[i].path, rel_path) == 0) {
      idx = i;
      break;
    }
  }
  if (idx < 0)
    return false;
  char disk[1280], meta_path[1100];
  if (!full_path(s, rel_path, disk, sizeof disk) ||
      SDL_snprintf(meta_path, sizeof meta_path, "%s/project.meta",
                   s->project_dir) >= (int)sizeof meta_path) {
    return false;
  }
  if (SDL_GetPathInfo(disk, NULL) && !SDL_RemovePath(disk))
    return false;
  if (s->media[idx].audio)
    studio_audio_stop_all(s);
  if (s->media[idx].texture.id && s->renderer)
    (void)mt_texture_release(s->renderer, s->media[idx].texture);
  for (int i = idx; i + 1 < s->count; ++i)
    s->media[i] = s->media[i + 1];
  s->count--;
  if (s->selected_asset == idx)
    s->selected_asset = -1;
  else if (s->selected_asset > idx)
    s->selected_asset--;
  if (s->drag_asset == idx)
    s->drag_asset = -1;
  else if (s->drag_asset > idx)
    s->drag_asset--;
  if (studio_asset_reg_remove_path(&s->asset_registry, rel_path))
    (void)studio_asset_reg_save(&s->asset_registry, meta_path);
  studio_refresh_folders(s);
  return true;
}

int studio_asset_prune_missing_cache(Studio *s) {
  if (!s)
    return 0;
  const int pruned = studio_asset_reg_prune_missing(&s->asset_registry);
  if (pruned > 0 && s->has_project && s->project_dir[0]) {
    char meta_path[1100];
    if (SDL_snprintf(meta_path, sizeof meta_path, "%s/project.meta",
                     s->project_dir) < (int)sizeof meta_path) {
      (void)studio_asset_reg_save(&s->asset_registry, meta_path);
    }
  }
  return pruned;
}

StudioAssetDepSummary studio_asset_collect_deps(const Studio *s) {
  StudioAssetDepSummary sum = {0};
  if (!s)
    return sum;
  Studio *ms = (Studio *)s;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->asset[0])
      continue;
    sum.total_refs++;
    sum.node_refs++;
    const Media *m = studio_find(ms, n->asset);
    if (!m || m->broken || m->audio)
      sum.broken_refs++;
  }
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    for (size_t j = 0; j < clip->count; ++j) {
      const StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind != STUDIO_ANIM_SRC_PNG_PATH || !src->data.png.path[0])
        continue;
      sum.total_refs++;
      sum.anim_refs++;
      const Media *m = studio_find(ms, src->data.png.path);
      if (!m || m->broken || m->audio)
        sum.broken_refs++;
    }
  }
  for (int r = 0; r < s->studio_rule_count; ++r) {
    const StudioRule *rule = &s->studio_rules[r];
    if (rule->effect != SR_ACT_PLAY_AUDIO || !rule->payload[0])
      continue;
    sum.total_refs++;
    sum.rule_refs++;
    const Media *m = studio_find(ms, rule->payload);
    if (!m || m->broken || !m->audio)
      sum.broken_refs++;
  }
  for (int q = 0; q < s->audio_mixer.cue_count; ++q) {
    const StudioAudioCue *cue = &s->audio_mixer.cues[q];
    if (!cue->asset_path[0])
      continue;
    sum.total_refs++;
    sum.rule_refs++;
    const Media *m = studio_find(ms, cue->asset_path);
    if (!m || m->broken || !m->audio)
      sum.broken_refs++;
  }
  for (int u = 0; u < s->game_ui.count; ++u) {
    const StudioUiWidget *w = &s->game_ui.items[u];
    if (w->kind != STUDIO_UI_IMAGE || !w->text[0])
      continue;
    sum.total_refs++;
    sum.ui_refs++;
    const Media *m = studio_find(ms, w->text);
    if (!m || m->broken || m->audio)
      sum.broken_refs++;
  }
  sum.missing_assets = studio_asset_reg_count_missing(&s->asset_registry);
  return sum;
}

int studio_asset_sync_registry(Studio *s) {
  if (!s || !s->has_project || !s->project_dir[0])
    return 0;
  char meta_path[1100];
  if (SDL_snprintf(meta_path, sizeof(meta_path), "%s/project.meta",
                   s->project_dir) >= (int)sizeof(meta_path))
    return 0;
  const int load_rc = studio_asset_reg_load(&s->asset_registry, meta_path);
  if (load_rc < 0) {
    if (s->asset_registry.count > 0)
      return 0;
    studio_asset_reg_free(&s->asset_registry);
    studio_asset_reg_init(&s->asset_registry);
  }
  studio_asset_reg_mark_all_missing(&s->asset_registry);

  const int proj_n =
      s->count > s->builtin_count ? s->count - s->builtin_count : 0;
  typedef struct {
    int media_idx;
    StudioAssetKind kind;
    uint64_t hash;
    int64_t mtime_ns;
    bool valid;
    bool matched;
    bool stale_keep;
  } SyncItem;
  SyncItem *items =
      proj_n > 0 ? SDL_calloc((size_t)proj_n, sizeof *items) : NULL;
  if (proj_n > 0 && !items)
    return 0;

  bool changed = false;
  int relinked = 0;
  for (int k = 0; k < proj_n; ++k) {
    const int mi = s->builtin_count + k;
    const Media *m = &s->media[mi];
    if (m->broken)
      continue;
    if (m->stale_preview) {
      items[k] = (SyncItem){
          .media_idx = mi,
          .kind = m->audio ? STUDIO_ASSET_AUDIO : STUDIO_ASSET_IMAGE,
          .valid = true,
          .matched = false,
          .stale_keep = true,
      };
      continue;
    }
    char full[1280];
    if (!full_path(s, m->path, full, sizeof(full)))
      continue;
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(full, &info))
      continue;
    size_t fsz = 0;
    void *buf = SDL_LoadFile(full, &fsz);
    const uint64_t chash = buf ? studio_pak_hash_bytes(buf, fsz) : 0ULL;
    SDL_free(buf);
    items[k] = (SyncItem){
        .media_idx = mi,
        .kind = m->audio ? STUDIO_ASSET_AUDIO : STUDIO_ASSET_IMAGE,
        .hash = chash,
        .mtime_ns = info.modify_time,
        .valid = true,
        .matched = false,
        .stale_keep = false,
    };
  }

  /* Geçiş 1: mevcut yol eşleşmelerini koru ve yeniden içe aktarmayı denetle. */
  for (int k = 0; k < proj_n; ++k) {
    if (!items[k].valid)
      continue;
    const Media *m = &s->media[items[k].media_idx];
    const int existing =
        studio_asset_reg_find_path(&s->asset_registry, m->path);
    if (existing >= 0) {
      StudioAssetRecord *rec = &s->asset_registry.items[existing];
      rec->missing = false;
      items[k].matched = true;
      if (items[k].stale_keep) {
        rec->dirty_reimport = true;
      } else if (studio_asset_reg_check_reimport(&s->asset_registry,
                                                 rec->asset_id, items[k].hash,
                                                 items[k].mtime_ns)) {
        changed = true;
      }
    }
  }

  /* Geçiş 2: yeni yollarda içerik özetiyle taşınan varlık kimliğini koru. */
  for (int k = 0; k < proj_n; ++k) {
    if (!items[k].valid || items[k].matched || items[k].stale_keep)
      continue;
    const Media *m = &s->media[items[k].media_idx];
    const int reloc = studio_asset_reg_find_missing_by_hash(
        &s->asset_registry, items[k].kind, items[k].hash);
    if (reloc >= 0) {
      char old_path[192];
      SDL_strlcpy(old_path, s->asset_registry.items[reloc].rel_path,
                  sizeof old_path);
      const uint64_t aid = s->asset_registry.items[reloc].asset_id;
      if (studio_asset_reg_relocate(&s->asset_registry, aid, m->path)) {
        s->asset_registry.items[reloc].mtime_ns = items[k].mtime_ns;
        changed = true;
        relinked += studio_relink_asset_path(s, old_path, m->path);
      }
    } else if (studio_asset_reg_register(&s->asset_registry, m->path,
                                         items[k].kind, items[k].hash,
                                         items[k].mtime_ns) != 0ULL) {
      changed = true;
    }
  }

  SDL_free(items);
  if (changed || !SDL_GetPathInfo(meta_path, NULL))
    (void)studio_asset_reg_save(&s->asset_registry, meta_path);
  return relinked;
}

bool studio_load(Studio *s) {
  if (!sheet(s, false) || !sheet(s, true))
    return false;
  SDL_Surface *sky = builtin("valley");
  bool ok = upload(s, sky, &s->valley);
  SDL_DestroySurface(sky);
  if (!ok)
    return false;
  const char *files[] = {"player", "pine", "ground", "goal", "ledge", "box"};
  const char *names[] = {"Robot", "Pine", "Island", "Crystal", "Rock", "Crate"};
  for (int i = 0; i < 6; ++i) {
    Media *m = &s->media[s->count++];
    SDL_snprintf(m->path, sizeof(m->path), "sprites/%s.png", files[i]);
    SDL_strlcpy(m->name, names[i], sizeof(m->name));
    SDL_Surface *image = builtin(files[i]);
    ok = upload(s, image, &m->texture);
    if (ok)
      m->aspect = (float)image->w / (float)image->h;
    SDL_DestroySurface(image);
    if (!ok)
      return false;
  }
  {
    enum { RAD_SIZE = 64 };
    uint8_t rad_px[RAD_SIZE * RAD_SIZE * 4];
    for (int ry = 0; ry < RAD_SIZE; ++ry) {
      for (int rx = 0; rx < RAD_SIZE; ++rx) {
        const float dx = ((float)rx + 0.5f) / (float)RAD_SIZE * 2.0f - 1.0f;
        const float dy = ((float)ry + 0.5f) / (float)RAD_SIZE * 2.0f - 1.0f;
        const float d2 = dx * dx + dy * dy;
        float f = d2 < 1.0f ? (1.0f - d2) : 0.0f;
        f = f * f;
        const size_t o = ((size_t)ry * RAD_SIZE + (size_t)rx) * 4u;
        rad_px[o + 0] = 255u;
        rad_px[o + 1] = 255u;
        rad_px[o + 2] = 255u;
        rad_px[o + 3] = (uint8_t)lroundf(f * 255.0f);
      }
    }
    if (mt_texture_create(s->renderer, (MtImage){RAD_SIZE, RAD_SIZE, rad_px},
                          &s->light_radial_tex) != MT_SUCCESS)
      return false;
  }
  s->builtin_count = s->count;
  studio_reload_assets(s);
  studio_gamepad_start(s);
  return true;
}

void studio_unload(Studio *s) {
  studio_gamepad_stop(s);
  studio_asset_reg_free(&s->asset_registry);
  studio_hot_module_unload(&s->hot_module);
  studio_fsm_free(&s->fsm_bank);
  studio_particles_free(&s->particle_bank);
  studio_audio_mixer_free(&s->audio_mixer);
  studio_game_ui_free(&s->game_ui);
  studio_input_map_free(&s->input_map);
  studio_anim_bank_free(&s->anim_bank);
  studio_anim_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  studio_physics_runtime_free(s);
  studio_timeline_bank_free(&s->timeline_bank);
  studio_timeline_runtime_free(s);
  studio_lighting_free(&s->lighting);
  SDL_free(s->multi_sel);
  SDL_free(s->locked_ids);
  SDL_free(s->tree_collapsed);
  SDL_free(s->tree_workspace);
  studio_atlases_clear(s);
  studio_audio_stop_all(s);
  for (int i = 0; i < s->count; ++i)
    if (s->media[i].texture.id)
      mt_texture_release(s->renderer, s->media[i].texture);
  for (int f = 0; f < 3; ++f)
    for (int i = 0; i < GLYPHS; ++i)
      if (s->glyph[f][i].id)
        mt_texture_release(s->renderer, s->glyph[f][i]);
  for (int i = 0; i < ICONS; ++i)
    if (s->icons[i].id)
      mt_texture_release(s->renderer, s->icons[i]);
  if (s->valley.id)
    mt_texture_release(s->renderer, s->valley);
  if (s->light_radial_tex.id)
    mt_texture_release(s->renderer, s->light_radial_tex);
  if (s->lightmap_rt.id)
    mt_render_target_release(s->renderer, s->lightmap_rt);
  s->light_radial_tex = (MtTexture){0};
  s->lightmap_rt = (MtRenderTarget){0};
  s->lightmap_w = 0;
  s->lightmap_h = 0;
}

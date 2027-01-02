#include "library_internal.h"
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
    s->log_script_lines[i] = s->log_script_lines[i - 1];
    s->log_script_cols[i] = s->log_script_cols[i - 1];
    SDL_strlcpy(s->log_script_files[i], s->log_script_files[i - 1],
                sizeof(s->log_script_files[i]));
  }
  SDL_strlcpy(s->log_lines[0], msg, sizeof(s->log_lines[0]));
  s->log_node_ids[0] = resolved;
  s->log_script_lines[0] = 0U;
  s->log_script_cols[0] = 0U;
  s->log_script_files[0][0] = '\0';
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

MtTextureCreateOptions
studio_lib_texture_options(const MtAssetImportMeta *meta) {
  if (!meta)
    return mt_texture_options_default();
  return (MtTextureCreateOptions){
      .color_space = meta->color_space == MT_ASSET_COLOR_LINEAR
                         ? MT_TEX_COLOR_LINEAR
                         : MT_TEX_COLOR_SRGB,
      .alpha_mode = meta->alpha_mode == MT_ASSET_ALPHA_PREMULTIPLIED
                        ? MT_TEX_ALPHA_PREMULTIPLIED
                        : MT_TEX_ALPHA_STRAIGHT,
      .mip_mode =
          meta->mip_mode == MT_ASSET_MIPS_ON ? MT_TEX_MIPS_ON : MT_TEX_MIPS_OFF,
  };
}

MtFilterMode studio_filter_for_import_meta(const MtAssetImportMeta *meta,
                                           bool pixel_snap,
                                           MtFilterMode legacy_default) {
  if (!meta || meta->profile == MT_ASSET_PROFILE_LEGACY)
    return pixel_snap ? MT_FILTER_NEAREST : legacy_default;
  if (meta->profile == MT_ASSET_PROFILE_PIXEL_ART)
    return MT_FILTER_NEAREST;
  if (meta->profile == MT_ASSET_PROFILE_SMOOTH_2D)
    return MT_FILTER_LINEAR;
  return pixel_snap ? MT_FILTER_NEAREST : legacy_default;
}

MtBlendMode studio_blend_for_import_meta(const MtAssetImportMeta *meta) {
  if (meta && meta->alpha_mode == MT_ASSET_ALPHA_PREMULTIPLIED)
    return MT_BLEND_PREMULTIPLIED;
  return MT_BLEND_ALPHA;
}

MtColor studio_tint_for_import_meta(MtColor tint,
                                    const MtAssetImportMeta *meta) {
  if (meta && meta->alpha_mode == MT_ASSET_ALPHA_PREMULTIPLIED) {
    return (MtColor){tint.r * tint.a, tint.g * tint.a, tint.b * tint.a, tint.a};
  }
  return tint;
}

bool studio_lib_upload_ex(Studio *s, SDL_Surface *src,
                          MtTextureCreateOptions options, MtTexture *out) {
  return s && s->renderer && src && src->pitch == src->w * 4 &&
         mt_texture_create_ex(
             s->renderer,
             (MtImage){(unsigned)src->w, (unsigned)src->h, src->pixels},
             options, out) == MT_SUCCESS;
}

bool studio_lib_upload(Studio *s, SDL_Surface *src, MtTexture *out) {
  return studio_lib_upload_ex(s, src, mt_texture_options_default(), out);
}

SDL_Surface *studio_lib_builtin(const char *name) {
  char path[4096];
  const char *root = SDL_GetBasePath();
  if (!root || SDL_snprintf(path, sizeof(path), "%seditor-data/%s.png", root,
                            name) >= (int)sizeof(path))
    return NULL;
  return read_png(path);
}

// Her hücreyi bir kez yükle. Oyun çalışırken dosya erişimi gerekmez.
bool studio_lib_sheet(Studio *s, bool icons) {
  SDL_Surface *src = studio_lib_builtin(icons ? "icons" : "type");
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
      ok = studio_lib_upload(s, cell, &s->icons[i]);
    else {
      Uint8 *pixel = cell->pixels;
      s->advances[i / GLYPHS][i % GLYPHS] = pixel[3];
      if (!pixel[3] || i % GLYPHS == 0)
        continue;
      pixel[3] = 0;
      ok = studio_lib_upload(s, cell, &s->glyph[i / GLYPHS][i % GLYPHS]);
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

bool studio_lib_extension(const char *path, const char *suffix) {
  const char *dot = SDL_strrchr(path, '.');
  return dot && SDL_strcasecmp(dot, suffix) == 0;
}

bool studio_lib_decode(Studio *s, Media *m, const char *path) {
  if (m->audio) {
    SDL_AudioSpec spec;
    Uint8 *buf = NULL;
    Uint32 len = 0;
    bool ok = SDL_LoadWAV(path, &spec, &buf, &len) && len > 0;
    SDL_free(buf);
    return ok;
  }
  SDL_Surface *image = read_png(path);
  const MtTextureCreateOptions opts =
      studio_lib_texture_options(&m->import_meta);
  bool ok = studio_lib_upload_ex(s, image, opts, &m->texture);
  if (ok)
    m->aspect = (float)image->w / (float)image->h;
  SDL_DestroySurface(image);
  return ok;
}

bool studio_lib_full_path(const Studio *s, const char *rel, char *out,
                          size_t cap) {
  if (s->has_project && s->project_dir[0])
    return SDL_snprintf(out, cap, "%s/%s", s->project_dir, rel) < (int)cap;
  return SDL_snprintf(out, cap, "%s", rel) < (int)cap;
}

bool studio_lib_add_file_meta(Studio *s, const char *file, const char *src,
                              const MtAssetImportMeta *explicit_meta) {
  if (s->count >= LIB_MAX) {
    studio_status(s, "Asset library limit reached.");
    return false;
  }
  Media m = {.audio = studio_lib_extension(file, ".wav"),
             .import_meta = mt_asset_import_meta_legacy()};
  if (!m.audio && !studio_lib_extension(file, ".png")) {
    studio_status(s, "Select a PNG or WAV file.");
    return false;
  }
  if (explicit_meta) {
    if (m.audio ||
        mt_asset_import_meta_validate(explicit_meta, nullptr) != MT_SUCCESS) {
      studio_status(s, "Invalid asset import metadata.");
      return false;
    }
    m.import_meta = *explicit_meta;
    m.import_meta.has_explicit = true;
  } else if (src && !m.audio) {
    m.import_meta = mt_asset_import_meta_default_import();
  }
  if (SDL_snprintf(m.path, sizeof(m.path), "assets/%s", file) >=
          (int)sizeof(m.path) ||
      SDL_strpbrk(file, "|\r\n") != NULL) {
    studio_status(s, "Invalid file name.");
    return false;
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
    return false;
  }
  if (!explicit_meta && !src && !m.audio) {
    MtAssetImportMeta reg_meta = mt_asset_import_meta_legacy();
    if (studio_asset_reg_get_import_meta(&s->asset_registry, m.path, &reg_meta))
      m.import_meta = reg_meta;
  }
  char dst[1280];
  char dir[1280];
  if (!studio_lib_full_path(s, m.path, dst, sizeof(dst)) ||
      !studio_lib_full_path(s, "assets", dir, sizeof(dir))) {
    studio_status(s, "Asset path is too long.");
    return false;
  }
  m.broken = !studio_lib_decode(s, &m, src ? src : dst);
  if (src) {
    if (m.broken) {
      studio_status(s, "Failed to decode file.");
      return false;
    }
    SDL_PathInfo info;
    if (!SDL_CreateDirectory(dir) || SDL_GetPathInfo(dst, &info) ||
        !SDL_CopyFile(src, dst)) {
      if (m.texture.id)
        mt_texture_release(s->renderer, m.texture);
      studio_status(s, "Failed to copy file. Check name or folder.");
      return false;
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
  return !m.broken;
}

void studio_lib_add_file(Studio *s, const char *file, const char *src) {
  (void)studio_lib_add_file_meta(s, file, src, nullptr);
}

bool studio_import_with_meta(Studio *s, const char *path,
                             MtAssetImportMeta meta) {
  if (!s || !path || !path[0] ||
      mt_asset_import_meta_validate(&meta, nullptr) != MT_SUCCESS) {
    if (s)
      studio_status(s, "Invalid asset import metadata.");
    return false;
  }
  if (!studio_lib_extension(path, ".png")) {
    studio_status(s, "Image import metadata applies only to PNG assets.");
    return false;
  }
  const char *file = path;
  for (const char *p = path; *p; ++p)
    if (*p == '/' || *p == '\\')
      file = p + 1;
  meta.has_explicit = true;
  return studio_lib_add_file_meta(s, file, path, &meta);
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
  studio_lib_add_file(s, file, path);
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
  if (!studio_lib_full_path(s, m->path, full, sizeof(full)))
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
  if (!studio_lib_full_path(s, asset_path, full, sizeof(full)))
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

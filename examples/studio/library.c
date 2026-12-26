#include "studio.h"
#include <string.h>
#include <limits.h>

void studio_status(Studio *s, const char *text) {
  const char *msg = text ? text : "";
  SDL_strlcpy(s->app.status, msg, sizeof(s->app.status));
  if (!msg[0])
    return;
  const int cap = (int)(sizeof(s->log_lines) / sizeof(s->log_lines[0]));
  if (s->log_count < 0)
    s->log_count = 0;
  if (s->log_count > cap)
    s->log_count = cap;
  if (s->log_count > 0 && SDL_strcmp(s->log_lines[0], msg) == 0)
    return;
  const int last = s->log_count < cap ? s->log_count : cap - 1;
  for (int i = last; i > 0; --i)
    SDL_strlcpy(s->log_lines[i], s->log_lines[i - 1], sizeof(s->log_lines[i]));
  SDL_strlcpy(s->log_lines[0], msg, sizeof(s->log_lines[0]));
  if (s->log_count < cap)
    s->log_count++;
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
    studio_status(s, "Kütüphane sınırına ulaşıldı.");
    return;
  }
  Media m = {.audio = extension(file, ".wav")};
  if (!m.audio && !extension(file, ".png")) {
    studio_status(s, "PNG veya WAV dosyası seçin.");
    return;
  }
  if (SDL_snprintf(m.path, sizeof(m.path), "assets/%s", file) >=
          (int)sizeof(m.path) ||
      SDL_strpbrk(file, "|\r\n") != NULL) {
    studio_status(s, "Dosya adı uygun değil.");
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
    studio_status(s, "Bu ad zaten kullanılıyor.");
    return;
  }
  char dst[1280];
  char dir[1280];
  if (!full_path(s, m.path, dst, sizeof(dst)) ||
      !full_path(s, "assets", dir, sizeof(dir))) {
    studio_status(s, "Dosya yolu çok uzun.");
    return;
  }
  m.broken = !decode(s, &m, src ? src : dst);
  if (src) {
    if (m.broken) {
      studio_status(s, "Dosya çözülemedi.");
      return;
    }
    SDL_PathInfo info;
    if (!SDL_CreateDirectory(dir) || SDL_GetPathInfo(dst, &info) ||
        !SDL_CopyFile(src, dst)) {
      if (m.texture.id)
        mt_texture_release(s->renderer, m.texture);
      studio_status(s, "Dosya kopyalanamadı. Adı veya klasörü kontrol edin.");
      return;
    }
    s->filter = 0;
    s->offset = s->count;
    if (!m.audio && !m.broken)
      s->selected_asset = s->count;
    studio_status(s, "Dosya assets klasörüne eklendi.");
  }
  s->media[s->count++] = m;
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
  bool ok = s->sound && SDL_SetAudioStreamGain(s->sound, s->fx.audio_volume) &&
            SDL_PutAudioStreamData(s->sound, buf, (int)len) &&
            SDL_FlushAudioStream(s->sound) &&
            SDL_ResumeAudioStreamDevice(s->sound);
  SDL_free(buf);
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
  } else if (extension(fname, ".png") || extension(fname, ".wav")) {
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

void studio_reload_assets(Studio *s) {
  if (!s)
    return;
  SDL_DestroyAudioStream(s->sound);
  s->sound = NULL;
  for (int i = s->builtin_count; i < s->count; ++i)
    if (s->media[i].texture.id)
      mt_texture_release(s->renderer, s->media[i].texture);
  s->count = s->builtin_count;
  s->filter = 0;
  s->offset = 0;
  s->drag_asset = -1;
  s->selected_asset = -1;
  char dir[1280];
  if (full_path(s, "assets", dir, sizeof(dir)))
    scan_assets_dir(s, dir, "", 0);
  studio_atlases_reload(s);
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
  const char *names[] = {"Robot", "Çam", "Ada", "Kristal", "Kaya", "Sandık"};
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
  s->builtin_count = s->count;
  studio_reload_assets(s);
  return true;
}

void studio_unload(Studio *s) {
  studio_atlases_clear(s);
  SDL_DestroyAudioStream(s->sound);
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
}

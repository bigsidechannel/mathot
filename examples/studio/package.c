#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/stat.h>
#endif

typedef struct {
  const char *name;
  const unsigned char *bytes;
  size_t size;
} ExportNotice;

#include "editor_notices.h"

typedef struct {
  const char *src_root;
  const char *dst_root;
  const char *skip_name;
  bool ok;
} TreeCopyCtx;

/* SDL_GetPathInfo bazı arka uçlarda bağlantının hedefini döndürür. Pakete
 * dışarıdan veri taşımamak ve eski paket temizliğinde bir bağlantı üzerinden
 * başka bir klasörü silmemek için önce girdinin kendisini denetle. */
static bool unsafe_entry(const char *path) {
#ifdef _WIN32
  wchar_t wide[1280];
  if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide,
                           (int)SDL_arraysize(wide)))
    return true;
  const DWORD attrs = GetFileAttributesW(wide);
  if (attrs != INVALID_FILE_ATTRIBUTES)
    return (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
  const DWORD error = GetLastError();
  return error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
#else
  struct stat st;
  if (lstat(path, &st) != 0)
    return errno != ENOENT;
  return !S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode);
#endif
}

static bool copy_file_mode(const char *src, const char *dst, bool exec_bit) {
  if (unsafe_entry(src) || !SDL_CopyFile(src, dst))
    return false;
#ifndef _WIN32
  if (exec_bit)
    (void)chmod(dst, 0755);
#else
  (void)exec_bit;
#endif
  return true;
}

/* Editör seçimi, kurtarma kopyası ve geçici hot-reload .so kopyaları pakete
 * girmez. */
static bool is_hot_reload_temp(const char *name) {
  return name && (SDL_strstr(name, ".so.hot.") != NULL ||
                  SDL_strstr(name, ".dll.hot.") != NULL);
}

static bool is_scene_editor_state(const char *name) {
  if (is_hot_reload_temp(name))
    return true;
  while (*name == '/' || *name == '\\')
    ++name;
  if (SDL_strncmp(name, "scenes/", 7) && SDL_strncmp(name, "scenes\\", 7))
    return false;
  static const char *const suffixes[] = {".mtscene.selection",
                                         ".mtscene.autosave"};
  const size_t n = SDL_strlen(name);
  for (size_t i = 0; i < SDL_arraysize(suffixes); ++i) {
    const size_t len = SDL_strlen(suffixes[i]);
    if (n > len && SDL_strcmp(name + n - len, suffixes[i]) == 0)
      return true;
  }
  return false;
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
  if (unsafe_entry(src) || !SDL_GetPathInfo(src, &info)) {
    ctx->ok = false;
    return SDL_ENUM_FAILURE;
  }
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    if (!SDL_CreateDirectory(dst)) {
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
    TreeCopyCtx sub = {.src_root = ctx->src_root,
                       .dst_root = dst,
                       .skip_name = NULL,
                       .ok = true};
    if (!SDL_EnumerateDirectory(src, copy_tree_cb, &sub) || !sub.ok) {
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
  } else if (info.type == SDL_PATHTYPE_FILE) {
    if (is_scene_editor_state(src + SDL_strlen(ctx->src_root)))
      return SDL_ENUM_CONTINUE;
    if (!SDL_CopyFile(src, dst)) {
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
  }
  return SDL_ENUM_CONTINUE;
}

static bool copy_tree(const char *src, const char *dst, const char *skip_name) {
  if (unsafe_entry(src) || !SDL_CreateDirectory(dst))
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
  if (!unsafe_entry(p) && SDL_GetPathInfo(p, &info) &&
      info.type == SDL_PATHTYPE_DIRECTORY) {
    if (!SDL_EnumerateDirectory(p, rm_tree_cb, ok))
      *ok = false;
  }
  if (!SDL_RemovePath(p))
    *ok = false;
  return SDL_ENUM_CONTINUE;
}

static void remove_tree(const char *path) {
  SDL_PathInfo info;
  if (unsafe_entry(path) || !SDL_GetPathInfo(path, &info))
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

typedef struct {
  StudioPakInputEntry *entries;
  void **owned;
  int count;
  int cap;
  size_t root_len;
  bool ok;
} PakCollectCtx;

static SDL_EnumerationResult SDLCALL collect_pak_cb(void *userdata,
                                                    const char *dirname,
                                                    const char *fname) {
  PakCollectCtx *ctx = (PakCollectCtx *)userdata;
  if (!ctx->ok)
    return SDL_ENUM_FAILURE;
  char full[1280];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full)) {
    ctx->ok = false;
    return SDL_ENUM_FAILURE;
  }
  SDL_PathInfo info;
  if (unsafe_entry(full) || !SDL_GetPathInfo(full, &info)) {
    ctx->ok = false;
    return SDL_ENUM_FAILURE;
  }
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    if (!SDL_EnumerateDirectory(full, collect_pak_cb, ctx))
      ctx->ok = false;
    return ctx->ok ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
  }
  if (info.type != SDL_PATHTYPE_FILE ||
      is_scene_editor_state(full + ctx->root_len))
    return SDL_ENUM_CONTINUE;
  const char *rel = full + ctx->root_len;
  while (*rel == '/' || *rel == '\\')
    ++rel;
  if (!*rel || SDL_strlen(rel) >= sizeof(ctx->entries[0].path)) {
    ctx->ok = false;
    return SDL_ENUM_FAILURE;
  }
  size_t fsz = 0;
  void *buf = NULL;
  if (info.size > 0) {
    buf = SDL_LoadFile(full, &fsz);
    if (!buf || fsz > UINT32_MAX) {
      SDL_free(buf);
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
  }
  if (ctx->count >= ctx->cap) {
    const int ncap = ctx->cap > 0 ? ctx->cap * 2 : 32;
    StudioPakInputEntry *ne = (StudioPakInputEntry *)SDL_realloc(
        ctx->entries, (size_t)ncap * sizeof(*ne));
    void **no = (void **)SDL_realloc(ctx->owned, (size_t)ncap * sizeof(*no));
    if (!ne || !no) {
      if (ne)
        ctx->entries = ne;
      if (no)
        ctx->owned = no;
      SDL_free(buf);
      ctx->ok = false;
      return SDL_ENUM_FAILURE;
    }
    ctx->entries = ne;
    ctx->owned = no;
    ctx->cap = ncap;
  }
  SDL_memset(&ctx->entries[ctx->count], 0, sizeof(ctx->entries[ctx->count]));
  SDL_strlcpy(ctx->entries[ctx->count].path, rel,
              sizeof(ctx->entries[ctx->count].path));
  ctx->entries[ctx->count].data = buf;
  ctx->entries[ctx->count].size = (uint32_t)fsz;
  ctx->owned[ctx->count] = buf;
  ++ctx->count;
  return SDL_ENUM_CONTINUE;
}

static bool build_verified_pak(const char *proj_dir, const char *pak_path) {
  PakCollectCtx ctx = {.root_len = SDL_strlen(proj_dir), .ok = true};
  bool ok = !unsafe_entry(proj_dir) && !unsafe_entry(pak_path) &&
            SDL_EnumerateDirectory(proj_dir, collect_pak_cb, &ctx) && ctx.ok &&
            ctx.count > 0 && studio_pak_write(pak_path, ctx.entries, ctx.count);
  if (ok) {
    StudioPakIndex idx = {0};
    ok = studio_pak_read_index(pak_path, &idx) == 1 && idx.count == ctx.count;
    studio_pak_index_free(&idx);
  }
  for (int i = 0; i < ctx.count; ++i)
    SDL_free(ctx.owned[i]);
  SDL_free(ctx.owned);
  SDL_free(ctx.entries);
  return ok;
}

bool studio_pack_project_pak(const char *proj_dir, const char *pak_path) {
  return proj_dir && proj_dir[0] && pak_path && pak_path[0] &&
         build_verified_pak(proj_dir, pak_path);
}

/* Bildirimler derleme girdisidir. Kurulumun üst dizininden dosya alma. */
static bool export_license_files(const char *base, const char *stage) {
  char dir[1280], path[1280], optional[1280];
  SDL_snprintf(dir, sizeof(dir), "%s/LICENSES/licenses", stage);
  if (!SDL_CreateDirectory(dir))
    return false;
  for (size_t i = 0; i < SDL_arraysize(export_notices); ++i) {
    const ExportNotice *entry = &export_notices[i];
    if (SDL_snprintf(path, sizeof(path), "%s/%s", dir, entry->name) >=
            (int)sizeof(path) ||
        !SDL_SaveFile(path, entry->bytes, entry->size))
      return false;
    if (SDL_strcmp(entry->name, "OFL.txt") == 0) {
      SDL_snprintf(path, sizeof(path), "%s/editor-data/OFL.txt", stage);
      SDL_PathInfo info;
      if (!SDL_GetPathInfo(path, &info)) {
        if (!SDL_SaveFile(path, entry->bytes, entry->size))
          return false;
      } else {
        if (info.type != SDL_PATHTYPE_FILE || info.size != entry->size)
          return false;
        size_t count = 0;
        void *data = SDL_LoadFile(path, &count);
        const bool same = data && count == entry->size &&
                          SDL_memcmp(data, entry->bytes, count) == 0;
        SDL_free(data);
        if (!same)
          return false;
      }
    }
  }
  SDL_snprintf(path, sizeof(path), "%s/LICENSES/third_party.md", stage);
  if (!SDL_SaveFile(path, export_index, sizeof(export_index) - 1U))
    return false;

  SDL_PathInfo info;
  SDL_snprintf(optional, sizeof(optional), "%s/LICENSES/LICENSE", base);
  if (!SDL_GetPathInfo(optional, &info))
    return true;
  SDL_snprintf(path, sizeof(path), "%s/LICENSES/LICENSE", stage);
  return info.type == SDL_PATHTYPE_FILE && info.size > 0U &&
         copy_file_mode(optional, path, false);
}

bool studio_export_game(Studio *s, const char *out_dir) {
  if (!s || !s->has_project || !s->project_dir[0]) {
    if (s)
      studio_status(s, "Open or create a project before packaging.");
    return false;
  }
  char base[1024];
  const char *raw_base = s->edit->export_base_override[0]
                             ? s->edit->export_base_override
                             : SDL_GetBasePath();
  if (!raw_base || !raw_base[0]) {
    studio_status(s, "Packaging failed: application directory not found.");
    return false;
  }
  if (SDL_strlcpy(base, raw_base, sizeof(base)) >= sizeof(base)) {
    studio_status(s, "Packaging failed: application path is too long.");
    return false;
  }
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
    if (SDL_strlcpy(target, out_dir, sizeof(target)) >= sizeof(target)) {
      studio_status(s, "Packaging failed: output path is too long.");
      return false;
    }
  } else {
    char dist_dir[1100];
    SDL_snprintf(dist_dir, sizeof(dist_dir), "%s/dist", s->project_dir);
    if (unsafe_entry(dist_dir) || !SDL_CreateDirectory(dist_dir)) {
      studio_status(s, "Packaging failed: check the project's dist folder.");
      return false;
    }
    SDL_snprintf(target, sizeof(target), "%s/%s", dist_dir, target_name);
  }
  trim_trailing_sep(target);
  if (unsafe_entry(target)) {
    studio_status(s, "Packaging stopped: unsafe output path.");
    return false;
  }
  const bool had_old = SDL_GetPathInfo(target, &info);
  if (had_old) {
    char version[1280], project[1280], source[1280];
    SDL_snprintf(version, sizeof(version), "%s/VERSION.txt", target);
    SDL_snprintf(project, sizeof(project), "%s/project/project.mtproj", target);
    SDL_snprintf(source, sizeof(source), "%s/project.mtproj", target);
    if (info.type != SDL_PATHTYPE_DIRECTORY || SDL_GetPathInfo(source, NULL) ||
        !SDL_GetPathInfo(version, &info) || info.type != SDL_PATHTYPE_FILE ||
        !SDL_GetPathInfo(project, &info) || info.type != SDL_PATHTYPE_FILE) {
      studio_status(s, "Packaging stopped: output is not a game package.");
      return false;
    }
  }
  if (SDL_snprintf(stage, sizeof(stage), "%s.tmp", target) >=
          (int)sizeof(stage) ||
      SDL_snprintf(bak, sizeof(bak), "%s.bak", target) >= (int)sizeof(bak)) {
    studio_status(s, "Packaging failed: output path is too long.");
    return false;
  }

  /* Önceki kesintiden kalan dizinler kullanıcı verisi içerebilir. */
  if (unsafe_entry(stage) || unsafe_entry(bak) ||
      SDL_GetPathInfo(stage, NULL) || SDL_GetPathInfo(bak, NULL)) {
    studio_status(s, "Packaging stopped: check the existing .tmp or .bak.");
    return false;
  }
  char p_player[1280], p_data[1280], p_proj[1280];
  char p_ver[1280], p_launch[1280];
  SDL_snprintf(p_player, sizeof(p_player), "%s/%s", stage, player_name);
  SDL_snprintf(p_data, sizeof(p_data), "%s/editor-data", stage);
  SDL_snprintf(p_proj, sizeof(p_proj), "%s/project", stage);
  SDL_snprintf(p_ver, sizeof(p_ver), "%s/VERSION.txt", stage);

  bool ok = SDL_CreateDirectory(stage) &&
            copy_file_mode(player_src, p_player, true) &&
            copy_tree(data_src, p_data, NULL) &&
            copy_tree(s->project_dir, p_proj, "dist");
#ifdef _WIN32
  if (ok) {
    char p_sdl[1280];
    SDL_snprintf(p_sdl, sizeof(p_sdl), "%s/SDL3.dll", stage);
    ok = copy_file_mode(sdl_src, p_sdl, false);
  }
#endif
  if (ok && !export_license_files(base, stage)) {
    remove_tree(stage);
    studio_status(s,
                  "Packaging failed: check licenses and editor-data/OFL.txt.");
    return false;
  }
  if (ok) {
    char p_pak[1280];
    SDL_snprintf(p_pak, sizeof(p_pak), "%s/game.pak", stage);
    ok = build_verified_pak(p_proj, p_pak);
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

  if (had_old) {
    if (!SDL_RenamePath(target, bak)) {
      remove_tree(stage);
      studio_status(s, "Packaging failed: could not update target folder.");
      return false;
    }
  }
  if (!SDL_RenamePath(stage, target)) {
    remove_tree(stage);
    if (had_old && !SDL_RenamePath(bak, target)) {
      studio_status(s, "Packaging failed. Previous output is in .bak.");
      return false;
    }
    studio_status(s, "Packaging failed. Existing output preserved.");
    return false;
  }
  if (had_old)
    remove_tree(bak);
  studio_status(s, "Standalone game package created.");
  return true;
}

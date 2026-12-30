#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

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
  if (!SDL_GetPathInfo(src, &info)) {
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
  if (!SDL_GetPathInfo(full, &info))
    return SDL_ENUM_CONTINUE;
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
  if (!*rel || SDL_strlen(rel) >= sizeof(ctx->entries[0].path))
    return SDL_ENUM_CONTINUE;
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
  bool ok = SDL_EnumerateDirectory(proj_dir, collect_pak_cb, &ctx) && ctx.ok &&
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
      const char *fallback =
          "mathot third-party licenses: SDL3 (Zlib), Vulkan (Apache-2.0), "
          "VMA (MIT), tomlc17 (MIT), stb_image (MIT), miniaudio (MIT-0), "
          "Liberation Sans (SIL OFL 1.1).\n";
      ok = SDL_SaveFile(p_lic, fallback, SDL_strlen(fallback));
    }
    if (ok) {
      char root_lic1[1280], root_lic2[1280], p_root_lic[1280];
      SDL_snprintf(root_lic1, sizeof(root_lic1), "%s/LICENSES/LICENSE", base);
      SDL_snprintf(root_lic2, sizeof(root_lic2), "%s/../LICENSE", base);
      SDL_snprintf(p_root_lic, sizeof(p_root_lic), "%s/LICENSE", p_lic_dir);
      if (SDL_GetPathInfo(root_lic1, &info) && info.type == SDL_PATHTYPE_FILE)
        ok = copy_file_mode(root_lic1, p_root_lic, false);
      else if (SDL_GetPathInfo(root_lic2, &info) &&
               info.type == SDL_PATHTYPE_FILE)
        ok = copy_file_mode(root_lic2, p_root_lic, false);
    }
    if (ok) {
      char p_lic_sub[1280];
      SDL_snprintf(p_lic_sub, sizeof(p_lic_sub), "%s/licenses", p_lic_dir);
      ok = SDL_CreateDirectory(p_lic_sub);
      static const char *const kBundledLics[] = {
          "VMA.txt",  "tomlc17.txt", "stb_image.txt", "miniaudio.txt",
#ifdef _WIN32
          "SDL3.txt",
#endif
      };
      for (size_t li = 0; ok && li < SDL_arraysize(kBundledLics); ++li) {
        char lc1[1280], lc2[1280], ldst[1280];
        SDL_snprintf(lc1, sizeof(lc1), "%s/LICENSES/licenses/%s", base,
                     kBundledLics[li]);
        SDL_snprintf(lc2, sizeof(lc2), "%s/../third_party/licenses/%s", base,
                     kBundledLics[li]);
        SDL_snprintf(ldst, sizeof(ldst), "%s/%s", p_lic_sub, kBundledLics[li]);
        if (SDL_GetPathInfo(lc1, &info) && info.type == SDL_PATHTYPE_FILE)
          ok = copy_file_mode(lc1, ldst, false);
        else if (SDL_GetPathInfo(lc2, &info) && info.type == SDL_PATHTYPE_FILE)
          ok = copy_file_mode(lc2, ldst, false);
      }
      if (ok) {
        char ofl_src[1280], ofl_dst[1280];
        SDL_snprintf(ofl_src, sizeof(ofl_src), "%s/OFL.txt", data_src);
        SDL_snprintf(ofl_dst, sizeof(ofl_dst), "%s/OFL.txt", p_lic_sub);
        if (SDL_GetPathInfo(ofl_src, &info) && info.type == SDL_PATHTYPE_FILE)
          ok = copy_file_mode(ofl_src, ofl_dst, false);
      }
    }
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

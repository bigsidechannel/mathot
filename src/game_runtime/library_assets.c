#include "library_internal.h"
#include <mathot/mathot.h>

static void scan_assets_dir(Studio *s, const char *root, const char *sub,
                            int depth);
static int studio_asset_sync_registry_impl(Studio *s, bool explicit_sync);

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
             (studio_lib_extension(fname, ".png") ||
              studio_lib_extension(fname, ".wav"))) {
    if (ctx->depth == 1 && SDL_strcasecmp(ctx->sub, "editor") == 0 &&
        is_bundled_editor_file(full, fname))
      return SDL_ENUM_CONTINUE;
    studio_lib_add_file(ctx->s, rel, NULL);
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
  if (studio_lib_full_path(s, "assets", dir, sizeof(dir)) &&
      SDL_GetPathInfo(dir, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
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
    if (!studio_lib_full_path(s, rel_buf, dir, sizeof dir) ||
        !SDL_CreateDirectory(dir))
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
  if (studio_lib_full_path(s, "assets", dir, sizeof(dir)))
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
        cur->import_meta = pr->import_meta;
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
  (void)studio_asset_sync_registry_impl(s, false);
  studio_atlases_reload(s);
  studio_map_refresh_profiles(s);
  studio_refresh_folders(s);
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
  const bool old_wav = studio_lib_extension(spec.old_path, ".wav");
  const bool old_png = studio_lib_extension(spec.old_path, ".png");
  const bool new_wav = studio_lib_extension(spec.new_path, ".wav");
  const bool new_png = studio_lib_extension(spec.new_path, ".png");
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
  if (!studio_lib_full_path(s, spec.old_path, old_disk, sizeof old_disk) ||
      !studio_lib_full_path(s, spec.new_path, new_disk, sizeof new_disk) ||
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
  if (want_wav ? !studio_lib_extension(spec.src_path, ".wav")
               : !studio_lib_extension(spec.src_path, ".png")) {
    studio_status(s, "Reimport rejected; previous preview preserved.");
    return false;
  }
  Media cand = {.audio = want_wav, .import_meta = existing->import_meta};
  if (!studio_lib_decode(s, &cand, spec.src_path)) {
    if (cand.texture.id && s->renderer)
      (void)mt_texture_release(s->renderer, cand.texture);
    studio_status(s, "Reimport rejected; previous preview preserved.");
    return false;
  }
  char dst_disk[1280];
  if (!studio_lib_full_path(s, spec.rel_path, dst_disk, sizeof dst_disk) ||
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
  if (!studio_lib_full_path(s, rel_path, disk, sizeof disk) ||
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

bool studio_set_asset_import_meta(Studio *s, const char *rel_path,
                                  MtAssetImportMeta meta) {
  if (!s || !s->has_project || !s->project_dir[0] || !rel_path ||
      !rel_path[0] ||
      mt_asset_import_meta_validate(&meta, nullptr) != MT_SUCCESS) {
    return false;
  }
  Media *m = studio_find(s, rel_path);
  if (!m || m->audio)
    return false;
  const int reg_idx = studio_asset_reg_find_path(&s->asset_registry, rel_path);
  if (reg_idx < 0 ||
      s->asset_registry.items[reg_idx].kind != STUDIO_ASSET_IMAGE)
    return false;
  char meta_path[1100];
  if (SDL_snprintf(meta_path, sizeof meta_path, "%s/project.meta",
                   s->project_dir) >= (int)sizeof meta_path)
    return false;
  const MtAssetImportMeta prev_reg =
      s->asset_registry.items[reg_idx].import_meta;
  const MtAssetImportMeta prev_media = m->import_meta;
  meta.has_explicit = true;
  Media rebuilt = {.audio = false, .import_meta = meta};
  bool has_rebuilt = false;
  if (s->renderer && !m->broken && !m->stale_preview && m->texture.id) {
    char disk_path[1280];
    if (studio_lib_full_path(s, rel_path, disk_path, sizeof disk_path) &&
        studio_lib_decode(s, &rebuilt, disk_path)) {
      has_rebuilt = true;
    }
  }
  s->asset_registry.items[reg_idx].import_meta = meta;
  m->import_meta = meta;
  if (!studio_asset_reg_save(&s->asset_registry, meta_path)) {
    if (has_rebuilt && rebuilt.texture.id)
      (void)mt_texture_release(s->renderer, rebuilt.texture);
    s->asset_registry.items[reg_idx].import_meta = prev_reg;
    m->import_meta = prev_media;
    return false;
  }
  if (has_rebuilt) {
    if (m->texture.id)
      (void)mt_texture_release(s->renderer, m->texture);
    m->texture = rebuilt.texture;
    m->aspect = rebuilt.aspect;
  }
  bool reload_atlases = false;
  for (int i = 0; i < s->atlas_count && i < STUDIO_ATLAS_MAX; ++i) {
    if (SDL_strcmp(s->atlases[i].image, rel_path) == 0) {
      reload_atlases = true;
      break;
    }
  }
  if (reload_atlases)
    studio_atlases_reload(s);
  studio_map_refresh_profiles(s);
  return true;
}

bool studio_get_asset_import_meta(const Studio *s, const char *rel_path,
                                  MtAssetImportMeta *out_meta) {
  if (!s || !rel_path || !rel_path[0] || !out_meta)
    return false;
  if (studio_asset_reg_get_import_meta(&s->asset_registry, rel_path, out_meta))
    return true;
  for (int i = 0; i < s->count; ++i) {
    if (!s->media[i].audio && SDL_strcmp(s->media[i].path, rel_path) == 0) {
      *out_meta = s->media[i].import_meta;
      return true;
    }
  }
  return false;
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

static int studio_asset_sync_registry_impl(Studio *s, bool explicit_sync) {
  if (!s || !s->has_project || !s->project_dir[0])
    return 0;
  char meta_path[1100];
  if (SDL_snprintf(meta_path, sizeof(meta_path), "%s/project.meta",
                   s->project_dir) >= (int)sizeof(meta_path))
    return 0;
  const bool meta_exists = SDL_GetPathInfo(meta_path, NULL);
  if (s->asset_registry.count == 0) {
    const int load_rc = studio_asset_reg_load(&s->asset_registry, meta_path);
    if (load_rc < 0 || (load_rc == 0 && meta_exists)) {
      /* Bozuk veya okunamayan üstveriyi ezme; önceki projenin kayıtlarını da
         yeni projeye taşıma. */
      studio_asset_reg_free(&s->asset_registry);
      studio_asset_reg_init(&s->asset_registry);
      return 0;
    }
  }
  /* Workspace switches clear the previous registry. Keep in-memory IDs
   * across rescans even when this project has no metadata on disk. */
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
    if (!studio_lib_full_path(s, m->path, full, sizeof(full)))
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
      if (items[k].kind == STUDIO_ASSET_IMAGE &&
          !rec->import_meta.has_explicit && m->import_meta.has_explicit) {
        rec->import_meta = m->import_meta;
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
      if (items[k].kind == STUDIO_ASSET_IMAGE && m->import_meta.has_explicit) {
        s->asset_registry.items[s->asset_registry.count - 1].import_meta =
            m->import_meta;
      }
      changed = true;
    }
  }

  /* Mirror resolved import metadata onto Media entries in memory. */
  for (int k = 0; k < proj_n; ++k) {
    Media *m = &s->media[s->builtin_count + k];
    if (m->audio) {
      m->import_meta = mt_asset_import_meta_legacy();
      continue;
    }
    MtAssetImportMeta resolved = mt_asset_import_meta_legacy();
    if (studio_asset_reg_get_import_meta(&s->asset_registry, m->path,
                                         &resolved)) {
      m->import_meta = resolved;
    } else if (!m->import_meta.has_explicit) {
      m->import_meta = mt_asset_import_meta_legacy();
    }
    if (s->renderer && !m->broken && !m->stale_preview && m->texture.id) {
      const MtTextureCreateOptions want_opts =
          studio_lib_texture_options(&m->import_meta);
      MtTextureMipInfo cur_info = {0};
      if (mt_texture_get_mip_info(s->renderer, m->texture, &cur_info) &&
          (cur_info.color_space != want_opts.color_space ||
           cur_info.alpha_mode != want_opts.alpha_mode ||
           cur_info.mip_mode != want_opts.mip_mode)) {
        char disk_path[1280];
        Media cand = {.audio = false, .import_meta = m->import_meta};
        if (studio_lib_full_path(s, m->path, disk_path, sizeof disk_path) &&
            studio_lib_decode(s, &cand, disk_path)) {
          (void)mt_texture_release(s->renderer, m->texture);
          m->texture = cand.texture;
          m->aspect = cand.aspect;
        }
      }
    }
  }

  SDL_free(items);
  /* Opening or scanning a project in Studio or Player must never write
   * project.meta to disk. Explicit asset actions (import/rename/delete) and
   * explicit project saves persist the registry. */
  if (explicit_sync &&
      (changed || (!meta_exists && s->asset_registry.count > 0)))
    (void)studio_asset_reg_save(&s->asset_registry, meta_path);
  return relinked;
}

int studio_asset_sync_registry(Studio *s) {
  return studio_asset_sync_registry_impl(s, true);
}

bool studio_load_ui(Studio *s) {
  if (!s || !s->renderer)
    return false;
  if (!studio_lib_sheet(s, false) || !studio_lib_sheet(s, true))
    return false;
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
  s->builtin_count = 0;
  studio_gamepad_start(s);
  return true;
}

bool studio_load_sample_assets(Studio *s) {
  if (!s || !s->renderer)
    return false;
  if (!s->valley.id) {
    SDL_Surface *sky = studio_lib_builtin("valley");
    const bool ok = studio_lib_upload(s, sky, &s->valley);
    SDL_DestroySurface(sky);
    if (!ok)
      return false;
  }
  if (s->builtin_count > 0)
    return true;
  static const char *const kFiles[6] = {"player", "pine",  "ground",
                                        "goal",   "ledge", "box"};
  static const char *const kNames[6] = {"Robot",   "Pine", "Island",
                                        "Crystal", "Rock", "Crate"};
  enum { SAMPLE_SPRITE_COUNT = 6 };
  if (s->count < 0 || s->count + SAMPLE_SPRITE_COUNT > LIB_MAX)
    return false;
  Media loaded[SAMPLE_SPRITE_COUNT] = {0};
  for (int i = 0; i < SAMPLE_SPRITE_COUNT; ++i) {
    Media *m = &loaded[i];
    SDL_snprintf(m->path, sizeof(m->path), "sprites/%s.png", kFiles[i]);
    SDL_strlcpy(m->name, kNames[i], sizeof(m->name));
    SDL_Surface *image = studio_lib_builtin(kFiles[i]);
    const bool ok = studio_lib_upload(s, image, &m->texture);
    if (ok)
      m->aspect = (float)image->w / (float)image->h;
    SDL_DestroySurface(image);
    if (!ok) {
      for (int k = 0; k < i; ++k) {
        if (loaded[k].texture.id)
          (void)mt_texture_release(s->renderer, loaded[k].texture);
      }
      return false;
    }
  }
  if (s->count > 0) {
    SDL_memmove(&s->media[SAMPLE_SPRITE_COUNT], &s->media[0],
                (size_t)s->count * sizeof(Media));
  }
  SDL_memcpy(&s->media[0], loaded, sizeof(loaded));
  s->builtin_count = SAMPLE_SPRITE_COUNT;
  s->count += SAMPLE_SPRITE_COUNT;
  return true;
}

bool studio_load(Studio *s) {
  if (!studio_load_ui(s))
    return false;
  if (!studio_load_sample_assets(s))
    return false;
  studio_reload_assets(s);
  return true;
}

void studio_unload(Studio *s) {
  studio_map_free(s->world);
  s->world = NULL;
  s->app.world_map = NULL;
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

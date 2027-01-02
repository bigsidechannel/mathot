#include <mathot/editor.h>
#include <mathot/mathot.h>
#include "check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static wchar_t *to_wide(const char *utf8) {
  const int n =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
  if (n <= 0)
    return NULL;
  wchar_t *w = calloc((size_t)n, sizeof(wchar_t));
  if (w == NULL)
    return NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, w, n) == 0) {
    free(w);
    return NULL;
  }
  return w;
}

static FILE *open_u8(const char *path, const wchar_t *mode) {
  wchar_t *w = to_wide(path);
  if (w == NULL)
    return NULL;
  FILE *fp = _wfopen(w, mode);
  free(w);
  return fp;
}

static void rm_file(const char *path) {
  wchar_t *w = to_wide(path);
  if (w != NULL) {
    (void)DeleteFileW(w);
    free(w);
  }
}

static void rm_dir(const char *path) {
  wchar_t *w = to_wide(path);
  if (w != NULL) {
    (void)RemoveDirectoryW(w);
    free(w);
  }
}

static bool mk_dir(const char *path) {
  wchar_t *w = to_wide(path);
  if (w == NULL)
    return false;
  const BOOL ok = CreateDirectoryW(w, NULL);
  const DWORD err = GetLastError();
  free(w);
  return ok || err == ERROR_ALREADY_EXISTS;
}

static bool move_dir(const char *from, const char *to) {
  wchar_t *wf = to_wide(from);
  wchar_t *wt = to_wide(to);
  if (wf == NULL || wt == NULL) {
    free(wf);
    free(wt);
    return false;
  }
  const BOOL ok = MoveFileW(wf, wt);
  free(wf);
  free(wt);
  return ok != 0;
}
#else
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

static FILE *open_u8(const char *path, const char *mode) {
  return fopen(path, mode);
}

static void rm_file(const char *path) { (void)remove(path); }

static void rm_dir(const char *path) { (void)rmdir(path); }

static bool mk_dir(const char *path) {
  return mkdir(path, 0755) == 0 || errno == EEXIST;
}

static bool move_dir(const char *from, const char *to) {
  return rename(from, to) == 0;
}
#endif

static void cleanup_project(const char *dir) {
  char buf[512];
  const size_t dlen = strlen(dir);
  static const char *const files[] = {"/project.mtproj", "/not.txt"};
  static const char *const subdirs[] = {"/assets", "/scenes"};
  for (size_t i = 0; i < 2; ++i) {
    const size_t flen = strlen(files[i]);
    if (dlen + flen < sizeof(buf)) {
      for (size_t k = 0; k < dlen; ++k)
        buf[k] = dir[k];
      for (size_t k = 0; k <= flen; ++k)
        buf[dlen + k] = files[i][k];
      rm_file(buf);
    }
  }
  for (size_t i = 0; i < 2; ++i) {
    const size_t slen = strlen(subdirs[i]);
    if (dlen + slen < sizeof(buf)) {
      for (size_t k = 0; k < dlen; ++k)
        buf[k] = dir[k];
      for (size_t k = 0; k <= slen; ++k)
        buf[dlen + k] = subdirs[i][k];
      rm_dir(buf);
    }
  }
  rm_dir(dir);
}

static void check_turkish_path_and_move(void) {
  const char *orig_dir = "Proje Örneği ÇĞİÖŞÜ";
  const char *moved_dir = "Taşınan Proje Alanı";
  cleanup_project(orig_dir);
  cleanup_project(moved_dir);

  MtEditorProject created = {0};
  CHECK(mt_editor_project_create(
            (MtProjectCreateSpec){.directory = orig_dir,
                                  .name = "Yörünge Deneyi 2D"},
            &created) == MT_SUCCESS);
  CHECK(created.format_version == 1);
  CHECK(strcmp(created.name, "Yörünge Deneyi 2D") == 0);
  CHECK(strcmp(created.engine_version, mt_version()) == 0);
  CHECK(strcmp(created.main_scene, "scenes/main.mtscene") == 0);

  /* Proje klasörünü Türkçe karakter ve boşluk içeren yeni konuma taşı. */
  CHECK(move_dir(orig_dir, moved_dir));

  MtEditorProject reopened = {0};
  CHECK(mt_editor_project_open(moved_dir, &reopened) == MT_SUCCESS);
  CHECK(reopened.format_version == 1);
  CHECK(strcmp(reopened.name, created.name) == 0);
  CHECK(strcmp(reopened.engine_version, created.engine_version) == 0);
  CHECK(strcmp(reopened.main_scene, created.main_scene) == 0);

  /* Başkasının geçici dosyasını silme veya üzerine yazma. */
  const char *tmp = "Taşınan Proje Alanı/project.mtproj.tmp";
#ifdef _WIN32
  FILE *fp = open_u8(tmp, L"wbx");
#else
  FILE *fp = open_u8(tmp, "wbx");
#endif
  CHECK(fp != NULL);
  CHECK(fputs("keep", fp) != EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_editor_project_set_main_scene(moved_dir, "scenes/new.mtscene",
                                         &reopened) == MT_ERROR_IO);
  CHECK(strcmp(reopened.main_scene, created.main_scene) == 0);
  CHECK(mt_editor_project_open(moved_dir, &reopened) == MT_SUCCESS);
  CHECK(strcmp(reopened.main_scene, created.main_scene) == 0);
#ifdef _WIN32
  fp = open_u8(tmp, L"rb");
#else
  fp = open_u8(tmp, "rb");
#endif
  CHECK(fp != NULL);
  char kept[5] = {0};
  CHECK(fread(kept, 1, 4, fp) == 4);
  CHECK(strcmp(kept, "keep") == 0 && fgetc(fp) == EOF);
  CHECK(fclose(fp) == 0);
  rm_file(tmp);
  CHECK(mt_editor_project_set_main_scene(moved_dir, "scenes/new.mtscene",
                                         &reopened) == MT_SUCCESS);
  CHECK(mt_editor_project_open(moved_dir, &reopened) == MT_SUCCESS);
  CHECK(strcmp(reopened.main_scene, "scenes/new.mtscene") == 0);

  /* Eski konumda artık proje yok -> MT_ERROR_IO */
  MtEditorProject sentinel = {.format_version = 77};
  CHECK(mt_editor_project_open(orig_dir, &sentinel) == MT_ERROR_IO);
  CHECK(sentinel.format_version == 77);

  cleanup_project(moved_dir);
}

static void check_nonempty_and_errors(void) {
  const char *full_dir = "Dolu Klasör Testi";
  cleanup_project(full_dir);
  CHECK(mk_dir(full_dir));

  const char *note_path = "Dolu Klasör Testi/not.txt";
#ifdef _WIN32
  FILE *fp = open_u8(note_path, L"wb");
#else
  FILE *fp = open_u8(note_path, "wb");
#endif
  CHECK(fp != NULL);
  CHECK(fputs("korunan-veri", fp) != EOF);
  CHECK(fclose(fp) == 0);

  /* Dolu klasöre proje oluşturma reddedilmeli ve mevcut dosya korunmalı. */
  MtEditorProject sentinel = {.format_version = 55};
  CHECK(mt_editor_project_create(
            (MtProjectCreateSpec){.directory = full_dir, .name = "Test"},
            &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.format_version == 55);

  char read_buf[32] = {0};
#ifdef _WIN32
  fp = open_u8(note_path, L"rb");
#else
  fp = open_u8(note_path, "rb");
#endif
  CHECK(fp != NULL);
  CHECK(fread(read_buf, 1, 12, fp) == 12);
  CHECK(fclose(fp) == 0);
  CHECK(strcmp(read_buf, "korunan-veri") == 0);

  /* Desteklenmeyen sürüm -> MT_ERROR_UNSUPPORTED */
  const char *proj_path = "Dolu Klasör Testi/project.mtproj";
#ifdef _WIN32
  fp = open_u8(proj_path, L"wb");
#else
  fp = open_u8(proj_path, "wb");
#endif
  CHECK(fp != NULL);
  CHECK(fputs("mathot-project-v99\nchecksum=0000000000000000\n", fp) != EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_editor_project_open(full_dir, &sentinel) == MT_ERROR_UNSUPPORTED);
  CHECK(sentinel.format_version == 55);

  /* Bozuk sağlama toplamı -> MT_ERROR_INVALID_ARGUMENT */
#ifdef _WIN32
  fp = open_u8(proj_path, L"wb");
#else
  fp = open_u8(proj_path, "wb");
#endif
  CHECK(fp != NULL);
  CHECK(fputs("mathot-project-v1\nchecksum=0000000000000000\nname=X\n", fp) !=
        EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_editor_project_open(full_dir, &sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.format_version == 55);

  cleanup_project(full_dir);
}

typedef struct {
  const char *path;
  const char *text;
} TestWriteSpec;

static bool write_text_path(TestWriteSpec spec) {
#ifdef _WIN32
  FILE *fp = open_u8(spec.path, L"wb");
#else
  FILE *fp = open_u8(spec.path, "wb");
#endif
  if (fp == NULL)
    return false;
  const bool ok = fputs(spec.text, fp) != EOF && fclose(fp) == 0;
  return ok;
}

typedef struct {
  char *dst;
  size_t cap;
  const char *prefix;
  const char *suffix;
} TestJoinSpec;

typedef struct {
  char *dst;
  size_t cap;
  const char *prefix;
  size_t value;
} TestIdxSpec;

static bool join_pair(TestJoinSpec spec) {
  size_t pos = 0;
  for (size_t i = 0; spec.prefix[i] != '\0'; ++i) {
    if (pos + 1U >= spec.cap)
      return false;
    spec.dst[pos++] = spec.prefix[i];
  }
  for (size_t i = 0; spec.suffix[i] != '\0'; ++i) {
    if (pos + 1U >= spec.cap)
      return false;
    spec.dst[pos++] = spec.suffix[i];
  }
  spec.dst[pos] = '\0';
  return true;
}

static bool join_indexed(TestIdxSpec spec) {
  size_t pos = 0;
  for (size_t i = 0; spec.prefix[i] != '\0'; ++i) {
    if (pos + 1U >= spec.cap)
      return false;
    spec.dst[pos++] = spec.prefix[i];
  }
  char digits[32] = {0};
  size_t d = 0;
  size_t v = spec.value;
  if (v == 0U) {
    digits[d++] = '0';
  } else {
    while (v > 0U && d < sizeof(digits)) {
      digits[d++] = (char)('0' + (v % 10U));
      v /= 10U;
    }
  }
  while (d > 0U) {
    if (pos + 1U >= spec.cap)
      return false;
    spec.dst[pos++] = digits[--d];
  }
  spec.dst[pos] = '\0';
  return true;
}

static bool format_outdated_mtproj(TestJoinSpec spec, uint64_t hash) {
  static const char kHex[] = "0123456789abcdef";
  char hex[17] = {0};
  for (int i = 0; i < 16; ++i)
    hex[i] = kHex[(hash >> (unsigned)((15 - i) * 4)) & 0xfU];
  char mid[64] = {0};
  if (!join_pair((TestJoinSpec){.dst = mid,
                                .cap = sizeof(mid),
                                .prefix = "mathot-project-v1\nchecksum=",
                                .suffix = hex}))
    return false;
  char tail[128] = {0};
  if (!join_pair((TestJoinSpec){.dst = tail,
                                .cap = sizeof(tail),
                                .prefix = "\n",
                                .suffix = spec.prefix}))
    return false;
  return join_pair((TestJoinSpec){
      .dst = spec.dst, .cap = spec.cap, .prefix = mid, .suffix = tail});
}

static void rm_tree_shallow_hub(const char *dir) {
  static const char *const kFiles[] = {
      "/project.mtproj",
      "/project.mtproj.tmp",
      "/scenes/main.mtscene",
      "/include/mathot_sdk2d.h",
      "/src/game_module.c",
      "/assets/player.png",
      "/assets/ground.png",
      "/assets/ledge.png",
      "/assets/box.png",
      "/assets/goal.png",
      "/assets/pine.png",
      "/assets/valley.png",
      "/showcase_src/game.c",
      "/showcase_src/game.h",
      "/showcase_src/CMakeLists.txt",
      "/showcase_src/README.md",
      "/mathot_sdk2d.h",
      "/player.png",
      "/ground.png",
      "/ledge.png",
      "/box.png",
      "/goal.png",
      "/pine.png",
      "/valley.png",
      "/game.c",
      "/game.h",
      "/CMakeLists.txt",
      "/README.md",
      "/keep.txt",
  };
  static const char *const kDirs[] = {
      "/assets", "/scenes", "/include", "/src", "/showcase_src",
  };
  char path[512] = {0};
  for (size_t i = 0; i < sizeof(kFiles) / sizeof(kFiles[0]); ++i) {
    if (join_pair((TestJoinSpec){.dst = path,
                                 .cap = sizeof(path),
                                 .prefix = dir,
                                 .suffix = kFiles[i]}))
      rm_file(path);
  }
  for (size_t i = 0; i < sizeof(kDirs) / sizeof(kDirs[0]); ++i) {
    if (join_pair((TestJoinSpec){.dst = path,
                                 .cap = sizeof(path),
                                 .prefix = dir,
                                 .suffix = kDirs[i]}))
      rm_dir(path);
  }
  rm_dir(dir);
}

static void write_outdated_mtproj(const char *dir) {
  static const char kBody[] =
      "name=OldProj\nengine=1.0.0\nmain_scene=scenes/main.mtscene\n";
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < sizeof(kBody) - 1U; ++i) {
    hash ^= (uint64_t)(unsigned char)kBody[i];
    hash *= 1099511628211ULL;
  }
  char pfile[512] = {0};
  char content[512] = {0};
  CHECK(join_pair((TestJoinSpec){.dst = pfile,
                                 .cap = sizeof(pfile),
                                 .prefix = dir,
                                 .suffix = "/project.mtproj"}));
  CHECK(format_outdated_mtproj((TestJoinSpec){.dst = content,
                                              .cap = sizeof(content),
                                              .prefix = kBody,
                                              .suffix = ""},
                               hash));
  CHECK(write_text_path((TestWriteSpec){.path = pfile, .text = content}));
}

static void check_hub_templates_and_health(void) {
  const size_t tpl_count = mt_editor_hub_template_count();
  CHECK(tpl_count == 17U);
  CHECK(tpl_count > 16U);
  CHECK(mt_editor_hub_template_at(99U) == NULL);
  CHECK(mt_editor_hub_template_find(NULL) == NULL);
  CHECK(mt_editor_hub_template_find("") == NULL);
  CHECK(mt_editor_hub_template_find("nonexistent") == NULL);

  for (size_t i = 0; i < tpl_count; ++i) {
    const MtHubTemplateInfo *info = mt_editor_hub_template_at(i);
    CHECK(info != NULL && info->id != NULL && info->id[0] != '\0');
    CHECK(info->title != NULL && info->title[0] != '\0');
    CHECK(info->category != NULL && info->category[0] != '\0');
    CHECK(info->summary != NULL && info->summary[0] != '\0');
    if (strcmp(info->id, "empty_2d") == 0) {
      CHECK(info->node_count == 0U);
      CHECK(!info->has_module);
    } else {
      CHECK(info->node_count >= 1U);
      CHECK(info->has_module);
    }
    CHECK(mt_editor_hub_template_find(info->id) == info);
    for (size_t j = i + 1U; j < tpl_count; ++j) {
      const MtHubTemplateInfo *other = mt_editor_hub_template_at(j);
      CHECK(other != NULL && strcmp(info->id, other->id) != 0);
    }
  }

  /* Pagination coverage: empty (0), 15, 16, 17, and >16 (25, 100) catalogs. */
  const MtHubPageWindow w0 = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 0U, .per_page = 6U, .requested_page = 0U});
  CHECK(w0.page_count == 1U && w0.current_page == 0U && w0.start_index == 0U &&
        w0.item_count == 0U);
  const MtHubPageWindow w0_oob = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 0U, .per_page = 0U, .requested_page = 5U});
  CHECK(w0_oob.per_page == 1U && w0_oob.page_count == 1U &&
        w0_oob.item_count == 0U);
  const MtHubPageWindow w15 = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 15U, .per_page = 6U, .requested_page = 2U});
  CHECK(w15.page_count == 3U && w15.current_page == 2U &&
        w15.start_index == 12U && w15.item_count == 3U);
  const MtHubPageWindow w17_p2 = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 17U, .per_page = 6U, .requested_page = 2U});
  CHECK(w17_p2.page_count == 3U && w17_p2.current_page == 2U &&
        w17_p2.start_index == 12U && w17_p2.item_count == 5U);
  const MtHubPageWindow w17_clamp = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 17U, .per_page = 6U, .requested_page = 99U});
  CHECK(w17_clamp.current_page == 2U && w17_clamp.item_count == 5U);
  const MtHubPageWindow w25 = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 25U, .per_page = 6U, .requested_page = 4U});
  CHECK(w25.page_count == 5U && w25.current_page == 4U &&
        w25.start_index == 24U && w25.item_count == 1U);
  const MtHubPageWindow w100 = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = 100U, .per_page = 6U, .requested_page = 16U});
  CHECK(w100.page_count == 17U && w100.current_page == 16U &&
        w100.start_index == 96U && w100.item_count == 4U);

  /* Mock editor-data directory so test is CWD-independent. */
  const char *mock_data = "hub_mock_data";
  rm_tree_shallow_hub(mock_data);
  CHECK(mk_dir(mock_data));
  static const char *const kMockFiles[] = {
      "mathot_sdk2d.h", "player.png", "ground.png", "ledge.png",
      "box.png",        "goal.png",   "pine.png",   "valley.png",
  };
  for (size_t i = 0; i < sizeof(kMockFiles) / sizeof(kMockFiles[0]); ++i) {
    char mp[512] = {0};
    CHECK(join_pair((TestJoinSpec){.dst = mp,
                                   .cap = sizeof(mp),
                                   .prefix = "hub_mock_data/",
                                   .suffix = kMockFiles[i]}));
    CHECK(write_text_path((TestWriteSpec){.path = mp, .text = "stub"}));
  }

  /* Create and verify representative templates across all categories, including
     Empty 2D (0 nodes, no module/SDK/demo assets) and Minimal Technical
     Showcase. */
  static const char *const kSampleTpls[] = {
      "empty_2d",    "minimal_showcase", "blank",  "metroidvania",
      "roguelike",   "fighter",          "rhythm", "visual_novel",
      "deckbuilder", "endless_runner",
  };
  for (size_t i = 0; i < sizeof(kSampleTpls) / sizeof(kSampleTpls[0]); ++i) {
    char dir[128] = {0};
    CHECK(join_pair((TestJoinSpec){.dst = dir,
                                   .cap = sizeof(dir),
                                   .prefix = "hub_tpl_",
                                   .suffix = kSampleTpls[i]}));
    rm_tree_shallow_hub(dir);
    MtEditorProject created = {0};
    CHECK(mt_editor_hub_create_from_template(
              (MtHubCreateFromTemplateSpec){
                  .directory = dir,
                  .name = kSampleTpls[i],
                  .template_id = kSampleTpls[i],
                  .editor_data_dir = mock_data,
              },
              &created) == MT_SUCCESS);
    MtHubRecentEntry entry = {0};
    CHECK(mt_editor_hub_inspect_project(dir, &entry) == MT_SUCCESS);
    CHECK(entry.health_flags == MT_HUB_HEALTH_OK);
    if (strcmp(kSampleTpls[i], "empty_2d") == 0) {
      CHECK(entry.scene_node_count == 0U && entry.preview_count == 0U);
      char mod_chk[256] = {0};
      char sdk_chk[256] = {0};
      char png_chk[256] = {0};
      CHECK(join_pair((TestJoinSpec){.dst = mod_chk,
                                     .cap = sizeof(mod_chk),
                                     .prefix = dir,
                                     .suffix = "/src/game_module.c"}));
      CHECK(join_pair((TestJoinSpec){.dst = sdk_chk,
                                     .cap = sizeof(sdk_chk),
                                     .prefix = dir,
                                     .suffix = "/include/mathot_sdk2d.h"}));
      CHECK(join_pair((TestJoinSpec){.dst = png_chk,
                                     .cap = sizeof(png_chk),
                                     .prefix = dir,
                                     .suffix = "/assets/player.png"}));
#ifdef _WIN32
      CHECK(open_u8(mod_chk, L"rb") == NULL);
      CHECK(open_u8(sdk_chk, L"rb") == NULL);
      CHECK(open_u8(png_chk, L"rb") == NULL);
#else
      CHECK(open_u8(mod_chk, "rb") == NULL);
      CHECK(open_u8(sdk_chk, "rb") == NULL);
      CHECK(open_u8(png_chk, "rb") == NULL);
#endif
    } else {
      CHECK(entry.scene_node_count >= 1U && entry.preview_count >= 1U);
    }
    rm_tree_shallow_hub(dir);
  }

  /* Invalid editor_data_dir must fail BEFORE creating destination directory. */
  const char *bad_data_dst = "hub_bad_data_dst";
  rm_tree_shallow_hub(bad_data_dst);
  MtEditorProject bad_out = {.format_version = 99};
  CHECK(mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = bad_data_dst,
                .name = "BadData",
                .template_id = "minimal_showcase",
                .editor_data_dir = "hub_missing_editor_data_xyz",
            },
            &bad_out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bad_out.format_version == 99);
  MtHubRecentEntry bad_entry = {0};
  CHECK(mt_editor_hub_inspect_project(bad_data_dst, &bad_entry) == MT_SUCCESS);
  CHECK((bad_entry.health_flags & MT_HUB_WARN_MISSING_PROJECT) != 0U);

  /* Negative template creation preserves sentinel and existing files. */
  const char *clash_dir = "hub_clash_dir";
  rm_tree_shallow_hub(clash_dir);
  CHECK(mk_dir(clash_dir));
  CHECK(write_text_path(
      (TestWriteSpec){.path = "hub_clash_dir/keep.txt", .text = "safe"}));
  MtEditorProject sentinel = {.format_version = 42};
  CHECK(mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = clash_dir,
                .name = "Clash",
                .template_id = "platformer",
                .editor_data_dir = mock_data,
            },
            &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = "hub_bad_tpl",
                .name = "Bad",
                .template_id = "unknown_tpl",
                .editor_data_dir = NULL,
            },
            &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.format_version == 42);
  rm_tree_shallow_hub(clash_dir);

  /* Health diagnostics: missing SDK, version mismatch, missing asset, corrupt,
     missing directory. */
  const char *warn_dir = "hub_warn_proj";
  rm_tree_shallow_hub(warn_dir);
  MtEditorProject wp = {0};
  CHECK(mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = warn_dir,
                .name = "WarnProj",
                .template_id = "platformer",
                .editor_data_dir = mock_data,
            },
            &wp) == MT_SUCCESS);
  rm_file("hub_warn_proj/include/mathot_sdk2d.h");
  rm_file("hub_warn_proj/assets/ledge.png");
  write_outdated_mtproj(warn_dir);
  MtHubRecentEntry wentry = {0};
  CHECK(mt_editor_hub_inspect_project(warn_dir, &wentry) == MT_SUCCESS);
  CHECK((wentry.health_flags & MT_HUB_WARN_MISSING_SDK) != 0U);
  CHECK((wentry.health_flags & MT_HUB_WARN_VERSION_MISMATCH) != 0U);
  CHECK((wentry.health_flags & MT_HUB_WARN_MISSING_ASSETS) != 0U);

  CHECK(write_text_path((TestWriteSpec){
      .path = "hub_warn_proj/project.mtproj",
      .text = "mathot-project-v1\nchecksum=deadbeef00000000\n"}));
  CHECK(mt_editor_hub_inspect_project(warn_dir, &wentry) == MT_SUCCESS);
  CHECK((wentry.health_flags & MT_HUB_WARN_CORRUPT_PROJECT) != 0U);
  rm_tree_shallow_hub(warn_dir);

  CHECK(mt_editor_hub_inspect_project("hub_nonexistent_dir_xyz", &wentry) ==
        MT_SUCCESS);
  CHECK((wentry.health_flags & MT_HUB_WARN_MISSING_PROJECT) != 0U);

  /* Showcase copy positive + negative path. */
  const char *mock_sc = "hub_mock_showcase";
  const char *sc_dst = "hub_sc_clone";
  rm_tree_shallow_hub(mock_sc);
  rm_tree_shallow_hub(sc_dst);
  CHECK(mk_dir(mock_sc));
  CHECK(write_text_path((TestWriteSpec){
      .path = "hub_mock_showcase/CMakeLists.txt", .text = "project(sc C)\n"}));
  CHECK(
      write_text_path((TestWriteSpec){.path = "hub_mock_showcase/game.c",
                                      .text = "int sc_ok(void){return 1;}\n"}));
  CHECK(write_text_path((TestWriteSpec){.path = "hub_mock_showcase/game.h",
                                        .text = "int sc_ok(void);\n"}));
  MtEditorProject sc_proj = {0};
  CHECK(mt_editor_hub_copy_showcase(
            (MtHubCopyShowcaseSpec){
                .showcase_dir = mock_sc,
                .target_dir = sc_dst,
                .project_name = "ShowcaseClone",
                .editor_data_dir = mock_data,
            },
            &sc_proj) == MT_SUCCESS);
  MtHubRecentEntry sc_entry = {0};
  CHECK(mt_editor_hub_inspect_project(sc_dst, &sc_entry) == MT_SUCCESS);
  CHECK(sc_entry.health_flags == MT_HUB_HEALTH_OK);
  CHECK(mt_editor_hub_copy_showcase(
            (MtHubCopyShowcaseSpec){
                .showcase_dir = "hub_missing_showcase",
                .target_dir = "hub_sc_missing",
                .project_name = "Bad",
                .editor_data_dir = NULL,
            },
            &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.format_version == 42);
  rm_tree_shallow_hub(mock_sc);
  rm_tree_shallow_hub(sc_dst);

  /* Recent list MRU, dedup, cap, save/load, and corruption guards. */
  const char *rfile = "hub_recent_test.txt";
  const char *rtmp = "hub_recent_test.txt.tmp";
  rm_file(rfile);
  rm_file(rtmp);

  MtHubRecentList list = {0};
  CHECK(mt_editor_hub_recent_load(rfile, &list) == MT_SUCCESS &&
        list.count == 0U);
  for (size_t i = 0; i < MT_HUB_RECENT_MAX + 2U; ++i) {
    char p[64] = {0};
    CHECK(join_indexed((TestIdxSpec){
        .dst = p, .cap = sizeof(p), .prefix = "proj_", .value = i}));
    CHECK(mt_editor_hub_recent_record(&list, p, (uint64_t)(100U + i)) ==
          MT_SUCCESS);
  }
  CHECK(list.count == MT_HUB_RECENT_MAX);
  CHECK(strcmp(list.entries[0].path, "proj_17") == 0);
  /* Dedup moves existing entry to index 0 without growing count. */
  CHECK(mt_editor_hub_recent_record(&list, "proj_10", 999ULL) == MT_SUCCESS);
  CHECK(list.count == MT_HUB_RECENT_MAX &&
        strcmp(list.entries[0].path, "proj_10") == 0 &&
        list.entries[0].last_opened_sec == 999ULL);
  CHECK(mt_editor_hub_recent_remove(&list, "proj_10") == MT_SUCCESS);
  CHECK(list.count == MT_HUB_RECENT_MAX - 1U);

  CHECK(mt_editor_hub_recent_save(rfile, &list) == MT_SUCCESS);
  MtHubRecentList reloaded = {0};
  CHECK(mt_editor_hub_recent_load(rfile, &reloaded) == MT_SUCCESS);
  CHECK(reloaded.count == list.count &&
        strcmp(reloaded.entries[0].path, list.entries[0].path) == 0 &&
        reloaded.entries[0].last_opened_sec == list.entries[0].last_opened_sec);

  /* Pre-existing .tmp must fail safely without clobbering prior file. */
  CHECK(write_text_path((TestWriteSpec){.path = rtmp, .text = "keep-tmp"}));
  CHECK(mt_editor_hub_recent_save(rfile, &list) == MT_ERROR_IO);
  rm_file(rtmp);

  /* Bad checksum and future version leave output untouched. */
  const size_t keep_count = reloaded.count;
  CHECK(write_text_path((TestWriteSpec){
      .path = rfile, .text = "mathot-hub-v9\nchecksum=0000000000000000\n"}));
  CHECK(mt_editor_hub_recent_load(rfile, &reloaded) == MT_ERROR_UNSUPPORTED);
  CHECK(reloaded.count == keep_count);
  CHECK(write_text_path((TestWriteSpec){
      .path = rfile,
      .text = "mathot-hub-v1\nchecksum=0000000000000000\n1|x\n"}));
  CHECK(mt_editor_hub_recent_load(rfile, &reloaded) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(reloaded.count == keep_count);
  CHECK(write_text_path((TestWriteSpec){.path = rfile, .text = "garbage\n"}));
  CHECK(mt_editor_hub_recent_load(rfile, &reloaded) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(reloaded.count == keep_count);

  rm_file(rfile);
  rm_tree_shallow_hub(mock_data);
}

int main(int argc, char **argv) {
  /* The Python integration test compares both generators in an isolated cwd. */
  if (argc == 3 && strcmp(argv[1], "--emit-starters") == 0) {
    for (size_t i = 0; i < mt_editor_hub_template_count(); ++i) {
      const MtHubTemplateInfo *info = mt_editor_hub_template_at(i);
      MtEditorProject out = {0};
      CHECK(info);
      CHECK(mt_editor_hub_create_from_template(
                (MtHubCreateFromTemplateSpec){.directory = info->id,
                                              .name = info->id,
                                              .template_id = info->id,
                                              .editor_data_dir = argv[2]},
                &out) == MT_SUCCESS);
    }
    return 0;
  }
  CHECK(argc == 1);
  check_turkish_path_and_move();
  check_nonempty_and_errors();
  check_hub_templates_and_health();
  return 0;
}

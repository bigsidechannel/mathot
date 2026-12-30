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

int main(void) {
  check_turkish_path_and_move();
  check_nonempty_and_errors();
  return 0;
}

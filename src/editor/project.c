#include <mathot/editor_project.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#endif

enum { MT_PROJECT_MAX_BYTES = 1024 * 1024 };

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} StrBuf;

static MtResult buf_append_char(StrBuf *buf, char ch) {
  if (buf->len + 2 > buf->cap) {
    const size_t next_cap = buf->cap == 0 ? 256 : buf->cap * 2;
    if (next_cap < buf->cap)
      return MT_ERROR_OUT_OF_MEMORY;
    char *grown = realloc(buf->data, next_cap);
    if (grown == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    buf->data = grown;
    buf->cap = next_cap;
  }
  buf->data[buf->len++] = ch;
  buf->data[buf->len] = '\0';
  return MT_SUCCESS;
}

static MtResult buf_append_str(StrBuf *buf, const char *text) {
  for (const char *p = text; *p != '\0'; ++p) {
    const MtResult res = buf_append_char(buf, *p);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static MtResult buf_append_hex64(StrBuf *buf, uint64_t value) {
  static const char digits[] = "0123456789abcdef";
  for (int shift = 60; shift >= 0; shift -= 4) {
    const unsigned nibble = (unsigned)((value >> (unsigned)shift) & 0xfU);
    const MtResult res = buf_append_char(buf, digits[nibble]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static uint64_t fnv1a_64(const char *data, size_t len) {
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (uint64_t)(unsigned char)data[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static bool parse_hex64(const char *src, size_t len, uint64_t *out) {
  if (len != 16)
    return false;
  uint64_t acc = 0;
  for (size_t i = 0; i < 16; ++i) {
    const unsigned char c = (unsigned char)src[i];
    uint64_t nibble = 0;
    if (c >= '0' && c <= '9')
      nibble = (uint64_t)(c - '0');
    else if (c >= 'a' && c <= 'f')
      nibble = (uint64_t)(c - 'a') + 10ULL;
    else if (c >= 'A' && c <= 'F')
      nibble = (uint64_t)(c - 'A') + 10ULL;
    else
      return false;
    acc = (acc << 4U) | nibble;
  }
  *out = acc;
  return true;
}

static bool copy_bounded(char *dst, size_t dst_cap, const char *src,
                         size_t src_len) {
  if (src_len == 0 || src_len >= dst_cap)
    return false;
  for (size_t i = 0; i < src_len; ++i)
    dst[i] = src[i];
  dst[src_len] = '\0';
  return true;
}

static bool name_valid(const char *name) {
  if (name == NULL || name[0] == '\0')
    return false;
  size_t len = 0;
  for (const char *p = name; *p != '\0'; ++p) {
    if (*p == '\n' || *p == '\r')
      return false;
    if (++len >= MT_PROJECT_NAME_MAX)
      return false;
  }
  return true;
}

static char *join_path(const char *dir, const char *child) {
  const size_t dlen = strlen(dir);
  const size_t clen = strlen(child);
  const bool need_sep =
      dlen > 0 && dir[dlen - 1] != '/' && dir[dlen - 1] != '\\';
  const size_t total = dlen + (need_sep ? 1 : 0) + clen + 1;
  char *out = calloc(total, 1);
  if (out == NULL)
    return NULL;
  size_t pos = 0;
  for (size_t i = 0; i < dlen; ++i)
    out[pos++] = dir[i];
  if (need_sep)
    out[pos++] = '/';
  for (size_t i = 0; i < clen; ++i)
    out[pos++] = child[i];
  out[pos] = '\0';
  return out;
}

#ifdef _WIN32
static wchar_t *utf8_to_wide(const char *utf8) {
  const int size =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
  if (size <= 0)
    return NULL;
  wchar_t *wide = calloc((size_t)size, sizeof(wchar_t));
  if (wide == NULL)
    return NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, wide,
                          size) == 0) {
    free(wide);
    return NULL;
  }
  return wide;
}

static FILE *open_utf8_file(const char *path, const wchar_t *mode) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return NULL;
  FILE *fp = _wfopen(wide, mode);
  free(wide);
  return fp;
}

static MtResult ensure_empty_or_new_dir(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const DWORD attrs = GetFileAttributesW(wide);
  if (attrs == INVALID_FILE_ATTRIBUTES) {
    const BOOL ok = CreateDirectoryW(wide, NULL);
    free(wide);
    return ok ? MT_SUCCESS : MT_ERROR_IO;
  }
  if ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
    free(wide);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  char *pattern = join_path(path, "*");
  free(wide);
  if (pattern == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  wchar_t *wpat = utf8_to_wide(pattern);
  free(pattern);
  if (wpat == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(wpat, &fd);
  free(wpat);
  if (h == INVALID_HANDLE_VALUE)
    return MT_SUCCESS;
  bool has_entry = false;
  do {
    if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
      has_entry = true;
      break;
    }
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return has_entry ? MT_ERROR_INVALID_ARGUMENT : MT_SUCCESS;
}

static MtResult make_subdir(const char *path) {
  wchar_t *wide = utf8_to_wide(path);
  if (wide == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const BOOL ok = CreateDirectoryW(wide, NULL);
  const DWORD err = GetLastError();
  free(wide);
  return (ok || err == ERROR_ALREADY_EXISTS) ? MT_SUCCESS : MT_ERROR_IO;
}
#else
static FILE *open_utf8_file(const char *path, const char *mode) {
  return fopen(path, mode);
}

static MtResult ensure_empty_or_new_dir(const char *path) {
  struct stat st = {0};
  if (stat(path, &st) != 0) {
    if (errno != ENOENT)
      return MT_ERROR_IO;
    return mkdir(path, 0755) == 0 ? MT_SUCCESS : MT_ERROR_IO;
  }
  if (!S_ISDIR(st.st_mode))
    return MT_ERROR_INVALID_ARGUMENT;
  DIR *dir = opendir(path);
  if (dir == NULL)
    return MT_ERROR_IO;
  bool has_entry = false;
  const struct dirent *ent = NULL;
  while ((ent = readdir(dir)) != NULL) {
    if (strcmp(ent->d_name, ".") != 0 && strcmp(ent->d_name, "..") != 0) {
      has_entry = true;
      break;
    }
  }
  (void)closedir(dir);
  return has_entry ? MT_ERROR_INVALID_ARGUMENT : MT_SUCCESS;
}

static MtResult make_subdir(const char *path) {
  if (mkdir(path, 0755) == 0 || errno == EEXIST)
    return MT_SUCCESS;
  return MT_ERROR_IO;
}
#endif

static MtResult write_project_file(const char *file_path,
                                   const MtEditorProject *proj) {
  StrBuf body = {0};
  MtResult res = buf_append_str(&body, "name=");
  if (res == MT_SUCCESS)
    res = buf_append_str(&body, proj->name);
  if (res == MT_SUCCESS)
    res = buf_append_str(&body, "\nengine=");
  if (res == MT_SUCCESS)
    res = buf_append_str(&body, proj->engine_version);
  if (res == MT_SUCCESS)
    res = buf_append_str(&body, "\nmain_scene=");
  if (res == MT_SUCCESS)
    res = buf_append_str(&body, proj->main_scene);
  if (res == MT_SUCCESS)
    res = buf_append_char(&body, '\n');
  if (res != MT_SUCCESS) {
    free(body.data);
    return res;
  }

  const uint64_t sum = fnv1a_64(body.data, body.len);
  StrBuf full = {0};
  res = buf_append_str(&full, "mathot-project-v1\nchecksum=");
  if (res == MT_SUCCESS)
    res = buf_append_hex64(&full, sum);
  if (res == MT_SUCCESS)
    res = buf_append_char(&full, '\n');
  if (res == MT_SUCCESS)
    res = buf_append_str(&full, body.data);
  free(body.data);
  if (res != MT_SUCCESS) {
    free(full.data);
    return res;
  }

#ifdef _WIN32
  FILE *fp = open_utf8_file(file_path, L"wbx");
#else
  FILE *fp = open_utf8_file(file_path, "wbx");
#endif
  if (fp == NULL) {
    free(full.data);
    return MT_ERROR_IO;
  }
  const bool written = fwrite(full.data, 1, full.len, fp) == full.len;
  const int closed = fclose(fp);
  free(full.data);
  if (written && closed == 0) {
    return MT_SUCCESS;
  }
  /* Yalnız bu çağrının oluşturduğu eksik dosyayı temizle. */
#ifdef _WIN32
  wchar_t *wide = utf8_to_wide(file_path);
  if (wide)
    (void)DeleteFileW(wide);
  free(wide);
#else
  (void)remove(file_path);
#endif
  return MT_ERROR_IO;
}

MtResult mt_editor_project_create(MtProjectCreateSpec spec,
                                  MtEditorProject *out) {
  if (out == NULL || spec.directory == NULL || spec.directory[0] == '\0' ||
      !name_valid(spec.name)) {
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor", "project_create",
                   "Gecersiz proje klasoru veya adi");
  }

  const MtResult dir_res = ensure_empty_or_new_dir(spec.directory);
  if (dir_res != MT_SUCCESS) {
    return MT_FAIL(NULL, dir_res, "editor", "project_create",
                   "Hedef klasor bos degil veya olusturulamadi");
  }

  char *assets_dir = join_path(spec.directory, "assets");
  char *scenes_dir = join_path(spec.directory, "scenes");
  char *proj_file = join_path(spec.directory, "project.mtproj");
  if (assets_dir == NULL || scenes_dir == NULL || proj_file == NULL) {
    free(assets_dir);
    free(scenes_dir);
    free(proj_file);
    return MT_ERROR_OUT_OF_MEMORY;
  }

  MtResult res = make_subdir(assets_dir);
  if (res == MT_SUCCESS)
    res = make_subdir(scenes_dir);

  MtEditorProject created = {.format_version = 1};
  const char *ver = mt_version();
  static const char default_scene[] = "scenes/main.mtscene";
  if (res == MT_SUCCESS &&
      (!copy_bounded(created.name, sizeof(created.name), spec.name,
                     strlen(spec.name)) ||
       !copy_bounded(created.engine_version, sizeof(created.engine_version),
                     ver, strlen(ver)) ||
       !copy_bounded(created.main_scene, sizeof(created.main_scene),
                     default_scene, sizeof(default_scene) - 1))) {
    res = MT_ERROR_INVALID_ARGUMENT;
  }
  if (res == MT_SUCCESS)
    res = write_project_file(proj_file, &created);

  free(assets_dir);
  free(scenes_dir);
  free(proj_file);
  if (res != MT_SUCCESS)
    return res;

  *out = created;
  return MT_SUCCESS;
}

static MtResult read_all(const char *path, char **out_data, size_t *out_len) {
#ifdef _WIN32
  FILE *fp = open_utf8_file(path, L"rb");
#else
  FILE *fp = open_utf8_file(path, "rb");
#endif
  if (fp == NULL)
    return MT_ERROR_IO;
  if (fseek(fp, 0, SEEK_END) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const long raw_size = ftell(fp);
  if (raw_size < 0 || raw_size > MT_PROJECT_MAX_BYTES ||
      fseek(fp, 0, SEEK_SET) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const size_t size = (size_t)raw_size;
  char *buf = calloc(size + 1, 1);
  if (buf == NULL) {
    (void)fclose(fp);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (size > 0 && fread(buf, 1, size, fp) != size) {
    free(buf);
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  (void)fclose(fp);
  *out_data = buf;
  *out_len = size;
  return MT_SUCCESS;
}

static bool starts_with(const char *text, size_t text_len, const char *prefix) {
  const size_t plen = strlen(prefix);
  return text_len >= plen && memcmp(text, prefix, plen) == 0;
}

MtResult mt_editor_project_open(const char *directory, MtEditorProject *out) {
  if (directory == NULL || directory[0] == '\0' || out == NULL) {
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor", "project_open",
                   "Gecersiz proje klasoru veya cikti");
  }
  char *proj_file = join_path(directory, "project.mtproj");
  if (proj_file == NULL)
    return MT_ERROR_OUT_OF_MEMORY;

  char *raw = NULL;
  size_t raw_len = 0;
  const MtResult rres = read_all(proj_file, &raw, &raw_len);
  free(proj_file);
  if (rres != MT_SUCCESS) {
    return MT_FAIL(NULL, rres, "editor", "project_open",
                   "project.mtproj dosyasi bulunamadi veya okunamadi");
  }

  size_t first_nl = 0;
  while (first_nl < raw_len && raw[first_nl] != '\n')
    ++first_nl;
  if (first_nl >= raw_len) {
    free(raw);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor", "project_open",
                   "Proje basligi eksik");
  }
  static const char v1_tag[] = "mathot-project-v1";
  static const char generic_prefix[] = "mathot-project-v";
  if (first_nl != sizeof(v1_tag) - 1 ||
      memcmp(raw, v1_tag, sizeof(v1_tag) - 1) != 0) {
    const bool known_prefix = starts_with(raw, first_nl, generic_prefix);
    free(raw);
    return MT_FAIL(
        NULL, known_prefix ? MT_ERROR_UNSUPPORTED : MT_ERROR_INVALID_ARGUMENT,
        "editor", "project_open",
        known_prefix ? "Desteklenmeyen proje surumu"
                     : "Gecersiz proje dosyasi basligi");
  }

  static const char csum_prefix[] = "checksum=";
  const size_t csum_start = first_nl + 1;
  const size_t csum_prefix_len = sizeof(csum_prefix) - 1;
  uint64_t expected = 0;
  if (raw_len < csum_start + csum_prefix_len + 17 ||
      memcmp(raw + csum_start, csum_prefix, csum_prefix_len) != 0 ||
      raw[csum_start + csum_prefix_len + 16] != '\n' ||
      !parse_hex64(raw + csum_start + csum_prefix_len, 16, &expected)) {
    free(raw);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor", "project_open",
                   "Gecersiz proje saglama toplami");
  }

  const size_t body_start = csum_start + csum_prefix_len + 17;
  const char *body = raw + body_start;
  const size_t body_len = raw_len - body_start;
  if (fnv1a_64(body, body_len) != expected) {
    free(raw);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor", "project_open",
                   "Proje dosyasi butunluk denetiminden gecemedi");
  }

  MtEditorProject parsed = {.format_version = 1};
  bool has_name = false;
  bool has_engine = false;
  bool has_scene = false;

  size_t pos = 0;
  while (pos < body_len) {
    size_t line_len = 0;
    while (pos + line_len < body_len && body[pos + line_len] != '\n')
      ++line_len;
    if (pos + line_len >= body_len) {
      free(raw);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const char *line = body + pos;
    if (starts_with(line, line_len, "name=")) {
      has_name = copy_bounded(parsed.name, sizeof(parsed.name), line + 5,
                              line_len - 5);
    } else if (starts_with(line, line_len, "engine=")) {
      has_engine =
          copy_bounded(parsed.engine_version, sizeof(parsed.engine_version),
                       line + 7, line_len - 7);
    } else if (starts_with(line, line_len, "main_scene=")) {
      has_scene = copy_bounded(parsed.main_scene, sizeof(parsed.main_scene),
                               line + 11, line_len - 11);
    }
    pos += line_len + 1;
  }
  free(raw);

  if (!has_name || !has_engine || !has_scene || !name_valid(parsed.name)) {
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor", "project_open",
                   "Proje ustverisinde eksik veya gecersiz alan");
  }

  *out = parsed;
  return MT_SUCCESS;
}

static bool scene_rel_valid(const char *s) {
  if (s == NULL || s[0] == '\0')
    return false;
  const size_t len = strlen(s);
  if (len <= 15 || len >= MT_PROJECT_SCENE_MAX)
    return false;
  if (memcmp(s, "scenes/", 7) != 0)
    return false;
  if (memcmp(s + len - 8, ".mtscene", 8) != 0)
    return false;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)s[i];
    if (c < 32 || c == '\\' || c == ':')
      return false;
    if (c == '.' && i + 1 < len && s[i + 1] == '.')
      return false;
  }
  return true;
}

MtResult mt_editor_project_set_main_scene(const char *directory,
                                          const char *main_scene,
                                          MtEditorProject *out) {
  if (directory == NULL || directory[0] == '\0' ||
      !scene_rel_valid(main_scene)) {
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "editor",
                   "project_set_main_scene",
                   "Gecersiz proje klasoru veya sahne yolu");
  }
  MtEditorProject proj = {0};
  const MtResult open_res = mt_editor_project_open(directory, &proj);
  if (open_res != MT_SUCCESS)
    return open_res;
  if (!copy_bounded(proj.main_scene, sizeof(proj.main_scene), main_scene,
                    strlen(main_scene))) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  char *proj_file = join_path(directory, "project.mtproj");
  char *tmp_file = join_path(directory, "project.mtproj.tmp");
  if (proj_file == NULL || tmp_file == NULL) {
    free(proj_file);
    free(tmp_file);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  MtResult res = write_project_file(tmp_file, &proj);
  if (res == MT_SUCCESS) {
#ifdef _WIN32
    wchar_t *wtmp = utf8_to_wide(tmp_file);
    wchar_t *wdst = utf8_to_wide(proj_file);
    const bool moved = wtmp != NULL && wdst != NULL &&
                       MoveFileExW(wtmp, wdst, MOVEFILE_REPLACE_EXISTING) != 0;
    if (!moved && wtmp != NULL)
      (void)DeleteFileW(wtmp);
    free(wtmp);
    free(wdst);
    if (!moved)
      res = MT_ERROR_IO;
#else
    if (rename(tmp_file, proj_file) != 0) {
      (void)remove(tmp_file);
      res = MT_ERROR_IO;
    }
#endif
  }
  free(proj_file);
  free(tmp_file);
  if (res == MT_SUCCESS && out != NULL)
    *out = proj;
  return res;
}

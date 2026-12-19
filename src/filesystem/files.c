#include "internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

char *mt_path_copy(const char *name) {
  const size_t size = strlen(name) + 1;
  char *copy = malloc(size);
  if (copy)
    for (size_t i = 0; i < size; ++i)
      copy[i] = name[i];
  return copy;
}

// Devam baytlarını okumadan önce sırayla denetle. NUL diziyi keser.
static bool valid_utf8(const unsigned char *p) {
  while (*p) {
    unsigned lead = *p++;
    if (lead < 0x80)
      continue;
    if (lead < 0xc2 || lead > 0xf4)
      return false;
    unsigned count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    if ((lead == 0xe0 && *p < 0xa0) || (lead == 0xed && *p >= 0xa0) ||
        (lead == 0xf0 && *p < 0x90) || (lead == 0xf4 && *p >= 0x90))
      return false;
    for (unsigned i = 0; i < count; ++i)
      if ((*p++ & 0xc0u) != 0x80)
        return false;
  }
  return true;
}

bool mt_valid_path(const char *path) {
  if (!path || !valid_utf8((const unsigned char *)path))
    return false;
  const char *start = path;
  for (const char *p = path;; ++p) {
    if (!*p || *p == '/') {
      if (start == p || (p - start == 1 && start[0] == '.') ||
          (p - start == 2 && start[0] == '.' && start[1] == '.'))
        return false;
      if (!*p)
        return true;
      start = p + 1;
    } else if ((unsigned char)*p < 32 || *p == 127 || *p == ':' || *p == '\\')
      return false;
  }
}

static FILE *open_file(const char *path) {
#ifdef _WIN32
  int size =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
  if (size <= 0)
    return NULL;
  wchar_t *wide = malloc((size_t)size * sizeof(*wide));
  if (!wide)
    return NULL;
  FILE *file = NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, size))
    file = _wfopen(wide, L"rb");
  free(wide);
  return file;
#else
  return fopen(path, "rb");
#endif
}

MtResult mt_vfs_open(const char *root, MtVfs **out) {
  if (!root || !*root || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "filesystem", "open",
                   "Invalid root or output");
  MtVfs *files = calloc(1, sizeof(*files));
  if (files)
    files->root = mt_path_copy(root);
  if (!files || !files->root) {
    free(files);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "filesystem", "open",
                   "Cannot copy root");
  }
  *out = files;
  return MT_SUCCESS;
}

void mt_vfs_close(MtVfs *files) {
  if (files) {
    free(files->entries);
    mt_blob_free(&files->package);
    free(files->root);
    free(files);
  }
}

void mt_blob_free(MtBlob *blob) {
  if (blob) {
    free(blob->bytes);
    *blob = (MtBlob){0};
  }
}

MtResult mt_file_read(const char *local, MtBlob *out, const char *logical,
                      size_t limit) {
  FILE *file = open_file(local);
  if (!file)
    return MT_FAIL(NULL, MT_ERROR_IO, "filesystem", logical,
                   "Cannot open file");
  long length = -1;
  if (!fseek(file, 0, SEEK_END))
    length = ftell(file);
  if (length < 0 || (uintmax_t)length > limit || fseek(file, 0, SEEK_SET)) {
    fclose(file);
    return MT_FAIL(NULL, MT_ERROR_IO, "filesystem", logical,
                   "Invalid or unsupported file size");
  }
  size_t size = (size_t)length;
  uint8_t *bytes = calloc(size + 1, 1);
  if (!bytes) {
    fclose(file);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "filesystem", logical,
                   "Cannot allocate file data");
  }
  const bool complete = fread(bytes, 1, size, file) == size && !ferror(file);
  if (fclose(file) != 0 || !complete) {
    free(bytes);
    return MT_FAIL(NULL, MT_ERROR_IO, "filesystem", logical,
                   "Incomplete file read");
  }
  *out = (MtBlob){bytes, size};
  return MT_SUCCESS;
}

MtResult mt_vfs_read(const MtVfs *files, const char *path, MtBlob *out) {
  if (!files || !out || !mt_valid_path(path))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "filesystem", "read",
                   "Expected a relative path with / separators");
  if (files->package.bytes)
    return mt_package_read(files, path, out);
  size_t a = strlen(files->root);
  size_t b = strlen(path);
  if (a > SIZE_MAX - b - 2)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "filesystem", "read",
                   "Path too long");
  char *local = malloc(a + b + 2);
  if (!local)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "filesystem", path,
                   "Cannot allocate path");
  for (size_t i = 0; i < a; ++i)
    local[i] = files->root[i];
  local[a] = '/';
  for (size_t i = 0; i <= b; ++i)
    local[a + 1 + i] = path[i];
  MtResult result = mt_file_read(local, out, path, SIZE_MAX - 1);
  free(local);
  return result;
}

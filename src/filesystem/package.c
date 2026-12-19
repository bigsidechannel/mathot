#include "internal.h"
#include <stdlib.h>
#include <string.h>

static uint32_t little32(const uint8_t *bytes) {
  return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8u) |
         ((uint32_t)bytes[2] << 16u) | ((uint32_t)bytes[3] << 24u);
}

static MtResult index_package(MtVfs *files) {
  static const uint8_t magic[] = {'M', 'T', 'H', 'P', 'A', 'K', 0, 1};
  const uint8_t *data = files->package.bytes;
  size_t size = files->package.size;
  if (size < 12 || size > INT32_MAX || memcmp(data, magic, sizeof(magic)) != 0)
    return MT_ERROR_IO;
  size_t count = little32(data + 8);
  // En kısa kayıt iki uzunluk, bir harf ve bir sonlandırıcı içerir.
  if (count > (size - 12) / 10 || count > SIZE_MAX / sizeof(MtFileEntry))
    return MT_ERROR_IO;
  if (count) {
    files->entries = calloc(count, sizeof(*files->entries));
    if (!files->entries)
      return MT_ERROR_OUT_OF_MEMORY;
  }
  files->count = count;
  size_t pos = 12;
  for (size_t i = 0; i < count; ++i) {
    if (size - pos < 8)
      return MT_ERROR_IO;
    size_t length = little32(data + pos);
    size_t bytes = little32(data + pos + 4);
    pos += 8;
    if (!length || length >= size - pos || data[pos + length] != 0 ||
        memchr(data + pos, 0, length))
      return MT_ERROR_IO;
    const char *path = (const char *)(data + pos);
    if (!mt_valid_path(path) ||
        (i && strcmp(files->entries[i - 1].path, path) >= 0))
      return MT_ERROR_IO;
    pos += length + 1;
    if (bytes > size - pos)
      return MT_ERROR_IO;
    files->entries[i] = (MtFileEntry){path, data + pos, bytes};
    pos += bytes;
  }
  return pos == size ? MT_SUCCESS : MT_ERROR_IO;
}

MtResult mt_vfs_open_package(const char *path, MtVfs **out) {
  if (!path || !*path || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "package", "open",
                   "Invalid package path or output");
  MtVfs *files = calloc(1, sizeof(*files));
  if (!files)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "package", path,
                   "Cannot allocate package");
  MtResult result = mt_file_read(path, &files->package, path, INT32_MAX);
  if (result != MT_SUCCESS) {
    mt_vfs_close(files);
    return result;
  }
  result = index_package(files);
  if (result != MT_SUCCESS) {
    mt_vfs_close(files);
    return MT_FAIL(NULL, result, "package", path,
                   result == MT_ERROR_IO ? "Invalid mathot package v1"
                                         : "Cannot allocate package index");
  }
  *out = files;
  return MT_SUCCESS;
}

MtResult mt_package_read(const MtVfs *files, const char *path, MtBlob *out) {
  size_t lo = 0, hi = files->count;
  while (lo < hi) {
    size_t middle = lo + (hi - lo) / 2;
    const MtFileEntry *entry = &files->entries[middle];
    int order = strcmp(path, entry->path);
    if (order < 0)
      hi = middle;
    else if (order > 0)
      lo = middle + 1;
    else {
      uint8_t *bytes = calloc(entry->size + 1, 1);
      if (!bytes)
        return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "package", path,
                       "Cannot copy package data");
      for (size_t i = 0; i < entry->size; ++i)
        bytes[i] = entry->bytes[i];
      *out = (MtBlob){bytes, entry->size};
      return MT_SUCCESS;
    }
  }
  return MT_FAIL(NULL, MT_ERROR_IO, "package", path, "No such package entry");
}

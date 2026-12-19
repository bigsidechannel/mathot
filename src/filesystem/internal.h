#ifndef MT_FILESYSTEM_INTERNAL_H
#define MT_FILESYSTEM_INTERNAL_H
#include <mathot/files.h>

typedef struct {
  const char *path;
  const uint8_t *bytes;
  size_t size;
} MtFileEntry;

MtResult mt_package_read(const MtVfs *files, const char *path, MtBlob *out);
struct MtVfs {
  MtBlob package;
  MtFileEntry *entries;
  size_t count;
  char *root;
};
char *mt_path_copy(const char *name);
bool mt_valid_path(const char *path);
MtResult mt_file_read(const char *local, MtBlob *out, const char *logical,
                      size_t limit);
#endif

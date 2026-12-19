#ifndef MT_FILESYSTEM_INTERNAL_H
#define MT_FILESYSTEM_INTERNAL_H
#include <mathot/files.h>

struct MtVfs {
  char *root;
};
char *mt_path_copy(const char *name);
bool mt_valid_path(const char *path);
MtResult mt_file_read(const char *local, MtBlob *out, const char *logical);
#endif

#ifndef MATHOT_STUDIO_LIBRARY_INTERNAL_H
#define MATHOT_STUDIO_LIBRARY_INTERNAL_H

#include "mipmap.h"
#include "studio.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  Studio *s;
  const char *root;
  const char *sub;
  int depth;
} AssetScanCtx;

MtTextureCreateOptions
studio_lib_texture_options(const MtAssetImportMeta *meta);
bool studio_lib_upload_ex(Studio *s, SDL_Surface *src,
                          MtTextureCreateOptions options, MtTexture *out);
bool studio_lib_upload(Studio *s, SDL_Surface *src, MtTexture *out);
SDL_Surface *studio_lib_builtin(const char *name);
bool studio_lib_sheet(Studio *s, bool icons);
bool studio_lib_extension(const char *path, const char *suffix);
bool studio_lib_decode(Studio *s, Media *m, const char *path);
bool studio_lib_full_path(const Studio *s, const char *rel, char *out,
                          size_t cap);
void studio_lib_add_file(Studio *s, const char *file, const char *src);
bool studio_lib_add_file_meta(Studio *s, const char *file, const char *src,
                              const MtAssetImportMeta *explicit_meta);

#endif

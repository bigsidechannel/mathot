#pragma once

#include <SDL3/SDL.h>

static SDL_EnumerationResult SDLCALL rm_tmp_tree_cb(void *userdata,
                                                    const char *dirname,
                                                    const char *fname) {
  (void)userdata;
  char full[1280];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full))
    return SDL_ENUM_CONTINUE;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(full, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    (void)SDL_EnumerateDirectory(full, rm_tmp_tree_cb, NULL);
  (void)SDL_RemovePath(full);
  return SDL_ENUM_CONTINUE;
}

static void rm_tmp_dir(const char *path) {
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info))
    return;
  if (info.type == SDL_PATHTYPE_DIRECTORY)
    (void)SDL_EnumerateDirectory(path, rm_tmp_tree_cb, NULL);
  (void)SDL_RemovePath(path);
}

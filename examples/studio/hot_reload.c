#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <string.h>

typedef const StudioHotModuleApi *(*MathotHotEntryFn)(void);

void studio_hot_module_init(StudioHotModule *hm) {
  if (hm)
    memset(hm, 0, sizeof *hm);
}

void studio_hot_module_unload(StudioHotModule *hm) {
  if (!hm)
    return;
  if (hm->dl_handle) {
    SDL_UnloadObject((SDL_SharedObject *)hm->dl_handle);
    hm->dl_handle = NULL;
  }
  memset(&hm->api, 0, sizeof hm->api);
  hm->loaded = false;
}

bool studio_hot_module_bind_api(StudioHotModule *hm,
                                const StudioHotModuleApi *api, void *user_ctx) {
  if (!hm || !api || api->abi_version != STUDIO_HOT_ABI_V1)
    return false;
  hm->api = *api;
  hm->loaded = true;
  hm->reload_generation++;
  if (hm->api.on_init && !hm->api.on_init(user_ctx)) {
    hm->loaded = false;
    return false;
  }
  return true;
}

bool studio_hot_module_hot_swap(StudioHotModule *hm,
                                const StudioHotModuleApi *next_api,
                                void *user_ctx) {
  if (!hm || !next_api || next_api->abi_version != STUDIO_HOT_ABI_V1)
    return false;
  unsigned char state_buf[4096];
  size_t saved = 0;
  if (hm->loaded && hm->api.on_save_state)
    saved = hm->api.on_save_state(user_ctx, state_buf, sizeof state_buf);
  hm->api = *next_api;
  hm->loaded = true;
  hm->reload_generation++;
  if (saved > 0 && hm->api.on_restore_state) {
    if (!hm->api.on_restore_state(user_ctx, state_buf, saved))
      return false;
  } else if (hm->api.on_init && !hm->api.on_init(user_ctx)) {
    return false;
  }
  return true;
}

bool studio_hot_module_load_so(StudioHotModule *hm, const char *so_path,
                               void *user_ctx) {
  if (!hm || !so_path || !so_path[0])
    return false;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(so_path, &info))
    return false;
  SDL_SharedObject *obj = SDL_LoadObject(so_path);
  if (!obj)
    return false;
  MathotHotEntryFn entry =
      (MathotHotEntryFn)SDL_LoadFunction(obj, "mathot_hot_module_api");
  const StudioHotModuleApi *api = entry ? entry() : NULL;
  if (!api || api->abi_version != STUDIO_HOT_ABI_V1) {
    SDL_UnloadObject(obj);
    return false;
  }
  unsigned char state_buf[4096];
  size_t saved = 0;
  if (hm->loaded && hm->api.on_save_state)
    saved = hm->api.on_save_state(user_ctx, state_buf, sizeof state_buf);
  if (hm->dl_handle)
    SDL_UnloadObject((SDL_SharedObject *)hm->dl_handle);
  hm->dl_handle = obj;
  hm->api = *api;
  hm->last_mtime_ns = info.modify_time;
  SDL_strlcpy(hm->module_path, so_path, sizeof hm->module_path);
  hm->loaded = true;
  hm->reload_generation++;
  if (saved > 0 && hm->api.on_restore_state)
    return hm->api.on_restore_state(user_ctx, state_buf, saved);
  return hm->api.on_init ? hm->api.on_init(user_ctx) : true;
}

bool studio_hot_module_needs_reload(const StudioHotModule *hm) {
  if (!hm || !hm->loaded || !hm->module_path[0])
    return false;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(hm->module_path, &info))
    return false;
  return info.modify_time != hm->last_mtime_ns;
}

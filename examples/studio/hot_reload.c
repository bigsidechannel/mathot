#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <stdio.h>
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
  if (hm->active_copy_path[0]) {
    (void)SDL_RemovePath(hm->active_copy_path);
    hm->active_copy_path[0] = '\0';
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
  /* Benzersiz gecici kopya dlopen / LoadLibrary onbellegini asar. */
#ifdef _WIN32
  const char *ext = ".dll";
#else
  const char *ext = ".so";
#endif
  char copy_path[560];
  const uint32_t next_gen = hm->reload_generation + 1U;
  if (SDL_snprintf(copy_path, sizeof copy_path, "%s.hot.%u%s", so_path,
                   (unsigned)next_gen, ext) >= (int)sizeof copy_path)
    return false;
  if (!SDL_CopyFile(so_path, copy_path))
    return false;
  SDL_SharedObject *obj = SDL_LoadObject(copy_path);
  if (!obj) {
    (void)SDL_RemovePath(copy_path);
    return false;
  }
  MathotHotEntryFn entry =
      (MathotHotEntryFn)SDL_LoadFunction(obj, "mathot_hot_module_api");
  const StudioHotModuleApi *api = entry ? entry() : NULL;
  if (!api || api->abi_version != STUDIO_HOT_ABI_V1) {
    SDL_UnloadObject(obj);
    (void)SDL_RemovePath(copy_path);
    return false;
  }
  unsigned char state_buf[4096];
  size_t saved = 0;
  if (hm->loaded && hm->api.on_save_state)
    saved = hm->api.on_save_state(user_ctx, state_buf, sizeof state_buf);
  if (hm->dl_handle)
    SDL_UnloadObject((SDL_SharedObject *)hm->dl_handle);
  if (hm->active_copy_path[0])
    (void)SDL_RemovePath(hm->active_copy_path);
  hm->dl_handle = obj;
  hm->api = *api;
  hm->last_mtime_ns = info.modify_time;
  SDL_strlcpy(hm->module_path, so_path, sizeof hm->module_path);
  SDL_strlcpy(hm->active_copy_path, copy_path, sizeof hm->active_copy_path);
  hm->loaded = true;
  hm->reload_generation = next_gen;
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

static const char *kDefaultC23ModuleTemplate =
    "#include \"mathot_sdk2d.h\"\n"
    "#include <string.h>\n"
    "\n"
    "typedef struct {\n"
    "  int ticks;\n"
    "  float phase;\n"
    "} GameState;\n"
    "\n"
    "static GameState g_state;\n"
    "\n"
    "static bool game_init(void *ctx) {\n"
    "  MtSdk2D *sdk = (MtSdk2D *)ctx;\n"
    "  g_state = (GameState){0};\n"
    "  if (sdk && sdk->log_info)\n"
    "    sdk->log_info(sdk, \"C23 module initialized.\");\n"
    "  return true;\n"
    "}\n"
    "\n"
    "static void game_step(void *ctx, float dt) {\n"
    "  MtSdk2D *sdk = (MtSdk2D *)ctx;\n"
    "  if (!sdk || sdk->abi_version != MT_SDK2D_ABI_V1)\n"
    "    return;\n"
    "  g_state.ticks++;\n"
    "  g_state.phase += dt;\n"
    "  if (sdk->input_pressed && sdk->input_pressed(sdk, \"Jump\")) {\n"
    "    if (sdk->camera_shake)\n"
    "      sdk->camera_shake(sdk, 0.35f);\n"
    "    if (sdk->score_add)\n"
    "      sdk->score_add(sdk, 1);\n"
    "  }\n"
    "}\n"
    "\n"
    "static size_t game_save(void *ctx, void *buf, size_t cap) {\n"
    "  (void)ctx;\n"
    "  if (!buf || cap < sizeof(g_state))\n"
    "    return 0;\n"
    "  memcpy(buf, &g_state, sizeof(g_state));\n"
    "  return sizeof(g_state);\n"
    "}\n"
    "\n"
    "static bool game_restore(void *ctx, const void *buf, size_t len) {\n"
    "  (void)ctx;\n"
    "  if (!buf || len != sizeof(g_state))\n"
    "    return false;\n"
    "  memcpy(&g_state, buf, sizeof(g_state));\n"
    "  return true;\n"
    "}\n"
    "\n"
    "static const MtHotModuleApi kApi = {\n"
    "    .abi_version = MT_SDK2D_ABI_V1,\n"
    "    .on_init = game_init,\n"
    "    .on_step = game_step,\n"
    "    .on_save_state = game_save,\n"
    "    .on_restore_state = game_restore};\n"
    "\n"
    "#ifdef _WIN32\n"
    "__declspec(dllexport)\n"
    "#endif\n"
    "const MtHotModuleApi *mathot_hot_module_api(void) { return &kApi; }\n";

bool studio_c23_init_script(const char *project_dir, const char *sdk_header_src,
                            char *out_script_path, size_t out_cap) {
  if (!project_dir || !project_dir[0])
    return false;
  char scripts_dir[1100], hdr_dst[1150], src_dst[1150];
  if (SDL_snprintf(scripts_dir, sizeof scripts_dir, "%s/scripts",
                   project_dir) >= (int)sizeof scripts_dir ||
      SDL_snprintf(hdr_dst, sizeof hdr_dst, "%s/mathot_sdk2d.h", scripts_dir) >=
          (int)sizeof hdr_dst ||
      SDL_snprintf(src_dst, sizeof src_dst, "%s/game_module.c", scripts_dir) >=
          (int)sizeof src_dst)
    return false;
  if (!SDL_CreateDirectory(scripts_dir))
    return false;
  if (sdk_header_src && sdk_header_src[0]) {
    if (!SDL_GetPathInfo(sdk_header_src, NULL) ||
        !SDL_CopyFile(sdk_header_src, hdr_dst))
      return false;
  }
  if (!SDL_GetPathInfo(src_dst, NULL)) {
    if (!SDL_SaveFile(src_dst, kDefaultC23ModuleTemplate,
                      SDL_strlen(kDefaultC23ModuleTemplate)))
      return false;
  }
  if (out_script_path && out_cap > 0)
    SDL_strlcpy(out_script_path, src_dst, out_cap);
  return true;
}

bool studio_c23_compile_so(const char *script_path, const char *include_dir,
                           const char *out_so_path, char *err_buf,
                           size_t err_cap) {
  if (err_buf && err_cap > 0)
    err_buf[0] = '\0';
  if (!script_path || !script_path[0] || !out_so_path || !out_so_path[0])
    return false;
  static const char *const kCompilers[] = {"cc", "clang", "gcc"};
  char inc_arg[1160];
  if (include_dir && include_dir[0])
    SDL_snprintf(inc_arg, sizeof inc_arg, "-I%s", include_dir);
  else
    SDL_strlcpy(inc_arg, "-I.", sizeof inc_arg);
  for (size_t i = 0; i < SDL_arraysize(kCompilers); ++i) {
#ifdef _WIN32
    const char *args[] = {kCompilers[i], "-std=c2x",  "-O2",
                          "-shared",     inc_arg,     script_path,
                          "-o",          out_so_path, NULL};
#else
    const char *args[] = {kCompilers[i], "-std=c2x", "-O2",       "-shared",
                          "-fPIC",       inc_arg,    script_path, "-o",
                          out_so_path,   NULL};
#endif
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                           (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,
                          SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props,
                           SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN,
                           true);
    SDL_Process *proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc)
      continue;
    size_t out_sz = 0;
    int exit_code = -1;
    void *err_data = SDL_ReadProcess(proc, &out_sz, &exit_code);
    SDL_DestroyProcess(proc);
    if (exit_code == 0) {
      SDL_free(err_data);
      return true;
    }
    if (err_buf && err_cap > 0) {
      if (err_data && out_sz > 0) {
        const size_t n = out_sz < err_cap - 1 ? out_sz : err_cap - 1;
        SDL_memcpy(err_buf, err_data, n);
        err_buf[n] = '\0';
      } else {
        SDL_snprintf(err_buf, err_cap, "C23 compiler exited with %d.",
                     exit_code);
      }
    }
    SDL_free(err_data);
    return false;
  }
  if (err_buf && err_cap > 0)
    SDL_strlcpy(err_buf, "No C compiler found (cc/clang/gcc).", err_cap);
  return false;
}

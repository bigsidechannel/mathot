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
  hm->module_path[0] = '\0';
  hm->last_mtime_ns = 0;
  memset(&hm->api, 0, sizeof hm->api);
  hm->loaded = false;
}

bool studio_hot_module_bind_api(StudioHotModule *hm,
                                const StudioHotModuleApi *api, void *user_ctx) {
  if (!hm || !api || api->abi_version != STUDIO_HOT_ABI_V1 ||
      (api->on_init && !api->on_init(user_ctx)))
    return false;
  hm->api = *api;
  hm->loaded = true;
  hm->reload_generation++;
  return true;
}

/* Do not publish a callback pointer until the candidate has accepted the state.
   The previous module must remain mapped while its callbacks are reachable. */
static bool prepare_swap(const StudioHotModule *hm,
                         const StudioHotModuleApi *next, void *ctx) {
  if (!hm || !next || next->abi_version != STUDIO_HOT_ABI_V1)
    return false;
  if (hm->loaded && hm->api.on_save_state) {
    unsigned char state[4096];
    const size_t size = hm->api.on_save_state(ctx, state, sizeof state);
    if (size > sizeof state)
      return false;
    if (size > 0)
      return next->on_restore_state && next->on_restore_state(ctx, state, size);
  }
  return !next->on_init || next->on_init(ctx);
}

bool studio_hot_module_hot_swap(StudioHotModule *hm,
                                const StudioHotModuleApi *next_api,
                                void *user_ctx) {
  if (!prepare_swap(hm, next_api, user_ctx))
    return false;
  hm->api = *next_api;
  hm->loaded = true;
  hm->reload_generation++;
  return true;
}

#ifdef _WIN32
#define MODULE_EXT ".dll"
#else
#define MODULE_EXT ".so"
#endif

typedef struct {
  const char *input;
  const char *output;
  bool publish;
} ModuleSource;

static bool load_library(StudioHotModule *hm, ModuleSource source, void *ctx) {
  SDL_PathInfo info;
  if (!hm || !source.input || !source.input[0] ||
      SDL_strlen(source.output) >= sizeof hm->module_path ||
      !SDL_GetPathInfo(source.input, &info) || info.type != SDL_PATHTYPE_FILE)
    return false;
  StudioHotModule candidate = {.last_mtime_ns = info.modify_time,
                               .reload_generation = hm->reload_generation + 1U};
  SDL_strlcpy(candidate.module_path, source.output,
              sizeof candidate.module_path);
  /* Studio and Player can load the same file concurrently. Never overwrite
     another instance's in-use copy, even at the same reload generation. */
  const int n = SDL_snprintf(candidate.active_copy_path,
                             sizeof candidate.active_copy_path,
                             "%s.hot.%llu.%u" MODULE_EXT, source.output,
                             (unsigned long long)SDL_GetPerformanceCounter(),
                             (unsigned)candidate.reload_generation);
  if (n <= 0 || (size_t)n >= sizeof candidate.active_copy_path ||
      SDL_GetPathInfo(candidate.active_copy_path, NULL) ||
      !SDL_CopyFile(source.input, candidate.active_copy_path))
    return false;
  SDL_SharedObject *obj = SDL_LoadObject(candidate.active_copy_path);
  candidate.dl_handle = obj;
  MathotHotEntryFn entry =
      obj ? (MathotHotEntryFn)SDL_LoadFunction(obj, "mathot_hot_module_api")
          : NULL;
  const StudioHotModuleApi *api = entry ? entry() : NULL;
  if (!prepare_swap(hm, api, ctx) ||
      (source.publish && !SDL_RenamePath(source.input, source.output))) {
    studio_hot_module_unload(&candidate);
    return false;
  }
  candidate.api = *api;
  candidate.loaded = true;
  studio_hot_module_unload(hm);
  *hm = candidate;
  return true;
}

bool studio_hot_module_load_so(StudioHotModule *hm, const char *so_path,
                               void *user_ctx) {
  return load_library(hm, (ModuleSource){.input = so_path, .output = so_path},
                      user_ctx);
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

static bool make_path(char *dst, size_t cap, const char *dir,
                      const char *file) {
  const int n = SDL_snprintf(dst, cap, "%s/%s", dir, file);
  return n > 0 && (size_t)n < cap;
}

bool studio_c23_project_paths(const char *directory, StudioC23Paths *paths) {
  if (!directory || !directory[0] || !paths)
    return false;
  StudioC23Paths p = {0};
  if (!make_path(p.output_dir, sizeof p.output_dir, directory, "scripts") ||
      !make_path(p.library, sizeof p.library, p.output_dir,
                 "game_module" MODULE_EXT) ||
      !make_path(p.script, sizeof p.script, p.output_dir, "game_module.c"))
    return false;
  /* An existing Studio script always wins over a starter. Never create a
     second script that silently shadows the one open in the user's IDE. */
  if (!SDL_GetPathInfo(p.script, NULL)) {
    char starter[sizeof p.script];
    if (!make_path(starter, sizeof starter, directory, "src/game_module.c"))
      return false;
    if (SDL_GetPathInfo(starter, NULL)) {
      SDL_strlcpy(p.script, starter, sizeof p.script);
      p.starter = true;
    }
  }
  if (!make_path(p.include_dir, sizeof p.include_dir, directory,
                 p.starter ? "include" : "scripts"))
    return false;
  *paths = p;
  return true;
}

bool studio_c23_init_script(const char *project_dir, const char *sdk_header_src,
                            char *out_script_path, size_t out_cap) {
  StudioC23Paths paths;
  char header[1150];
  if (!studio_c23_project_paths(project_dir, &paths) ||
      (out_script_path && out_cap <= SDL_strlen(paths.script)) ||
      !make_path(header, sizeof header, paths.include_dir, "mathot_sdk2d.h") ||
      !SDL_CreateDirectory(paths.output_dir) ||
      !SDL_CreateDirectory(paths.include_dir))
    return false;
  if (!SDL_GetPathInfo(header, NULL) && sdk_header_src && sdk_header_src[0] &&
      !SDL_CopyFile(sdk_header_src, header))
    return false;
  if (!SDL_GetPathInfo(paths.script, NULL) &&
      !SDL_SaveFile(paths.script, kDefaultC23ModuleTemplate,
                    SDL_strlen(kDefaultC23ModuleTemplate)))
    return false;
  if (out_script_path)
    SDL_strlcpy(out_script_path, paths.script, out_cap);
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
  const int n_inc =
      SDL_snprintf(inc_arg, sizeof inc_arg, "-I%s",
                   include_dir && include_dir[0] ? include_dir : ".");
  if (n_inc <= 0 || (size_t)n_inc >= sizeof inc_arg)
    return false;
  for (size_t i = 0; i < SDL_arraysize(kCompilers); ++i) {
#ifdef _WIN32
    const char *args[] = {kCompilers[i], "-std=c2x",  "-O2",
                          "-shared",     inc_arg,     script_path,
                          "-o",          out_so_path, NULL};
#elif defined(__APPLE__)
    const char *args[] = {kCompilers[i], "-std=c2x",  "-O2",
                          "-dynamiclib", inc_arg,     script_path,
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
    SDL_SetBooleanProperty(
        props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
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

bool studio_c23_build_module(StudioHotModule *hm, const StudioC23Paths *paths,
                             void *ctx, char *err_buf, size_t err_cap) {
  if (err_buf && err_cap)
    err_buf[0] = '\0';
  if (!hm || !paths || !SDL_CreateDirectory(paths->output_dir))
    return false;
  char stage[1200];
  const int n = SDL_snprintf(stage, sizeof stage,
                             "%s.hot.build.%llu" MODULE_EXT, paths->library,
                             (unsigned long long)SDL_GetPerformanceCounter());
  if (n <= 0 || (size_t)n >= sizeof stage || SDL_GetPathInfo(stage, NULL))
    return false;
  if (!studio_c23_compile_so(paths->script, paths->include_dir, stage, err_buf,
                             err_cap) ||
      !load_library(hm,
                    (ModuleSource){.input = stage,
                                   .output = paths->library,
                                   .publish = true},
                    ctx)) {
    (void)SDL_RemovePath(stage);
    return false;
  }
  return true;
}

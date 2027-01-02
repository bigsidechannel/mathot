#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef const StudioHotModuleApi *(*MathotHotEntryFn)(void);

void studio_hot_module_init(StudioHotModule *hm) {
  if (hm)
    *hm = (StudioHotModule){0};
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
  hm->api = (StudioHotModuleApi){0};
  hm->loaded = false;
}

enum { HOT_SCHEMA_MAX_FIELDS = 256, HOT_SCHEMA_NAME_MAX = 63 };

static bool hot_api_valid(const StudioHotModuleApi *api) {
  return api && (api->abi_version == STUDIO_HOT_ABI_V1 ||
                 api->abi_version == STUDIO_HOT_ABI_V2);
}

/* Copy only the fields that exist for the module's declared ABI. A v1 module
   returns a shorter table, so reading state_schema from it is out of bounds. */
static void hot_api_copy(StudioHotModuleApi *dst,
                         const StudioHotModuleApi *src) {
  if (dst == src)
    return;
  *dst = (StudioHotModuleApi){0};
  dst->abi_version = src->abi_version;
  dst->on_init = src->on_init;
  dst->on_step = src->on_step;
  dst->on_save_state = src->on_save_state;
  dst->on_restore_state = src->on_restore_state;
  if (src->abi_version >= STUDIO_HOT_ABI_V2)
    dst->state_schema = src->state_schema;
}

static size_t hot_field_type_size(uint32_t type) {
  switch (type) {
  case MT_SDK_FIELD_I32:
  case MT_SDK_FIELD_U32:
  case MT_SDK_FIELD_F32:
    return 4U;
  case MT_SDK_FIELD_BOOL:
    return sizeof(bool);
  default:
    return 0U;
  }
}

static bool hot_schema_validate(const MtSdkStateSchema *schema) {
  if (!schema || schema->field_count > HOT_SCHEMA_MAX_FIELDS)
    return false;
  if (schema->field_count == 0U)
    return true;
  if (!schema->fields || !schema->state || schema->state_size == 0U)
    return false;
  for (size_t i = 0; i < schema->field_count; ++i) {
    const MtSdkFieldDesc *f = &schema->fields[i];
    if (!f->name || !f->name[0])
      return false;
    size_t name_len = 0;
    while (f->name[name_len]) {
      if (name_len >= HOT_SCHEMA_NAME_MAX)
        return false;
      ++name_len;
    }
    const size_t expected = hot_field_type_size(f->type);
    if (expected == 0U || f->size != expected)
      return false;
    if (f->offset > schema->state_size ||
        f->size > schema->state_size - f->offset)
      return false;
    for (size_t j = 0; j < i; ++j) {
      const MtSdkFieldDesc *g = &schema->fields[j];
      if (SDL_strcmp(f->name, g->name) == 0)
        return false;
      const size_t f0 = f->offset;
      const size_t f1 = f0 + f->size;
      const size_t g0 = g->offset;
      const size_t g1 = g0 + g->size;
      if (!(f1 <= g0 || g1 <= f0))
        return false;
    }
  }
  return true;
}

static const MtSdkStateSchema *hot_api_schema(const StudioHotModuleApi *api,
                                              void *ctx) {
  if (!api || api->abi_version < STUDIO_HOT_ABI_V2 || !api->state_schema)
    return NULL;
  return api->state_schema(ctx);
}

static bool hot_validate_api_schema(const StudioHotModuleApi *api, void *ctx) {
  if (!hot_api_valid(api))
    return false;
  if (api->abi_version >= STUDIO_HOT_ABI_V2 && api->state_schema) {
    const MtSdkStateSchema *schema = api->state_schema(ctx);
    if (!hot_schema_validate(schema))
      return false;
  }
  return true;
}

static const MtSdkFieldDesc *hot_schema_find(const MtSdkStateSchema *schema,
                                             const char *name) {
  for (size_t i = 0; i < schema->field_count; ++i)
    if (SDL_strcmp(schema->fields[i].name, name) == 0)
      return &schema->fields[i];
  return NULL;
}

static bool hot_schema_migrate_from_buf(const MtSdkStateSchema *old_schema,
                                        const unsigned char *old_state,
                                        const MtSdkStateSchema *new_schema) {
  if (!hot_schema_validate(old_schema) || !hot_schema_validate(new_schema))
    return false;
  if (old_schema->field_count == 0U || new_schema->field_count == 0U)
    return true;
  if (!old_state)
    return false;
  unsigned char *new_state = (unsigned char *)new_schema->state;
  for (size_t i = 0; i < old_schema->field_count; ++i) {
    const MtSdkFieldDesc *old_f = &old_schema->fields[i];
    const MtSdkFieldDesc *new_f = hot_schema_find(new_schema, old_f->name);
    if (!new_f || new_f->type != old_f->type || new_f->size != old_f->size)
      continue;
    SDL_memmove(new_state + new_f->offset, old_state + old_f->offset,
                old_f->size);
  }
  return true;
}

bool studio_hot_module_bind_api(StudioHotModule *hm,
                                const StudioHotModuleApi *api, void *user_ctx) {
  if (!hm || !hot_validate_api_schema(api, user_ctx) ||
      (api->on_init && !api->on_init(user_ctx)))
    return false;
  hot_api_copy(&hm->api, api);
  hm->loaded = true;
  hm->reload_generation++;
  return true;
}

/* Do not publish a callback pointer until the candidate has accepted the state.
   The previous module must remain mapped while its callbacks are reachable. */
static bool prepare_swap(const StudioHotModule *hm,
                         const StudioHotModuleApi *next, void *ctx) {
  if (!hm || !hot_api_valid(next))
    return false;
  const MtSdkStateSchema *old_schema =
      hm->loaded ? hot_api_schema(&hm->api, ctx) : NULL;
  const MtSdkStateSchema *new_schema = hot_api_schema(next, ctx);
  if (old_schema && !hot_schema_validate(old_schema))
    return false;
  if (new_schema && !hot_schema_validate(new_schema))
    return false;
  if (old_schema && new_schema) {
    unsigned char stack_snap[4096];
    unsigned char *old_snap = NULL;
    bool snap_heap = false;
    if (old_schema->state_size > 0U) {
      if (old_schema->state_size <= sizeof stack_snap) {
        old_snap = stack_snap;
      } else {
        old_snap = (unsigned char *)SDL_malloc(old_schema->state_size);
        if (!old_snap)
          return false;
        snap_heap = true;
      }
      SDL_memcpy(old_snap, old_schema->state, old_schema->state_size);
    }
    if (next->on_init && !next->on_init(ctx)) {
      if (old_snap && old_schema->state)
        SDL_memcpy(old_schema->state, old_snap, old_schema->state_size);
      if (snap_heap)
        SDL_free(old_snap);
      return false;
    }
    const bool migrated =
        hot_schema_migrate_from_buf(old_schema, old_snap, new_schema);
    if (!migrated && old_snap && old_schema->state)
      SDL_memcpy(old_schema->state, old_snap, old_schema->state_size);
    if (snap_heap)
      SDL_free(old_snap);
    return migrated;
  }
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
  if (!hot_validate_api_schema(next_api, user_ctx) ||
      !prepare_swap(hm, next_api, user_ctx))
    return false;
  hot_api_copy(&hm->api, next_api);
  hm->loaded = true;
  hm->reload_generation++;
  return true;
}

const MtSdkStateSchema *studio_hot_module_schema(const StudioHotModule *hm,
                                                 void *user_ctx) {
  if (!hm || !hm->loaded)
    return NULL;
  const MtSdkStateSchema *schema = hot_api_schema(&hm->api, user_ctx);
  return schema && hot_schema_validate(schema) ? schema : NULL;
}

bool studio_hot_module_field_get(const StudioHotModule *hm, void *user_ctx,
                                 size_t index, MtSdkFieldValue *out) {
  return studio_hot_schema_read(studio_hot_module_schema(hm, user_ctx), index,
                                out);
}

bool studio_hot_schema_read(const MtSdkStateSchema *schema, size_t index,
                            MtSdkFieldValue *out) {
  if (!out || !schema || index >= schema->field_count)
    return false;
  const MtSdkFieldDesc *f = &schema->fields[index];
  const unsigned char *base = (const unsigned char *)schema->state;
  out->type = f->type;
  switch (f->type) {
  case MT_SDK_FIELD_I32:
    SDL_memcpy(&out->as.i32, base + f->offset, sizeof out->as.i32);
    return true;
  case MT_SDK_FIELD_U32:
    SDL_memcpy(&out->as.u32, base + f->offset, sizeof out->as.u32);
    return true;
  case MT_SDK_FIELD_F32:
    SDL_memcpy(&out->as.f32, base + f->offset, sizeof out->as.f32);
    return true;
  case MT_SDK_FIELD_BOOL:
    SDL_memcpy(&out->as.b, base + f->offset, sizeof out->as.b);
    return true;
  default:
    return false;
  }
}

bool studio_hot_module_field_set(StudioHotModule *hm, void *user_ctx,
                                 size_t index, const MtSdkFieldValue *value) {
  if (!value)
    return false;
  const MtSdkStateSchema *schema = studio_hot_module_schema(hm, user_ctx);
  if (!schema || index >= schema->field_count)
    return false;
  const MtSdkFieldDesc *f = &schema->fields[index];
  if (value->type != f->type)
    return false;
  unsigned char *base = (unsigned char *)schema->state;
  switch (f->type) {
  case MT_SDK_FIELD_I32:
    SDL_memcpy(base + f->offset, &value->as.i32, sizeof value->as.i32);
    return true;
  case MT_SDK_FIELD_U32:
    SDL_memcpy(base + f->offset, &value->as.u32, sizeof value->as.u32);
    return true;
  case MT_SDK_FIELD_F32:
    if (!isfinite(value->as.f32))
      return false;
    SDL_memcpy(base + f->offset, &value->as.f32, sizeof value->as.f32);
    return true;
  case MT_SDK_FIELD_BOOL:
    SDL_memcpy(base + f->offset, &value->as.b, sizeof value->as.b);
    return true;
  default:
    return false;
  }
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

static const char *hot_temp_dir(void) {
#ifdef _WIN32
  const char *tmp = getenv("TEMP");
  if (!tmp || !tmp[0])
    tmp = getenv("TMP");
  return (tmp && tmp[0]) ? tmp : ".";
#else
  const char *tmp = getenv("TMPDIR");
  return (tmp && tmp[0]) ? tmp : "/tmp";
#endif
}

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
  /* Stage the runtime shadow copy in the OS temp directory so opening or
     running a project (including read-only project folders) writes zero files
     into the project tree and concurrent Studio/Player instances never clash.
   */
  const char *tmp_root = hot_temp_dir();
  const size_t tlen = SDL_strlen(tmp_root);
  const bool has_sep =
      tlen > 0U && (tmp_root[tlen - 1U] == '/' || tmp_root[tlen - 1U] == '\\');
  const int n = SDL_snprintf(
      candidate.active_copy_path, sizeof candidate.active_copy_path,
      "%s%smathot_hot_%llu_%u" MODULE_EXT, tmp_root, has_sep ? "" : "/",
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
  if (!hot_validate_api_schema(api, ctx) || !prepare_swap(hm, api, ctx) ||
      (source.publish && !SDL_RenamePath(source.input, source.output))) {
    studio_hot_module_unload(&candidate);
    return false;
  }
  hot_api_copy(&candidate.api, api);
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
    "#ifdef MT_EXPORT_FIELD\n"
    "static const MtSdkFieldDesc kFields[] = {\n"
    "    MT_EXPORT_FIELD(GameState, ticks),\n"
    "    MT_EXPORT_FIELD(GameState, phase),\n"
    "};\n"
    "\n"
    "static const MtSdkStateSchema kSchema = {\n"
    "    .fields = kFields,\n"
    "    .field_count = sizeof(kFields) / sizeof(kFields[0]),\n"
    "    .state = &g_state,\n"
    "    .state_size = sizeof(g_state)};\n"
    "\n"
    "static const MtSdkStateSchema *game_schema(void *ctx) {\n"
    "  (void)ctx;\n"
    "  return &kSchema;\n"
    "}\n"
    "#endif\n"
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
    "  if (g_state.ticks < INT32_MAX) g_state.ticks++;\n"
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
    "#ifdef MT_EXPORT_FIELD\n"
    "    .abi_version = MT_SDK2D_ABI_V2,\n"
    "    .state_schema = game_schema,\n"
    "#else\n"
    "    .abi_version = MT_SDK2D_ABI_V1,\n"
    "#endif\n"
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

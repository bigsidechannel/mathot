#include "studio.h"
#include "virtual_gamepad.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_int_range(const char *text, int min_val, int max_val,
                            int *out) {
  if (!text || !text[0] || !out)
    return false;
  const char *p = text;
  if (*p == '-') {
    ++p;
    if (*p < '0' || *p > '9')
      return false;
  } else if (*p < '0' || *p > '9') {
    return false;
  }
  errno = 0;
  char *end = NULL;
  const long val = strtol(text, &end, 10);
  if (errno != 0 || !end || *end != '\0' || val < (long)min_val ||
      val > (long)max_val)
    return false;
  *out = (int)val;
  return true;
}

static bool is_regular_file(const char *path) {
  SDL_PathInfo info;
  return path && path[0] && SDL_GetPathInfo(path, &info) &&
         info.type == SDL_PATHTYPE_FILE;
}

static bool is_valid_output_path(const char *path) {
  if (!path || !path[0])
    return false;
  const size_t len = strlen(path);
  if (path[len - 1] == '/' || path[len - 1] == '\\')
    return false;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    return false;
  const char *last_sep = NULL;
  for (const char *p = path; *p; ++p) {
    if (*p == '/' || *p == '\\')
      last_sep = p;
  }
  if (!last_sep)
    return true;
  if (last_sep == path)
    return SDL_GetPathInfo("/", &info) && info.type == SDL_PATHTYPE_DIRECTORY;
  size_t plen = (size_t)(last_sep - path);
  if (plen == 2 &&
      ((path[0] >= 'A' && path[0] <= 'Z') ||
       (path[0] >= 'a' && path[0] <= 'z')) &&
      path[1] == ':') {
    plen = 3;
  }
  char parent[1024];
  if (plen >= sizeof(parent))
    return false;
  memcpy(parent, path, plen);
  parent[plen] = '\0';
  return SDL_GetPathInfo(parent, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

typedef enum {
  PIS_KEY_DOWN = 0,
  PIS_KEY_UP = 1,
  PIS_MOUSE_MOVE = 2,
  PIS_MOUSE_CLICK = 3,
  PIS_PAD_DOWN,
  PIS_PAD_UP,
} PlayerInputScriptKind;

typedef struct {
  int frame;
  PlayerInputScriptKind kind;
  int code;
  bool shift;
  float x;
  float y;
} PlayerInputScriptEvent;

typedef struct {
  PlayerInputScriptEvent items[128];
  int count;
  bool uses_gamepad;
} PlayerInputScript;

static bool pis_only_ws(const char *p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
    ++p;
  return *p == '\0';
}

static bool parse_input_script(const char *path, PlayerInputScript *out) {
  if (!out || !is_regular_file(path))
    return false;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  PlayerInputScript parsed = {0};
  bool ok = true;
  char line[256];
  while (ok && fgets(line, sizeof line, fp)) {
    if (!strchr(line, '\n') && !feof(fp)) {
      ok = false;
      break;
    }
    if (pis_only_ws(line) || line[0] == '#')
      continue;
    if (parsed.count >= 128) {
      ok = false;
      break;
    }
    int frame = -1;
    char op[32] = {0};
    int nread = 0;
    if (sscanf(line, "%d %31s%n", &frame, op, &nread) != 2 || frame < 0 ||
        frame > 1000000) {
      ok = false;
      break;
    }
    const char *rest = line + nread;
    PlayerInputScriptEvent ev = {.frame = frame};
    if (strcmp(op, "key_down") == 0) {
      int sc = 0;
      int sh = 0;
      int n2 = 0;
      if (sscanf(rest, "%d %d%n", &sc, &sh, &n2) == 2 &&
          pis_only_ws(rest + n2) && (sh == 0 || sh == 1)) {
        ev.shift = sh != 0;
      } else if (sscanf(rest, "%d%n", &sc, &n2) != 1 ||
                 !pis_only_ws(rest + n2)) {
        ok = false;
        break;
      }
      if (sc <= 0 || sc >= (int)SDL_SCANCODE_COUNT) {
        ok = false;
        break;
      }
      ev.kind = PIS_KEY_DOWN;
      ev.code = sc;
    } else if (strcmp(op, "key_up") == 0) {
      int sc = 0;
      int n2 = 0;
      if (sscanf(rest, "%d%n", &sc, &n2) != 1 || !pis_only_ws(rest + n2) ||
          sc <= 0 || sc >= (int)SDL_SCANCODE_COUNT) {
        ok = false;
        break;
      }
      ev.kind = PIS_KEY_UP;
      ev.code = sc;
    } else if (strcmp(op, "pad_down") == 0 || strcmp(op, "pad_up") == 0) {
      char button[32] = {0};
      int n2 = 0;
      if (sscanf(rest, "%31s%n", button, &n2) != 1 || !pis_only_ws(rest + n2) ||
          !parse_int_range(button, 0, SDL_GAMEPAD_BUTTON_COUNT - 1, &ev.code)) {
        ok = false;
        break;
      }
      ev.kind = strcmp(op, "pad_down") == 0 ? PIS_PAD_DOWN : PIS_PAD_UP;
      parsed.uses_gamepad = true;
    } else if (strcmp(op, "mouse_move") == 0 ||
               strcmp(op, "mouse_click") == 0) {
      float x = 0.0f;
      float y = 0.0f;
      int n2 = 0;
      if (sscanf(rest, "%f %f%n", &x, &y, &n2) != 2 ||
          !pis_only_ws(rest + n2) || !isfinite(x) || !isfinite(y)) {
        ok = false;
        break;
      }
      ev.kind =
          strcmp(op, "mouse_move") == 0 ? PIS_MOUSE_MOVE : PIS_MOUSE_CLICK;
      ev.x = x;
      ev.y = y;
    } else {
      ok = false;
      break;
    }
    parsed.items[parsed.count++] = ev;
  }
  if (ferror(fp))
    ok = false;
  fclose(fp);
  if (!ok)
    return false;
  *out = parsed;
  return true;
}

static bool push_script_events(const PlayerInputScript *script, int frame,
                               SDL_Window *win, SDL_JoystickID pad) {
  if (!script || script->count <= 0)
    return true;
  const float raw_ratio = win ? SDL_GetWindowPixelDensity(win) : 1.0f;
  const float ratio = raw_ratio > 0.0f ? raw_ratio : 1.0f;
  for (int i = 0; i < script->count; ++i) {
    const PlayerInputScriptEvent *se = &script->items[i];
    if (se->frame != frame)
      continue;
    SDL_Event ev;
    SDL_zero(ev);
    if (se->kind == PIS_KEY_DOWN || se->kind == PIS_KEY_UP) {
      const SDL_Keymod mods = se->shift ? SDL_KMOD_SHIFT : SDL_KMOD_NONE;
      ev.type =
          se->kind == PIS_KEY_DOWN ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
      ev.key.scancode = (SDL_Scancode)se->code;
      ev.key.mod = mods;
      ev.key.key = SDL_GetKeyFromScancode(ev.key.scancode, mods, false);
      ev.key.down = se->kind == PIS_KEY_DOWN;
      if (!SDL_PushEvent(&ev))
        return false;
    } else if (se->kind == PIS_PAD_DOWN || se->kind == PIS_PAD_UP) {
      SDL_Joystick *stick = SDL_GetJoystickFromID(pad);
      if (!stick || !SDL_IsJoystickVirtual(pad) ||
          !SDL_SetJoystickVirtualButton(stick, se->code,
                                        se->kind == PIS_PAD_DOWN))
        return false;
      SDL_UpdateJoysticks();
    } else if (se->kind == PIS_MOUSE_MOVE) {
      ev.type = SDL_EVENT_MOUSE_MOTION;
      ev.motion.x = se->x / ratio;
      ev.motion.y = se->y / ratio;
      if (!SDL_PushEvent(&ev))
        return false;
    } else if (se->kind == PIS_MOUSE_CLICK) {
      ev.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
      ev.button.button = SDL_BUTTON_LEFT;
      ev.button.down = true;
      ev.button.clicks = 1;
      ev.button.x = se->x / ratio;
      ev.button.y = se->y / ratio;
      if (!SDL_PushEvent(&ev))
        return false;
    }
  }
  return true;
}

/* Oyuncuda örnek düzenleme sahnesi ve geri alma geçmişi oluşturma. */
static void player_init(Studio *s, uint32_t width, uint32_t height) {
  s->app.width = width;
  s->app.height = height;
  s->app.selected = SIZE_MAX;
  s->app.camera.zoom = 40;
  s->lighting = studio_lighting_defaults();
  s->selected_light = -1;
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_init(&s->game_ui);
  mt_var_store_init(&s->var_store);
  s->score_var_id = 0U;
  s->last_synced_score = 0;
  studio_audio_mixer_init(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);
  studio_particles_init(&s->particle_bank, 256);
  studio_fsm_init(&s->fsm_bank);
  studio_ai_bank_init(&s->ai_bank);
  studio_timers_init(&s->timer_bank);
  studio_hot_module_init(&s->hot_module);
  studio_asset_reg_init(&s->asset_registry);
  studio_debug_init(&s->live_debugger);
  studio_replay_init(&s->replay);
  s->active_layer_filter = -1;
  mt_editor_scene_init(&s->app.scene);
}

static bool capture_player_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  MtImage img = {0};
  if (mt_renderer_capture(s->renderer, (MtColor){.009f, .012f, .018f, 1},
                          &img) != MT_SUCCESS ||
      !img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}

typedef struct {
  const char *replay_path;
  bool has_load_save;
  StudioSaveSlot load_save_slot;
} PlayerRunOptions;

static int run_project_mode(const char *project_dir, int smoke_frames,
                            bool test_right, bool paced, int test_jump_at,
                            const char *shot_path, bool frame_perf,
                            const char *frame_perf_shot,
                            const char *anim_trace_path, const char *anim_shot0,
                            const char *anim_shot1, const char *anim_shot2,
                            const char *state_out_path, uint32_t width,
                            uint32_t height, int draw_budget,
                            const PlayerInputScript *input_script,
                            const PlayerRunOptions *run_opts) {
  char proj_file[1024];
  if (!project_dir || !project_dir[0] ||
      SDL_snprintf(proj_file, sizeof(proj_file), "%s/project.mtproj",
                   project_dir) >= (int)sizeof(proj_file)) {
    fprintf(stderr, "Hata: Proje yolu cok uzun.\n");
    return EXIT_FAILURE;
  }
  if (!is_regular_file(proj_file)) {
    fprintf(stderr,
            "Hata: Proje dosyasi bulunamadi (%s).\n"
            "Cozum: Paketi oyna.sh/oyna.bat ile acin veya --project ile "
            "project.mtproj iceren klasoru verin.\n",
            proj_file);
    return EXIT_FAILURE;
  }

  MtEditorProject proj = {0};
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  char scene_file[1024] = {0};
  if (mt_editor_project_open(project_dir, &proj) != MT_SUCCESS ||
      SDL_snprintf(scene_file, sizeof(scene_file), "%s/%s", project_dir,
                   proj.main_scene) >= (int)sizeof(scene_file) ||
      !is_regular_file(scene_file) ||
      mt_editor_scene_load(scene_file, &loaded) != MT_SUCCESS) {
    mt_editor_scene_free(&loaded);
    fprintf(stderr,
            "Hata: Proje veya sahne yuklenemedi (%s).\n"
            "Cozum: project/ altindaki sahne ve assets dosyalarinin "
            "eksiksiz oldugunu kontrol edin.\n",
            project_dir);
    return EXIT_FAILURE;
  }

  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1,
              .selected_asset = -1,
              .selected_atlas = -1,
              .field = -1,
              .edit_field = -1,
              .sky = true,
              .fx = studio_default_effects};
  player_init(&s, width, height);
  if (mt_window_create((MtWindowConfig){.title = "mathot   ·   Oyun",
                                        .width = width,
                                        .height = height},
                       &window) != MT_SUCCESS ||
      mt_renderer_create(window, &s.renderer) != MT_SUCCESS) {
    fprintf(stderr,
            "Hata: Pencere veya Vulkan cizici baslatilamadi.\n"
            "Cozum: Vulkan 1.2+ surucusunun ve SDL3 kutuphanesinin kurulu "
            "oldugunu dogrulayin.\n");
    mt_editor_scene_free(&loaded);
    studio_runtime_shutdown(&s);
    if (s.renderer)
      mt_renderer_destroy(s.renderer);
    if (window)
      mt_window_destroy(window);
    return EXIT_FAILURE;
  }
  if (!studio_load(&s)) {
    fprintf(stderr, "Hata: Paket verisi (editor-data) eksik veya bozuk.\n"
                    "Cozum: Arsivi tam cikarin ve editor-data klasorunu "
                    "mathot-player ile ayni dizinde tutun.\n");
    mt_editor_scene_free(&loaded);
    studio_unload(&s);
    studio_runtime_shutdown(&s);
    mt_renderer_destroy(s.renderer);
    mt_window_destroy(window);
    return EXIT_FAILURE;
  }

  bool ok = true;
  SDL_strlcpy(s.project_dir, project_dir, sizeof(s.project_dir));
  SDL_strlcpy(s.scene_path, scene_file, sizeof(s.scene_path));
  s.project = proj;
  s.has_project = true;
  mt_editor_scene_free(&s.app.scene);
  s.app.scene = loaded;
  s.app.selected = s.app.scene.count > 0 ? 0 : SIZE_MAX;
  {
    char meta_path[1100];
    if (SDL_snprintf(meta_path, sizeof meta_path, "%s/project.meta",
                     project_dir) >= (int)sizeof meta_path ||
        studio_asset_reg_load(&s.asset_registry, meta_path) < 0) {
      ok = false;
    }
  }
  if (ok)
    studio_reload_assets(&s);
  StudioMap *world = NULL;
  if (ok && !studio_map_load(&s, scene_file, &world)) {
    SDL_SetError("Invalid scene map");
    ok = false;
  }
  studio_map_swap(&s, &world);
  studio_map_free(world);
  if (!ok || studio_anim_bank_load(&s.timeline, &s.anim_bank, scene_file) < 0 ||
      studio_physics_bank_load(&s.physics_bank, scene_file) < 0 ||
      studio_timeline_load_full(&s.timeline_bank, &s.anim_events, scene_file) <
          0 ||
      studio_lighting_load(&s.lighting, scene_file) < 0 ||
      studio_input_map_load(&s.input_map, scene_file) < 0 ||
      studio_game_ui_load(&s.game_ui, scene_file) < 0 ||
      studio_audio_mixer_load(&s.audio_mixer, scene_file) < 0 ||
      studio_camera2d_load(&s.camera2d, scene_file) < 0 ||
      studio_particles_load(&s.particle_bank, scene_file) < 0 ||
      studio_fsm_load(&s.fsm_bank, scene_file) < 0 ||
      studio_ai_bank_load(&s.ai_bank, scene_file) < 0 ||
      studio_vars_load(&s.var_store, scene_file) < 0 ||
      studio_fx_load(&s.fx, scene_file) < 0 ||
      studio_tiles_load(&s.tiles, scene_file) == -1 ||
      studio_rules_load(s.studio_rules, STUDIO_RULES_MAX, scene_file,
                        &s.studio_rule_count) == -1) {
    ok = false;
  } else {
    (void)studio_prefab_sync_from_file(&s, &s.app.scene, scene_file);
    studio_tiles_sync(&s);
    char vm_path[1150];
    if (SDL_snprintf(vm_path, sizeof vm_path, "%s/scripts/scene.mtvm",
                     project_dir) < (int)sizeof vm_path &&
        SDL_GetPathInfo(vm_path, NULL)) {
      (void)studio_vm_load_file(&s.script_vm, vm_path);
    }
  }
  if (!ok) {
    fprintf(stderr,
            "Hata: Proje veya sahne yuklenemedi (%s).\n"
            "Cozum: project/ altindaki sahne ve assets dosyalarinin "
            "eksiksiz oldugunu kontrol edin.\n",
            project_dir);
  }
  if (ok) {
    if (draw_budget > 0) {
      (void)mt_renderer_draw_budget(s.renderer, (unsigned)draw_budget);
      studio_debug_set_draw_budget(&s.live_debugger, (uint32_t)draw_budget);
    }
    s.home_zoom = fminf((float)width / 16.0f, (float)height / 9.0f);
    s.app.camera = (MtCamera2){.zoom = s.home_zoom};
    ok = studio_runtime_start_play(&s);
    if (ok) {
      StudioC23Paths paths;
      ok = studio_c23_project_paths(project_dir, &paths);
      if (ok && is_regular_file(paths.library)) {
        studio_sdk2d_bind_host(&s);
        ok = studio_hot_module_load_so(&s.hot_module, paths.library,
                                       &s.sdk2d_host);
        if (!ok)
          fprintf(stderr,
                  "Cannot load C23 module %s. Check mathot_hot_module_api, ABI "
                  "and initialization.\n",
                  paths.library);
      }
    }
    if (ok && run_opts && run_opts->has_load_save)
      ok = studio_save_slot_apply(&s, &run_opts->load_save_slot);
    if (ok && run_opts && run_opts->replay_path) {
      ok = studio_replay_load_file(&s.replay, run_opts->replay_path);
      if (ok)
        studio_replay_start_playback(&s.replay);
    }
  }
  if (ok && frame_perf) {
    ok = studio_run_frame_perf(&s, NULL, true, frame_perf_shot);
    const uint64_t live_tex = studio_count_live_textures(&s);
    studio_unload(&s);
    if (ok)
      ok = studio_log_frame_perf_lifetime(s.renderer, live_tex);
    studio_runtime_shutdown(&s);
    mt_renderer_destroy(s.renderer);
    mt_window_destroy(window);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
  }

  float max_x = -INFINITY;
  int frames = 0;
  bool running = true;
  const MtRect full = {0, 0, (float)width, (float)height};
  FILE *anim_trace_fp = (anim_trace_path && anim_trace_path[0])
                            ? fopen(anim_trace_path, "w")
                            : NULL;
  if (anim_trace_path && anim_trace_path[0] && !anim_trace_fp)
    ok = false;
  SDL_Window *player_win = NULL;
  {
    int wcnt = 0;
    SDL_Window **ws = SDL_GetWindows(&wcnt);
    if (wcnt == 1)
      player_win = ws[0];
    SDL_free(ws);
  }
  SDL_JoystickID test_pad = 0;
  if (ok && input_script && input_script->uses_gamepad) {
    test_pad = studio_attach_test_gamepad();
    ok = studio_gamepad_select(&s, test_pad);
    if (!ok)
      fprintf(stderr, "Virtual gamepad unavailable: %s\n", SDL_GetError());
  }
  uint64_t last = mt_time_ns();
  while (ok && running) {
    studio_input_map_begin_frame(&s.input_map);
    if (!push_script_events(input_script, frames, player_win, test_pad)) {
      fprintf(stderr, "Input script failed at frame %d: %s\n", frames,
              SDL_GetError());
      ok = false;
      break;
    }
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (studio_gamepad_event(&s, &ev, !run_opts || !run_opts->replay_path))
        continue;
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
          (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE))
        running = false;
      else if (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_KEY_UP) {
        studio_input_map_apply_key(&s.input_map, (uint32_t)ev.key.scancode,
                                   ev.type == SDL_EVENT_KEY_DOWN);
        if (ev.type == SDL_EVENT_KEY_DOWN) {
          if (ev.key.key == SDLK_F5)
            (void)studio_quick_save_game(&s);
          else if (ev.key.key == SDLK_F6)
            (void)studio_quick_load_game(&s);
          else if (studio_game_ui_has_focusable(&s.game_ui)) {
            if (ev.key.scancode == SDL_SCANCODE_TAB)
              (void)studio_game_ui_focus_step(
                  &s.game_ui, (ev.key.mod & SDL_KMOD_SHIFT) ? -1 : 1);
            else if (ev.key.scancode == SDL_SCANCODE_DOWN)
              (void)studio_game_ui_focus_step(&s.game_ui, 1);
            else if (ev.key.scancode == SDL_SCANCODE_UP)
              (void)studio_game_ui_focus_step(&s.game_ui, -1);
            else if (ev.key.scancode == SDL_SCANCODE_RETURN ||
                     ev.key.scancode == SDL_SCANCODE_KP_ENTER ||
                     (ev.key.scancode == SDL_SCANCODE_SPACE &&
                      s.game_ui.focused_id != 0U))
              (void)studio_execute_ui_action(
                  &s, studio_game_ui_activate_focused(&s.game_ui));
          }
        }
      } else if (ev.type == SDL_EVENT_MOUSE_MOTION && s.game_ui.count > 0) {
        const float ratio =
            player_win ? SDL_GetWindowPixelDensity(player_win) : 1.0f;
        studio_game_ui_solve_layout(&s.game_ui, (float)width, (float)height);
        const uint32_t hid = studio_game_ui_hit_test(
            &s.game_ui, (MtRect){0, 0, (float)width, (float)height},
            (MtVec2){ev.motion.x * ratio, ev.motion.y * ratio});
        if (hid != 0U)
          s.game_ui.focused_id = hid;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 ev.button.button == SDL_BUTTON_LEFT && s.game_ui.count > 0) {
        const float ratio =
            player_win ? SDL_GetWindowPixelDensity(player_win) : 1.0f;
        studio_game_ui_solve_layout(&s.game_ui, (float)width, (float)height);
        const uint32_t hid = studio_game_ui_hit_test(
            &s.game_ui, (MtRect){0, 0, (float)width, (float)height},
            (MtVec2){ev.button.x * ratio, ev.button.y * ratio});
        if (hid != 0U) {
          s.game_ui.focused_id = hid;
          (void)studio_execute_ui_action(
              &s, studio_game_ui_activate_focused(&s.game_ui));
        }
      }
    }
    if (!running)
      break;
    if (smoke_frames > 0 && test_right)
      studio_input_map_apply_key(&s.input_map, SDL_SCANCODE_RIGHT, true);
    if (smoke_frames > 0 && test_jump_at >= 0)
      studio_input_map_apply_key(&s.input_map, SDL_SCANCODE_SPACE,
                                 frames >= test_jump_at &&
                                     frames < test_jump_at + 2);
    int dx = 0;
    int dy = 0;
    if (run_opts && run_opts->replay_path) {
      int rdx = 0;
      int rdy = 0;
      uint32_t ract = 0U;
      (void)studio_replay_step_frame(&s.replay, STUDIO_TICK_NS, &rdx, &rdy,
                                     &ract);
      studio_replay_apply_to_input(&s.input_map, rdx, rdy, ract);
      dx = rdx;
      dy = rdy;
    } else {
      int kb_count = 0;
      const bool *keys = SDL_GetKeyboardState(&kb_count);
      if (s.input_map.count > 0) {
        const MtVec2 ax = studio_input_map_axis2d_kb(
            &s.input_map, keys, kb_count,
            (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown",
                                  "MoveUp"});
        dx = fabsf(ax.x) > 0.15f ? (ax.x > 0.0f ? 1 : -1) : 0;
        dy = fabsf(ax.y) > 0.15f ? (ax.y > 0.0f ? 1 : -1) : 0;
      } else if (keys) {
        const int kdx =
            ((SDL_SCANCODE_D < kb_count && keys[SDL_SCANCODE_D]) ||
                     (SDL_SCANCODE_RIGHT < kb_count && keys[SDL_SCANCODE_RIGHT])
                 ? 1
                 : 0) -
            ((SDL_SCANCODE_A < kb_count && keys[SDL_SCANCODE_A]) ||
                     (SDL_SCANCODE_LEFT < kb_count && keys[SDL_SCANCODE_LEFT])
                 ? 1
                 : 0);
        const int kdy =
            ((SDL_SCANCODE_W < kb_count && keys[SDL_SCANCODE_W]) ||
                     (SDL_SCANCODE_UP < kb_count && keys[SDL_SCANCODE_UP])
                 ? 1
                 : 0) -
            ((SDL_SCANCODE_S < kb_count && keys[SDL_SCANCODE_S]) ||
                     (SDL_SCANCODE_DOWN < kb_count && keys[SDL_SCANCODE_DOWN])
                 ? 1
                 : 0);
        dx = kdx;
        dy = kdy;
      }
    }
    const uint64_t now = mt_time_ns();
    uint64_t elapsed_ns = now > last ? now - last : 0;
    last = now;
    studio_debug_record_frame(
        &s.live_debugger, (float)elapsed_ns * 1e-6f,
        s.renderer ? mt_renderer_stats(s.renderer).draw_calls : 0U,
        studio_estimate_memory_kb(&s));
    if (smoke_frames > 0)
      elapsed_ns = paced ? studio_test_frame_duration(frames) : STUDIO_TICK_NS;
    ok = studio_project_advance(&s, elapsed_ns, test_right ? 1 : dx,
                                test_right ? 0 : dy) &&
         studio_draw_scene_only(&s, &s.app.preview.runtime, full);
    if (ok && anim_trace_fp) {
      for (int i = 0; i < s.anim_runtime_count; ++i) {
        char trace_line[512];
        studio_anim_format_trace_line(&s, frames, &s.anim_runtime[i],
                                      trace_line, sizeof(trace_line));
        fprintf(anim_trace_fp, "%s\n", trace_line);
      }
      if (frames == 0 && anim_shot0)
        ok = capture_player_png(&s, anim_shot0);
      else if (frames == 12 && anim_shot1)
        ok = capture_player_png(&s, anim_shot1);
      else if (smoke_frames > 0 && frames == smoke_frames - 1 && anim_shot2)
        ok = capture_player_png(&s, anim_shot2);
    }
    if (ok && smoke_frames > 0 && frames == smoke_frames - 1 && shot_path &&
        shot_path[0])
      ok = capture_player_png(&s, shot_path);
    if (ok)
      ok = mt_renderer_present(s.renderer, (MtColor){.009f, .012f, .018f, 1}) ==
           MT_SUCCESS;
    if (test_right && s.app.preview.runtime.count) {
      studio_trace_frame(&s);
      max_x =
          fmaxf(max_x, s.app.preview.runtime.nodes[0].transform.translation.x);
    }
    ++frames;
    if (smoke_frames > 0 && frames >= smoke_frames)
      break;
    SDL_Delay(16);
  }
  const bool audio_stream_active = s.sound != NULL;
  if (anim_trace_fp)
    fclose(anim_trace_fp);
  if (smoke_frames > 0 && frames != smoke_frames) {
    fprintf(stderr, "Oynatma erken sona erdi (%d/%d kare).\n", frames,
            smoke_frames);
    ok = false;
  }
  if (test_pad && !SDL_DetachVirtualJoystick(test_pad))
    ok = false;
  if (ok && state_out_path && state_out_path[0])
    ok = studio_write_runtime_state(&s, frames, state_out_path);
  if (draw_budget > 0) {
    const uint64_t exceeded = mt_renderer_draw_budget_exceeded(s.renderer);
    const StudioProfStats st = studio_debug_compute_stats(&s.live_debugger);
    printf("PLAYER_DRAW_BUDGET limit=%d max=%u exceeded=%llu\n", draw_budget,
           (unsigned)st.max_draws, (unsigned long long)exceeded);
    fflush(stdout);
    if (exceeded > 0)
      ok = false;
  }
  if (ok) {
    printf("PLAYER_PROJECT_OK nodes=%zu rules=%d frames=%d score=%lld\n",
           s.app.preview.runtime.count, s.studio_rule_count, frames,
           (long long)s.app.preview_score);
    if (anim_trace_path && anim_trace_path[0])
      printf("PLAYER_AUDIO_STREAM active=%d fires=%d\n",
             audio_stream_active ? 1 : 0, s.rule_audio_fires);
    if (s.switched_scene[0] && SDL_strcmp(s.switched_scene, "restart") != 0)
      printf("PLAYER_SCENE_SWITCH target=%s count=%d nodes=%zu\n",
             s.switched_scene, s.rule_scene_switches,
             s.app.preview.runtime.count);
    if (test_right && s.app.preview.runtime.count)
      printf("nocode_player max_x=%.3f final_x=%.3f audio=%d score=%lld "
             "restarts=%d\n",
             (double)max_x,
             (double)s.app.preview.runtime.nodes[0].transform.translation.x,
             s.rule_audio_fires, (long long)s.app.preview_score,
             s.rule_scene_switches);
    fflush(stdout);
  }
  studio_unload(&s);
  studio_runtime_shutdown(&s);
  mt_renderer_destroy(s.renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

static SDL_EnumerationResult SDLCALL rm_pak_tmp_cb(void *userdata,
                                                   const char *dirname,
                                                   const char *fname) {
  (void)userdata;
  char p[1280];
  if (SDL_snprintf(p, sizeof p, "%s/%s", dirname, fname) >= (int)sizeof p)
    return SDL_ENUM_CONTINUE;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(p, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    (void)SDL_EnumerateDirectory(p, rm_pak_tmp_cb, NULL);
  (void)SDL_RemovePath(p);
  return SDL_ENUM_CONTINUE;
}

static void remove_dir_recursive(const char *dir) {
  if (!dir || !dir[0])
    return;
  (void)SDL_EnumerateDirectory(dir, rm_pak_tmp_cb, NULL);
  (void)SDL_RemovePath(dir);
}

static int run_pak_mode(const char *pak_path, int smoke_frames, bool test_right,
                        bool paced, int test_jump_at, const char *shot_path,
                        bool frame_perf, const char *frame_perf_shot,
                        const char *anim_trace_path, const char *anim_shot0,
                        const char *anim_shot1, const char *anim_shot2,
                        const char *state_out_path, uint32_t width,
                        uint32_t height, int draw_budget,
                        const PlayerInputScript *input_script,
                        const PlayerRunOptions *run_opts) {
  if (!is_regular_file(pak_path)) {
    fprintf(stderr, "Hata: .pak dosyasi bulunamadi (%s).\n",
            pak_path ? pak_path : "");
    return EXIT_FAILURE;
  }
  char tmp_dir[1024];
#ifdef _WIN32
  const char *tmp_root = getenv("TEMP");
  if (!tmp_root || !tmp_root[0])
    tmp_root = ".";
  SDL_snprintf(tmp_dir, sizeof tmp_dir, "%s\\mathot_pak_%llu", tmp_root,
               (unsigned long long)SDL_GetTicksNS());
#else
  SDL_snprintf(tmp_dir, sizeof tmp_dir, "/tmp/mathot_pak_%llu",
               (unsigned long long)SDL_GetTicksNS());
#endif
  if (!studio_pak_unpack_to_dir(pak_path, tmp_dir)) {
    remove_dir_recursive(tmp_dir);
    fprintf(stderr, "Hata: .pak arsivi acilamadi veya bozuk (%s).\n", pak_path);
    return EXIT_FAILURE;
  }
  const int rc =
      run_project_mode(tmp_dir, smoke_frames, test_right, paced, test_jump_at,
                       shot_path, frame_perf, frame_perf_shot, anim_trace_path,
                       anim_shot0, anim_shot1, anim_shot2, state_out_path,
                       width, height, draw_budget, input_script, run_opts);
  remove_dir_recursive(tmp_dir);
  return rc;
}

int main(int argc, char **argv) {
  const char *auto_pak = NULL;
  char auto_pak_buf[1150];
  if (argc == 1) {
    const char *base = SDL_GetBasePath();
    if (base &&
        SDL_snprintf(auto_pak_buf, sizeof auto_pak_buf, "%sgame.pak", base) <
            (int)sizeof auto_pak_buf &&
        is_regular_file(auto_pak_buf)) {
      auto_pak = auto_pak_buf;
    }
  }
  const bool flag_pak = argc >= 2 && strcmp(argv[1], "--pak") == 0;
  const bool flag_proj = argc >= 2 && strcmp(argv[1], "--project") == 0;
  if (flag_pak || flag_proj) {
    if (argc < 3 || !argv[2][0] ||
        (argv[2][0] == '-' && !SDL_GetPathInfo(argv[2], NULL))) {
      fprintf(stderr, "Hata: Eksik veya gecersiz proje/paket yolu (%s).\n",
              argc >= 3 ? argv[2] : argv[1]);
      return EXIT_FAILURE;
    }
  }
  const bool pak_mode = auto_pak != NULL || flag_pak;
  if (pak_mode || flag_proj) {
    const char *target_path = auto_pak ? auto_pak : argv[2];
    const int arg_start = auto_pak ? 1 : 3;
    int smoke_frames = 0;
    bool paced = false;
    bool test_right = false;
    int test_jump_at = -1;
    bool smoke_only_opt = false;
    const char *shot_path = NULL;
    bool frame_perf = false;
    const char *frame_perf_shot = NULL;
    const char *anim_trace = NULL;
    const char *anim_shot0 = NULL;
    const char *anim_shot1 = NULL;
    const char *anim_shot2 = NULL;
    const char *state_out_path = NULL;
    int win_w = 960;
    int win_h = 600;
    int draw_budget = 0;
    PlayerInputScript input_script = {0};
    bool has_input_script = false;
    PlayerRunOptions run_opts = {0};
    for (int i = arg_start; i < argc; ++i) {
      if (strcmp(argv[i], "--smoke-frames") == 0) {
        if (i + 1 >= argc ||
            !parse_int_range(argv[i + 1], 1, 1000000, &smoke_frames)) {
          fprintf(stderr, "Hata: Gecersiz --smoke-frames degeri (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
      } else if (strcmp(argv[i], "--width") == 0) {
        if (i + 1 >= argc ||
            !parse_int_range(argv[i + 1], 320, 16384, &win_w)) {
          fprintf(stderr, "Hata: Gecersiz --width degeri (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
      } else if (strcmp(argv[i], "--height") == 0) {
        if (i + 1 >= argc ||
            !parse_int_range(argv[i + 1], 240, 16384, &win_h)) {
          fprintf(stderr, "Hata: Gecersiz --height degeri (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
      } else if (strcmp(argv[i], "--draw-budget") == 0) {
        if (i + 1 >= argc ||
            !parse_int_range(argv[i + 1], 1, 1000000, &draw_budget)) {
          fprintf(stderr, "Hata: Gecersiz --draw-budget degeri (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
      } else if (strcmp(argv[i], "--frame-perf") == 0) {
        frame_perf = true;
        if (i + 1 < argc && argv[i + 1][0] != '-') {
          if (!is_valid_output_path(argv[i + 1])) {
            fprintf(stderr, "Hata: Gecersiz --frame-perf cikti yolu (%s).\n",
                    argv[i + 1]);
            return EXIT_FAILURE;
          }
          frame_perf_shot = argv[++i];
        }
      } else if (strcmp(argv[i], "--test-right-paced") == 0) {
        paced = true;
        test_right = true;
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--test-right") == 0) {
        test_right = true;
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--test-input-script") == 0) {
        if (i + 1 >= argc || argv[i + 1][0] == '-' ||
            !parse_input_script(argv[i + 1], &input_script)) {
          fprintf(stderr,
                  "Hata: Gecersiz veya okunamayan --test-input-script dosyasi "
                  "(%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
        has_input_script = true;
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--replay") == 0) {
        MtReplayLog check_log = {0};
        if (i + 1 >= argc || !argv[i + 1][0] || argv[i + 1][0] == '-' ||
            !is_regular_file(argv[i + 1]) ||
            mt_replay_load(argv[i + 1], &check_log) != MT_SUCCESS) {
          mt_replay_free(&check_log);
          fprintf(stderr,
                  "Hata: Gecersiz veya okunamayan --replay dosyasi (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        mt_replay_free(&check_log);
        run_opts.replay_path = argv[++i];
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--load-save") == 0) {
        studio_save_slot_init(&run_opts.load_save_slot);
        if (i + 1 >= argc || !argv[i + 1][0] || argv[i + 1][0] == '-' ||
            !is_regular_file(argv[i + 1]) ||
            studio_save_slot_read_migrated(&run_opts.load_save_slot,
                                           argv[i + 1],
                                           STUDIO_SAVE_VERSION_V2) != 1) {
          fprintf(stderr,
                  "Hata: Gecersiz veya okunamayan --load-save dosyasi (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
        run_opts.has_load_save = true;
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--test-jump-at") == 0) {
        if (i + 1 >= argc ||
            !parse_int_range(argv[i + 1], 0, 1000000, &test_jump_at)) {
          fprintf(stderr, "Hata: Gecersiz --test-jump-at degeri (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        ++i;
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--shot") == 0) {
        if (i + 1 >= argc || argv[i + 1][0] == '-' ||
            !is_valid_output_path(argv[i + 1])) {
          fprintf(stderr, "Hata: Gecersiz veya eksik --shot yolu (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        shot_path = argv[++i];
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--state-out") == 0) {
        if (i + 1 >= argc || argv[i + 1][0] == '-' ||
            !is_valid_output_path(argv[i + 1])) {
          fprintf(stderr, "Hata: Gecersiz veya eksik --state-out yolu (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        state_out_path = argv[++i];
        smoke_only_opt = true;
      } else if (strcmp(argv[i], "--anim-trace") == 0) {
        if (i + 1 >= argc || argv[i + 1][0] == '-' ||
            !is_valid_output_path(argv[i + 1])) {
          fprintf(stderr, "Hata: Gecersiz veya eksik --anim-trace yolu (%s).\n",
                  i + 1 < argc ? argv[i + 1] : "");
          return EXIT_FAILURE;
        }
        anim_trace = argv[++i];
        smoke_only_opt = true;
        int shot_idx = 0;
        while (i + 1 < argc && argv[i + 1][0] != '-' && shot_idx < 3) {
          if (!is_valid_output_path(argv[i + 1])) {
            fprintf(stderr, "Hata: Gecersiz --anim-trace goruntu yolu (%s).\n",
                    argv[i + 1]);
            return EXIT_FAILURE;
          }
          const char *shot = argv[++i];
          if (shot_idx == 0)
            anim_shot0 = shot;
          else if (shot_idx == 1)
            anim_shot1 = shot;
          else
            anim_shot2 = shot;
          ++shot_idx;
        }
      } else {
        fprintf(stderr, "Hata: Gecersiz veya eksik arguman (%s).\n", argv[i]);
        return EXIT_FAILURE;
      }
    }
    if (smoke_only_opt && smoke_frames <= 0) {
      fprintf(stderr,
              "Hata: Test ve izleme secenekleri --smoke-frames gerektirir.\n");
      return EXIT_FAILURE;
    }
    if (pak_mode)
      return run_pak_mode(
          target_path, smoke_frames, test_right, paced, test_jump_at, shot_path,
          frame_perf, frame_perf_shot, anim_trace, anim_shot0, anim_shot1,
          anim_shot2, state_out_path, (uint32_t)win_w, (uint32_t)win_h,
          draw_budget, has_input_script ? &input_script : NULL, &run_opts);
    return run_project_mode(
        target_path, smoke_frames, test_right, paced, test_jump_at, shot_path,
        frame_perf, frame_perf_shot, anim_trace, anim_shot0, anim_shot1,
        anim_shot2, state_out_path, (uint32_t)win_w, (uint32_t)win_h,
        draw_budget, has_input_script ? &input_script : NULL, &run_opts);
  }
  if (argc >= 2 && argv[1][0] == '-') {
    fprintf(stderr, "Hata: Gecersiz secenek (%s).\n", argv[1]);
    return EXIT_FAILURE;
  }
  if (argc != 6) {
    fprintf(stderr,
            "Kullanim: mathot-player --project <proje_dizini> [--smoke-frames "
            "N]\n"
            "      veya mathot-player <scene> <input> <state> <w> <h>\n");
    return EXIT_FAILURE;
  }
  int w_i = 0;
  int h_i = 0;
  if (!parse_int_range(argv[4], 320, 16384, &w_i) ||
      !parse_int_range(argv[5], 240, 16384, &h_i)) {
    fprintf(stderr, "Hata: Gecersiz pencere boyutu (%s x %s).\n", argv[4],
            argv[5]);
    return EXIT_FAILURE;
  }
  if (!is_valid_output_path(argv[3])) {
    fprintf(stderr, "Hata: Gecersiz durum cikti yolu (%s).\n", argv[3]);
    return EXIT_FAILURE;
  }
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  if (!is_regular_file(argv[1]) ||
      mt_editor_scene_load(argv[1], &loaded) != MT_SUCCESS) {
    mt_editor_scene_free(&loaded);
    fprintf(stderr, "Hata: Sahne dosyasi yuklenemedi (%s).\n", argv[1]);
    return EXIT_FAILURE;
  }
  FILE *in_fp = is_regular_file(argv[2]) ? fopen(argv[2], "r") : NULL;
  if (!in_fp) {
    mt_editor_scene_free(&loaded);
    fprintf(stderr, "Hata: Girdi dosyasi acilamadi (%s).\n", argv[2]);
    return EXIT_FAILURE;
  }

  const uint32_t width = (uint32_t)w_i;
  const uint32_t height = (uint32_t)h_i;
  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1,
              .selected_asset = -1,
              .selected_atlas = -1,
              .field = -1,
              .edit_field = -1,
              .sky = true};
  player_init(&s, width, height);
  if (mt_window_create((MtWindowConfig){.title = "mathot   ·   Bağımsız Oyuncu",
                                        .width = w_i,
                                        .height = h_i},
                       &window) != MT_SUCCESS ||
      mt_renderer_create(window, &s.renderer) != MT_SUCCESS) {
    fprintf(stderr,
            "Hata: Pencere veya Vulkan cizici baslatilamadi.\n"
            "Cozum: Vulkan 1.2+ surucusunun ve SDL3 kutuphanesinin kurulu "
            "oldugunu dogrulayin.\n");
    fclose(in_fp);
    mt_editor_scene_free(&loaded);
    studio_runtime_shutdown(&s);
    if (s.renderer)
      mt_renderer_destroy(s.renderer);
    if (window)
      mt_window_destroy(window);
    return EXIT_FAILURE;
  }
  if (!studio_load(&s)) {
    fprintf(stderr, "Hata: Paket verisi (editor-data) eksik veya bozuk.\n"
                    "Cozum: Arsivi tam cikarin ve editor-data klasorunu "
                    "mathot-player ile ayni dizinde tutun.\n");
    fclose(in_fp);
    mt_editor_scene_free(&loaded);
    studio_unload(&s);
    studio_runtime_shutdown(&s);
    mt_renderer_destroy(s.renderer);
    mt_window_destroy(window);
    return EXIT_FAILURE;
  }

  mt_editor_scene_free(&s.app.scene);
  s.app.scene = loaded;
  s.app.selected = s.app.scene.count > 0 ? 0 : SIZE_MAX;
  s.home_zoom = fminf((float)width / 16.0f, (float)height / 9.0f);
  s.app.camera = (MtCamera2){.zoom = s.home_zoom};
  const int rules_status = studio_rules_load(s.studio_rules, STUDIO_RULES_MAX,
                                             argv[1], &s.studio_rule_count);
  bool ok = rules_status >= 0 &&
            studio_anim_bank_load(&s.timeline, &s.anim_bank, argv[1]) >= 0 &&
            studio_physics_bank_load(&s.physics_bank, argv[1]) >= 0 &&
            studio_timeline_load_full(&s.timeline_bank, &s.anim_events,
                                      argv[1]) >= 0 &&
            studio_game_ui_load(&s.game_ui, argv[1]) >= 0 &&
            studio_vars_load(&s.var_store, argv[1]) >= 0 &&
            studio_fx_load(&s.fx, argv[1]) >= 0 &&
            studio_tiles_load(&s.tiles, argv[1]) >= 0;
  if (ok)
    studio_tiles_sync(&s);
  if (ok && rules_status == 0) {
    const uint64_t target =
        s.app.selected < s.app.scene.count
            ? s.app.scene.nodes[s.app.selected].id
            : (s.app.scene.count > 0 ? s.app.scene.nodes[0].id : 1);
    MtRuleEntry parity_entry = {0};
    if (mt_rules_build_preset(
            MT_RULE_PRESET_TIMER_SCORE,
            (MtRulePresetSpec){.source_id = target, .interval_ms = 250U},
            &parity_entry) == MT_SUCCESS &&
        mt_rules_to_behavior(&parity_entry, &s.app.rules[0]) == MT_SUCCESS) {
      s.app.rule_entries[0] = parity_entry;
      s.app.rule_count = 1;
    }
  }
  ok = ok && studio_runtime_start_play(&s) &&
       mt_editor_preview_pause(&s.app.preview) == MT_SUCCESS;
  if (ok) {
    unsigned long long step_ns = 0;
    int dx = 0, dy = 0;
    while (ok && fscanf(in_fp, "%llu %d %d", &step_ns, &dx, &dy) == 3)
      ok = studio_project_step(&s, (uint64_t)step_ns, dx, dy);
  }
  fclose(in_fp);
  if (ok) {
    FILE *out = fopen(argv[3], "w");
    ok = out != NULL;
    if (out) {
      fprintf(out, "viewport 0 0 %u %u\n", width, height);
      fprintf(out, "score %lld\n", (long long)s.app.preview_score);
      fprintf(out, "steps %llu\n",
              (unsigned long long)s.app.preview.step_count);
      for (size_t i = 0; i < s.app.preview.runtime.count; ++i) {
        const MtEditorNode *n = &s.app.preview.runtime.nodes[i];
        fprintf(out, "node %llu %.6f %.6f %.6f %.6f %.6f\n",
                (unsigned long long)n->id, (double)n->transform.translation.x,
                (double)n->transform.translation.y,
                (double)n->transform.scale.x, (double)n->transform.scale.y,
                (double)n->transform.radians);
      }
      fclose(out);
    }
  }
  int frames = 0;
  bool running = true;
  const MtRect full = {0, 0, (float)width, (float)height};
  while (ok && running) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        running = false;
    }
    if (!running)
      break;
    ok = studio_draw_scene_only(&s, &s.app.preview.runtime, full) &&
         mt_renderer_present(s.renderer, (MtColor){.009f, .012f, .018f, 1}) ==
             MT_SUCCESS;
    if (ok && frames == 2) {
      printf("PLAYER_READY 0 0 %u %u\n", width, height);
      fflush(stdout);
    }
    if (++frames >= 180)
      break;
    SDL_Delay(16);
  }
  studio_unload(&s);
  studio_runtime_shutdown(&s);
  mt_renderer_destroy(s.renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

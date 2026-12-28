#include "studio/studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static int run_project_mode(const char *project_dir, int smoke_frames,
                            bool test_right, bool paced, int test_jump_at,
                            const char *shot_path, bool frame_perf,
                            const char *frame_perf_shot,
                            const char *anim_trace_path, const char *anim_shot0,
                            const char *anim_shot1, const char *anim_shot2) {
  char proj_file[1024];
  if (SDL_snprintf(proj_file, sizeof(proj_file), "%s/project.mtproj",
                   project_dir) >= (int)sizeof(proj_file)) {
    fprintf(stderr, "Hata: Proje yolu cok uzun.\n");
    return EXIT_FAILURE;
  }
  FILE *check = fopen(proj_file, "r");
  if (!check) {
    fprintf(stderr,
            "Hata: Proje dosyasi bulunamadi (%s).\n"
            "Cozum: Paketi oyna.sh/oyna.bat ile acin veya --project ile "
            "project.mtproj iceren klasoru verin.\n",
            proj_file);
    return EXIT_FAILURE;
  }
  fclose(check);

  const uint32_t width = 960;
  const uint32_t height = 600;
  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1,
              .selected_asset = -1,
              .selected_atlas = -1,
              .field = -1,
              .edit_field = -1,
              .sky = true,
              .fx = studio_default_effects};
  player_init(&s, width, height);
  if (mt_window_create((MtWindowConfig){"mathot   ·   Oyun", width, height},
                       &window) != MT_SUCCESS ||
      mt_renderer_create(window, &s.renderer) != MT_SUCCESS) {
    fprintf(stderr,
            "Hata: Pencere veya Vulkan cizici baslatilamadi.\n"
            "Cozum: Vulkan 1.2+ surucusunun ve SDL3 kutuphanesinin kurulu "
            "oldugunu dogrulayin.\n");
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
    studio_unload(&s);
    studio_runtime_shutdown(&s);
    mt_renderer_destroy(s.renderer);
    mt_window_destroy(window);
    return EXIT_FAILURE;
  }

  MtEditorProject proj = {0};
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  char scene_file[1024] = {0};
  bool ok = mt_editor_project_open(project_dir, &proj) == MT_SUCCESS &&
            SDL_snprintf(scene_file, sizeof(scene_file), "%s/%s", project_dir,
                         proj.main_scene) < (int)sizeof(scene_file) &&
            mt_editor_scene_load(scene_file, &loaded) == MT_SUCCESS;
  if (ok) {
    SDL_strlcpy(s.project_dir, project_dir, sizeof(s.project_dir));
    SDL_strlcpy(s.scene_path, scene_file, sizeof(s.scene_path));
    s.project = proj;
    s.has_project = true;
    mt_editor_scene_free(&s.app.scene);
    s.app.scene = loaded;
    s.app.selected = s.app.scene.count > 0 ? 0 : SIZE_MAX;
    studio_reload_assets(&s);
    if (studio_anim_bank_load(&s.timeline, &s.anim_bank, scene_file) < 0 ||
        studio_physics_bank_load(&s.physics_bank, scene_file) < 0 ||
        studio_timeline_load_full(&s.timeline_bank, &s.anim_events,
                                  scene_file) < 0 ||
        studio_lighting_load(&s.lighting, scene_file) < 0 ||
        studio_input_map_load(&s.input_map, scene_file) < 0 ||
        studio_game_ui_load(&s.game_ui, scene_file) < 0 ||
        studio_audio_mixer_load(&s.audio_mixer, scene_file) < 0 ||
        studio_camera2d_load(&s.camera2d, scene_file) < 0 ||
        studio_particles_load(&s.particle_bank, scene_file) < 0 ||
        studio_fsm_load(&s.fsm_bank, scene_file) < 0 ||
        studio_ai_bank_load(&s.ai_bank, scene_file) < 0 ||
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
  } else {
    mt_editor_scene_free(&loaded);
  }
  if (!ok) {
    fprintf(stderr,
            "Hata: Proje veya sahne yuklenemedi (%s).\n"
            "Cozum: project/ altindaki sahne ve assets dosyalarinin "
            "eksiksiz oldugunu kontrol edin.\n",
            project_dir);
  }
  if (ok) {
    s.home_zoom = fminf((float)width / 16.0f, (float)height / 9.0f);
    s.app.camera = (MtCamera2){.zoom = s.home_zoom};
    ok = studio_runtime_start_play(&s);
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
  uint64_t last = mt_time_ns();
  while (ok && running) {
    studio_input_map_begin_frame(&s.input_map);
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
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
          else if (s.game_ui.count > 0) {
            if (ev.key.scancode == SDL_SCANCODE_TAB)
              (void)studio_game_ui_focus_step(&s.game_ui, 1);
            else if (ev.key.scancode == SDL_SCANCODE_RETURN ||
                     ev.key.scancode == SDL_SCANCODE_SPACE)
              (void)studio_execute_ui_action(
                  &s, studio_game_ui_activate_focused(&s.game_ui));
          }
        }
      } else if (ev.type == SDL_EVENT_MOUSE_MOTION && s.game_ui.count > 0) {
        SDL_Window *win = NULL;
        int wcnt = 0;
        SDL_Window **ws = SDL_GetWindows(&wcnt);
        if (wcnt == 1)
          win = ws[0];
        SDL_free(ws);
        const float ratio = win ? SDL_GetWindowPixelDensity(win) : 1.0f;
        studio_game_ui_solve_layout(&s.game_ui, (float)width, (float)height);
        const uint32_t hid = studio_game_ui_hit_test(
            &s.game_ui, (MtRect){0, 0, (float)width, (float)height},
            (MtVec2){ev.motion.x * ratio, ev.motion.y * ratio});
        if (hid != 0U)
          s.game_ui.focused_id = hid;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 ev.button.button == SDL_BUTTON_LEFT && s.game_ui.count > 0) {
        SDL_Window *win = NULL;
        int wcnt = 0;
        SDL_Window **ws = SDL_GetWindows(&wcnt);
        if (wcnt == 1)
          win = ws[0];
        SDL_free(ws);
        const float ratio = win ? SDL_GetWindowPixelDensity(win) : 1.0f;
        studio_game_ui_solve_layout(&s.game_ui, (float)width, (float)height);
        const uint32_t hid = studio_game_ui_hit_test(
            &s.game_ui, (MtRect){0, 0, (float)width, (float)height},
            (MtVec2){ev.button.x * ratio, ev.button.y * ratio});
        if (hid != 0U) {
          s.game_ui.focused_id = hid;
          (void)studio_execute_ui_action(
              &s, studio_game_ui_activate_focused(&s.game_ui));
        }
      } else if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                 ev.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
        s.input_map.gamepad_connected = true;
        studio_input_map_apply_gamepad_button(
            &s.input_map, (int)ev.gbutton.button,
            ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
      } else if (ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        s.input_map.gamepad_connected = true;
        studio_input_map_apply_gamepad_axis(&s.input_map, (int)ev.gaxis.axis,
                                            (float)ev.gaxis.value / 32767.0f);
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
    const bool *keys = SDL_GetKeyboardState(NULL);
    const MtVec2 ax = studio_input_map_axis2d(
        &s.input_map, "MoveLeft", "MoveRight", "MoveDown", "MoveUp");
    const int kdx = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT] ? 1 : 0) -
                    (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT] ? 1 : 0);
    const int kdy = (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP] ? 1 : 0) -
                    (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN] ? 1 : 0);
    const int dx = fabsf(ax.x) > 0.15f ? (ax.x > 0.0f ? 1 : -1) : kdx;
    const int dy = fabsf(ax.y) > 0.15f ? (ax.y > 0.0f ? 1 : -1) : kdy;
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
                        const char *anim_shot1, const char *anim_shot2) {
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
                       anim_shot0, anim_shot1, anim_shot2);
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
        SDL_GetPathInfo(auto_pak_buf, NULL)) {
      auto_pak = auto_pak_buf;
    }
  }
  const bool pak_mode =
      auto_pak != NULL || (argc >= 3 && strcmp(argv[1], "--pak") == 0);
  if (pak_mode || (argc >= 3 && strcmp(argv[1], "--project") == 0)) {
    const char *target_path = auto_pak ? auto_pak : argv[2];
    const int arg_start = auto_pak ? 1 : 3;
    int smoke_frames = 0;
    bool paced = false;
    bool test_right = false;
    int test_jump_at = -1;
    const char *shot_path = NULL;
    bool frame_perf = false;
    const char *frame_perf_shot = NULL;
    const char *anim_trace = NULL;
    const char *anim_shot0 = NULL;
    const char *anim_shot1 = NULL;
    const char *anim_shot2 = NULL;
    for (int i = arg_start; i < argc; ++i) {
      if (strcmp(argv[i], "--smoke-frames") == 0 && i + 1 < argc) {
        smoke_frames = atoi(argv[++i]);
      } else if (strcmp(argv[i], "--frame-perf") == 0) {
        frame_perf = true;
        if (i + 1 < argc && argv[i + 1][0] != '-')
          frame_perf_shot = argv[++i];
      } else if (strcmp(argv[i], "--test-right-paced") == 0) {
        paced = true;
        test_right = true;
      } else if (strcmp(argv[i], "--test-right") == 0) {
        test_right = true;
      } else if (strcmp(argv[i], "--test-jump-at") == 0 && i + 1 < argc) {
        test_jump_at = atoi(argv[++i]);
      } else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
        shot_path = argv[++i];
      } else if (strcmp(argv[i], "--anim-trace") == 0 && i + 1 < argc) {
        anim_trace = argv[++i];
        int shot_idx = 0;
        while (i + 1 < argc && argv[i + 1][0] != '-' && shot_idx < 3) {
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
    if (smoke_frames <= 0) {
      paced = false;
      test_right = false;
      test_jump_at = -1;
      shot_path = NULL;
      anim_trace = NULL;
      anim_shot0 = NULL;
      anim_shot1 = NULL;
      anim_shot2 = NULL;
    }
    if (pak_mode)
      return run_pak_mode(target_path, smoke_frames, test_right, paced,
                          test_jump_at, shot_path, frame_perf, frame_perf_shot,
                          anim_trace, anim_shot0, anim_shot1, anim_shot2);
    return run_project_mode(target_path, smoke_frames, test_right, paced,
                            test_jump_at, shot_path, frame_perf,
                            frame_perf_shot, anim_trace, anim_shot0, anim_shot1,
                            anim_shot2);
  }
  if (argc != 6) {
    fprintf(stderr,
            "Kullanim: mathot-player --project <proje_dizini> [--smoke-frames "
            "N]\n"
            "      veya mathot-player <scene> <input> <state> <w> <h>\n");
    return EXIT_FAILURE;
  }
  const uint32_t width = (uint32_t)atoi(argv[4]);
  const uint32_t height = (uint32_t)atoi(argv[5]);
  if (width < 320 || height < 240)
    return EXIT_FAILURE;

  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1,
              .selected_asset = -1,
              .selected_atlas = -1,
              .field = -1,
              .edit_field = -1,
              .sky = true};
  player_init(&s, width, height);
  bool ok = mt_window_create(
                (MtWindowConfig){"mathot   ·   Bağımsız Oyuncu", width, height},
                &window) == MT_SUCCESS &&
            mt_renderer_create(window, &s.renderer) == MT_SUCCESS &&
            studio_load(&s);
  if (ok) {
    MtEditorScene loaded = {0};
    mt_editor_scene_init(&loaded);
    ok = mt_editor_scene_load(argv[1], &loaded) == MT_SUCCESS;
    if (ok) {
      mt_editor_scene_free(&s.app.scene);
      s.app.scene = loaded;
      s.app.selected = s.app.scene.count > 0 ? 0 : SIZE_MAX;
      s.home_zoom = fminf((float)width / 16.0f, (float)height / 9.0f);
      s.app.camera = (MtCamera2){.zoom = s.home_zoom};
      const uint64_t target =
          s.app.selected < s.app.scene.count
              ? s.app.scene.nodes[s.app.selected].id
              : (s.app.scene.count > 0 ? s.app.scene.nodes[0].id : 1);
      s.app.rules[0] = (MtBehaviorRule){
          .trigger = MT_TRIGGER_TIMER,
          .interval_ns = UINT64_C(250000000),
          .effect = MT_EFFECT_ADD_SCORE,
          .target_node = target,
          .score_delta = 10,
      };
      s.app.rule_count = 1;
      ok = studio_runtime_start_play(&s) &&
           mt_editor_preview_pause(&s.app.preview) == MT_SUCCESS;
    } else {
      mt_editor_scene_free(&loaded);
    }
  }
  if (ok) {
    FILE *fp = fopen(argv[2], "r");
    ok = fp != NULL;
    unsigned long long step_ns = 0;
    int dx = 0, dy = 0;
    while (ok && fscanf(fp, "%llu %d %d", &step_ns, &dx, &dy) == 3)
      ok = studio_sim_step(&s.app, (uint64_t)step_ns, dx, dy);
    if (fp)
      fclose(fp);
  }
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

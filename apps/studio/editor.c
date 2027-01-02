#include "../../src/platform/window.h"
#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
  enum { SHELL_FRAMES = 25, DPI_FRAMES = 4 };
  if (argc == 2 && strcmp(argv[1], "--test-foundation") == 0)
    return studio_foundation_test() ? EXIT_SUCCESS : EXIT_FAILURE;
  if (argc == 2 && strcmp(argv[1], "--test-lighting-gpu") == 0) {
    MtWindow *win = NULL;
    Studio s = {.drag_asset = -1,
                .selected_asset = -1,
                .selected_atlas = -1,
                .field = -1,
                .edit_field = -1,
                .sky = true,
                .fx = studio_default_effects};
    bool ok = studio_edit_init(&s) &&
              mt_window_create((MtWindowConfig){.title = "mathot light test",
                                                .width = 640,
                                                .height = 400},
                               &win) == MT_SUCCESS &&
              mt_renderer_create(win, &s.renderer) == MT_SUCCESS;
    if (ok) {
      s.window = win->handle;
      ok = studio_load(&s) && studio_test_lighting_gpu(&s);
    }
    if (s.renderer) {
      studio_unload(&s);
      mt_renderer_destroy(s.renderer);
    }
    if (win)
      mt_window_destroy(win);
    studio_edit_free(&s);
    studio_runtime_shutdown(&s);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (argc == 4 && strcmp(argv[1], "--pack-pak") == 0)
    return studio_pack_project_pak(argv[2], argv[3]) ? EXIT_SUCCESS
                                                     : EXIT_FAILURE;
  const bool placement = argc >= 2 && strcmp(argv[1], "--test-placement") == 0;
  int scale = 0;
  if (placement) {
    if (argc != 3 || (strcmp(argv[2], "1") != 0 && strcmp(argv[2], "2") != 0))
      return EXIT_FAILURE;
    scale = argv[2][0] - '0';
  }
  const bool inspect_save =
      argc == 2 && strcmp(argv[1], "--test-inspector-save") == 0;
  const bool inspect_reload =
      argc == 2 && strcmp(argv[1], "--test-inspector-reload") == 0;
  const bool inspect = inspect_save || inspect_reload;
  const bool history = argc == 2 && strcmp(argv[1], "--test-history") == 0;
  const bool proj_flow =
      argc == 7 && strcmp(argv[1], "--test-project-flow") == 0;
  const bool proj_reopen =
      argc == 4 && strcmp(argv[1], "--test-project-reopen") == 0;
  const bool guard_reopen =
      argc == 3 && strcmp(argv[1], "--test-guard-reopen") == 0;
  const bool guard_compact =
      argc == 4 && strcmp(argv[1], "--test-guard-compact") == 0;
  const bool guard = guard_reopen || guard_compact ||
                     (argc == 4 && strcmp(argv[1], "--test-guard") == 0);
  const int guard_steps = guard_reopen ? 1 : STUDIO_GUARD_STEPS;
  const bool preview_test = argc == 3 && strcmp(argv[1], "--test-preview") == 0;
  const bool diag_test = argc == 3 && strcmp(argv[1], "--test-diag") == 0;
  const bool anim_save_compact =
      (argc == 2 || argc == 4) &&
      strcmp(argv[1], "--test-anim-save-compact") == 0;
  const bool anim_save =
      anim_save_compact ||
      ((argc == 2 || argc == 4) && strcmp(argv[1], "--test-anim-save") == 0);
  const bool anim_reload =
      argc == 2 && strcmp(argv[1], "--test-anim-reload") == 0;
  const bool anim_test = anim_save || anim_reload;
  const char *anim_before_png = (anim_save && argc == 4) ? argv[2] : NULL;
  const char *anim_after_png = (anim_save && argc == 4) ? argv[3] : NULL;
  const int anim_limit = anim_reload ? 2 : STUDIO_ANIM_SAVE_STEPS;
  const bool sprite_anim_save_compact =
      argc == 7 && strcmp(argv[1], "--test-sprite-anim-save-compact") == 0;
  const bool sprite_anim_save =
      sprite_anim_save_compact ||
      (argc == 7 && strcmp(argv[1], "--test-sprite-anim-save") == 0);
  const bool sprite_anim_reopen =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-reopen") == 0;
  const bool sprite_anim_switch =
      argc == 5 && strcmp(argv[1], "--test-sprite-anim-switch") == 0;
  const bool sprite_anim_missing =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-missing") == 0;
  const bool sprite_anim_empty =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-empty") == 0;
  const bool sprite_anim_format =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-format") == 0;
  const bool sprite_anim_parity =
      argc == 6 && strcmp(argv[1], "--test-sprite-anim-parity") == 0;
  const bool sprite_anim_test = sprite_anim_save || sprite_anim_reopen ||
                                sprite_anim_switch || sprite_anim_missing ||
                                sprite_anim_empty || sprite_anim_format ||
                                sprite_anim_parity;
  const int sprite_anim_mode = sprite_anim_save      ? 0
                               : sprite_anim_reopen  ? 1
                               : sprite_anim_switch  ? 2
                               : sprite_anim_missing ? 3
                               : sprite_anim_empty   ? 4
                               : sprite_anim_format  ? 5
                                                     : 6;
  const int sprite_anim_limit = sprite_anim_save      ? 18
                                : sprite_anim_reopen  ? 2
                                : sprite_anim_switch  ? 3
                                : sprite_anim_missing ? 3
                                : sprite_anim_empty   ? 9
                                                      : 1;
  const bool tiles_save =
      argc == 2 && strcmp(argv[1], "--test-tiles-save") == 0;
  const bool tiles_reload =
      argc == 2 && strcmp(argv[1], "--test-tiles-reload") == 0;
  const bool tiles_test = tiles_save || tiles_reload;
  const bool fx_save_compact =
      argc == 2 && strcmp(argv[1], "--test-fx-save-compact") == 0;
  const bool fx_save =
      fx_save_compact || (argc == 2 && strcmp(argv[1], "--test-fx-save") == 0);
  const bool fx_reload = argc == 2 && strcmp(argv[1], "--test-fx-reload") == 0;
  const bool fx_test = fx_save || fx_reload;
  const int fx_limit = fx_reload ? 4 : 15;
  const bool rules_compact =
      (argc == 3 || argc == 4) && strcmp(argv[1], "--test-rules-compact") == 0;
  const bool rules_test =
      rules_compact ||
      ((argc == 3 || argc == 4) && strcmp(argv[1], "--test-rules") == 0);
  const int rules_limit = 34;
  const bool persist_save =
      argc == 5 && strcmp(argv[1], "--test-persist-save") == 0;
  const bool persist_reload =
      argc == 5 && strcmp(argv[1], "--test-persist-reload") == 0;
  const bool persist_test = persist_save || persist_reload;
  const bool slow = argc > 2 && strcmp(argv[argc - 1], "--slow") == 0;
  const int nocode_args = slow ? argc - 1 : argc;
  const bool nocode_compact =
      nocode_args == 6 && strcmp(argv[1], "--test-nocode-build-compact") == 0;
  const bool nocode_build =
      nocode_compact ||
      (nocode_args == 6 && strcmp(argv[1], "--test-nocode-build") == 0);
  const bool paced =
      nocode_args == 3 && strcmp(argv[1], "--test-nocode-paced") == 0;
  const bool nocode_play =
      paced || (nocode_args == 3 && strcmp(argv[1], "--test-nocode-play") == 0);
  const bool nocode_test = nocode_build || nocode_play;
  NocodeTest nocode = {.play_only = nocode_play,
                       .slow = slow,
                       .paced = paced,
                       .frame_count =
                           paced ? NOCODE_PACED_FRAMES : NOCODE_FRAMES,
                       .first_frame = nocode_play ? 1 : 12,
                       .max_x = -INFINITY};
  const int nocode_steps = nocode.first_frame + nocode.frame_count + 1;
  int recovery_mode = 0;
  bool recovery_compact = false;
  if (argc == 3 && strcmp(argv[1], "--test-recovery-prep") == 0)
    recovery_mode = 1;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-discard") == 0)
    recovery_mode = 2;
  else if (argc == 3 &&
           strcmp(argv[1], "--test-recovery-discard-compact") == 0) {
    recovery_mode = 2;
    recovery_compact = true;
  } else if (argc == 3 && strcmp(argv[1], "--test-recovery-apply") == 0)
    recovery_mode = 3;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-migrate") == 0)
    recovery_mode = 4;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-verify") == 0)
    recovery_mode = 5;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-corrupt") == 0)
    recovery_mode = 6;
  const bool perf_test = argc == 4 && strcmp(argv[1], "--test-perf") == 0;
  const int perf_count = perf_test ? atoi(argv[3]) : 0;
  const bool frame_perf_compact =
      (argc == 4 || argc == 5) &&
      strcmp(argv[1], "--test-frame-perf-compact") == 0;
  const bool frame_perf_test =
      frame_perf_compact ||
      ((argc == 4 || argc == 5) && strcmp(argv[1], "--test-frame-perf") == 0);
  const bool render2d_test =
      argc == 3 && argv[2][0] && strcmp(argv[1], "--test-render2d") == 0;
  const bool map_world_build =
      argc == 3 && argv[2][0] && strcmp(argv[1], "--test-map-world-build") == 0;
  const bool map_world_reopen = argc == 6 && argv[2][0] && argv[3][0] &&
                                argv[4][0] && argv[5][0] &&
                                strcmp(argv[1], "--test-map-world-reopen") == 0;
  const bool map_world_test = map_world_build || map_world_reopen;
  const bool anim_adv_build = argc == 4 && argv[2][0] && argv[3][0] &&
                              strcmp(argv[1], "--test-anim-adv-build") == 0;
  const bool anim_adv_reopen = argc == 5 && argv[2][0] && argv[3][0] &&
                               argv[4][0] &&
                               strcmp(argv[1], "--test-anim-adv-reopen") == 0;
  const bool anim_adv_test = anim_adv_build || anim_adv_reopen;
  const bool audio_adv_build = argc == 4 && argv[2][0] && argv[3][0] &&
                               strcmp(argv[1], "--test-audio-adv-build") == 0;
  const bool audio_adv_reopen = argc == 5 && argv[2][0] && argv[3][0] &&
                                argv[4][0] &&
                                strcmp(argv[1], "--test-audio-adv-reopen") == 0;
  const bool audio_adv_test = audio_adv_build || audio_adv_reopen;
  const bool input_ui_build =
      argc == 3 && argv[2][0] && strcmp(argv[1], "--test-input-ui-build") == 0;
  const bool input_ui_reopen = argc == 4 && argv[2][0] && argv[3][0] &&
                               strcmp(argv[1], "--test-input-ui-reopen") == 0;
  const bool input_ui_test = input_ui_build || input_ui_reopen;
  const bool asset_adv_build = argc == 6 && argv[2][0] && argv[3][0] &&
                               argv[4][0] && argv[5][0] &&
                               strcmp(argv[1], "--test-asset-adv-build") == 0;
  const bool asset_adv_reopen = argc == 6 && argv[2][0] && argv[3][0] &&
                                argv[4][0] && argv[5][0] &&
                                strcmp(argv[1], "--test-asset-adv-reopen") == 0;
  const bool asset_adv_test = asset_adv_build || asset_adv_reopen;
  const bool logic_adv_build = argc == 6 && argv[2][0] && argv[3][0] &&
                               argv[4][0] && argv[5][0] &&
                               strcmp(argv[1], "--test-logic-adv-build") == 0;
  const bool logic_adv_reopen = argc == 4 && argv[2][0] && argv[3][0] &&
                                strcmp(argv[1], "--test-logic-adv-reopen") == 0;
  const bool logic_adv_test = logic_adv_build || logic_adv_reopen;
  const bool frame_perf_build =
      frame_perf_test && strcmp(argv[3], "build") == 0;
  const bool frame_perf_play = frame_perf_test && strcmp(argv[3], "play") == 0;
  const bool frame_perf_edit = frame_perf_test && strcmp(argv[3], "edit") == 0;
  if (frame_perf_test && !frame_perf_build && !frame_perf_play &&
      !frame_perf_edit)
    return EXIT_FAILURE;
  int layout_mode = 0;
  if (argc == 3 && strcmp(argv[1], "--test-layout-save") == 0)
    layout_mode = 1;
  else if (argc == 3 && strcmp(argv[1], "--test-layout-reload") == 0)
    layout_mode = 2;
  else if (argc == 3 && strcmp(argv[1], "--test-layout-corrupt") == 0)
    layout_mode = 3;
  const bool diag_shots = argc == 6 && !strcmp(argv[1], "--test-diag-kb") &&
                          !strcmp(argv[4], "--shots-dir") && argv[5][0];
  const bool keyboard_args =
      (argc == 4 || diag_shots) && argv[2][0] &&
      (!strcmp(argv[3], "normal") || !strcmp(argv[3], "compact"));
  const bool keyboard_reopen =
      keyboard_args && !strcmp(argv[1], "--test-keyboard-reopen");
  const bool controls_test =
      keyboard_args && !strcmp(argv[1], "--test-controls");
  const bool keyboard_test =
      controls_test || keyboard_reopen ||
      (keyboard_args && !strcmp(argv[1], "--test-keyboard"));
  const int keyboard_limit =
      keyboard_reopen || controls_test ? 1 : studio_keyboard_frames();
  const bool diag_kb_reopen =
      keyboard_args && !strcmp(argv[1], "--test-diag-kb-reopen");
  const bool diag_kb_test =
      diag_kb_reopen || (keyboard_args && !strcmp(argv[1], "--test-diag-kb"));
  const int diag_kb_limit = diag_kb_reopen ? 2 : studio_diag_kb_frames();
  const bool cp_build_args =
      argc == 4 && argv[2][0] &&
      (!strcmp(argv[3], "normal") || !strcmp(argv[3], "compact"));
  const bool cp_build =
      cp_build_args && !strcmp(argv[1], "--test-collider-prefab-build");
  const bool cp_reopen = argc == 3 && argv[2][0] &&
                         !strcmp(argv[1], "--test-collider-prefab-reopen");
  const bool cp_play = argc == 4 && argv[2][0] && argv[3][0] &&
                       !strcmp(argv[1], "--test-collider-prefab-play");
  const bool cp_test = cp_build || cp_reopen || cp_play;
  const int cp_mode = cp_build ? 0 : cp_reopen ? 1 : 2;
  const int cp_limit = studio_collider_prefab_frames(cp_mode);
  static const struct {
    const char *name;
    uint32_t w, h;
  } sizes[] = {{"960x660", 960, 660},
               {"1360x824", 1360, 824},
               {"1920x1080", 1920, 1080},
               {"2560x1440", 2560, 1440}};
  size_t dpi = 0;
  if (argc == 3 && !strcmp(argv[1], "--test-dpi")) {
    while (dpi < SDL_arraysize(sizes) && strcmp(argv[2], sizes[dpi].name) != 0)
      ++dpi;
  } else {
    dpi = SDL_arraysize(sizes);
  }
  const bool dpi_test = dpi < SDL_arraysize(sizes);
  const bool a11y_test = argc == 4 && strcmp(argv[1], "--test-a11y") == 0;
  const bool shelf_compact =
      argc == 6 && strcmp(argv[1], "--test-shelf-compact") == 0;
  const bool shelf_test =
      shelf_compact || (argc == 6 && strcmp(argv[1], "--test-shelf") == 0);
  if (a11y_test || shelf_test) {
    if (strcmp(argv[2], "1") != 0 && strcmp(argv[2], "2") != 0)
      return EXIT_FAILURE;
    scale = argv[2][0] - '0';
  }
  const bool multi_save =
      argc == 3 && strcmp(argv[1], "--test-multi-save") == 0;
  const bool multi_reload =
      argc == 3 && strcmp(argv[1], "--test-multi-reload") == 0;
  const bool multi_test = multi_save || multi_reload;
  const bool prefab_build =
      argc == 3 && strcmp(argv[1], "--test-prefab-build") == 0;
  const bool prefab_verify =
      argc == 3 && strcmp(argv[1], "--test-prefab-verify") == 0;
  const bool prefab_test = prefab_build || prefab_verify;
  const bool layers_save =
      argc == 3 && strcmp(argv[1], "--test-layers-save") == 0;
  const bool layers_reload =
      argc == 3 && strcmp(argv[1], "--test-layers-reload") == 0;
  const bool layers_test = layers_save || layers_reload;
  const bool camera_test = argc == 2 && strcmp(argv[1], "--test-camera") == 0;
  const bool rule_dbg_test =
      argc == 2 && strcmp(argv[1], "--test-rule-debug") == 0;
  const bool audio_grp_test =
      argc == 3 && strcmp(argv[1], "--test-audio-groups") == 0;
  const bool i18n_ui_test = argc == 2 && strcmp(argv[1], "--test-i18n-ui") == 0;
  const bool map_perf_test =
      argc == 2 && strcmp(argv[1], "--test-map-perf") == 0;
  const bool export_game_test =
      argc == 4 && strcmp(argv[1], "--test-export-game") == 0;
  const bool tree_search_test =
      argc == 2 && strcmp(argv[1], "--test-tree-search") == 0;
  const bool multi_scene_reopen =
      argc == 3 && strcmp(argv[1], "--test-multi-scene-reopen") == 0;
  const int reopen_steps = SDL_getenv("MATHOT_TEST_SCENE_DELETE") ? 3 : 2;
  const int multi_scene_steps = multi_scene_reopen ? reopen_steps : 20;
  const bool multi_scene_test =
      multi_scene_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-multi-scene") == 0);
  const bool asset_search_test =
      argc == 4 && strcmp(argv[1], "--test-asset-search") == 0;
  const bool duplicate_reopen =
      argc == 3 && strcmp(argv[1], "--test-duplicate-reopen") == 0;
  const bool duplicate_test =
      duplicate_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-duplicate") == 0);
  const bool reorder_reopen =
      argc == 3 && strcmp(argv[1], "--test-reorder-reopen") == 0;
  const bool reorder_test =
      reorder_reopen || (argc == 3 && strcmp(argv[1], "--test-reorder") == 0);
  const bool quick_keys_reopen =
      argc == 3 && strcmp(argv[1], "--test-quick-keys-reopen") == 0;
  const bool quick_keys_test =
      quick_keys_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-quick-keys") == 0);
  const bool rebind_reopen =
      argc == 3 && strcmp(argv[1], "--test-rebind-reopen") == 0;
  const bool rebind_test =
      rebind_reopen || (argc == 4 && strcmp(argv[1], "--test-rebind") == 0);
  const bool multi_ops_reopen =
      argc == 3 && strcmp(argv[1], "--test-multi-ops-reopen") == 0;
  const bool multi_ops_test =
      multi_ops_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-multi-ops") == 0);
  const bool marquee_align_reopen =
      argc == 3 && strcmp(argv[1], "--test-marquee-align-reopen") == 0;
  const bool marquee_align_test =
      marquee_align_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-marquee-align") == 0);
  const bool lock_node_reopen =
      argc == 3 && strcmp(argv[1], "--test-lock-node-reopen") == 0;
  const bool lock_node_test =
      lock_node_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-lock-node") == 0);
  const bool perf_hud_test =
      argc == 2 && strcmp(argv[1], "--test-perf-hud") == 0;
  const bool rule_trace_ui_test =
      argc == 2 && strcmp(argv[1], "--test-rule-trace-ui") == 0;
  const bool prefab_ui_reopen =
      argc == 3 && strcmp(argv[1], "--test-prefab-ui-reopen") == 0;
  const bool prefab_ui_test =
      prefab_ui_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-prefab-ui") == 0);
  const bool overlap_pick_test =
      argc == 2 && strcmp(argv[1], "--test-overlap-pick") == 0;
  const bool grid_step_test =
      argc == 2 && strcmp(argv[1], "--test-grid-step") == 0;
  const bool shell_compact =
      argc == 2 && strcmp(argv[1], "--test-shell-compact") == 0;
  const bool shell_test =
      shell_compact || (argc == 2 && strcmp(argv[1], "--test-shell") == 0);
  const bool theme_shots =
      argc == 4 && strcmp(argv[2], "--shots-dir") == 0 && argv[3][0];
  const bool theme_compact = (argc == 2 || theme_shots) &&
                             strcmp(argv[1], "--test-theme-compact") == 0;
  const bool theme_test =
      theme_compact ||
      ((argc == 2 || theme_shots) && strcmp(argv[1], "--test-theme") == 0);
  const char *theme_shots_dir = (theme_test && theme_shots) ? argv[3] : NULL;
  const bool drawer_compact =
      (argc == 5 || argc == 8) && strcmp(argv[1], "--test-drawer-compact") == 0;
  const bool drawer_test =
      drawer_compact ||
      ((argc == 5 || argc == 8) && strcmp(argv[1], "--test-drawer") == 0);
  const bool panels160_compact =
      (argc == 6 || argc == 7) &&
      strcmp(argv[1], "--test-panels-160-compact") == 0;
  const bool panels160_test =
      panels160_compact ||
      ((argc == 6 || argc == 7) && strcmp(argv[1], "--test-panels-160") == 0);
  const bool ergonomy_reopen =
      argc == 3 && strcmp(argv[1], "--test-ergonomy-reopen") == 0;
  const bool ergonomy_compact = (argc == 3 || argc == 4) &&
                                strcmp(argv[1], "--test-ergonomy-compact") == 0;
  const bool ergonomy_test =
      ergonomy_reopen || ergonomy_compact ||
      ((argc == 3 || argc == 4) && strcmp(argv[1], "--test-ergonomy") == 0);
  const bool gizmo_reopen =
      argc == 3 && strcmp(argv[1], "--test-gizmo-reopen") == 0;
  const bool gizmo_compact =
      (argc == 3 || argc == 4) && strcmp(argv[1], "--test-gizmo-compact") == 0;
  const bool gizmo_test =
      gizmo_reopen || gizmo_compact ||
      ((argc == 3 || argc == 4) && strcmp(argv[1], "--test-gizmo") == 0);
  const bool za_reopen =
      argc == 4 && strcmp(argv[1], "--test-zorder-align-reopen") == 0;
  const bool za_parity =
      argc == 6 && strcmp(argv[1], "--test-zorder-align-parity") == 0;
  const bool za_compact = (argc == 6 || argc == 7) &&
                          strcmp(argv[1], "--test-zorder-align-compact") == 0;
  const bool za_test =
      za_reopen || za_parity || za_compact ||
      ((argc == 6 || argc == 7) && strcmp(argv[1], "--test-zorder-align") == 0);
  const int za_mode = za_reopen ? 1 : (za_parity ? 2 : 0);
  const int za_limit = za_reopen ? 1 : (za_parity ? 4 : 45);
  const bool delivery_build_compact =
      (argc == 8 || argc == 9) &&
      strcmp(argv[1], "--test-delivery-build-compact") == 0;
  const bool delivery_build =
      delivery_build_compact || ((argc == 8 || argc == 9) &&
                                 strcmp(argv[1], "--test-delivery-build") == 0);
  const bool delivery_reopen =
      argc == 4 && strcmp(argv[1], "--test-delivery-reopen") == 0;
  const bool delivery_parity =
      argc == 4 && strcmp(argv[1], "--test-delivery-parity") == 0;
  const bool delivery_missing =
      argc == 4 && strcmp(argv[1], "--test-delivery-missing") == 0;
  const bool delivery_save_fail =
      argc == 3 && strcmp(argv[1], "--test-delivery-save-fail") == 0;
  const bool delivery_test = delivery_build || delivery_reopen ||
                             delivery_parity || delivery_missing ||
                             delivery_save_fail;
  const int delivery_mode = delivery_build     ? 0
                            : delivery_reopen  ? 1
                            : delivery_parity  ? 2
                            : delivery_missing ? 3
                                               : 4;
  const int delivery_limit = delivery_build     ? 32
                             : delivery_reopen  ? 9
                             : delivery_parity  ? 1
                             : delivery_missing ? 2
                                                : 3;
  const bool parity = argc == 5 && strcmp(argv[1], "--parity-preview") == 0;
  StudioStartupCli cli = {0};
  studio_parse_startup_cli(argc, argv, &cli);
  const bool map_reopen = argc == 4 && argv[2][0] && argv[3][0] &&
                          !strcmp(argv[1], "--test-map-reopen");
  const bool map_import_test =
      map_reopen ||
      (argc == 4 && argv[2][0] && !strcmp(argv[1], "--test-map-import") &&
       (!strcmp(argv[3], "normal") || !strcmp(argv[3], "compact")));
  const bool script_palette_test =
      argc == 4 && argv[2][0] &&
      strcmp(argv[1], "--test-script-palette") == 0 &&
      (!strcmp(argv[3], "normal") || !strcmp(argv[3], "compact"));
  const bool script_palette_compact =
      script_palette_test && !strcmp(argv[3], "compact");
  const bool hub_test =
      argc == 4 && argv[2][0] && strcmp(argv[1], "--test-hub") == 0 &&
      (!strcmp(argv[3], "normal") || !strcmp(argv[3], "compact"));
  const bool hub_compact = hub_test && !strcmp(argv[3], "compact");
  const bool hub_open_test =
      argc == 4 && argv[2][0] && strcmp(argv[1], "--test-hub-open") == 0 &&
      (!strcmp(argv[3], "ok") || !strcmp(argv[3], "fallback"));
  const bool hub_open_expect_ok = hub_open_test && !strcmp(argv[3], "ok");
  const bool new_proj_cli = cli.new_proj_cli;
  const bool open_proj_cli = cli.open_proj_cli;
  const bool media = argc == 4 && strcmp(argv[1], "--test-media") == 0;
  const bool test = media || (argc == 2 && strcmp(argv[1], "--test") == 0);
  const bool test_mode =
      placement || inspect || history || proj_flow || proj_reopen || guard ||
      preview_test || diag_test || anim_test || sprite_anim_test ||
      tiles_test || fx_test || rules_test || persist_test || nocode_test ||
      recovery_mode || perf_test || layout_mode || dpi_test || a11y_test ||
      shelf_test || keyboard_test || diag_kb_test || cp_test || multi_test ||
      prefab_test || layers_test || camera_test || rule_dbg_test ||
      audio_grp_test || i18n_ui_test || map_perf_test || export_game_test ||
      tree_search_test || multi_scene_test || asset_search_test ||
      duplicate_test || reorder_test || quick_keys_test || rebind_test ||
      multi_ops_test || marquee_align_test || lock_node_test || perf_hud_test ||
      rule_trace_ui_test || prefab_ui_test || overlap_pick_test ||
      grid_step_test || shell_test || theme_test || drawer_test ||
      panels160_test || ergonomy_test || gizmo_test || za_test ||
      delivery_test || frame_perf_test || render2d_test || map_world_test ||
      anim_adv_test || audio_adv_test || input_ui_test || asset_adv_test ||
      logic_adv_test || hub_test || hub_open_test || script_palette_test ||
      map_import_test || test;
  if (argc > 1 && strncmp(argv[1], "--test", 6) == 0 && !test_mode &&
      !open_proj_cli) {
    fprintf(stderr, "Invalid editor test or arguments: %s\n", argv[1]);
    return EXIT_FAILURE;
  }
  const bool compact =
      (keyboard_test && !strcmp(argv[3], "compact")) || hub_compact ||
      (map_import_test && !map_reopen && !strcmp(argv[3], "compact")) ||
      script_palette_compact || (diag_kb_test && !strcmp(argv[3], "compact")) ||
      (cp_build && !strcmp(argv[3], "compact")) || nocode_compact ||
      guard_compact || shelf_compact || recovery_compact || fx_save_compact ||
      anim_save_compact || sprite_anim_save_compact || rules_compact ||
      shell_compact || theme_compact || drawer_compact || panels160_compact ||
      ergonomy_compact || gizmo_compact || za_compact ||
      delivery_build_compact || frame_perf_compact || cli.compact ||
      layout_mode == 2 || layout_mode == 3;
  const uint32_t width = dpi_test ? sizes[dpi].w : compact ? 960 : 1360;
  const uint32_t height = dpi_test ? sizes[dpi].h : compact ? 660 : 824;
  MtWindow *window = NULL;
  const bool interactive = cli.interactive;
  const bool legacy_sample_boot =
      (test_mode && !hub_test && !hub_open_test) || parity;
  Studio s = {.drag_asset = -1,
              .hide_bottom = interactive || shell_test,
              .hub_open = cli.hub_open || hub_test,
              .script_open = cli.script_cli,
              .selected_asset = -1,
              .selected_atlas = -1,
              .field = -1,
              .edit_field = -1,
              .sky = legacy_sample_boot,
              .show_camera_bounds = true,
              .gizmo_mode = STUDIO_GIZMO_MOVE,
              .fx = studio_default_effects,
              .expected_density = scale};
  bool ok = mt_editor_app_init_empty(&s.app, width, height) == MT_SUCCESS &&
            mt_particles2_create((MtParticleConfig){.capacity = 64, .seed = 42},
                                 &s.particles) == MT_SUCCESS &&
            mt_window_create_internal(
                (MtWindowConfig){.title = "mathot   ·   2D Editor",
                                 .width = (int)width,
                                 .height = (int)height},
                placement || a11y_test || shelf_test, &window) == MT_SUCCESS &&
            mt_renderer_create(window, &s.renderer) == MT_SUCCESS;
  if (ok) {
    editor_register_dialog_event();
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    if (count == 1)
      s.window = windows[0];
    SDL_free((void *)windows);
    ok = s.window && SDL_SetWindowMinimumSize(s.window, 960, 660) &&
         mt_editor_app_layout(s.app.width, s.app.height, &s.layout) ==
             MT_SUCCESS;
    if (ok) {
      editor_init_cursors(&s);
      studio_apply_layout(&s);
      if (legacy_sample_boot) {
        ok = studio_edit_init(&s) && studio_load(&s) &&
             editor_load_sample_scene(&s);
      } else {
        ok = studio_edit_init(&s) && studio_load_ui(&s) &&
             editor_empty_scene(&s);
      }
      if (ok) {
        studio_hub_init(&s);
        studio_script_init(&s);
        studio_palette_init(&s);
      }
    }
    if (ok && nocode_build)
      ok = studio_new_project(&s, argv[2], "Kodsuz Örnek");
    else if (ok && new_proj_cli) {
      if (!studio_new_project(&s, cli.project_path, cli.project_name)) {
        s.hub_open = true;
        s.edit->hub_status_error = true;
        studio_status(&s, "Could not create project. Returned to Project Hub.");
      }
    }
    if (ok && (open_proj_cli || hub_open_test)) {
      const char *target = hub_open_test ? argv[2] : cli.project_path;
      if (!studio_open_project(&s, target)) {
        s.hub_open = true;
        s.edit->hub_status_error = true;
        studio_status(&s, "Could not open project. Returned to Project Hub.");
      }
    } else if (ok &&
               (nocode_play || guard_reopen || export_game_test ||
                multi_scene_reopen || duplicate_reopen || reorder_reopen ||
                quick_keys_reopen || rebind_reopen || multi_ops_reopen ||
                marquee_align_reopen || prefab_ui_reopen || lock_node_reopen ||
                ergonomy_reopen || gizmo_reopen || za_reopen ||
                delivery_reopen || delivery_parity || delivery_missing ||
                delivery_save_fail || keyboard_reopen || diag_kb_reopen ||
                cp_reopen || cp_play || frame_perf_edit || frame_perf_play ||
                map_world_reopen || map_reopen || anim_adv_reopen ||
                audio_adv_reopen || input_ui_reopen || asset_adv_reopen ||
                logic_adv_reopen))
      ok = studio_open_project(&s, argc == 2 ? argv[1] : argv[2]);
    if (ok && proj_reopen)
      ok = studio_open_project(&s, argv[2]);
    if (ok && parity)
      ok = editor_run_parity_input(&s, argv[2], argv[3], argv[4]);
  }
  uint64_t last = mt_time_ns();
  int frames = 0;
  bool running = true;
  const int inspect_limit = inspect_reload ? 3 : 18;
  while (ok && running && !s.quit_now) {
    studio_input_map_begin_frame(&s.input_map);
    SDL_Event ev;
    while (SDL_PollEvent(&ev) && running && !s.quit_now) {
      if (parity) {
        if (ev.type == SDL_EVENT_QUIT ||
            ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
          running = false;
      } else {
        running = editor_event(&s, ev);
      }
    }
    if (!running || s.quit_now)
      break;
    uint64_t now = mt_time_ns();
    editor_map_poll(&s, now / UINT64_C(1000000));
    uint64_t elapsed_ns = now > last ? now - last : 0;
    float dt = fminf(.05f, fmaxf(.001f, (float)elapsed_ns * 1e-9f));
    const float frame_ms = (float)elapsed_ns * 1e-6f;
    s.perf_frame_ms = s.perf_frame_ms > 0.0f
                          ? (s.perf_frame_ms * 0.85f + frame_ms * 0.15f)
                          : frame_ms;
    studio_debug_record_frame(
        &s.live_debugger, frame_ms,
        s.renderer ? mt_renderer_stats(s.renderer).draw_calls : 0U,
        studio_estimate_memory_kb(&s));
    last = now;
    if (test) {
      if (frames == 1)
        ok = media ? editor_check_media(&s, argv + 2) : editor_exercise(&s);
      if (frames == 2 || frames == 4)
        editor_command(&s, MT_ECMD_TOGGLE_PLAY);
    }
    if (ok && s.app.playing && s.app.preview.mode == MT_PREVIEW_PLAYING) {
      if (nocode_test)
        elapsed_ns =
            paced ? studio_test_frame_duration(frames - nocode.first_frame)
                  : STUDIO_TICK_NS;
      ok = editor_preview_input(&s, elapsed_ns, nocode_test);
    }
    if (ok && !s.app.playing &&
        (s.particle_edit_preview || s.particle_bank.active_count > 0)) {
      if (s.particle_edit_preview) {
        for (int ei = 0; ei < s.particle_bank.emitter_count; ++ei) {
          StudioParticleEmitter *em = &s.particle_bank.emitters[ei];
          if (em->node_id == 0)
            continue;
          for (size_t ni = 0; ni < s.app.scene.count; ++ni) {
            if ((uint32_t)s.app.scene.nodes[ni].id == em->node_id) {
              em->pos = s.app.scene.nodes[ni].transform.translation;
              break;
            }
          }
        }
      }
      if (s.particle_edit_preview || s.particle_bank.active_count > 0)
        studio_particles_step(&s.particle_bank, dt);
    }
    if (ok && !s.app.playing && s.anim_playing) {
      if (s.anim_preview_node_id != 0) {
        const StudioAnimClip *clip =
            studio_anim_bank_find_const(&s.anim_bank, s.anim_preview_node_id);
        if (clip && clip->count > 0) {
          const MtAnimClip mc = {.frames = clip->frames,
                                 .frame_count = clip->count,
                                 .mode = clip->mode};
          (void)mt_anim_step(mc, &s.anim_state, (uint64_t)((double)dt * 1e9));
        } else {
          s.anim_playing = false;
        }
      } else if (s.timeline.count > 0) {
        MtAnimClip clip = {0};
        if (mt_editor_timeline_clip(&s.timeline, &clip) == MT_SUCCESS)
          mt_anim_step(clip, &s.anim_state, (uint64_t)((double)dt * 1e9));
      }
    }
    if (ok && !s.app.playing && s.tl_playing) {
      const MtEditorNode *sel = s.app.selected < s.app.scene.count
                                    ? &s.app.scene.nodes[s.app.selected]
                                    : NULL;
      const StudioNodeTimeline *sel_nt =
          sel ? studio_timeline_bank_find_const(&s.timeline_bank, sel->id)
              : NULL;
      const uint32_t dur_ms =
          sel_nt ? SDL_max(100U, sel_nt->duration_ms) : 2000U;
      const bool loop = sel_nt ? sel_nt->loop : true;
      s.tl_preview_rem_ns += (uint64_t)((double)dt * 1e9);
      const uint32_t step_ms =
          (uint32_t)(s.tl_preview_rem_ns / UINT64_C(1000000));
      s.tl_preview_rem_ns %= UINT64_C(1000000);
      if (step_ms > 0) {
        const uint64_t next_ms = (uint64_t)s.tl_playhead_ms + step_ms;
        if (loop) {
          s.tl_playhead_ms = (uint32_t)(next_ms % dur_ms);
        } else if (next_ms >= dur_ms) {
          s.tl_playhead_ms = dur_ms;
          s.tl_playing = false;
        } else {
          s.tl_playhead_ms = (uint32_t)next_ms;
        }
        for (int i = 0; i < s.timeline_bank.count; ++i) {
          const StudioNodeTimeline *nt = &s.timeline_bank.items[i];
          const uint32_t ndur = SDL_max(100U, nt->duration_ms);
          const uint32_t t_ms =
              nt->loop ? (s.tl_playhead_ms % ndur)
                       : (s.tl_playhead_ms > ndur ? ndur : s.tl_playhead_ms);
          for (size_t k = 0; k < s.app.scene.count; ++k) {
            if (s.app.scene.nodes[k].id == nt->node_id) {
              studio_timeline_apply_node(nt, t_ms, &s.app.scene.nodes[k]);
              break;
            }
          }
        }
      }
    }
    if (ok && !mt_window_minimized(window)) {
      const MtColor clear_bg =
          s.app.playing
              ? (MtColor){.009f, .012f, .018f, 1.0f}
              : studio_theme_color(studio_theme_current()->background, 1.0f);
      ok = studio_draw(&s) &&
           mt_renderer_present(s.renderer, clear_bg) == MT_SUCCESS;
    }
    if (placement && ok) {
      ok = studio_check_placement(&s, frames);
      if (!ok)
        SDL_SetError("Yerleştirme adımı %d başarısız (beklenen yoğunluk %d)",
                     frames, scale);
      if (++frames == 9)
        break;
    }
    if (inspect && ok) {
      ok = studio_check_inspector(&s, frames, inspect_reload);
      if (!ok)
        SDL_SetError("Panel adımı %d başarısız (%s)", frames,
                     inspect_reload ? "yeniden açma" : "kayıt");
      if (++frames == inspect_limit)
        break;
    }
    if (history && ok) {
      ok = studio_check_history(&s, frames);
      if (!ok)
        SDL_SetError("Geçmiş adımı %d başarısız", frames);
      if (++frames == 20)
        break;
    }
    if (proj_flow && ok) {
      ok = studio_check_project_flow(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Proje akışı adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (proj_reopen && ok) {
      ok = studio_check_project_reopen(&s, frames, argv[3]);
      if (!ok)
        SDL_SetError("Taşınan proje açma adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (guard && ok) {
      ok = guard_reopen ? studio_check_guard_reopen(&s)
                        : studio_check_guard(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Koruma adımı %d başarısız", frames);
      if (++frames == guard_steps)
        break;
    }
    if (preview_test && ok) {
      ok = studio_check_preview(&s, frames, argv[2]);
      if (!ok)
        SDL_SetError("Önizleme adımı %d başarısız", frames);
      if (++frames == 141)
        break;
    }
    if (diag_test && ok) {
      ok = studio_check_diag(&s, frames, argv[2]);
      if (!ok)
        SDL_SetError("Tanı adımı %d başarısız", frames);
      if (++frames == 8)
        break;
    }
    if (anim_test && ok) {
      ok = studio_check_anim(&s, frames, anim_reload, anim_before_png,
                             anim_after_png);
      if (!ok)
        SDL_SetError("Animasyon adımı %d başarısız (%s)", frames,
                     anim_reload         ? "yeniden açma"
                     : anim_save_compact ? "kompakt"
                                         : "normal");
      if (++frames == anim_limit)
        break;
    }
    if (sprite_anim_test && ok) {
      ok = studio_check_sprite_anim(&s, frames, sprite_anim_mode, argv);
      if (!ok)
        SDL_SetError("Sprite animasyon adımı %d başarısız (mode=%d)", frames,
                     sprite_anim_mode);
      if (++frames == sprite_anim_limit)
        break;
    }
    if (tiles_test && ok) {
      const int tile_limit = tiles_reload ? 3 : 12;
      ok = studio_check_tiles(&s, frames, tiles_reload);
      if (!ok)
        SDL_SetError("Harita adımı %d başarısız", frames);
      if (++frames == tile_limit)
        break;
    }
    if (fx_test && ok) {
      ok = studio_check_fx(&s, frames, fx_reload);
      if (!ok)
        SDL_SetError("Efekt adımı %d başarısız", frames);
      if (++frames == fx_limit)
        break;
    }
    if (rules_test && ok) {
      ok = studio_check_rules(&s, frames, argv[2], rules_compact,
                              argc > 3 ? argv[3] : NULL);
      if (!ok)
        SDL_SetError("Kural adımı %d başarısız (compact=%d)", frames,
                     rules_compact ? 1 : 0);
      if (++frames == rules_limit)
        break;
    }
    if (persist_test && ok) {
      const int plim = persist_reload ? 4 : 5;
      ok = studio_check_persist(&s, frames, argv + 2, persist_reload);
      if (!ok)
        SDL_SetError("Kalıcılık adımı %d başarısız", frames);
      if (++frames == plim)
        break;
    }
    if (nocode_test && ok) {
      ok = studio_check_nocode(&s, frames, argv + 2, &nocode);
      if (!ok)
        SDL_SetError("Kodsuz örnek adımı %d başarısız", frames);
      if (++frames == nocode_steps)
        break;
    }
    if (recovery_mode > 0 && ok) {
      const int rlim = recovery_mode == 3   ? 6
                       : recovery_mode == 2 ? 5
                       : recovery_mode == 6 ? 4
                                            : 3;
      ok = studio_check_recovery(&s, frames, argv + 2, recovery_mode);
      if (!ok)
        SDL_SetError("Kurtarma adımı %d başarısız", frames);
      if (++frames == rlim)
        break;
    }
    if (perf_test && ok) {
      ok = studio_check_perf(&s, frames, argv[2], perf_count);
      if (!ok)
        SDL_SetError("Performans adımı %d başarısız", frames);
      if (++frames == 4)
        break;
    }
    if (frame_perf_test && ok) {
      if (frame_perf_build)
        ok = studio_build_frame_perf_fixture(&s, argv[2]);
      else
        ok = studio_run_frame_perf(&s, studio_draw, frame_perf_play,
                                   argc == 5 ? argv[4] : NULL);
      if (!ok)
        SDL_SetError("Kare ölçüm adımı başarısız");
      ++frames;
      break;
    }
    if (render2d_test && ok) {
      ok = studio_check_render2d(&s, argv[2]);
      if (!ok)
        SDL_SetError("2D çizim testi başarısız");
      ++frames;
      break;
    }
    if (map_import_test && ok) {
      ok = studio_check_map_import(&s, map_reopen,
                                   map_reopen ? argv[3] : argv[2]);
      if (!ok)
        SDL_SetError("Map import check failed.");
      ++frames;
      break;
    }
    if (map_world_test && ok) {
      ok = studio_check_map_world(&s, map_world_reopen, argv + 2);
      if (!ok)
        SDL_SetError("Harita ve dünya testi başarısız");
      ++frames;
      break;
    }
    if (anim_adv_test && ok) {
      ok = studio_check_anim_adv(&s, anim_adv_reopen, argv + 2);
      if (!ok)
        SDL_SetError("İleri animasyon testi başarısız");
      ++frames;
      break;
    }
    if (audio_adv_test && ok) {
      ok = studio_check_audio_adv(&s, audio_adv_reopen, argv + 2);
      if (!ok)
        SDL_SetError("İleri ses testi başarısız");
      ++frames;
      break;
    }
    if (input_ui_test && ok) {
      ok = studio_check_input_ui_adv(&s, input_ui_reopen, argv + 2);
      if (!ok)
        SDL_SetError("İleri girdi ve oyun UI testi başarısız");
      ++frames;
      break;
    }
    if (asset_adv_test && ok) {
      ok = studio_check_asset_adv(&s, asset_adv_reopen, argv + 2);
      if (!ok)
        SDL_SetError("İleri varlık yönetimi testi başarısız");
      ++frames;
      break;
    }
    if (logic_adv_test && ok) {
      ok = studio_check_logic_adv(&s, logic_adv_reopen, argv + 2);
      if (!ok)
        SDL_SetError("İleri oyun mantığı testi başarısız");
      ++frames;
      break;
    }
    if (layout_mode > 0 && ok) {
      ok = studio_check_layout(&s, frames, argv[2], layout_mode);
      if (!ok)
        SDL_SetError("Düzen adımı %d başarısız", frames);
      if (++frames == 4)
        break;
    }
    if (keyboard_test && ok) {
      ok = controls_test
               ? studio_check_controls(&s, argv[2])
               : studio_check_keyboard(&s, frames, argv[2], keyboard_reopen);
      if (!ok)
        SDL_SetError("Klavye adımı %d başarısız", frames);
      if (++frames == keyboard_limit)
        break;
    }
    if (hub_test && ok) {
      ok = studio_check_hub(&s, frames, argv[2], hub_compact);
      if (!ok)
        SDL_SetError("Project Hub adımı %d başarısız", frames);
      if (++frames == STUDIO_HUB_TEST_STEPS)
        break;
    }
    if (hub_open_test && ok) {
      ok = studio_check_hub_open(&s, hub_open_expect_ok, argv[2]);
      if (!ok)
        SDL_SetError("Project Hub doğrudan açılış kontrolü başarısız");
      if (++frames == 1)
        break;
    }
    if (script_palette_test && ok) {
      ok = studio_check_script_palette(&s, frames, argv[2],
                                       script_palette_compact);
      if (!ok)
        SDL_SetError("Script/Palette adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (diag_kb_test && ok) {
      ok = studio_check_diag_kb(&s, frames, argv[2], diag_kb_reopen,
                                diag_shots ? argv[5] : NULL);
      if (!ok)
        SDL_SetError("Tanı klavye adımı %d başarısız", frames);
      if (++frames == diag_kb_limit)
        break;
    }
    if (cp_test && ok) {
      ok = studio_check_collider_prefab(&s, frames, argv[2], cp_mode,
                                        cp_play ? argv[3] : NULL);
      if (!ok)
        SDL_SetError("Çarpışma/prefab adımı %d başarısız", frames);
      if (++frames == cp_limit)
        break;
    }
    if (dpi_test && ok) {
      ok = s.app.width == width && s.app.height == height &&
           studio_check_dpi(&s, frames);
      if (!ok)
        SDL_SetError("DPI check failed at %ux%u step %d", width, height,
                     frames);
      if (++frames == DPI_FRAMES)
        break;
    }
    if (a11y_test && ok) {
      ok = studio_check_a11y(&s, frames, argv[3], scale);
      if (!ok)
        SDL_SetError("Erişilebilirlik adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (shelf_test && ok) {
      ok = studio_check_shelf(&s, frames, scale, argv + 3);
      if (!ok)
        SDL_SetError("Varlık rafı adımı %d başarısız", frames);
      if (++frames == 5)
        break;
    }
    if (multi_test && ok) {
      const int mlim = multi_reload ? 3 : 8;
      ok = studio_check_multi(&s, frames, argv[2], multi_reload);
      if (!ok)
        SDL_SetError("Çoklu seçim adımı %d başarısız", frames);
      if (++frames == mlim)
        break;
    }
    if (prefab_test && ok) {
      const int pflim = prefab_verify ? 3 : 5;
      ok = studio_check_prefab(&s, frames, argv[2], prefab_verify);
      if (!ok)
        SDL_SetError("Prefab adımı %d başarısız", frames);
      if (++frames == pflim)
        break;
    }
    if (layers_test && ok) {
      ok = studio_check_layers(&s, frames, argv[2], layers_reload);
      if (!ok)
        SDL_SetError("Katman adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (camera_test && ok) {
      ok = studio_check_camera(&s, frames);
      if (!ok)
        SDL_SetError("Kamera adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (rule_dbg_test && ok) {
      ok = studio_check_rule_debug(&s, frames);
      if (!ok)
        SDL_SetError("Kural izleme adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (audio_grp_test && ok) {
      ok = studio_check_audio_groups(&s, frames, argv[2]);
      if (!ok)
        SDL_SetError("Ses grubu adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (i18n_ui_test && ok) {
      ok = studio_check_i18n_ui(&s, frames);
      if (!ok)
        SDL_SetError("Dil/arayüz adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (map_perf_test && ok) {
      ok = studio_check_map_perf(&s, frames);
      if (!ok)
        SDL_SetError("Harita ölçüm adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (export_game_test && ok) {
      ok = studio_check_export_game(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Oyun paketleme adımı %d başarısız", frames);
      if (++frames == 5)
        break;
    }
    if (tree_search_test && ok) {
      ok = studio_check_tree_search(&s, frames);
      if (!ok)
        SDL_SetError("Ağaç arama adımı %d başarısız", frames);
      if (++frames == 6)
        break;
    }
    if (multi_scene_test && ok) {
      ok = studio_check_multi_scene(&s, frames, argv + 2, multi_scene_reopen);
      if (!ok)
        SDL_SetError("Çoklu sahne adımı %d başarısız", frames);
      if (++frames == multi_scene_steps)
        break;
    }
    if (asset_search_test && ok) {
      ok = studio_check_asset_search(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Varlık arama adımı %d başarısız", frames);
      if (++frames == 4)
        break;
    }
    if (duplicate_test && ok) {
      const int lim = duplicate_reopen ? 1 : 6;
      ok = studio_check_duplicate(&s, frames, argv + 2, duplicate_reopen);
      if (!ok)
        SDL_SetError("Çoğaltma adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (reorder_test && ok) {
      const int lim = reorder_reopen ? 1 : 6;
      ok = studio_check_reorder(&s, frames, argv + 2, reorder_reopen);
      if (!ok)
        SDL_SetError("Sıralama adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (quick_keys_test && ok) {
      const int lim = quick_keys_reopen ? 4 : 11;
      ok = studio_check_quick_keys(&s, frames, argv + 2, quick_keys_reopen);
      if (!ok)
        SDL_SetError("Kısayol adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (rebind_test && ok) {
      const int lim = rebind_reopen ? 1 : 7;
      ok = studio_check_rebind(&s, frames, argv + 2, rebind_reopen);
      if (!ok)
        SDL_SetError("Yeniden bağlama adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (multi_ops_test && ok) {
      const int lim = multi_ops_reopen ? 1 : 16;
      ok = studio_check_multi_ops(&s, frames, argv + 2, multi_ops_reopen);
      if (!ok)
        SDL_SetError("Çoklu işlem adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (marquee_align_test && ok) {
      const int lim = marquee_align_reopen ? 1 : 18;
      ok = studio_check_marquee_align(&s, frames, argv + 2,
                                      marquee_align_reopen);
      if (!ok)
        SDL_SetError("Kutu/hizalama adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (lock_node_test && ok) {
      const int lim = lock_node_reopen ? 2 : 12;
      ok = studio_check_lock_node(&s, frames, argv + 2, lock_node_reopen);
      if (!ok)
        SDL_SetError("Kilitleme adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (perf_hud_test && ok) {
      ok = studio_check_perf_hud(&s, frames);
      if (!ok)
        SDL_SetError("Performans HUD adımı %d başarısız", frames);
      if (++frames == 6)
        break;
    }
    if (rule_trace_ui_test && ok) {
      ok = studio_check_rule_trace_ui(&s, frames);
      if (!ok)
        SDL_SetError("Kural izleyici adımı %d başarısız", frames);
      if (++frames == 8)
        break;
    }
    if (prefab_ui_test && ok) {
      const int lim = prefab_ui_reopen ? 14 : 15;
      ok = studio_check_prefab_ui(&s, frames, argv + 2, prefab_ui_reopen);
      if (!ok)
        SDL_SetError("Prefab arayüz adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (overlap_pick_test && ok) {
      ok = studio_check_overlap_pick(&s, frames);
      if (!ok)
        SDL_SetError("Üst üste seçim adımı %d başarısız", frames);
      if (++frames == 10)
        break;
    }
    if (grid_step_test && ok) {
      ok = studio_check_grid_step(&s, frames);
      if (!ok)
        SDL_SetError("Izgara adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (shell_test && ok) {
      ok = studio_check_shell(&s, frames, shell_compact);
      if (!ok)
        SDL_SetError("Kabuk adımı %d başarısız (%s)", frames,
                     shell_compact ? "kompakt" : "normal");
      if (++frames == SHELL_FRAMES)
        break;
    }
    if (theme_test && ok) {
      ok = studio_check_theme(&s, frames, theme_compact, theme_shots_dir);
      if (!ok)
        SDL_SetError("Tema adımı %d başarısız (%s)", frames,
                     theme_compact ? "kompakt" : "normal");
      if (++frames == 23)
        break;
    }
    if (drawer_test && ok) {
      char *dargs[6] = {argv[2],
                        argv[3],
                        argv[4],
                        argc == 8 ? argv[5] : NULL,
                        argc == 8 ? argv[6] : NULL,
                        argc == 8 ? argv[7] : NULL};
      ok = studio_check_drawer(&s, frames, drawer_compact, dargs);
      if (!ok)
        SDL_SetError("Content Drawer adımı %d başarısız (%s)", frames,
                     drawer_compact ? "kompakt" : "normal");
      if (++frames == 15)
        break;
    }
    if (panels160_test && ok) {
      char *pargs[5] = {argv[2], argv[3], argv[4], argv[5],
                        argc == 7 ? argv[6] : NULL};
      ok = studio_check_panels_160(&s, frames, panels160_compact, pargs);
      if (!ok)
        SDL_SetError("Panels 160 adımı %d başarısız (%s)", frames,
                     panels160_compact ? "kompakt" : "normal");
      if (++frames == 15)
        break;
    }
    if (ergonomy_test && ok) {
      char *eargs[2] = {argv[2], argc == 4 ? argv[3] : NULL};
      const int lim = ergonomy_reopen ? 1 : 38;
      ok = studio_check_ergonomy(&s, frames, ergonomy_compact, eargs,
                                 ergonomy_reopen);
      if (!ok)
        SDL_SetError("Ergonomi adımı %d başarısız (%s)", frames,
                     ergonomy_reopen    ? "yeniden aç"
                     : ergonomy_compact ? "kompakt"
                                        : "normal");
      if (++frames == lim)
        break;
    }
    if (gizmo_test && ok) {
      char *gargs[2] = {argv[2], argc == 4 ? argv[3] : NULL};
      const int lim = gizmo_reopen ? 1 : 39;
      ok = studio_check_gizmo(&s, frames, gizmo_compact, gargs, gizmo_reopen);
      if (!ok)
        SDL_SetError("Gizmo adımı %d başarısız (%s)", frames,
                     gizmo_reopen    ? "yeniden aç"
                     : gizmo_compact ? "kompakt"
                                     : "normal");
      if (++frames == lim)
        break;
    }
    if (za_test && ok) {
      char *zargs[5] = {argc > 2 ? argv[2] : NULL, argc > 3 ? argv[3] : NULL,
                        argc > 4 ? argv[4] : NULL, argc > 5 ? argv[5] : NULL,
                        argc > 6 ? argv[6] : NULL};
      ok = studio_check_zorder_align(&s, frames, za_compact, za_mode, zargs);
      if (!ok)
        SDL_SetError("ZOrder/Align adımı %d başarısız (mode=%d compact=%d)",
                     frames, za_mode, za_compact ? 1 : 0);
      if (++frames == za_limit)
        break;
    }
    if (delivery_test && ok) {
      char *dargs[7] = {argc > 2 ? argv[2] : NULL, argc > 3 ? argv[3] : NULL,
                        argc > 4 ? argv[4] : NULL, argc > 5 ? argv[5] : NULL,
                        argc > 6 ? argv[6] : NULL, argc > 7 ? argv[7] : NULL,
                        argc > 8 ? argv[8] : NULL};
      ok = studio_check_delivery(&s, frames, delivery_mode,
                                 delivery_build_compact, dargs);
      if (!ok)
        SDL_SetError("Teslim adımı %d başarısız (mode=%d compact=%d)", frames,
                     delivery_mode, delivery_build_compact ? 1 : 0);
      if (++frames == delivery_limit)
        break;
    }
    if (parity && ok) {
      if (frames == 2) {
        const MtRect v = s.layout.viewport;
        printf("PARITY_READY %d %d %d %d\n", (int)v.x, (int)v.y, (int)v.width,
               (int)v.height);
        fflush(stdout);
      }
      if (++frames >= 180)
        break;
    }
    if (test && ++frames >= 5)
      break;
    SDL_Delay(16);
  }
  if (ok && guard && frames < guard_steps)
    SDL_SetError("Koruma testi %d. adım beklenirken kapandı.", frames);
  if ((placement && frames < 9) || (inspect && frames < inspect_limit) ||
      (history && frames < 20) || (proj_flow && frames < 9) ||
      (proj_reopen && frames < 3) || (guard && frames < guard_steps) ||
      (preview_test && frames < 141) || (diag_test && frames < 8) ||
      (anim_test && frames < anim_limit) ||
      (sprite_anim_test && frames < sprite_anim_limit) ||
      (tiles_test && frames < (tiles_reload ? 3 : 12)) ||
      (fx_test && frames < fx_limit) || (rules_test && frames < rules_limit) ||
      (persist_test && frames < (persist_reload ? 4 : 5)) ||
      (nocode_test && frames < nocode_steps) ||
      (recovery_mode > 0 && frames < 3) || (perf_test && frames < 4) ||
      (layout_mode > 0 && frames < 4) || (dpi_test && frames < DPI_FRAMES) ||
      (a11y_test && frames < 9) || (shelf_test && frames < 5) ||
      (keyboard_test && frames < keyboard_limit) ||
      (hub_test && frames < STUDIO_HUB_TEST_STEPS) ||
      (hub_open_test && frames < 1) || (script_palette_test && frames < 9) ||
      (diag_kb_test && frames < diag_kb_limit) ||
      (cp_test && frames < cp_limit) ||
      (multi_test && frames < (multi_reload ? 3 : 8)) ||
      (prefab_test && frames < (prefab_verify ? 3 : 5)) ||
      (layers_test && frames < 3) || (camera_test && frames < 3) ||
      (rule_dbg_test && frames < 3) || (audio_grp_test && frames < 3) ||
      (i18n_ui_test && frames < 3) || (map_perf_test && frames < 3) ||
      (export_game_test && frames < 5) || (tree_search_test && frames < 6) ||
      (multi_scene_test && frames < multi_scene_steps) ||
      (asset_search_test && frames < 4) ||
      (duplicate_test && frames < (duplicate_reopen ? 1 : 6)) ||
      (reorder_test && frames < (reorder_reopen ? 1 : 6)) ||
      (quick_keys_test && frames < (quick_keys_reopen ? 4 : 11)) ||
      (rebind_test && frames < (rebind_reopen ? 1 : 7)) ||
      (multi_ops_test && frames < (multi_ops_reopen ? 1 : 16)) ||
      (marquee_align_test && frames < (marquee_align_reopen ? 1 : 18)) ||
      (lock_node_test && frames < (lock_node_reopen ? 2 : 12)) ||
      (perf_hud_test && frames < 6) || (rule_trace_ui_test && frames < 8) ||
      (prefab_ui_test && frames < (prefab_ui_reopen ? 5 : 12)) ||
      (overlap_pick_test && frames < 10) || (grid_step_test && frames < 9) ||
      (shell_test && frames < SHELL_FRAMES) || (theme_test && frames < 23) ||
      (drawer_test && frames < 15) || (panels160_test && frames < 15) ||
      (ergonomy_test && frames < (ergonomy_reopen ? 1 : 38)) ||
      (gizmo_test && frames < (gizmo_reopen ? 1 : 39)) ||
      (za_test && frames < za_limit) ||
      (delivery_test && frames < delivery_limit) ||
      (frame_perf_test && frames < 1) || (render2d_test && frames < 1) ||
      (map_import_test && frames < 1) || (map_world_test && frames < 1) ||
      (anim_adv_test && frames < 1) || (audio_adv_test && frames < 1) ||
      (input_ui_test && frames < 1) || (asset_adv_test && frames < 1) ||
      (test && frames < 5))
    ok = false;
  if (!ok)
    fprintf(stderr, "mathot-editor: %s\n", SDL_GetError());
  const uint64_t live_tex_before_unload =
      frame_perf_test ? studio_count_live_textures(&s) : 0;
  mt_particles2_destroy(s.particles);
  studio_gizmo_reset(&s);
  studio_edit_free(&s);
  studio_unload(&s);
  if (ok && frame_perf_test && !frame_perf_build)
    ok = studio_log_frame_perf_lifetime(s.renderer, live_tex_before_unload);
  mt_editor_app_shutdown(&s.app);
  editor_free_cursors(&s);
  mt_renderer_destroy(s.renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * @file studio_flow_capture.c
 * @brief Product screenshot script for the real Studio Hub-to-HUD flow.
 *
 * This file is not part of any CMake target. `capture.py` compiles it with the
 * Studio compile flags and links it into a copy of `mathot-editor` that wraps
 * `studio_check_hub` (`-Wl,--wrap=studio_check_hub`). The script then drives
 * the normal `--test-hub` loop with real clicks and captures the swapchain
 * image after each milestone:
 *
 *   hub       Project Hub with no project and no hidden scene
 *   empty     Empty 2D project created from the Hub template (0 nodes)
 *   variables Sample scene, Systems tab, Variables page with live values
 *   hud       Sample scene, Systems tab, HUD Bindings page with preview
 *
 * Load Sample Scene is drawn only while the Hub is standalone. After the
 * empty project shot the clean project is closed through the same guard the
 * File menu uses, then the sample is loaded from that Hub.
 *
 * A capture fails when text is clipped, a layout overflows or the UI scale is
 * not 1.0.
 */
#include "editor_internal.h"

static bool shot(Studio *s, const char *path, const char *name) {
  char png[1024];
  int n = SDL_snprintf(png, sizeof png, "%s/%s.png", path, name);
  if (n <= 0 || (size_t)n >= sizeof png || !studio_test_capture_png(s, png))
    return false;
  printf("shot=%s size=%ux%u ui=%.2f clipped=%d overflow=%d nodes=%zu vars=%zu "
         "binds=%zu preview=%s\n",
         name, s->app.width, s->app.height, (double)s->metrics.ui_scale,
         s->ui_clipped_count, s->layout_overflow, s->app.scene.count,
         s->var_store.count, s->game_ui.bindings.count,
         s->edit->hud_live_preview_text);
  return s->ui_clipped_count == 0 && !s->layout_overflow &&
         s->metrics.ui_scale == 1;
}

bool __wrap_studio_check_hub(Studio *s, int step, const char *dir,
                             bool compact) {
  (void)compact;
  switch (step) {
  case 0:
    if (!s->hub_open || s->has_project || s->edit->workspace_drawn ||
        !shot(s, dir, "hub"))
      return false;
    SDL_snprintf(s->edit->hub_target_dir, sizeof s->edit->hub_target_dir,
                 "%s/empty", dir);
    return studio_test_click(s, HUB_CREATE_TEMPLATE, 0);
  case 1:
    return s->has_project && !s->app.scene.count && !s->studio_rule_count &&
           !s->game_ui.count &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ASSETS);
  case 2:
    if (!s->hide_bottom || !shot(s, dir, "empty"))
      return false;
    /* A project is open, so the Hub shows Back to Editor instead of Load
     * Sample Scene. Close the clean Empty 2D project first. */
    if (studio_dirty(s)) {
      printf("capture: empty project is dirty; refusing to close\n");
      return false;
    }
    editor_request_guard(s, PENDING_CLOSE_PROJECT, NULL, NULL);
    return !s->has_project && s->hub_open && !studio_hub_can_close(s);
  case 3:
    if (!s->hub_open || !s->edit->hub_drawn || s->has_project ||
        studio_hub_can_close(s))
      return false;
    return studio_test_click(s, HUB_LOAD_SAMPLE, 0);
  case 4:
    return s->sample_scene_loaded && s->app.scene.count == 7 &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_SYSTEMS);
  case 5:
    return studio_test_click(s, FX_VIEW_MODE, 3);
  case 6:
    return studio_test_click(s, SYS_PAGE, 7);
  case 7:
    return studio_test_click(s, VAR_SELECT, 0);
  case 8:
  case 9:
  case 10:
    return studio_test_click(s, VAR_VAL_INC, 0);
  case 11:
    return s->edit->vars_panel_drawn && shot(s, dir, "variables") &&
           studio_test_click(s, SYS_PAGE, 1);
  case 12:
    return s->hud_edit_preview || studio_test_click(s, SYS_UI_PREVIEW, 0);
  case 13:
    return s->hud_edit_preview && s->edit->hud_panel_drawn &&
           !s->edit->hud_broken_diag_count && s->game_ui.bindings.count == 1 &&
           shot(s, dir, "hud");
  default:
    return true;
  }
}

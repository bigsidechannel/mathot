#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool editor_exercise(Studio *s) {
  MtRect r = s->layout.viewport;
  MtVec2 p = s->app.scene.nodes[6].transform.translation;
  s->app.selected = SIZE_MAX;
  s->mouse = (MtVec2){r.x + r.width / 2 + p.x * s->home_zoom,
                      r.y + r.height / 2 - p.y * s->home_zoom};
  editor_press(s);
  if (!s->app.dragging || s->app.selected != 6)
    return false;
  s->mouse.x += 30;
  editor_move(s, (MtVec2){30, 0});
  editor_release(s);
  if (s->app.scene.nodes[6].transform.translation.x <= p.x)
    return false;
  editor_key(s, SDLK_Z, 0);
  if (s->app.scene.nodes[6].transform.translation.x != p.x)
    return false;
  editor_key(s, SDLK_N, 0);
  return s->app.scene.count == 8;
}

static bool filter_visible(Studio *s, int filter, int index) {
  editor_activate(s, (Hit){.action = FILTER, .index = filter});
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, (MtColor){0, 0, 0, 1}) != MT_SUCCESS)
    return false;
  bool present = false;
  for (int i = 0; i < s->hit_count; i++) {
    Hit h = s->edit->hits[i];
    if (h.action != ASSET)
      continue;
    if (s->media[h.index].audio != (filter == 2))
      return false;
    if (h.index == index)
      present = true;
  }
  return present;
}

bool editor_check_media(Studio *s, char **files) {
  Media *bad = studio_find(s, "assets/bad.png");
  if (!bad || !bad->broken || SDL_GetPathInfo(s->app.save_path, NULL))
    return false;
  MtEditorNode *node = editor_selection(s);
  SDL_strlcpy(node->asset, "assets/missing.png", sizeof(node->asset));
  editor_record(s);
  editor_command(s, MT_ECMD_SAVE_SCENE);
  editor_command(s, MT_ECMD_LOAD_SCENE);
  if (!s->opened || !SDL_strstr(s->app.status, "Missing"))
    return false;
  s->app.selected = 6;
  int i = s->count;
  studio_import(s, files[0]);
  studio_import(s, files[1]);
  if (s->count != i + 2 || !s->media[i].texture.id || !s->media[i + 1].audio)
    return false;
  if (!filter_visible(s, 2, i + 1))
    return false;
  editor_activate(s, (Hit){.action = ASSET, .index = i + 1});
  if (!s->sound || s->filter != 2)
    return false;
  if (!filter_visible(s, 1, i))
    return false;
  editor_activate(s, (Hit){.action = ASSET, .index = i});
  s->mouse = (MtVec2){s->layout.inspector.x + 10, s->layout.inspector.y + 100};
  editor_release(s);
  editor_command(s, MT_ECMD_SAVE_SCENE);
  editor_key(s, SDLK_Z, 0);
  if (SDL_strcmp(s->app.scene.nodes[6].asset, "assets/missing.png") != 0)
    return false;
  editor_load_current(s);
  return s->app.scene.count == 7 &&
         studio_find(s, s->app.scene.nodes[6].asset) == &s->media[i];
}

bool editor_run_parity_input(Studio *s, const char *scene_out,
                             const char *input_path, const char *state_path) {
  editor_command(s, MT_ECMD_ADD_RULE);
  if (studio_save_bundle(s, scene_out) != STUDIO_SAVE_OK)
    return false;
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (!s->app.playing)
    return false;
  mt_editor_preview_pause(&s->app.preview);
  FILE *fp = fopen(input_path, "r");
  if (!fp)
    return false;
  unsigned long long step_ns = 0;
  int dx = 0, dy = 0;
  while (fscanf(fp, "%llu %d %d", &step_ns, &dx, &dy) == 3) {
    if (!studio_project_step(s, (uint64_t)step_ns, dx, dy)) {
      fclose(fp);
      return false;
    }
  }
  fclose(fp);
  FILE *out = fopen(state_path, "w");
  if (!out)
    return false;
  const MtRect v = s->layout.viewport;
  fprintf(out, "viewport %d %d %d %d\n", (int)v.x, (int)v.y, (int)v.width,
          (int)v.height);
  fprintf(out, "score %lld\n", (long long)s->app.preview_score);
  fprintf(out, "steps %llu\n", (unsigned long long)s->app.preview.step_count);
  for (size_t i = 0; i < s->app.preview.runtime.count; ++i) {
    const MtEditorNode *n = &s->app.preview.runtime.nodes[i];
    fprintf(out, "node %llu %.6f %.6f %.6f %.6f %.6f\n",
            (unsigned long long)n->id, (double)n->transform.translation.x,
            (double)n->transform.translation.y, (double)n->transform.scale.x,
            (double)n->transform.scale.y, (double)n->transform.radians);
  }
  fclose(out);
  return true;
}

static bool shell_capsule_single_row(const Studio *s) {
  const MtRect v = s->layout.viewport;
  /* D17.11: Viewport capsule shows a single zoom readout (no 1x/100% clash). */
  if (studio_test_hit(s, SHELL_SPEED, 0, NULL))
    return false;
  MtRect rs[3] = {0};
  const Action acts[3] = {CENTER, SHELL_GIZMO, GRID};
  const int idxs[3] = {1, 0, 1};
  for (int k = 0; k < 3; ++k) {
    bool found = false;
    for (int i = 0; i < s->hit_count; ++i) {
      if (!s->edit->hits[i].disabled && s->edit->hits[i].action == acts[k] &&
          s->edit->hits[i].index == idxs[k]) {
        rs[k] = s->edit->hits[i].area;
        found = true;
        break;
      }
    }
    if (!found || rs[k].x < v.x || rs[k].y < v.y ||
        rs[k].x + rs[k].width > v.x + v.width + 1.0f ||
        rs[k].y + rs[k].height > v.y + v.height + 1.0f)
      return false;
    if (k > 0 && (fabsf(rs[k].y - rs[0].y) > 1.0f ||
                  rs[k].x < rs[k - 1].x + rs[k - 1].width - 0.5f))
      return false;
  }
  return true;
}

bool studio_check_shell(Studio *s, int step, bool compact) {
  static bool initial_snap = false;
  static MtVec2 snap_pt = {0};
  const float toolbar_bottom = s->layout.toolbar.y + s->layout.toolbar.height;
  if (!studio_theme_validate(studio_theme_current()))
    return false;
  /* Adım 2 (#149): İkinci üst şerit yok; viewport doğrudan toolbar altında. */
  if (fabsf(s->layout.viewport.y - toolbar_bottom) > 1.0f)
    return false;
  if (s->ui_clipped_count > 0)
    return false;
  switch (step) {
  case 0:
    if (s->shell_menu != 0 || s->hide_left || s->hide_right ||
        !s->hide_bottom || s->swap_sides || s->show_log || s->pan_speed != 0 ||
        s->hide_gizmo || s->app.playing)
      return false;
    initial_snap = s->app.grid_snap;
    /* Tek araç çubuğu + yüzer kapsül + 4 Inspector kartı + Export yok. */
    if (!studio_test_hit(s, COMMAND, MT_ECMD_TOGGLE_SNAP, &snap_pt) ||
        !studio_test_hit(s, GRID, 1, NULL) ||
        s->layout.toolbar.height != s->metrics.toolbar_h ||
        s->metrics.toolbar_h != studio_theme_current()->toolbar_height ||
        s->layout.statusbar.height != s->metrics.statusbar_h ||
        s->metrics.statusbar_h != studio_theme_current()->statusbar_height ||
        !studio_test_hit(s, SHELL_MENU, 4, NULL) ||
        !studio_test_hit(s, SHELL_MENU, 5, NULL) ||
        !shell_capsule_single_row(s) ||
        !studio_test_hit(s, INSPECTOR_CARD, 0, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 1, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 2, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 3, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ASSETS, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ANIMATION, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_SYSTEMS, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_CONSOLE, NULL) ||
        studio_test_hit(s, EXPORT_GAME, 0, NULL) ||
        studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL))
      return false;
    return studio_test_click(s, SHELL_MENU, 1);
  case 1:
    if (s->shell_menu != 1 || !studio_test_hit(s, PROJECT_OPEN, 0, NULL) ||
        !studio_test_hit(s, PROJECT_NEW, 0, NULL) ||
        !studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL))
      return false;
    return studio_test_click_at(snap_pt);
  case 2:
    if (s->shell_menu != 0 || s->app.grid_snap != initial_snap)
      return false;
    return studio_test_click(s, SHELL_MENU, 3);
  case 3:
    if (s->shell_menu != 3)
      return false;
    return studio_test_click(s, SHELL_PANEL, 9);
  case 4:
    if (!s->hide_left || s->shell_menu != 0)
      return false;
    return studio_test_key(SDLK_F9);
  case 5:
    if (s->hide_left)
      return false;
    return studio_test_click(s, BOTTOM_TAB, 0);
  case 6:
    if (s->hide_bottom)
      return false;
    return studio_test_click(s, BOTTOM_TAB, 0);
  case 7:
    if (!s->hide_bottom)
      return false;
    return studio_test_key(SDLK_F10);
  case 8:
    if (!s->hide_right)
      return false;
    return studio_test_key(SDLK_F10);
  case 9:
    if (s->hide_right)
      return false;
    /* Inspector Transform kartını daralt ve takaslı düzende kaydırmayı sına. */
    return studio_test_click(s, INSPECTOR_CARD, 0);
  case 10:
    if (!s->inspector_collapsed[0] || studio_test_hit(s, PROPERTY, 0, NULL))
      return false;
    return studio_test_click(s, INSPECTOR_CARD, 0) &&
           studio_test_key(SDLK_F11) && studio_test_key(SDLK_F12);
  case 11:
    if (s->inspector_collapsed[0] || !studio_test_hit(s, PROPERTY, 0, NULL) ||
        !s->swap_sides)
      return false;
    if (compact && (!studio_test_hit(s, INSPECTOR_SCROLL, 1, NULL) ||
                    !studio_test_click(s, INSPECTOR_SCROLL, 1)))
      return false;
    /* Dar özel panel genişliğinde taşma ve kırpma olmadığını sına. */
    s->layout_custom = true;
    s->panel_left_w = 152.0f;
    s->panel_right_w = 204.0f;
    s->panel_bottom_h = 172.0f;
    studio_apply_layout(s);
    return true;
  case 12:
    if (s->ui_clipped_count > 0 ||
        !studio_test_hit(s, INSPECTOR_CARD, 0, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 1, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 2, NULL))
      return false;
    return studio_test_key(SDLK_F8);
  case 13:
    if (s->swap_sides || s->layout_custom)
      return false;
    /* Outliner ağaç daraltma/genişletme kontrolü (node 6 -> parent node 2). */
    return studio_test_click(s, PARENT_PICK, 0) &&
           studio_test_click(s, SELECT, 2);
  case 14:
    if (s->app.scene.nodes[6].parent_id != s->app.scene.nodes[2].id ||
        !studio_test_hit(s, TREE_TOGGLE, 2, NULL) ||
        !studio_test_hit(s, SELECT, 6, NULL))
      return false;
    return studio_test_click(s, TREE_TOGGLE, 2);
  case 15:
    if (studio_test_hit(s, SELECT, 6, NULL))
      return false;
    return studio_test_click(s, TREE_TOGGLE, 2);
  case 16:
    if (!studio_test_hit(s, SELECT, 6, NULL))
      return false;
    return studio_test_key(SDLK_Z) && studio_test_key(SDLK_F7);
  case 17:
    if (!s->show_log || s->hide_bottom || s->log_count <= 0)
      return false;
    return studio_test_key(SDLK_F11);
  case 18:
    if (s->show_log || s->hide_bottom)
      return false;
    return studio_test_click(s, SHELL_MENU, 3);
  case 19:
    if (s->shell_menu != 3)
      return false;
    return studio_test_click(s, SHELL_SPEED, 0);
  case 20:
    if (s->pan_speed != 1)
      return false;
    return studio_test_click(s, SHELL_GIZMO, 0);
  case 21:
    if (!s->hide_gizmo)
      return false;
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 22:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PLAYING)
      return false;
    return studio_test_click(s, PREVIEW_PAUSE, 0);
  case 23:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PAUSED)
      return false;
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 24:
    if (s->app.playing)
      return false;
    printf("SHELL_TEST_OK compact=%d nodes=%zu log_count=%d speed=%d "
           "gizmo=%d theme_ok=1 clipped=%d cards=4 capsule=1 single_bar=1 "
           "tree_toggle=1 narrow_ok=1\n",
           compact ? 1 : 0, s->app.scene.count, s->log_count, s->pan_speed,
           s->hide_gizmo ? 0 : 1, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

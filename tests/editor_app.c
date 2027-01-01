#include "check.h"
#include <math.h>
#include <mathot/editor.h>
#include <mathot/mathot.h>
#include <stdio.h>

static void check_empty_init(void) {
  MtEditorApp empty = {0};
  CHECK(mt_editor_app_init_empty(nullptr, 1280U, 760U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_editor_app_init_empty(&empty, 319U, 760U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_editor_app_init_empty(&empty, 1280U, 239U) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_editor_app_init_empty(&empty, 1280U, 760U) == MT_SUCCESS);
  CHECK(empty.scene.count == 0U);
  CHECK(empty.selected == SIZE_MAX);
  CHECK(empty.next_id == 1U);
  CHECK(empty.rule_count == 0U);
  CHECK(empty.preview_score == 0);
  CHECK(!empty.playing);
  CHECK(mt_editor_app_command(&empty, MT_ECMD_UNDO) == MT_SUCCESS);
  CHECK(empty.scene.count == 0U);
  CHECK(mt_editor_app_command(&empty, MT_ECMD_TOGGLE_PLAY) == MT_SUCCESS);
  CHECK(empty.playing && empty.preview.runtime.count == 0U);
  CHECK(mt_editor_app_tick(&empty, 0.25F) == MT_SUCCESS);
  CHECK(empty.preview_score == 0);
  CHECK(mt_editor_app_command(&empty, MT_ECMD_TOGGLE_PLAY) == MT_SUCCESS);
  CHECK(!empty.playing && empty.scene.count == 0U);
  CHECK(mt_editor_app_command(&empty, MT_ECMD_ADD_NODE) == MT_SUCCESS);
  CHECK(empty.scene.count == 1U && empty.scene.nodes[0].id == 1U);
  CHECK(mt_editor_app_command(&empty, MT_ECMD_UNDO) == MT_SUCCESS);
  CHECK(empty.scene.count == 0U);
  mt_editor_app_shutdown(&empty);
}

int main(void) {
  check_empty_init();
  MtEditorApp app = {0};
  if (mt_editor_app_init(&app, 1280U, 760U) != MT_SUCCESS) {
    fputs("editor_app: init basarisiz\n", stderr);
    return 1;
  }
  if (app.scene.count != 3U || app.selected != 1U) {
    fputs("editor_app: baslangic sahnesi beklenen gibi degil\n", stderr);
    return 2;
  }

  MtEditorLayout lay = {0};
  if (mt_editor_app_layout(1280U, 760U, &lay) != MT_SUCCESS ||
      lay.viewport.width <= 400.0F) {
    fputs("editor_app: yerlesim hatasi\n", stderr);
    return 3;
  }

  /* Arac cubugundaki + Object dugmesine tikla */
  const MtVec2 add_btn = {lay.buttons[0].x + 10.0F, lay.buttons[0].y + 10.0F};
  if (mt_editor_app_click(&app, add_btn) != MT_SUCCESS ||
      app.scene.count != 4U) {
    fputs("editor_app: dugme ile nesne ekleme basarisiz\n", stderr);
    return 4;
  }

  /* Geri al ve yinele */
  if (mt_editor_app_command(&app, MT_ECMD_UNDO) != MT_SUCCESS ||
      app.scene.count != 3U) {
    fputs("editor_app: undo basarisiz\n", stderr);
    return 5;
  }
  if (mt_editor_app_command(&app, MT_ECMD_REDO) != MT_SUCCESS ||
      app.scene.count != 4U) {
    fputs("editor_app: redo basarisiz\n", stderr);
    return 6;
  }

  // Fare ile gerçek seçim yolunu kullan. Seçimden önce sürükleme kapalı.
  MtVec2 pointer;
  CHECK(mt_camera2_world_to_screen(app.camera, (uint32_t)lay.viewport.width,
                                   (uint32_t)lay.viewport.height,
                                   app.scene.nodes[1].transform.translation,
                                   &pointer) == MT_SUCCESS);
  pointer.x += lay.viewport.x;
  pointer.y += lay.viewport.y;
  CHECK(mt_editor_app_click(&app, pointer) == MT_SUCCESS);
  CHECK(app.selected == 1 && app.dragging);
  MtEditorLayout compact;
  CHECK(mt_editor_app_layout(320, 240, &compact) == MT_SUCCESS);
  CHECK(compact.viewport.width > 0 && compact.viewport.height > 0);
  for (size_t i = 0; i < MT_EDITOR_TOOLBAR_BTNS; ++i)
    CHECK(compact.buttons[i].x + compact.buttons[i].width <= 320);
  const MtVec2 drag_pt = {lay.viewport.x + (lay.viewport.width * 0.5F) + 65.0F,
                          lay.viewport.y + (lay.viewport.height * 0.5F)};
  if (mt_editor_app_drag(&app, drag_pt) != MT_SUCCESS) {
    fputs("editor_app: drag basarisiz\n", stderr);
    return 7;
  }
  const float tx = app.scene.nodes[app.selected].transform.translation.x;
  if (fabsf(tx - (roundf(tx / app.grid_size) * app.grid_size)) > 1e-4F) {
    fputs("editor_app: izgara hizalama basarisiz\n", stderr);
    return 8;
  }
  /* Ayni nesnede ikinci ayri surukleme ayri bir geri alma adimi olmali. */
  app.dragging = false;
  CHECK(mt_camera2_world_to_screen(app.camera, (uint32_t)lay.viewport.width,
                                   (uint32_t)lay.viewport.height,
                                   app.scene.nodes[1].transform.translation,
                                   &pointer) == MT_SUCCESS);
  pointer.x += lay.viewport.x;
  pointer.y += lay.viewport.y;
  CHECK(mt_editor_app_click(&app, pointer) == MT_SUCCESS && app.dragging);
  const MtVec2 drag_pt2 = {drag_pt.x + 40.0F, drag_pt.y};
  CHECK(mt_editor_app_drag(&app, drag_pt2) == MT_SUCCESS);
  const float tx2 = app.scene.nodes[app.selected].transform.translation.x;
  CHECK(fabsf(tx2 - tx) > 0.1F);
  CHECK(mt_editor_app_command(&app, MT_ECMD_UNDO) == MT_SUCCESS);
  CHECK(fabsf(app.scene.nodes[app.selected].transform.translation.x - tx) <
        1e-4F);
  CHECK(mt_editor_app_command(&app, MT_ECMD_REDO) == MT_SUCCESS);
  CHECK(fabsf(app.scene.nodes[app.selected].transform.translation.x - tx2) <
        1e-4F);

  /* Izole canli onizleme: oynat -> adimla -> durdur -> sahne degismemis olmali
   */
  const float orig_x = app.scene.nodes[0].transform.translation.x;
  if (mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS ||
      !app.playing) {
    fputs("editor_app: oynat baslatilamadi\n", stderr);
    return 9;
  }
  if (mt_editor_app_tick(&app, 0.5F) != MT_SUCCESS ||
      app.preview.runtime.nodes[0].transform.translation.x <= orig_x) {
    fputs("editor_app: onizleme ilerlemedi\n", stderr);
    return 10;
  }
  if (mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS ||
      app.playing ||
      fabsf(app.scene.nodes[0].transform.translation.x - orig_x) > 1e-5F) {
    fputs("editor_app: onizleme durduruldugunda sahne bozuldu\n", stderr);
    return 11;
  }

  /* Silme komutu */
  if (mt_editor_app_command(&app, MT_ECMD_DELETE_NODE) != MT_SUCCESS ||
      app.scene.count != 3U) {
    fputs("editor_app: silme basarisiz\n", stderr);
    mt_editor_app_shutdown(&app);
    return 12;
  }

  /* v1.20.0: Karo/carpisma boyama, ince ayar, kural ve manifest disa aktarma */
  if (mt_editor_app_set_tool(&app, MT_ETOOL_TILE_PAINT) != MT_SUCCESS ||
      mt_editor_app_paint_at(&app, (MtVec2){0.0F, 0.0F}) != MT_SUCCESS) {
    mt_editor_app_shutdown(&app);
    return 13;
  }
  if (mt_editor_app_set_tool(&app, MT_ETOOL_COLLIDER_PAINT) != MT_SUCCESS ||
      mt_editor_app_paint_at(&app, (MtVec2){1.0F, 0.0F}) != MT_SUCCESS) {
    mt_editor_app_shutdown(&app);
    return 14;
  }
  if (mt_editor_app_command(&app, MT_ECMD_ADD_RULE) != MT_SUCCESS ||
      app.rule_count != 1U ||
      app.rule_entries[0].trigger != MT_RULE_TRIG_TIMER ||
      app.rule_entries[0].effect != MT_RULE_ACT_ADD_SCORE ||
      app.rule_entries[0].interval_ms != 250U ||
      app.rule_entries[0].condition.kind != MT_RULE_COND_NONE) {
    mt_editor_app_shutdown(&app);
    return 15;
  }
  const MtRuleEntry bad_entry = {.trigger = 99, .effect = 88};
  if (mt_editor_app_add_rule_entry(&app, &bad_entry) !=
          MT_ERROR_INVALID_ARGUMENT ||
      app.rule_count != 1U) {
    mt_editor_app_shutdown(&app);
    return 15;
  }
  if (mt_editor_app_nudge(&app,
                          (MtEditorNudgeSpec){{0.5F, 0.0F}, {0.2F, 0.0F}}) !=
      MT_SUCCESS) {
    mt_editor_app_shutdown(&app);
    return 16;
  }
  if (mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS ||
      mt_editor_app_tick(&app, 0.3F) != MT_SUCCESS || app.preview_score < 10) {
    mt_editor_app_shutdown(&app);
    return 17;
  }
  (void)mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY);
  if (mt_editor_app_command(&app, MT_ECMD_EXPORT_MANIFEST) != MT_SUCCESS) {
    mt_editor_app_shutdown(&app);
    return 18;
  }
  (void)remove(app.export_path);

  /* v1.22.0: Kamera kaydirma (pan) ve sahne kaydet/yukle gidis-donusu */
  const float old_cam_x = app.camera.position.x;
  if (mt_editor_app_pan(&app, (MtVec2){40.0F, 20.0F}) != MT_SUCCESS ||
      fabsf(app.camera.position.x - (old_cam_x - (40.0F / app.camera.zoom))) >
          1e-4F) {
    mt_editor_app_shutdown(&app);
    return 19;
  }
  if (mt_editor_app_command(&app, MT_ECMD_SAVE_SCENE) != MT_SUCCESS ||
      mt_editor_app_command(&app, MT_ECMD_LOAD_SCENE) != MT_SUCCESS ||
      app.scene.count != 3U) {
    (void)remove(app.save_path);
    mt_editor_app_shutdown(&app);
    return 20;
  }
  // Yeni oturum, kayıtlı 4 numaralı nesneyle çakışmamalı.
  mt_editor_app_shutdown(&app);
  CHECK(mt_editor_app_init(&app, 1280U, 760U) == MT_SUCCESS);
  CHECK(mt_editor_app_command(&app, MT_ECMD_ADD_NODE) == MT_SUCCESS);
  CHECK(mt_editor_app_command(&app, MT_ECMD_SAVE_SCENE) == MT_SUCCESS);
  mt_editor_app_shutdown(&app);
  CHECK(mt_editor_app_init(&app, 1280U, 760U) == MT_SUCCESS);
  CHECK(mt_editor_app_command(&app, MT_ECMD_LOAD_SCENE) == MT_SUCCESS);
  CHECK(mt_editor_app_command(&app, MT_ECMD_ADD_NODE) == MT_SUCCESS);
  CHECK(app.scene.count == 5 &&
        mt_editor_scene_validate(&app.scene) == MT_SUCCESS);
  (void)remove(app.save_path);
  mt_editor_app_shutdown(&app);
  return 0;
}

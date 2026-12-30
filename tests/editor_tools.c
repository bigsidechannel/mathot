#include <mathot/editor.h>
#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void check_assets_and_relink(void) {
  MtEditorProject proj = {0};
  const char *dir = "mathot_tools_proj";
  (void)remove("mathot_tools_proj/assets/ok.png");
  (void)remove("mathot_tools_proj/assets/bad.png");
  (void)remove("mathot_tools_proj/project.mtproj");
  (void)mt_editor_project_create(
      (MtProjectCreateSpec){.directory = dir, .name = "Araç Testi"}, &proj);

  /* Geçerli PNG başlığı ve bozuk PNG dosyası oluştur. */
  static const uint8_t png_hdr[8] = {0x89, 'P',  'N',  'G',
                                     0x0d, 0x0a, 0x1a, 0x0a};
  FILE *fp = fopen("mathot_tools_proj/assets/ok.png", "wb");
  CHECK(fp != NULL);
  CHECK(fwrite(png_hdr, 1, 8, fp) == 8);
  CHECK(fclose(fp) == 0);

  fp = fopen("mathot_tools_proj/assets/bad.png", "wb");
  CHECK(fp != NULL);
  CHECK(fputs("NOTPNG", fp) != EOF);
  CHECK(fclose(fp) == 0);

  MtEditorAssetInfo info = {0};
  CHECK(mt_editor_asset_inspect(
            (MtAssetInspectQuery){.project_dir = dir,
                                  .rel_path = "assets/ok.png"},
            &info) == MT_SUCCESS);
  CHECK(info.kind == MT_EDITOR_ASSET_IMAGE &&
        info.status == MT_EDITOR_ASSET_OK);
  CHECK(mt_editor_asset_inspect(
            (MtAssetInspectQuery){.project_dir = dir,
                                  .rel_path = "assets/bad.png"},
            &info) == MT_SUCCESS);
  CHECK(info.status == MT_EDITOR_ASSET_CORRUPT);
  CHECK(mt_editor_asset_inspect(
            (MtAssetInspectQuery){.project_dir = dir,
                                  .rel_path = "assets/missing.wav"},
            &info) == MT_SUCCESS);
  CHECK(info.kind == MT_EDITOR_ASSET_AUDIO &&
        info.status == MT_EDITOR_ASSET_MISSING);

  MtEditorScene scene = {0};
  mt_editor_scene_init(&scene);
  CHECK(mt_editor_scene_add(
            &scene, (MtEditorNode){.id = 1,
                                   .name = "A",
                                   .asset = "assets/missing.png",
                                   .transform = mt_transform2_identity(),
                                   .visible = true}) == MT_SUCCESS);
  size_t updated = 0;
  CHECK(mt_editor_asset_relink(
            &scene,
            (MtAssetRelinkSpec){.old_path = "assets/missing.png",
                                .new_path = "assets/ok.png"},
            &updated) == MT_SUCCESS);
  CHECK(updated == 1 && strcmp(scene.nodes[0].asset, "assets/ok.png") == 0);

  mt_editor_scene_free(&scene);
  (void)remove("mathot_tools_proj/assets/ok.png");
  (void)remove("mathot_tools_proj/assets/bad.png");
  (void)remove("mathot_tools_proj/project.mtproj");
}

static void check_pick_hierarchy_and_undo_redo(void) {
  MtEditorScene scene = {0};
  mt_editor_scene_init(&scene);
  CHECK(mt_editor_scene_add(&scene,
                            (MtEditorNode){.id = 1,
                                           .name = "Alt",
                                           .asset = "",
                                           .transform = {.scale = {2, 2},
                                                         .translation = {0, 0}},
                                           .visible = true}) == MT_SUCCESS);
  CHECK(mt_editor_scene_add(&scene,
                            (MtEditorNode){.id = 2,
                                           .name = "Ust",
                                           .asset = "",
                                           .transform = {.scale = {2, 2},
                                                         .translation = {0, 0}},
                                           .visible = true}) == MT_SUCCESS);

  /* İki ekran ölçeğinde üst üste gelen nesnede üstteki (2) seçilmeli. */
  const MtCamera2 cam = {.position = {0, 0}, .zoom = 10.0f};
  uint64_t picked = 99;
  CHECK(mt_editor_scene_pick(&scene,
                             (MtEditorPickQuery){.camera = cam,
                                                 .width = 200,
                                                 .height = 200,
                                                 .screen = {100, 100},
                                                 .half_size = 1.0f},
                             &picked) == MT_SUCCESS);
  CHECK(picked == 2);

  /* Boş alana tıklama -> 0 */
  CHECK(mt_editor_scene_pick(&scene,
                             (MtEditorPickQuery){.camera = cam,
                                                 .width = 200,
                                                 .height = 200,
                                                 .screen = {5, 5},
                                                 .half_size = 1.0f},
                             &picked) == MT_SUCCESS);
  CHECK(picked == 0);

  // Döndürülmüş ince dikdörtgeni ikinci ölçekte yerel eksenlerde sına.
  scene.nodes[1].transform.scale = (MtVec2){4, 1};
  scene.nodes[1].transform.radians = 1.5707963f;
  MtEditorPickQuery rotated = {.camera = {.zoom = 20},
                               .width = 400,
                               .height = 400,
                               .screen = {200, 170},
                               .half_size = .5f};
  CHECK(mt_editor_scene_pick(&scene, rotated, &picked) == MT_SUCCESS &&
        picked == 2);
  rotated.screen = (MtVec2){230, 200};
  CHECK(mt_editor_scene_pick(&scene, rotated, &picked) == MT_SUCCESS &&
        picked == 0);

  /* Hiyerarşi: 2'yi 1'in altına al, sonra döngü (1 -> 2) reddedilmeli. */
  CHECK(mt_editor_scene_reparent(
            &scene, (MtReparentSpec){.node_id = 2, .new_parent_id = 1}) ==
        MT_SUCCESS);
  CHECK(mt_editor_scene_reparent(
            &scene, (MtReparentSpec){.node_id = 1, .new_parent_id = 2}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(scene.nodes[0].parent_id == 0 && scene.nodes[1].parent_id == 1);

  /* Izgara hizalama */
  MtVec2 snapped = {0};
  CHECK(mt_editor_snap_grid((MtVec2){3.7f, -2.2f}, 2.0f, &snapped) ==
        MT_SUCCESS);
  CHECK(fabsf(snapped.x - 4.0f) < 1e-5f && fabsf(snapped.y + 2.0f) < 1e-5f);

  /* Geri al / yinele + sürükleme birleştirme + yineleme dalı temizliği */
  MtEditorHistory *hist = NULL;
  CHECK(mt_editor_history_create(16, &hist) == MT_SUCCESS);
  CHECK(mt_editor_history_push(hist, &scene, 0) == MT_SUCCESS);

  /* Aynı etiketle (100) iki sürükleme adımı tek işlemde birleşmeli. */
  scene.nodes[1].transform.translation.x = 5.0f;
  CHECK(mt_editor_history_push(hist, &scene, 100) == MT_SUCCESS);
  scene.nodes[1].transform.translation.x = 10.0f;
  CHECK(mt_editor_history_push(hist, &scene, 100) == MT_SUCCESS);

  bool applied = false;
  CHECK(mt_editor_history_undo(hist, &scene, &applied) == MT_SUCCESS &&
        applied);
  CHECK(scene.nodes[1].transform.translation.x == 0.0f);

  CHECK(mt_editor_history_redo(hist, &scene, &applied) == MT_SUCCESS &&
        applied);
  CHECK(scene.nodes[1].transform.translation.x == 10.0f);

  /* Geri al + yeni değişiklik -> eski yineleme dalı temizlenmeli. */
  CHECK(mt_editor_history_undo(hist, &scene, &applied) == MT_SUCCESS &&
        applied);
  scene.nodes[1].transform.translation.x = 7.0f;
  CHECK(mt_editor_history_push(hist, &scene, 0) == MT_SUCCESS);
  CHECK(mt_editor_history_redo(hist, &scene, &applied) == MT_SUCCESS &&
        !applied);

  mt_editor_history_destroy(hist);
  mt_editor_scene_free(&scene);
}

int main(void) {
  check_assets_and_relink();
  check_pick_hierarchy_and_undo_redo();
  return 0;
}

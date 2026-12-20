#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

int main(void) {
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

  /* Arac cubugundaki + Nesne dugmesine tikla */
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

  /* Viewport'tan surukle ve izgara hizalamasini dogrula */
  app.dragging = true;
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
  mt_editor_app_shutdown(&app);
  return 0;
}

#include <mathot/editor.h>
#include <mathot/mathot.h>
#include "check.h"
#include <stdio.h>
#include <string.h>

static void check_scene_roundtrip_and_guards(void) {
  const char *path = "mathot_editor_scene_v1.mtscene";
  (void)remove(path);

  MtEditorScene scene = {0};
  mt_editor_scene_init(&scene);
  CHECK(mt_editor_scene_add(
            &scene, (MtEditorNode){.id = 1,
                                   .parent_id = 0,
                                   .name = "Kapsül",
                                   .asset = "assets/kapsul.png",
                                   .transform = {.scale = {1.0f, 1.0f},
                                                 .radians = 0.25f,
                                                 .translation = {12.5f, -4.0f}},
                                   .visible = true}) == MT_SUCCESS);
  CHECK(mt_editor_scene_add(
            &scene, (MtEditorNode){.id = 2,
                                   .parent_id = 1,
                                   .name = "İtici",
                                   .asset = "assets/alev.png",
                                   .transform = {.scale = {0.5f, 0.5f},
                                                 .radians = 0.0f,
                                                 .translation = {0.0f, -1.5f}},
                                   .visible = true}) == MT_SUCCESS);

  /* Yinelenen kimlik eklenememeli. */
  CHECK(mt_editor_scene_add(
            &scene, (MtEditorNode){.id = 1,
                                   .parent_id = 0,
                                   .name = "Kopya",
                                   .asset = "",
                                   .transform = mt_transform2_identity(),
                                   .visible = true}) ==
        MT_ERROR_INVALID_ARGUMENT);

  CHECK(mt_editor_scene_save(&scene, path) == MT_SUCCESS);

  /* Daha yeni bir şemayı sessizce v1 olarak yazma. Eski kayıt korunur. */
  scene.format_version = 2;
  CHECK(mt_editor_scene_save(&scene, path) == MT_ERROR_UNSUPPORTED);
  scene.format_version = 1;
  MtEditorScene preserved = {0};
  CHECK(mt_editor_scene_load(path, &preserved) == MT_SUCCESS);
  CHECK(preserved.count == 2 && preserved.format_version == 1);
  mt_editor_scene_free(&preserved);

  /* Geri yükle ve iki nesneyi birebir karşılaştır. */
  // Önceki çalışmadan veya başka bir yazıcıdan kalan dosya korunmalı.
  const char *busy = "mathot_editor_scene_v1.mtscene.tmp";
  FILE *other = fopen(busy, "wb");
  CHECK(other && fputs("keep", other) >= 0 && fclose(other) == 0);
  CHECK(mt_editor_scene_save(&scene, path) == MT_SUCCESS);
  other = fopen(busy, "rb");
  char marker[5] = {0};
  CHECK(other && fread(marker, 1, 4, other) == 4 && fclose(other) == 0);
  CHECK(strcmp(marker, "keep") == 0 && remove(busy) == 0);
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  CHECK(mt_editor_scene_load(path, &loaded) == MT_SUCCESS);
  CHECK(loaded.format_version == 1 && loaded.count == 2);
  for (size_t i = 0; i < 2; ++i) {
    CHECK(loaded.nodes[i].id == scene.nodes[i].id);
    CHECK(loaded.nodes[i].parent_id == scene.nodes[i].parent_id);
    CHECK(strcmp(loaded.nodes[i].name, scene.nodes[i].name) == 0);
    CHECK(strcmp(loaded.nodes[i].asset, scene.nodes[i].asset) == 0);
    CHECK(loaded.nodes[i].transform.translation.x ==
          scene.nodes[i].transform.translation.x);
    CHECK(loaded.nodes[i].transform.translation.y ==
          scene.nodes[i].transform.translation.y);
    CHECK(loaded.nodes[i].transform.radians ==
          scene.nodes[i].transform.radians);
    CHECK(loaded.nodes[i].transform.scale.x ==
          scene.nodes[i].transform.scale.x);
    CHECK(loaded.nodes[i].transform.scale.y ==
          scene.nodes[i].transform.scale.y);
    CHECK(loaded.nodes[i].visible == scene.nodes[i].visible);
  }

  /* Yarım yazma (bozuk/kesilmiş dosya) mevcut geçerli sahneyi korumalı! */
  const char *bad_path = "mathot_editor_scene_bad.mtscene";
  FILE *fp = fopen(bad_path, "wb");
  CHECK(fp != NULL);
  CHECK(fputs("mathot-scene-v1\nchecksum=0000000000000000\n1|0|", fp) != EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_editor_scene_load(bad_path, &loaded) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(loaded.count == 2 && strcmp(loaded.nodes[0].name, "Kapsül") == 0);

  /* Bilinmeyen sürüm -> MT_ERROR_UNSUPPORTED, mevcut sahne korunur. */
  fp = fopen(bad_path, "wb");
  CHECK(fp != NULL);
  CHECK(fputs("mathot-scene-v99\nchecksum=0000000000000000\n", fp) != EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_editor_scene_load(bad_path, &loaded) == MT_ERROR_UNSUPPORTED);
  CHECK(loaded.count == 2 && strcmp(loaded.nodes[1].name, "İtici") == 0);

  /* Geçersiz sahne (bozuk kimlik) kaydı reddetmeli ve eski dosyayı korumalı. */
  scene.nodes[1].id = 1;
  CHECK(mt_editor_scene_save(&scene, path) == MT_ERROR_INVALID_ARGUMENT);
  MtEditorScene still_valid = {0};
  CHECK(mt_editor_scene_load(path, &still_valid) == MT_SUCCESS);
  CHECK(still_valid.count == 2 && still_valid.nodes[1].id == 2);

  mt_editor_scene_free(&still_valid);
  mt_editor_scene_free(&loaded);
  mt_editor_scene_free(&scene);
  (void)remove(path);
  (void)remove(bad_path);
}

int main(void) {
  check_scene_roundtrip_and_guards();
  return 0;
}

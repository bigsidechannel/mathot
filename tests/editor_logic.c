#include <mathot/editor.h>
#include <mathot/mathot.h>
#include "check.h"
#include <stdio.h>
#include <string.h>

static void check_nocode_game_loop_and_autosave(void) {
  /* #51-#53: Kod yazmadan oynanabilir küçük 2D sahne (girdi + temas + puan +
   * zamanlayıcı) */
  MtEditorScene scene = {0};
  mt_editor_scene_init(&scene);
  CHECK(mt_editor_scene_add(&scene,
                            (MtEditorNode){.id = 1,
                                           .name = "Oyuncu",
                                           .asset = "assets/player.png",
                                           .transform = {.scale = {1, 1},
                                                         .translation = {0, 0}},
                                           .visible = true}) == MT_SUCCESS);
  CHECK(mt_editor_scene_add(&scene,
                            (MtEditorNode){.id = 2,
                                           .name = "Yıldız",
                                           .asset = "assets/star.png",
                                           .transform = {.scale = {1, 1},
                                                         .translation = {2, 0}},
                                           .visible = true}) == MT_SUCCESS);

  MtBehaviorRule rules[3] = {
      {.trigger = MT_TRIGGER_ACTION,
       .action = 0,
       .effect = MT_EFFECT_MOVE,
       .target_node = 1,
       .delta = {1.0f, 0.0f}},
      {.trigger = MT_TRIGGER_COLLISION,
       .node_a = 1,
       .node_b = 2,
       .effect = MT_EFFECT_ADD_SCORE,
       .score_delta = 100},
      {.trigger = MT_TRIGGER_TIMER,
       .interval_ns = 100000000ULL,
       .effect = MT_EFFECT_TOGGLE_VISIBLE,
       .target_node = 2},
  };
  MtRuleContext ctx = {.rules = rules, .count = 3};

  MtStep step = {.end_ns = 50000000ULL};
  step.actions[0].presses = 1;
  CHECK(mt_editor_rules_step(&ctx, &scene, &step, 50000000ULL) == MT_SUCCESS);
  CHECK(scene.nodes[0].transform.translation.x == 1.0f);
  /* Oyuncu (1,0) ve Yıldız (2,0) yarı boyut 0.5 -> sınırda temas! */
  CHECK(ctx.score == 100);
  CHECK(scene.nodes[1].visible);

  /* 50 ms daha: zamanlayıcı 100 ms dolunca Yıldız görünürlüğü ters döner. */
  step.actions[0].presses = 0;
  CHECK(mt_editor_rules_step(&ctx, &scene, &step, 50000000ULL) == MT_SUCCESS);
  CHECK(!scene.nodes[1].visible);

  /* #55: Otomatik kayıt ve kurtarma */
  const char *scene_path = "mathot_nocode_scene.mtscene";
  const char *manifest_path = "mathot_export.manifest";
  CHECK(mt_editor_autosave_write(&scene, scene_path) == MT_SUCCESS);

  MtEditorScene recovered = {0};
  mt_editor_scene_init(&recovered);
  bool did_recover = false;
  CHECK(mt_editor_autosave_recover(scene_path, &recovered, &did_recover) ==
        MT_SUCCESS);
  CHECK(did_recover && recovered.count == 2 &&
        recovered.nodes[0].transform.translation.x == 1.0f);

  /* Kurtarma sonrası .autosave temizlenmiş olmalı. */
  CHECK(mt_editor_autosave_recover(scene_path, &recovered, &did_recover) ==
        MT_SUCCESS);
  CHECK(!did_recover);

  /* #54: Dağıtım manifesti */
  CHECK(mt_editor_export_manifest(&recovered, manifest_path) == MT_SUCCESS);
  FILE *fp = fopen(manifest_path, "rb");
  CHECK(fp != NULL);
  char buf[128] = {0};
  CHECK(fread(buf, 1, sizeof(buf) - 1, fp) > 0);
  CHECK(fclose(fp) == 0);
  CHECK(strstr(buf, "mathot-export-v1") != NULL &&
        strstr(buf, "asset=assets/player.png") != NULL);

  (void)remove(manifest_path);
  mt_editor_scene_free(&recovered);
  mt_editor_scene_free(&scene);
}

int main(void) {
  check_nocode_game_loop_and_autosave();
  return 0;
}

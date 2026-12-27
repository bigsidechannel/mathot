#include <mathot/editor_runtime.h>
#include <mathot/editor_tools.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define REQUIRE(expr)                                                          \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fputs("Failed: " #expr "\n", stderr);                                    \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static int measure(size_t count) {
  MtEditorScene scene = {0};
  mt_editor_scene_init(&scene);
  scene.nodes = calloc(count, sizeof *scene.nodes);
  REQUIRE(scene.nodes);
  scene.count = scene.capacity = count;
  for (size_t i = 0; i < count; i++)
    scene.nodes[i] =
        (MtEditorNode){.id = i + 1, .name = "Block", .parent_id = i ? 1 : 0};
  MtEditorHistory *history = NULL;
  REQUIRE(mt_editor_history_create(4, &history) == MT_SUCCESS);
  MtEditorPreview preview = {0};
  clock_t start = clock();
  for (int i = 0; i < 5; i++) {
    REQUIRE(mt_editor_scene_validate(&scene) == MT_SUCCESS);
    REQUIRE(mt_editor_preview_start(&scene, &preview) == MT_SUCCESS);
    REQUIRE(preview.runtime.nodes != scene.nodes &&
            preview.runtime.count == count);
    mt_editor_preview_stop(&preview);
    scene.nodes[count - 1].transform.radians = 1;
    REQUIRE(mt_editor_history_push(history, &scene, 0) == MT_SUCCESS);
    scene.nodes[count - 1].transform.radians = 2;
    REQUIRE(mt_editor_history_push(history, &scene, 0) == MT_SUCCESS);
    bool applied = false;
    REQUIRE(mt_editor_history_undo(history, &scene, &applied) == MT_SUCCESS &&
            applied && scene.nodes[count - 1].transform.radians == 1);
    REQUIRE(mt_editor_history_redo(history, &scene, &applied) == MT_SUCCESS &&
            applied && scene.nodes[count - 1].transform.radians == 2);
  }
  printf("nodes=%zu node_bytes=%zu mean_cpu_ms=%.3f\n", count,
         count * sizeof *scene.nodes,
         200.0 * (double)(clock() - start) / (double)CLOCKS_PER_SEC);
  mt_editor_history_destroy(history);
  mt_editor_scene_free(&scene);
  return 0;
}

static int check_branch(void) {
  MtEditorScene scene = {0};
  mt_editor_scene_init(&scene);
  MtEditorHistory *h = NULL;
  REQUIRE(mt_editor_history_create(3, &h) == MT_SUCCESS);
  REQUIRE(mt_editor_history_push(h, &scene, 0) == MT_SUCCESS);
  for (size_t i = 1; i <= 65; i++)
    REQUIRE(mt_editor_scene_add(
                &scene, (MtEditorNode){.id = i, .name = "Node"}) == MT_SUCCESS);
  REQUIRE(mt_editor_history_push(h, &scene, 0) == MT_SUCCESS);
  scene.count = 33;
  REQUIRE(mt_editor_history_push(h, &scene, 1) == MT_SUCCESS);
  scene.nodes[32].visible = true;
  REQUIRE(mt_editor_history_push(h, &scene, 1) == MT_SUCCESS);
  bool applied = false;
  REQUIRE(mt_editor_history_undo(h, &scene, &applied) == MT_SUCCESS &&
          applied && scene.count == 65);
  REQUIRE(mt_editor_history_redo(h, &scene, &applied) == MT_SUCCESS &&
          applied && scene.count == 33 && scene.nodes[32].visible);
  REQUIRE(mt_editor_history_undo(h, &scene, &applied) == MT_SUCCESS &&
          applied && !scene.nodes[32].visible);
  scene.nodes[1].parent_id = 65;
  REQUIRE(mt_editor_history_push(h, &scene, 0) == MT_SUCCESS);
  REQUIRE(mt_editor_history_redo(h, &scene, &applied) == MT_SUCCESS &&
          !applied);
  REQUIRE(mt_editor_history_undo(h, &scene, &applied) == MT_SUCCESS &&
          applied && scene.nodes[1].parent_id == 0);
  REQUIRE(mt_editor_history_undo(h, &scene, &applied) == MT_SUCCESS &&
          applied && !scene.count);
  mt_editor_history_destroy(h);
  mt_editor_scene_free(&scene);
  return 0;
}

int main(void) {
  return measure(100) || measure(1000) || measure(10000) || measure(50000) ||
         check_branch();
}

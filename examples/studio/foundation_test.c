#include "editor_internal.h"
#include "outliner.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK_SCALE(expr)                                                      \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "Studio scale failure at %d: %s\n", __LINE__, #expr);    \
      return false;                                                            \
    }                                                                          \
  } while (0)

static bool check_large_scene(Studio *s) {
  enum { N = 10000 };
  MtEditorScene *scene = &s->app.scene;
  mt_editor_scene_init(scene);
  scene->nodes = calloc(N, sizeof *scene->nodes);
  CHECK_SCALE(scene->nodes);
  scene->capacity = scene->count = N;
  for (int i = 0; i < N; ++i)
    scene->nodes[i] = (MtEditorNode){.id = (uint64_t)(N - i),
                                     .name = "Block",
                                     .visible = true,
                                     .transform.scale = {1, 1}};
  CHECK_SCALE(studio_tree_order(s, scene, true) == N);
  TreeWorkspace *buffer = s->tree_workspace;
  for (int i = 0; i < N; i++)
    CHECK_SCALE(buffer[i].row.index == i);
  for (int i = 0; i < N - 1; i++)
    scene->nodes[i].parent_id = scene->nodes[i + 1].id;
  CHECK_SCALE(mt_editor_scene_validate(scene) == MT_SUCCESS);
  CHECK_SCALE(studio_tree_order(s, scene, true) == N &&
              s->tree_workspace == buffer);
  CHECK_SCALE(buffer[N - 1].row.depth == N - 1 && buffer[N - 1].row.index == 0);
  for (int i = 1; i <= 513; i++)
    studio_tree_toggle_collapse(s, (uint64_t)i);
  CHECK_SCALE(s->tree_collapsed_count == 513 &&
              studio_tree_order(s, scene, true) == 1);
  CHECK_SCALE(studio_tree_order(s, scene, false) == N);
  scene->nodes[N - 1].parent_id = N;
  CHECK_SCALE(mt_editor_scene_validate(scene) == MT_ERROR_INVALID_ARGUMENT);
  scene->nodes[N - 1].parent_id = 0;
  scene->nodes[0].id = 1;
  CHECK_SCALE(mt_editor_scene_validate(scene) == MT_ERROR_INVALID_ARGUMENT);
  scene->nodes[0].id = N;
  s->layout.viewport = (MtRect){0, 0, 800, 600};
  s->app.camera.zoom = 1;
  CHECK_SCALE(studio_sel_box(s, s->layout.viewport, false) == N);
  CHECK_SCALE(s->multi_sel[N - 1] == 1);
  for (int i = 0; i < 513; i++) {
    CHECK_SCALE(studio_pick_overlap_next(s, (MtVec2){0}) == (uint64_t)(N - i));
    studio_set_locked(s, (uint64_t)(513 - i), true);
  }
  CHECK_SCALE(s->locked_count == 513 && studio_is_locked(s, 513));
  CHECK_SCALE(studio_sel_box(s, s->layout.viewport, false) == N - 513);
  studio_set_locked(s, 257, false);
  CHECK_SCALE(!studio_is_locked(s, 257) && studio_is_locked(s, 258));
  puts("STUDIO_SCALE_OK nodes=10000 depth=9999 selected=10000 locks=513");
  return true;
}

bool studio_foundation_test(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) && studio_reserve_meta(s, 10000);
  if (ok) {
    s->node_meta[9999].node_id = 10000;
    ok = !studio_reserve_meta(s, SIZE_MAX) &&
         s->node_meta[9999].node_id == 10000 && check_large_scene(s);
  }
  studio_edit_free(s);
  mt_editor_scene_free(&s->app.scene);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

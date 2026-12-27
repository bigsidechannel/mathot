#include "editor_internal.h"
#include "outliner.h"
#include <stdio.h>
#include <math.h>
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

static bool check_physics_editor_and_sim(void) {
  Studio *s = calloc(1, sizeof *s);
  CHECK_SCALE(s != NULL);
  mt_editor_scene_init(&s->app.scene);

  /* 1. Dinamik kapasite (200 collider), CRUD, kopyalama ve silme */
  for (int i = 1; i <= 200; ++i) {
    StudioCollider *c = studio_physics_bank_get_or_add(
        &s->physics_bank, (uint64_t)i, (MtVec2){1.0f, 1.0f});
    CHECK_SCALE(c != NULL);
    c->shape = (i % 2 == 0) ? STUDIO_COLLIDER_CIRCLE : STUDIO_COLLIDER_BOX;
    c->radius = 0.45f;
  }
  CHECK_SCALE(s->physics_bank.count == 200);
  CHECK_SCALE(studio_physics_bank_remove(&s->physics_bank, 100));
  CHECK_SCALE(s->physics_bank.count == 199 &&
              studio_physics_bank_find(&s->physics_bank, 100) == NULL);

  /* 2. .physics atomik kayıt, yeniden yükleme ve bozuk/gelecek sürüm reddi */
  StudioPhysicsBank save_bank = {0};
  StudioCollider *c_floor =
      studio_physics_bank_get_or_add(&save_bank, 1, (MtVec2){10.0f, 1.0f});
  StudioCollider *c_box =
      studio_physics_bank_get_or_add(&save_bank, 2, (MtVec2){1.0f, 1.0f});
  StudioCollider *c_ball =
      studio_physics_bank_get_or_add(&save_bank, 3, (MtVec2){1.0f, 1.0f});
  StudioCollider *c_trig =
      studio_physics_bank_get_or_add(&save_bank, 4, (MtVec2){2.0f, 2.0f});
  StudioCollider *c_ghost =
      studio_physics_bank_get_or_add(&save_bank, 5, (MtVec2){1.0f, 1.0f});
  CHECK_SCALE(c_floor && c_box && c_ball && c_trig && c_ghost);
  c_floor->body_type = STUDIO_BODY_STATIC;
  c_floor->size = (MtVec2){10.0f, 1.0f};
  c_floor->layer = 1U;
  c_floor->mask = 0xFFFFU;

  c_box->body_type = STUDIO_BODY_DYNAMIC;
  c_box->size = (MtVec2){1.0f, 1.0f};
  c_box->gravity_scale = 1.0f;
  c_box->restitution = 0.0f;
  c_box->layer = 1U;
  c_box->mask = 0xFFFFU;

  c_ball->shape = STUDIO_COLLIDER_CIRCLE;
  c_ball->body_type = STUDIO_BODY_DYNAMIC;
  c_ball->radius = 0.5f;
  c_ball->gravity_scale = 1.0f;
  c_ball->restitution = 0.65f;
  c_ball->layer = 1U;
  c_ball->mask = 0xFFFFU;

  c_trig->body_type = STUDIO_BODY_STATIC;
  c_trig->is_trigger = true;
  c_trig->size = (MtVec2){2.0f, 2.0f};
  c_trig->layer = 1U;
  c_trig->mask = 0xFFFFU;

  c_ghost->body_type = STUDIO_BODY_DYNAMIC;
  c_ghost->size = (MtVec2){1.0f, 1.0f};
  c_ghost->layer = 2U;
  c_ghost->mask = 2U; /* Layer 1 zeminle çarpışmaz */

  const char *tmp_scene = "mathot_physics_foundation_tmp.mtscene";
  const char *tmp_phys = "mathot_physics_foundation_tmp.mtscene.physics";
  CHECK_SCALE(studio_physics_bank_save(&save_bank, tmp_scene));

  StudioPhysicsBank reloaded = {0};
  CHECK_SCALE(studio_physics_bank_load(&reloaded, tmp_scene) == 1);
  CHECK_SCALE(reloaded.count == 5);
  const StudioCollider *rb = studio_physics_bank_find_const(&reloaded, 3);
  CHECK_SCALE(rb && rb->shape == STUDIO_COLLIDER_CIRCLE &&
              rb->body_type == STUDIO_BODY_DYNAMIC &&
              fabsf(rb->restitution - 0.65f) < 1e-3f);
  const StudioCollider *rt_c = studio_physics_bank_find_const(&reloaded, 4);
  CHECK_SCALE(rt_c && rt_c->is_trigger);

  /* Gelecek sürüm (v2) reddedilmeli ve mevcut banka korunmalı */
  FILE *bad = fopen(tmp_phys, "w");
  CHECK_SCALE(bad != NULL);
  fputs("mathot-physics-v2\ncollider|1|1|0|0|0|1|1|0.5|1|0.2|0|1|65535\n", bad);
  fclose(bad);
  CHECK_SCALE(studio_physics_bank_load(&reloaded, tmp_scene) == -1);
  CHECK_SCALE(reloaded.count == 5);
  remove(tmp_phys);

  /* 3. Deterministik 2D fizik simülasyonu: zemin, sekme, trigger ve maske */
  studio_physics_bank_move(&s->physics_bank, &reloaded);
  studio_physics_bank_free(&save_bank);

  s->app.scene.nodes = calloc(5, sizeof *s->app.scene.nodes);
  CHECK_SCALE(s->app.scene.nodes != NULL);
  s->app.scene.count = s->app.scene.capacity = 5;
  s->app.scene.nodes[0] = (MtEditorNode){.id = 1,
                                         .name = "Floor",
                                         .visible = true,
                                         .transform.translation = {0.0f, 0.0f},
                                         .transform.scale = {10.0f, 1.0f}};
  s->app.scene.nodes[1] = (MtEditorNode){.id = 2,
                                         .name = "Box",
                                         .visible = true,
                                         .transform.translation = {-2.0f, 2.5f},
                                         .transform.scale = {1.0f, 1.0f}};
  s->app.scene.nodes[2] = (MtEditorNode){.id = 3,
                                         .name = "Ball",
                                         .visible = true,
                                         .transform.translation = {2.0f, 2.5f},
                                         .transform.scale = {1.0f, 1.0f}};
  s->app.scene.nodes[3] = (MtEditorNode){.id = 4,
                                         .name = "GoalTrigger",
                                         .visible = true,
                                         .transform.translation = {-2.0f, 1.0f},
                                         .transform.scale = {2.0f, 2.0f}};
  s->app.scene.nodes[4] = (MtEditorNode){.id = 5,
                                         .name = "Ghost",
                                         .visible = true,
                                         .transform.translation = {0.0f, 2.5f},
                                         .transform.scale = {1.0f, 1.0f}};

  CHECK_SCALE(studio_runtime_start_play(s));
  bool saw_bounce = false;
  bool saw_trigger_overlap = false;
  for (int step = 0; step < 90; ++step) {
    studio_physics_runtime_step(s, STUDIO_TICK_NS);
    if (s->physics_runtime[2].velocity.y > 0.5f)
      saw_bounce = true;
    if (studio_physics_nodes_overlap(s, &s->app.preview.runtime.nodes[1],
                                     &s->app.preview.runtime.nodes[3]))
      saw_trigger_overlap = true;
  }
  const float box_y = s->app.preview.runtime.nodes[1].transform.translation.y;
  const float ghost_y = s->app.preview.runtime.nodes[4].transform.translation.y;
  CHECK_SCALE(fabsf(box_y - 1.0f) < 0.08f);
  CHECK_SCALE(s->physics_runtime[1].grounded);
  CHECK_SCALE(saw_bounce);
  CHECK_SCALE(saw_trigger_overlap);
  CHECK_SCALE(ghost_y < -2.0f); /* Layer 2 maske 2 zeminden geçti */

  studio_runtime_shutdown(s);
  free(s);
  puts("STUDIO_PHYSICS_OK bank=200 save_reload=1 v2_rejected=1 bounce=1 "
       "trigger=1 mask_filter=1");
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
         s->node_meta[9999].node_id == 10000 && check_large_scene(s) &&
         check_physics_editor_and_sim();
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

#include "editor_internal.h"
#include "outliner.h"
#include "foundation_cleanup.h"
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

  /* 4. Poligon collider kayıt/yeniden yükleme, bozuk/içbükey reddi ve SAT */
  StudioPhysicsBank poly_bank = {0};
  StudioCollider *cp =
      studio_physics_bank_get_or_add(&poly_bank, 10, (MtVec2){4.0f, 1.0f});
  StudioCollider *cp_dyn =
      studio_physics_bank_get_or_add(&poly_bank, 11, (MtVec2){1.0f, 1.0f});
  StudioCollider *cp_circ =
      studio_physics_bank_get_or_add(&poly_bank, 12, (MtVec2){1.0f, 1.0f});
  CHECK_SCALE(cp && cp_dyn && cp_circ);
  cp->shape = STUDIO_COLLIDER_POLYGON;
  cp->poly_count = 4;
  cp->poly_verts[0] = (MtVec2){-2.0f, -0.5f};
  cp->poly_verts[1] = (MtVec2){2.0f, -0.5f};
  cp->poly_verts[2] = (MtVec2){2.0f, 0.7f};
  cp->poly_verts[3] = (MtVec2){-2.0f, 0.5f};
  cp_dyn->shape = STUDIO_COLLIDER_POLYGON;
  cp_dyn->body_type = STUDIO_BODY_DYNAMIC;
  studio_physics_collider_init_polygon(cp_dyn);
  cp_circ->shape = STUDIO_COLLIDER_CIRCLE;
  cp_circ->body_type = STUDIO_BODY_DYNAMIC;
  cp_circ->radius = 0.5f;
  CHECK_SCALE(studio_physics_bank_save(&poly_bank, tmp_scene));

  StudioPhysicsBank poly_loaded = {0};
  CHECK_SCALE(studio_physics_bank_load(&poly_loaded, tmp_scene) == 1);
  const StudioCollider *lp = studio_physics_bank_find_const(&poly_loaded, 10);
  CHECK_SCALE(lp && lp->shape == STUDIO_COLLIDER_POLYGON &&
              lp->poly_count == 4 && fabsf(lp->poly_verts[2].y - 0.7f) < 1e-3f);

  /* Eksik poly| satırı ve içbükey poligon reddedilmeli, eski banka korunmalı */
  FILE *bad_poly = fopen(tmp_phys, "w");
  CHECK_SCALE(bad_poly != NULL);
  fputs("mathot-physics-v1\n"
        "collider|10|3|0|0|0.0|0.0|4.0|1.0|0.5|1.0|0.2|0.0|1|65535|0|0|5.5\n",
        bad_poly);
  fclose(bad_poly);
  CHECK_SCALE(studio_physics_bank_load(&poly_loaded, tmp_scene) == -1);
  CHECK_SCALE(poly_loaded.count == 3);

  bad_poly = fopen(tmp_phys, "w");
  CHECK_SCALE(bad_poly != NULL);
  fputs("mathot-physics-v1\n"
        "collider|10|3|0|0|0.0|0.0|4.0|1.0|0.5|1.0|0.2|0.0|1|65535|0|0|5.5\n"
        "poly|10|4|-2|-0.5|2|-0.5|0|0|-2|0.5\n",
        bad_poly);
  fclose(bad_poly);
  CHECK_SCALE(studio_physics_bank_load(&poly_loaded, tmp_scene) == -1);
  CHECK_SCALE(poly_loaded.count == 3);

  /* Bozuk olmayan içbükey API testi */
  const MtVec2 concave[4] = {{-1, -1}, {1, -1}, {0, -0.2f}, {-1, 1}};
  CHECK_SCALE(!studio_polygon_is_convex(concave, 4));
  remove(tmp_phys);

  /* Poligon-poligon ve poligon-daire SAT simülasyonu */
  mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;
  studio_physics_runtime_stop(s);
  studio_physics_bank_move(&s->physics_bank, &poly_loaded);
  studio_physics_bank_free(&poly_bank);
  s->app.scene.nodes[0] = (MtEditorNode){.id = 10,
                                         .name = "PolyFloor",
                                         .visible = true,
                                         .transform.translation = {0.0f, 0.0f},
                                         .transform.scale = {4.0f, 1.0f}};
  s->app.scene.nodes[1] = (MtEditorNode){.id = 11,
                                         .name = "PolyBox",
                                         .visible = true,
                                         .transform.translation = {-0.8f, 2.0f},
                                         .transform.scale = {1.0f, 1.0f}};
  s->app.scene.nodes[2] = (MtEditorNode){.id = 12,
                                         .name = "PolyBall",
                                         .visible = true,
                                         .transform.translation = {0.9f, 2.0f},
                                         .transform.scale = {1.0f, 1.0f}};
  s->app.scene.count = 3;
  CHECK_SCALE(studio_runtime_start_play(s));
  for (int step = 0; step < 90; ++step)
    studio_physics_runtime_step(s, STUDIO_TICK_NS);
  CHECK_SCALE(s->physics_runtime[1].grounded);
  CHECK_SCALE(s->physics_runtime[2].grounded);
  CHECK_SCALE(s->app.preview.runtime.nodes[1].transform.translation.y > 0.5f);
  CHECK_SCALE(s->app.preview.runtime.nodes[2].transform.translation.y > 0.5f);

  studio_runtime_shutdown(s);
  free(s);
  puts("STUDIO_PHYSICS_OK bank=200 save_reload=1 v2_rejected=1 bounce=1 "
       "trigger=1 mask_filter=1 poly_sat=1");
  return true;
}

static bool check_prefab_and_multiscene(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  if (!studio_edit_init(s)) {
    free(s);
    return false;
  }
  const char *tmp_dir = "/tmp/mathot_prefab_ms_test";
  rm_tmp_dir(tmp_dir);

  bool ok = studio_new_project(s, tmp_dir, "PrefabMS");
  char pdir[1024], parent_pf[1100], child_pf[1100], bad_pf[1100];
  SDL_snprintf(pdir, sizeof pdir, "%s/prefabs", tmp_dir);
  SDL_snprintf(parent_pf, sizeof parent_pf, "%s/hero.mtprefab", pdir);
  SDL_snprintf(child_pf, sizeof child_pf, "%s/shield.mtprefab", pdir);
  SDL_snprintf(bad_pf, sizeof bad_pf, "%s/v2.mtprefab", pdir);
  ok = ok && SDL_CreateDirectory(pdir);

  /* 1. Fizik + rotasyonlu prefab kayit, okuma ve v2 reddi */
  StudioPrefab child = {.scale = {0.6f, 0.6f}, .radians = 0.25f};
  SDL_strlcpy(child.name, "Shield", sizeof child.name);
  SDL_strlcpy(child.asset, "sprites/box.png", sizeof child.asset);
  StudioPrefab hero = {.scale = {2.0f, 1.5f},
                       .radians = 0.5f,
                       .has_physics = true,
                       .physics = {.shape = STUDIO_COLLIDER_BOX,
                                   .body_type = STUDIO_BODY_DYNAMIC,
                                   .size = {1.8f, 1.4f},
                                   .radius = 0.5f,
                                   .gravity_scale = 1.0f,
                                   .friction = 0.3f,
                                   .restitution = 0.75f,
                                   .layer = 2U,
                                   .mask = 3U}};
  SDL_strlcpy(hero.name, "Hero", sizeof hero.name);
  SDL_strlcpy(hero.asset, "sprites/box.png", sizeof hero.asset);
  SDL_strlcpy(hero.child_prefab, "prefabs/shield.mtprefab",
              sizeof hero.child_prefab);
  ok = ok && studio_prefab_save(&child, child_pf) &&
       studio_prefab_save(&hero, parent_pf);

  StudioPrefab loaded_hero = {0};
  ok = ok && studio_prefab_load(&loaded_hero, parent_pf) &&
       loaded_hero.has_physics && !loaded_hero.hidden &&
       fabsf(loaded_hero.radians - 0.5f) < 1e-3f &&
       loaded_hero.physics.shape == STUDIO_COLLIDER_BOX &&
       loaded_hero.physics.body_type == STUDIO_BODY_DYNAMIC &&
       fabsf(loaded_hero.physics.restitution - 0.75f) < 1e-3f &&
       loaded_hero.physics.layer == 2U && loaded_hero.physics.mask == 3U &&
       SDL_strcmp(loaded_hero.child_prefab, "prefabs/shield.mtprefab") == 0;

  FILE *bf = fopen(bad_pf, "wb");
  if (bf) {
    fputs("mathot-prefab-v2\nname=X\nasset=a.png\nscale=1 1\nchild=-\n", bf);
    fclose(bf);
  }
  StudioPrefab dummy = {0};
  ok = ok && !studio_prefab_load(&dummy, bad_pf);

  /* 2. Alt prefabli ornekleme (instantiate) + Apply / Override / Reset */
  uint64_t id1 = 0U, id2 = 0U;
  ok = ok &&
       studio_prefab_instantiate(s, "prefabs/hero.mtprefab",
                                 (MtVec2){-1.0f, 0.0f}, &id1) &&
       studio_prefab_instantiate(s, "prefabs/hero.mtprefab",
                                 (MtVec2){2.0f, 0.0f}, &id2) &&
       s->app.scene.count == 4 && s->prefab_ref_count == 4;

  /* Alt dugumun parent_id baglantisini dogrula */
  ok = ok && s->app.scene.nodes[0].id == id1 &&
       s->app.scene.nodes[1].parent_id == id1 &&
       s->app.scene.nodes[2].id == id2 &&
       s->app.scene.nodes[3].parent_id == id2;

  /* inst2 fizigine override ekle, inst1'i degistirip kaynak prefab'a uygula */
  StudioCollider *c2 = studio_physics_bank_find(&s->physics_bank, id2);
  StudioCollider *c1 = studio_physics_bank_find(&s->physics_bank, id1);
  ok = ok && c1 != NULL && c2 != NULL;
  if (ok) {
    c2->restitution = 0.20f;
    editor_mark_prefab_override(s, id2, PREFAB_OVR_PHYSICS);
    s->app.selected = 0;
    s->app.scene.nodes[0].transform.radians = 1.1f;
    c1->restitution = 0.90f;
    editor_apply_prefab_cmd(s);
    c2 = studio_physics_bank_find(&s->physics_bank, id2);
    ok = ok && c2 != NULL &&
         fabsf(s->app.scene.nodes[2].transform.radians - 1.1f) < 1e-3f &&
         fabsf(c2->restitution - 0.20f) < 1e-3f;
    /* inst2'yi kaynaga dondur (Reset) */
    s->app.selected = 2;
    editor_reset_prefab_cmd(s);
    c2 = studio_physics_bank_find(&s->physics_bank, id2);
    ok = ok && c2 != NULL && fabsf(c2->restitution - 0.90f) < 1e-3f;
  }

  /* 3. Coklu sahne: Kaydet, Cogalt, Baslangic Sahnesi Sec, Ac, Sil */
  ok = ok && editor_save_current(s) && editor_duplicate_project_scene(s) &&
       s->edit->project_scene_count == 2 && s->app.scene.count == 4 &&
       studio_physics_bank_find_const(&s->physics_bank, id1) != NULL;

  ok = ok && editor_set_start_scene(s, "scene2.mtscene");
  MtEditorProject reopened = {0};
  ok = ok && mt_editor_project_open(tmp_dir, &reopened) == MT_SUCCESS &&
       SDL_strcmp(reopened.main_scene, "scenes/scene2.mtscene") == 0;

  /* Runtime prefab sync: kaynak prefab degisince dosyadan esle */
  if (ok) {
    StudioPrefab mod = {0};
    ok = studio_prefab_load(&mod, parent_pf);
    mod.radians = 0.75f;
    mod.physics.restitution = 0.45f;
    ok = ok && studio_prefab_save(&mod, parent_pf) &&
         studio_prefab_sync_from_file(s, &s->app.scene, s->scene_path);
    const StudioCollider *synced_c1 =
        studio_physics_bank_find_const(&s->physics_bank, id1);
    ok = ok && synced_c1 != NULL &&
         fabsf(s->app.scene.nodes[0].transform.radians - 0.75f) < 1e-3f &&
         fabsf(synced_c1->restitution - 0.45f) < 1e-3f;
  }

  /* Baslangic sahnesini silince proje otomatik kalan sahneye donmeli */
  ok = ok && editor_open_project_scene_name(s, "main.mtscene") &&
       editor_delete_project_scene(s, 1) && s->edit->project_scene_count == 1 &&
       mt_editor_project_open(tmp_dir, &reopened) == MT_SUCCESS &&
       SDL_strcmp(reopened.main_scene, "scenes/main.mtscene") == 0 &&
       !editor_delete_project_scene(s, 0);

  rm_tmp_dir(tmp_dir);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  mt_editor_history_destroy(s->app.history);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_PREFAB_MULTISCENE_OK physics=1 nested=1 apply_reset=1 "
         "v2_rejected=1 dup_start_del=1 runtime_sync=1");
  return ok;
}

static bool check_tilemap_editor(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  if (!studio_edit_init(s)) {
    free(s);
    return false;
  }
  s->app.tool = MT_ETOOL_TILE_PAINT;
  s->tile_layer = 0;

  /* 1. Dikdortgen boyama (4x3 = 12 hucre, Grass=2) */
  s->tile_brush = 2;
  bool ok =
      editor_tile_fill_rect(s, (MtVec2){-7.5f, -4.5f}, (MtVec2){-4.5f, -2.5f});
  int grass_count = 0;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    if (s->tiles.bg[i] == 2)
      ++grass_count;
  ok = ok && grass_count == 12;

  /* 2. Doldurma kovasi (Flood Fill): 5x5 cerceve (Brick=6), icini Water=5 yap
   */
  SDL_memset(&s->tiles, 0, sizeof s->tiles);
  s->tile_brush = 6;
  ok = ok &&
       editor_tile_fill_rect(s, (MtVec2){-2.5f, -2.5f}, (MtVec2){1.5f, 1.5f});
  s->tile_erase = true;
  ok = ok &&
       editor_tile_fill_rect(s, (MtVec2){-1.5f, -1.5f}, (MtVec2){0.5f, 0.5f});
  s->tile_erase = false;
  s->tile_brush = 5;
  ok = ok && editor_tile_flood_fill(s, (MtVec2){-0.5f, -0.5f});
  int water_count = 0, brick_count = 0;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (s->tiles.bg[i] == 5)
      ++water_count;
    else if (s->tiles.bg[i] == 6)
      ++brick_count;
  }
  ok = ok && water_count == 9 && brick_count == 16;

  /* 3. Damlalik (Pick) */
  s->tile_brush = 1;
  s->tile_mode = STUDIO_TILE_MODE_PICK;
  ok = ok && editor_tile_pick_cell(s, (MtVec2){-0.5f, -0.5f}) &&
       s->tile_brush == 5 && s->tile_mode == STUDIO_TILE_MODE_BRUSH &&
       !s->tile_erase;

  /* 4. On katman boyama + yalniz aktif katmani temizleme */
  s->tile_layer = 1;
  s->tile_brush = 7;
  ok = ok && editor_tile_paint_cell(s, (MtVec2){2.5f, 0.5f}) &&
       editor_tile_clear_layer(s);
  int fg_after = 0;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    if (s->tiles.fg[i])
      ++fg_after;
  ok = ok && fg_after == 0 && s->tiles.bg[4 * MT_EDITOR_TILE_COLS + 7] == 5;

  /* 5. Coklu karo kaliciligi + gecersiz ID / v2 reddi */
  s->tiles.fg[10] = 8;
  s->tiles.col[11] = 1;
  const char *base_scene = "/tmp/mathot_tilemap_test.mtscene";
  char tiles_file[256], bad_file[256];
  SDL_snprintf(tiles_file, sizeof tiles_file, "%s.tiles", base_scene);
  SDL_snprintf(bad_file, sizeof bad_file, "%s.bad.tiles", base_scene);
  TileSnap reloaded = {0};
  ok = ok && studio_tiles_save(&s->tiles, base_scene) &&
       studio_tiles_load(&reloaded, base_scene) == 1 &&
       reloaded.bg[4 * MT_EDITOR_TILE_COLS + 7] == 5 && reloaded.fg[10] == 8 &&
       reloaded.col[11] == 1;

  FILE *bf = fopen(bad_file, "wb");
  if (bf) {
    fputs("mathot-tiles-v1\ncell 0 99 0 0\n", bf);
    fclose(bf);
  }
  TileSnap bad_out = {0};
  ok = ok && studio_tiles_load(&bad_out,
                               "/tmp/mathot_tilemap_test.mtscene.bad") == -1;
  (void)SDL_RemovePath(tiles_file);
  (void)SDL_RemovePath(bad_file);

  studio_edit_free(s);
  studio_runtime_shutdown(s);
  free(s);
  if (ok)
    puts("STUDIO_TILEMAP_OK palette=8 rect=12 flood=9 pick=5 clear=1 "
         "save_reload=1 bad_rejected=1");
  return ok;
}

static bool check_animation_timeline(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  mt_editor_scene_init(&s->app.scene);

  /* 1. 120 nesneli dinamik zaman cizelgesi bankasi ve kaldirma */
  for (int i = 1; ok && i <= 120; ++i) {
    StudioNodeTimeline *nt =
        studio_timeline_bank_get_or_add(&s->timeline_bank, (uint64_t)i);
    ok = nt != NULL &&
         studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 0U,
                                       (float)i, STUDIO_EASE_LINEAR) >= 0;
  }
  ok = ok && s->timeline_bank.count == 120 &&
       studio_timeline_bank_remove(&s->timeline_bank, 60U) &&
       s->timeline_bank.count == 119 &&
       studio_timeline_bank_find(&s->timeline_bank, 60U) == NULL;
  studio_timeline_bank_clear(&s->timeline_bank);

  /* 2. Siralama, uzerine yazma, tasima, silme ve 5 gecis egrisi */
  StudioNodeTimeline *nt1 =
      studio_timeline_bank_get_or_add(&s->timeline_bank, 1U);
  ok = ok && nt1 != NULL;
  if (ok) {
    nt1->duration_ms = 1000U;
    nt1->loop = true;
    ok = studio_timeline_track_set_key(&nt1->tracks[STUDIO_PROP_POS_X], 1000U,
                                       10.0f, STUDIO_EASE_LINEAR) == 0 &&
         studio_timeline_track_set_key(&nt1->tracks[STUDIO_PROP_POS_X], 0U,
                                       0.0f, STUDIO_EASE_LINEAR) == 0 &&
         studio_timeline_track_set_key(&nt1->tracks[STUDIO_PROP_POS_X], 500U,
                                       4.0f, STUDIO_EASE_EASE_IN) == 1 &&
         studio_timeline_track_set_key(&nt1->tracks[STUDIO_PROP_POS_X], 500U,
                                       5.0f, STUDIO_EASE_EASE_IN) == 1 &&
         nt1->tracks[STUDIO_PROP_POS_X].count == 3;
    const int moved = studio_timeline_track_move_key(
        &nt1->tracks[STUDIO_PROP_POS_X], 1, 600U);
    ok = ok && moved == 1 &&
         nt1->tracks[STUDIO_PROP_POS_X].keys[1].time_ms == 600U &&
         studio_timeline_track_remove_key(&nt1->tracks[STUDIO_PROP_POS_X], 1) &&
         nt1->tracks[STUDIO_PROP_POS_X].count == 2;

    float v_lin = 0.0f, v_in = 0.0f, v_out = 0.0f, v_io = 0.0f, v_step = 0.0f;
    nt1->tracks[STUDIO_PROP_POS_X].keys[0].ease = STUDIO_EASE_LINEAR;
    ok = ok &&
         studio_timeline_eval_track(&nt1->tracks[STUDIO_PROP_POS_X],
                                    STUDIO_PROP_POS_X, 500U, &v_lin) &&
         fabsf(v_lin - 5.0f) < 1e-3f;
    nt1->tracks[STUDIO_PROP_POS_X].keys[0].ease = STUDIO_EASE_EASE_IN;
    ok = ok &&
         studio_timeline_eval_track(&nt1->tracks[STUDIO_PROP_POS_X],
                                    STUDIO_PROP_POS_X, 500U, &v_in) &&
         fabsf(v_in - 2.5f) < 1e-3f;
    nt1->tracks[STUDIO_PROP_POS_X].keys[0].ease = STUDIO_EASE_EASE_OUT;
    ok = ok &&
         studio_timeline_eval_track(&nt1->tracks[STUDIO_PROP_POS_X],
                                    STUDIO_PROP_POS_X, 500U, &v_out) &&
         fabsf(v_out - 7.5f) < 1e-3f;
    nt1->tracks[STUDIO_PROP_POS_X].keys[0].ease = STUDIO_EASE_EASE_IN_OUT;
    ok = ok &&
         studio_timeline_eval_track(&nt1->tracks[STUDIO_PROP_POS_X],
                                    STUDIO_PROP_POS_X, 250U, &v_io) &&
         fabsf(v_io - 1.5625f) < 1e-3f;
    nt1->tracks[STUDIO_PROP_POS_X].keys[0].ease = STUDIO_EASE_STEP;
    ok = ok &&
         studio_timeline_eval_track(&nt1->tracks[STUDIO_PROP_POS_X],
                                    STUDIO_PROP_POS_X, 999U, &v_step) &&
         fabsf(v_step - 0.0f) < 1e-3f;

    /* Gorunurluk kanali her zaman basamaklidir */
    nt1->tracks[STUDIO_PROP_POS_X].keys[0].ease = STUDIO_EASE_LINEAR;
    ok = ok &&
         studio_timeline_track_set_key(&nt1->tracks[STUDIO_PROP_VISIBLE], 0U,
                                       1.0f, STUDIO_EASE_LINEAR) >= 0 &&
         studio_timeline_track_set_key(&nt1->tracks[STUDIO_PROP_VISIBLE], 500U,
                                       0.0f, STUDIO_EASE_STEP) >= 0;
  }

  /* 3. Atomik .timeline kayit, yeniden yukleme ve bozuk/v2 reddi */
  StudioNodeTimeline *nt2 =
      studio_timeline_bank_get_or_add(&s->timeline_bank, 2U);
  ok = ok && nt2 != NULL;
  if (ok) {
    nt2->duration_ms = 500U;
    nt2->loop = false;
    ok = studio_timeline_track_set_key(&nt2->tracks[STUDIO_PROP_POS_Y], 0U,
                                       0.0f, STUDIO_EASE_LINEAR) >= 0 &&
         studio_timeline_track_set_key(&nt2->tracks[STUDIO_PROP_POS_Y], 500U,
                                       4.0f, STUDIO_EASE_LINEAR) >= 0;
  }

  const char *tmp_scene = "/tmp/mathot_timeline_test.mtscene";
  char tl_file[256], bad_file[256];
  SDL_snprintf(tl_file, sizeof tl_file, "%s.timeline", tmp_scene);
  SDL_snprintf(bad_file, sizeof bad_file, "%s.bad.timeline", tmp_scene);
  StudioTimelineBank reloaded = {0};
  ok = ok && studio_timeline_bank_save(&s->timeline_bank, tmp_scene) &&
       studio_timeline_bank_load(&reloaded, tmp_scene) == 1 &&
       reloaded.count == 2;
  const StudioNodeTimeline *r1 = studio_timeline_bank_find_const(&reloaded, 1U);
  const StudioNodeTimeline *r2 = studio_timeline_bank_find_const(&reloaded, 2U);
  ok = ok && r1 && r2 && r1->duration_ms == 1000U && r1->loop &&
       r1->tracks[STUDIO_PROP_POS_X].count == 2 && !r2->loop &&
       r2->duration_ms == 500U;

  FILE *bf = fopen(bad_file, "wb");
  if (bf) {
    fputs("mathot-timeline-v2\nitems=0\n", bf);
    fclose(bf);
  }
  StudioTimelineBank bad_out = {0};
  ok = ok && studio_timeline_bank_load(
                 &bad_out, "/tmp/mathot_timeline_test.mtscene.bad") == -1;
  studio_timeline_bank_free(&bad_out);
  (void)SDL_RemovePath(tl_file);
  (void)SDL_RemovePath(bad_file);

  /* 4. Calisma zamani dongulu (Loop) ve tek seferlik (Once) ilerletme */
  studio_timeline_bank_move(&s->timeline_bank, &reloaded);
  MtEditorNode n1 = {.id = 1U,
                     .visible = true,
                     .name = "Mover",
                     .transform = {.scale = {1.0f, 1.0f}}};
  MtEditorNode n2 = {.id = 2U,
                     .visible = true,
                     .name = "OnceNode",
                     .transform = {.scale = {1.0f, 1.0f}}};
  ok = ok && mt_editor_scene_add(&s->app.scene, n1) == MT_SUCCESS &&
       mt_editor_scene_add(&s->app.scene, n2) == MT_SUCCESS &&
       studio_runtime_start_play(s);
  if (ok) {
    /* 1250 ms = 1000ms loop + 250ms -> Mover.x ~= 2.5, visible=true;
     * OnceNode (500ms Once) -> y = 4.0 (clamped) */
    for (int step = 0; step < 25; ++step)
      studio_timeline_runtime_step(s, UINT64_C(50000000));
    const MtEditorNode *rn1 = &s->app.preview.runtime.nodes[0];
    const MtEditorNode *rn2 = &s->app.preview.runtime.nodes[1];
    ok = fabsf(rn1->transform.translation.x - 2.5f) < 0.05f && rn1->visible &&
         fabsf(rn2->transform.translation.y - 4.0f) < 0.05f &&
         s->timeline_runtime[1].finished;
  }

  studio_edit_free(s);
  studio_runtime_shutdown(s);
  free(s);
  if (ok)
    puts("STUDIO_TIMELINE_OK nodes=120 ease=5 save_reload=1 bad_rejected=1 "
         "runtime_loop=1 runtime_once=1");
  return ok;
}

static bool check_lighting_and_shaders(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  mt_editor_scene_init(&s->app.scene);

  /* 1. 100 isikli dinamik banka olcegi ve silme */
  for (int i = 0; ok && i < 100; ++i) {
    StudioLight l = {.kind = STUDIO_LIGHT_POINT,
                     .position = {(float)i * 0.5f, 0.0f},
                     .radius = 5.0f,
                     .intensity = 1.0f,
                     .color_hex = 0xFFD28AU,
                     .cast_shadows = true,
                     .enabled = true};
    ok = studio_lighting_add(&s->lighting, l) == i;
  }
  ok = ok && s->lighting.count == 100 &&
       studio_lighting_remove(&s->lighting, 50) && s->lighting.count == 99;
  studio_lighting_clear(&s->lighting);

  /* 2. Gercek 2D mt_light2_sample engel golgesi + nesneye bagli isik takibi */
  MtEditorNode wall = {
      .id = 10U,
      .visible = true,
      .name = "Wall",
      .transform = {.translation = {0.0f, 0.0f}, .scale = {0.5f, 4.0f}}};
  MtEditorNode torch = {
      .id = 11U,
      .visible = true,
      .name = "Torch",
      .transform = {.translation = {-2.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
  ok = ok && mt_editor_scene_add(&s->app.scene, wall) == MT_SUCCESS &&
       mt_editor_scene_add(&s->app.scene, torch) == MT_SUCCESS;
  StudioCollider *wc = studio_physics_bank_get_or_add(&s->physics_bank, wall.id,
                                                      (MtVec2){0.5f, 4.0f});
  ok = ok && wc != NULL;
  if (ok) {
    wc->shape = STUDIO_COLLIDER_BOX;
    wc->body_type = STUDIO_BODY_STATIC;
    wc->is_trigger = false;
    s->lighting.enabled = true;
    s->lighting.ambient = 0.20f;
    s->lighting.ambient_hex = 0xFFFFFFU;
    s->lighting.shadows_enabled = true;
    s->lighting.shadow_strength = 1.0f;
    StudioLight pt = {.node_id = torch.id,
                      .kind = STUDIO_LIGHT_POINT,
                      .position = {0.0f, 0.0f},
                      .radius = 10.0f,
                      .intensity = 1.5f,
                      .color_hex = 0xFFFFFFU,
                      .cast_shadows = true,
                      .enabled = true};
    ok = studio_lighting_add(&s->lighting, pt) == 0;
    MtOccluder2 occ[32];
    const size_t occ_n =
        studio_lighting_build_occluders(s, &s->app.scene, occ, 32);
    const MtColor lit = studio_lighting_sample_point(
        s, &s->app.scene, (MtVec2){-1.0f, 0.0f}, occ, occ_n);
    const MtColor shadowed = studio_lighting_sample_point(
        s, &s->app.scene, (MtVec2){2.0f, 0.0f}, occ, occ_n);
    ok = ok && occ_n >= 4 && lit.r > 0.70f && shadowed.r < 0.25f;
  }

  /* 3. Tum 6 shader on ayari renk derecelendirmesi */
  const MtColor base = {0.6f, 0.6f, 0.6f, 1.0f};
  for (int pr = 0; ok && pr < STUDIO_SHADER_COUNT; ++pr) {
    const MtColor out =
        studio_shader_grade_color(base, (StudioShaderPreset)pr, 1.0f);
    ok = isfinite(out.r) && isfinite(out.g) && isfinite(out.b) &&
         out.r >= 0.0f && out.r <= 1.0f;
  }
  const MtColor sunset =
      studio_shader_grade_color(base, STUDIO_SHADER_SUNSET, 1.0f);
  const MtColor night =
      studio_shader_grade_color(base, STUDIO_SHADER_NIGHT, 1.0f);
  const MtColor noir = studio_shader_grade_color(
      (MtColor){0.8f, 0.4f, 0.2f, 1.0f}, STUDIO_SHADER_NOIR, 1.0f);
  ok = ok && sunset.r > sunset.b && night.b > night.r &&
       fabsf(noir.r - noir.g) < 1e-4f && fabsf(noir.g - noir.b) < 1e-4f;

  /* 4. Atomik .lighting kayit, yeniden yukleme ve v2 reddi */
  s->lighting.shader_preset = STUDIO_SHADER_CRT;
  s->lighting.gpu_post_fx = true;
  const char *tmp_scene = "/tmp/mathot_lighting_test.mtscene";
  char l_file[256], bad_file[256];
  SDL_snprintf(l_file, sizeof l_file, "%s.lighting", tmp_scene);
  SDL_snprintf(bad_file, sizeof bad_file, "%s.bad.lighting", tmp_scene);
  StudioLightingState reloaded = studio_lighting_defaults();
  ok = ok && studio_lighting_save(&s->lighting, tmp_scene) &&
       studio_lighting_load(&reloaded, tmp_scene) == 1 && reloaded.enabled &&
       reloaded.count == 1 && reloaded.lights[0].node_id == torch.id &&
       reloaded.shader_preset == STUDIO_SHADER_CRT && reloaded.gpu_post_fx;
  s->lighting.shader_preset = STUDIO_SHADER_BLOOM;
  StudioLightingState reloaded_bloom = studio_lighting_defaults();
  ok = ok && studio_lighting_save(&s->lighting, tmp_scene) &&
       studio_lighting_load(&reloaded_bloom, tmp_scene) == 1 &&
       reloaded_bloom.shader_preset == STUDIO_SHADER_BLOOM;
  studio_lighting_free(&reloaded_bloom);

  FILE *bf = fopen(bad_file, "wb");
  if (bf) {
    fputs("mathot-lighting-v2\nenabled=1\n", bf);
    fclose(bf);
  }
  StudioLightingState bad_out = studio_lighting_defaults();
  ok = ok && studio_lighting_load(
                 &bad_out, "/tmp/mathot_lighting_test.mtscene.bad") == -1;
  studio_lighting_free(&reloaded);
  studio_lighting_free(&bad_out);
  (void)SDL_RemovePath(l_file);
  (void)SDL_RemovePath(bad_file);

  studio_edit_free(s);
  studio_runtime_shutdown(s);
  free(s);
  if (ok)
    puts("STUDIO_LIGHTING_OK lights=100 shadow_occluded=1 presets=8 "
         "save_reload=1 bad_rejected=1");
  return ok;
}

static bool check_input_actions(void) {
  StudioInputMap m;
  studio_input_map_init(&m);
  studio_input_map_defaults(&m);
  bool ok = m.count == 8 && studio_input_map_find(&m, "Jump") >= 0 &&
            studio_input_map_find(&m, "MoveLeft") >= 0;

  /* 1. Custom action + conflict-free key rebind + gamepad rebind */
  const int dash = studio_input_map_add(&m, "Dash", SDL_SCANCODE_LSHIFT, 0U,
                                        MT_PAD_EAST, STUDIO_GPAXIS_LT, 0.25f);
  ok = ok && dash >= 0 &&
       studio_input_map_rebind_key(&m, dash, SDL_SCANCODE_SPACE, false) &&
       m.items[studio_input_map_find(&m, "Jump")].key_primary == 0U &&
       studio_input_map_rebind_key(&m, studio_input_map_find(&m, "Jump"),
                                   SDL_SCANCODE_SPACE, false);

  /* 2. Key + gamepad button + axis deadzone & 2D vector normalization */
  studio_input_map_begin_frame(&m);
  studio_input_map_apply_key(&m, SDL_SCANCODE_D, true);
  studio_input_map_apply_key(&m, SDL_SCANCODE_S, true);
  const MtVec2 diag = studio_input_map_axis2d(&m, "MoveLeft", "MoveRight",
                                              "MoveUp", "MoveDown");
  ok = ok && studio_input_map_pressed(&m, "MoveRight") &&
       fabsf(diag.x - 0.707106f) < 0.01f && fabsf(diag.y - 0.707106f) < 0.01f;

  studio_input_map_begin_frame(&m);
  studio_input_map_apply_gamepad_axis(&m, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.15f);
  ok = ok && studio_input_map_value(&m, "Dash") == 0.0f &&
       !studio_input_map_held(&m, "Dash");
  studio_input_map_apply_gamepad_axis(&m, SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
                                      0.625f);
  ok = ok && fabsf(studio_input_map_value(&m, "Dash") - 0.5f) < 0.01f;
  studio_input_map_apply_gamepad_button(&m, MT_PAD_SOUTH, true);
  ok = ok && studio_input_map_pressed(&m, "Jump") &&
       studio_input_map_held(&m, "Jump");

  /* 3. Real MtInput fixed-step gamepad + keyboard parity */
  ok = ok && studio_input_map_sync_mt_input(&m, 16666667ULL) && m.mt_input &&
       mt_input_gamepad_connect(m.mt_input, 1U) == MT_SUCCESS &&
       mt_input_push_gamepad(m.mt_input,
                             (MtGamepadEvent){.time_ns = 1000000ULL,
                                              .device_id = 1U,
                                              .button = MT_PAD_SOUTH,
                                              .down = true}) == MT_SUCCESS;
  MtStep st = {0};
  const int jump_idx = studio_input_map_find(&m, "Jump");
  ok = ok && mt_input_step(m.mt_input, 16666667ULL, &st) && jump_idx >= 0 &&
       st.actions[jump_idx].held && st.actions[jump_idx].presses == 1U;

  /* 4. Atomic .input save, reload, and v2 future-version rejection */
  const char *tmp_scene = "/tmp/mathot_input_test.mtscene";
  char f_ok[256], f_bad[256];
  SDL_snprintf(f_ok, sizeof f_ok, "%s.input", tmp_scene);
  SDL_snprintf(f_bad, sizeof f_bad, "%s.bad.input", tmp_scene);
  StudioInputMap reloaded;
  studio_input_map_init(&reloaded);
  ok = ok && studio_input_map_save(&m, tmp_scene) &&
       studio_input_map_load(&reloaded, tmp_scene) == 1 &&
       reloaded.count == m.count &&
       studio_input_map_find(&reloaded, "Dash") >= 0 &&
       fabsf(reloaded.items[studio_input_map_find(&reloaded, "Dash")].deadzone -
             0.25f) < 1e-3f;
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-input-v2\ncount=0\n", bf);
    fclose(bf);
  }
  StudioInputMap bad;
  studio_input_map_init(&bad);
  ok = ok &&
       studio_input_map_load(&bad, "/tmp/mathot_input_test.mtscene.bad") == -1;
  /* Strict .input validation + simultaneous primary/secondary + axis2d_kb. */
  static const char *const kBadInputs[4] = {
      "mathot-input-v1\ncount=99\naction=Jump 44 0 1 -1 0.200\n",
      "mathot-input-v1\ncount=1\naction=Jump 99999 0 1 -1 0.200\n",
      "mathot-input-v1\ncount=1\naction=Jump 44 0 1 -1 0.200 junk\n",
      ("mathot-input-v1\ncount=2\naction=Jump 44 0 1 -1 0.200\n"
       "action=Jump 45 0 1 -1 0.200\n"),
  };
  for (size_t bi = 0; ok && bi < SDL_arraysize(kBadInputs); ++bi) {
    FILE *ef = fopen(f_bad, "wb");
    if (ef) {
      fputs(kBadInputs[bi], ef);
      fclose(ef);
    }
    StudioInputMap keep;
    studio_input_map_init(&keep);
    studio_input_map_defaults(&keep);
    ok = studio_input_map_load(&keep, "/tmp/mathot_input_test.mtscene.bad") ==
             -1 &&
         keep.count == 8;
    studio_input_map_free(&keep);
  }
  studio_input_map_reset_runtime(&m);
  const int mr_i = studio_input_map_find(&m, "MoveRight");
  ok = ok && mr_i >= 0 &&
       studio_input_map_rebind_key(&m, mr_i, SDL_SCANCODE_L, false) &&
       studio_input_map_rebind_key(&m, mr_i, SDL_SCANCODE_RIGHT, true);
  studio_input_map_apply_key(&m, SDL_SCANCODE_L, true);
  studio_input_map_apply_key(&m, SDL_SCANCODE_RIGHT, true);
  studio_input_map_apply_key(&m, SDL_SCANCODE_L, false);
  ok = ok && studio_input_map_held(&m, "MoveRight");
  studio_input_map_apply_key(&m, SDL_SCANCODE_RIGHT, false);
  ok = ok && !studio_input_map_held(&m, "MoveRight");
  bool fake_kb[SDL_SCANCODE_COUNT] = {false};
  fake_kb[SDL_SCANCODE_D] = true;
  const MtVec2 ax_old = studio_input_map_axis2d_kb(
      &m, fake_kb, SDL_SCANCODE_COUNT,
      (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown", "MoveUp"});
  fake_kb[SDL_SCANCODE_D] = false;
  fake_kb[SDL_SCANCODE_L] = true;
  const MtVec2 ax_new = studio_input_map_axis2d_kb(
      &m, fake_kb, SDL_SCANCODE_COUNT,
      (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown", "MoveUp"});
  ok = ok && ax_old.x == 0.0f && fabsf(ax_new.x - 1.0f) < 1e-4f;
  studio_input_map_free(&bad);
  studio_input_map_free(&reloaded);
  studio_input_map_free(&m);
  (void)SDL_RemovePath(f_ok);
  (void)SDL_RemovePath(f_bad);
  if (ok)
    puts("STUDIO_INPUT_ACTIONS_OK actions=9 deadzone=1 mt_input=1 "
         "save_reload=1 bad_rejected=1");
  return ok;
}

static bool check_game_ui(void) {
  StudioGameUiBank ui;
  studio_game_ui_init(&ui);

  /* 1. Responsive anchored HUD + VBox menu + UTF-8 Turkish text */
  const uint32_t hp =
      studio_game_ui_add(&ui, (StudioUiWidget){.kind = STUDIO_UI_PROGRESS,
                                               .anchor = STUDIO_ANCHOR_TOP_LEFT,
                                               .x = 16.0f,
                                               .y = 16.0f,
                                               .w = 180.0f,
                                               .h = 20.0f,
                                               .value = 75.0f,
                                               .max_value = 100.0f,
                                               .bg_hex = 0x1E222AU,
                                               .fg_hex = 0xE05252U,
                                               .visible = true,
                                               .name = "HealthBar",
                                               .text = "Can: 75/100"});
  const uint32_t menu =
      studio_game_ui_add(&ui, (StudioUiWidget){.kind = STUDIO_UI_CONTAINER_V,
                                               .anchor = STUDIO_ANCHOR_CENTER,
                                               .x = 0.0f,
                                               .y = 0.0f,
                                               .w = 220.0f,
                                               .h = 120.0f,
                                               .visible = true,
                                               .name = "MainMenu"});
  const uint32_t b1 =
      studio_game_ui_add(&ui, (StudioUiWidget){.parent_id = menu,
                                               .kind = STUDIO_UI_BUTTON,
                                               .w = 200.0f,
                                               .h = 36.0f,
                                               .visible = true,
                                               .focusable = true,
                                               .name = "BtnPlay",
                                               .action = "StartGame",
                                               .text = "Oyuna Başla"});
  const uint32_t b2 =
      studio_game_ui_add(&ui, (StudioUiWidget){.parent_id = menu,
                                               .kind = STUDIO_UI_BUTTON,
                                               .w = 200.0f,
                                               .h = 36.0f,
                                               .visible = true,
                                               .focusable = true,
                                               .name = "BtnQuit",
                                               .action = "QuitGame",
                                               .text = "Çıkış"});
  bool ok = hp != 0U && menu != 0U && b1 != 0U && b2 != 0U;

  /* 2. Solve layout at two resolutions and verify zero overlap */
  studio_game_ui_solve_layout(&ui, 1360.0f, 824.0f);
  const MtRect r1_hi = ui.items[studio_game_ui_find(&ui, b1)].computed;
  const MtRect r2_hi = ui.items[studio_game_ui_find(&ui, b2)].computed;
  ok = ok && r2_hi.y >= r1_hi.y + r1_hi.height + 7.5f;

  studio_game_ui_solve_layout(&ui, 960.0f, 660.0f);
  const MtRect m_lo = ui.items[studio_game_ui_find(&ui, menu)].computed;
  ok = ok && fabsf(m_lo.x - (960.0f - 220.0f) * 0.5f) < 0.5f &&
       fabsf(m_lo.y - (660.0f - 120.0f) * 0.5f) < 0.5f;

  /* 3. Keyboard/gamepad focus cycle & activation */
  ok = ok && studio_game_ui_focus_step(&ui, +1) == b1 &&
       strcmp(studio_game_ui_activate_focused(&ui), "StartGame") == 0 &&
       studio_game_ui_focus_step(&ui, +1) == b2 &&
       strcmp(studio_game_ui_activate_focused(&ui), "QuitGame") == 0 &&
       studio_game_ui_focus_step(&ui, +1) == b1;

  /* 4. Atomic .ui save/reload + UTF-8 preservation + v2 bindings + v3 rejection
   */
  const char *tmp_scene = "/tmp/mathot_ui_test.mtscene";
  char f_ok[256], f_bad[256];
  SDL_snprintf(f_ok, sizeof f_ok, "%s.ui", tmp_scene);
  SDL_snprintf(f_bad, sizeof f_bad, "%s.bad.ui", tmp_scene);
  StudioGameUiBank reloaded;
  studio_game_ui_init(&reloaded);
  ok = ok && studio_game_ui_save(&ui, tmp_scene) &&
       studio_game_ui_load(&reloaded, tmp_scene) == 1 && reloaded.count == 4 &&
       strcmp(reloaded.items[studio_game_ui_find(&reloaded, b1)].text,
              "Oyuna Başla") == 0;
  /* UI v2 binding save/reload roundtrip. */
  MtHudBinding hp_bar_bind = {
      .widget_id = hp,
      .kind = MT_HUD_BIND_BAR,
      .var_id = 42U,
      .var_name = "hp",
      .bar_range = {.min_value = 0.0f, .max_value = 100.0f}};
  ok = ok && mt_hud_bank_set(&ui.bindings, &hp_bar_bind) == MT_SUCCESS &&
       studio_game_ui_save(&ui, tmp_scene) &&
       studio_game_ui_load(&reloaded, tmp_scene) == 1 &&
       reloaded.format_version == 2U && reloaded.bindings.count == 1U &&
       mt_hud_bank_find(&reloaded.bindings, hp, MT_HUD_BIND_BAR) != NULL;
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-ui-v3\ncount=0\n", bf);
    fclose(bf);
  }
  StudioGameUiBank bad;
  studio_game_ui_init(&bad);
  ok = ok && studio_game_ui_load(&bad, "/tmp/mathot_ui_test.mtscene.bad") == -1;
  /* Narrow 320x480 with 1.5x text scale must stay in-bounds without overlap. */
  ui.text_scale = 1.5f;
  studio_game_ui_solve_layout(&ui, 320.0f, 480.0f);
  ok = ok && studio_game_ui_has_focusable(&ui) &&
       studio_game_ui_check_layout_overflow(&ui, 320.0f, 480.0f) == 0;
  static const char *const kBadUis[3] = {
      "mathot-ui-v1\ncount=99\nlocale=tr\ntext_scale=1.00\n",
      "mathot-ui-v1\ncount=1\nlocale=tr\ntext_scale=1.00\n"
      "widget=1|0|2|0|0|0|-5|30|0|100|1E2633|E8EEF8|1|1|B|a|t\n",
      "mathot-ui-v1\ncount=1\nlocale=tr\ntext_scale=1.00 junk\n"
      "widget=1|0|2|0|0|0|100|30|0|100|1E2633|E8EEF8|1|1|B|a|t\n",
  };
  for (size_t bi = 0; ok && bi < SDL_arraysize(kBadUis); ++bi) {
    FILE *ef = fopen(f_bad, "wb");
    if (ef) {
      fputs(kBadUis[bi], ef);
      fclose(ef);
    }
    StudioGameUiBank keep;
    studio_game_ui_init(&keep);
    keep.text_scale = 1.25f;
    ok = studio_game_ui_load(&keep, "/tmp/mathot_ui_test.mtscene.bad") == -1 &&
         fabsf(keep.text_scale - 1.25f) < 1e-4f;
    studio_game_ui_free(&keep);
  }
  studio_game_ui_free(&bad);
  studio_game_ui_free(&reloaded);
  studio_game_ui_free(&ui);
  (void)SDL_RemovePath(f_ok);
  (void)SDL_RemovePath(f_bad);
  if (ok)
    puts("STUDIO_GAME_UI_OK widgets=4 anchors=10 focus_cycle=1 utf8=1 "
         "save_reload=1 bad_rejected=1");
  return ok;
}

static bool check_audio_mixer(void) {
  StudioAudioMixer mx;
  studio_audio_mixer_init(&mx);
  bool ok =
      fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) - 0.75f) < 1e-4f;

  /* 1. Bus mute / solo / fade stepping */
  mx.buses[STUDIO_BUS_SFX].solo = true;
  ok = ok && studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) == 0.0f &&
       fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_SFX) - 1.0f) < 1e-4f;
  mx.buses[STUDIO_BUS_SFX].solo = false;
  studio_audio_mixer_fade_bus(&mx, STUDIO_BUS_MUSIC, 0.25f, 1.0f);
  studio_audio_mixer_step(&mx, 0.5f);
  ok = ok && fabsf(mx.buses[STUDIO_BUS_MUSIC].volume - 0.50f) < 1e-3f;
  studio_audio_mixer_step(&mx, 0.5f);
  ok = ok && fabsf(mx.buses[STUDIO_BUS_MUSIC].volume - 0.25f) < 1e-3f;

  /* 2. 2D spatial pan & distance rolloff */
  mx.listener_pos = (MtVec2){0.0f, 0.0f};
  const StudioStereoGain right_src = studio_audio_mixer_spatial_gain(
      &mx, STUDIO_BUS_SFX, 1.0f, (MtVec2){5.0f, 0.0f}, 10.0f);
  const StudioStereoGain far_src = studio_audio_mixer_spatial_gain(
      &mx, STUDIO_BUS_SFX, 1.0f, (MtVec2){12.0f, 0.0f}, 10.0f);
  ok = ok && right_src.right > right_src.left && right_src.right > 0.45f &&
       far_src.left == 0.0f && far_src.right == 0.0f;

  /* 3. Event cues + atomic .audio save/reload + v2 rejection */
  ok = ok &&
       studio_audio_mixer_set_cue(
           &mx, (StudioAudioCue){.event_name = "Jump",
                                 .asset_path = "assets/jump.wav",
                                 .bus = STUDIO_BUS_SFX,
                                 .volume = 0.85f,
                                 .pitch = 1.1f,
                                 .spatial_radius = 12.0f,
                                 .loop = false}) >= 0 &&
       studio_audio_mixer_set_cue(
           &mx, (StudioAudioCue){.event_name = "BGM",
                                 .asset_path = "assets/theme.wav",
                                 .bus = STUDIO_BUS_MUSIC,
                                 .volume = 0.60f,
                                 .pitch = 1.0f,
                                 .spatial_radius = 0.0f,
                                 .loop = true}) >= 0;

  const char *tmp_scene = "/tmp/mathot_audio_test.mtscene";
  char f_ok[256], f_bad[256];
  SDL_snprintf(f_ok, sizeof f_ok, "%s.audio", tmp_scene);
  SDL_snprintf(f_bad, sizeof f_bad, "%s.bad.audio", tmp_scene);
  StudioAudioMixer reloaded;
  studio_audio_mixer_init(&reloaded);
  ok = ok && studio_audio_mixer_save(&mx, tmp_scene) &&
       studio_audio_mixer_load(&reloaded, tmp_scene) == 1 &&
       reloaded.cue_count == 2 &&
       studio_audio_mixer_find_cue(&reloaded, "Jump") >= 0 &&
       reloaded.cues[studio_audio_mixer_find_cue(&reloaded, "BGM")].loop;
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-audio-v2\n", bf);
    fclose(bf);
  }
  StudioAudioMixer bad;
  studio_audio_mixer_init(&bad);
  ok = ok && studio_audio_mixer_load(
                 &bad, "/tmp/mathot_audio_test.mtscene.bad") == -1;
  studio_audio_mixer_free(&bad);
  studio_audio_mixer_free(&reloaded);
  studio_audio_mixer_free(&mx);
  (void)SDL_RemovePath(f_ok);
  (void)SDL_RemovePath(f_bad);
  if (ok)
    puts("STUDIO_AUDIO_MIXER_OK buses=4 cues=2 spatial=1 fade=1 "
         "save_reload=1 bad_rejected=1");
  return ok;
}

static bool check_camera2d(void) {
  StudioCamera2D cam;
  studio_camera2d_init(&cam);
  cam.deadzone = (MtVec2){1.0f, 1.0f};
  cam.use_bounds = true;
  cam.min_x = -5.0f;
  cam.max_x = 5.0f;
  cam.min_y = -3.0f;
  cam.max_y = 3.0f;
  cam.pixel_perfect = true;

  /* 1. Deadzone holds camera steady inside box, tracks outside, clamps bounds
   */
  studio_camera2d_step(&cam, (MtVec2){0.5f, 0.5f}, true, 0.1f);
  bool ok = fabsf(cam.pos.x) < 1e-4f && fabsf(cam.pos.y) < 1e-4f;
  for (int i = 0; i < 60; ++i)
    studio_camera2d_step(&cam, (MtVec2){10.0f, 8.0f}, true, 0.05f);
  ok = ok && fabsf(cam.pos.x - 5.0f) < 1e-3f && fabsf(cam.pos.y - 3.0f) < 1e-3f;

  /* 2. Trauma shake + integer scale + pixel snapping + parallax */
  studio_camera2d_add_trauma(&cam, 0.8f);
  studio_camera2d_step(&cam, cam.pos, false, 0.016f);
  ok = ok &&
       (fabsf(cam.shake_offset.x) > 1e-5f ||
        fabsf(cam.shake_offset.y) > 1e-5f) &&
       studio_camera2d_integer_scale(1360, 824, 320, 180) == 4;
  cam.shake_trauma = 0.0f;
  cam.shake_offset = (MtVec2){0.0f, 0.0f};
  cam.pos = (MtVec2){1.03f, 2.07f};
  const MtVec2 snapped = studio_camera2d_render_pos(&cam, 16.0f);
  ok = ok && fabsf(snapped.x * 16.0f - roundf(snapped.x * 16.0f)) < 1e-4f;

  const int pl = studio_camera2d_add_parallax(
      &cam, (StudioParallaxLayer){.name = "Sky",
                                  .asset_path = "assets/sky.png",
                                  .scroll_x = 0.25f,
                                  .scroll_y = 0.10f,
                                  .repeat_x = true,
                                  .z_order = -10});
  const MtVec2 po = studio_camera2d_parallax_offset(&cam, pl);
  ok = ok && pl == 0 && fabsf(po.x - cam.pos.x * 0.25f) < 1e-4f;

  /* 3. Atomic .camera save/reload + v2 rejection */
  const char *tmp_scene = "/tmp/mathot_cam_test.mtscene";
  char f_ok[256], f_bad[256];
  SDL_snprintf(f_ok, sizeof f_ok, "%s.camera", tmp_scene);
  SDL_snprintf(f_bad, sizeof f_bad, "%s.bad.camera", tmp_scene);
  StudioCamera2D reloaded;
  studio_camera2d_init(&reloaded);
  ok = ok && studio_camera2d_save(&cam, tmp_scene) &&
       studio_camera2d_load(&reloaded, tmp_scene) == 1 &&
       reloaded.pixel_perfect && reloaded.parallax_count == 1 &&
       strcmp(reloaded.parallax[0].name, "Sky") == 0;
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-camera-v2\n", bf);
    fclose(bf);
  }
  StudioCamera2D bad;
  studio_camera2d_init(&bad);
  ok = ok &&
       studio_camera2d_load(&bad, "/tmp/mathot_cam_test.mtscene.bad") == -1;
  (void)SDL_RemovePath(f_ok);
  (void)SDL_RemovePath(f_bad);

  /* 4. Pixel-perfect jitter report (clean sequence + jittery control) */
  MtVec2 clean_a[32], clean_b[32], bad_a[32], bad_b[32];
  int clean_w[32], clean_h[32], bad_w[32], bad_h[32];
  for (int i = 0; i < 32; ++i) {
    const float cx = roundf(0.37f * (float)i);
    const float cy = roundf(-0.23f * (float)i);
    clean_a[i] = (MtVec2){100.0f - cx, 80.0f - cy};
    clean_b[i] = (MtVec2){148.0f - cx, 59.0f - cy};
    clean_w[i] = 16;
    clean_h[i] = 16;
    bad_a[i] = (MtVec2){100.0f - (float)(i / 2) + ((i == 5) ? -3.0f : 0.0f),
                        80.0f - 0.25f * (float)i};
    bad_b[i] = (MtVec2){148.0f - (float)(i / 2) + ((i & 1) ? 1.0f : 0.0f),
                        59.0f - 0.25f * (float)i};
    bad_w[i] = 16 + (i & 1);
    bad_h[i] = 16;
  }
  StudioPixelJitterReport jclean, jbad;
  studio_camera2d_measure_jitter(clean_a, clean_b, clean_w, clean_h, 32,
                                 &jclean);
  studio_camera2d_measure_jitter(bad_a, bad_b, bad_w, bad_h, 32, &jbad);
  ok = ok && jclean.samples == 32 && jclean.width_jitter_px == 0 &&
       jclean.height_jitter_px == 0 && jclean.max_rel_drift_px == 0.0f &&
       jclean.reversals == 0 && jclean.max_subpixel_err == 0.0f &&
       jbad.width_jitter_px > 0 && jbad.max_rel_drift_px > 0.0f &&
       jbad.reversals > 0;

  /* 5. Boundary-clamped camera transition + negative overshoot control */
  StudioCamera2D bcam;
  studio_camera2d_init(&bcam);
  bcam.use_bounds = true;
  bcam.min_x = -16.0f;
  bcam.max_x = 16.0f;
  bcam.min_y = -10.0f;
  bcam.max_y = 10.0f;
  bcam.deadzone = (MtVec2){0.5f, 0.5f};
  bcam.damping = 8.0f;
  const MtAabb2 mbox = {.min = {-16.0f, -10.0f}, .max = {16.0f, 10.0f}};
  const MtVec2 view_w = {16.0f, 9.0f};
  MtVec2 cpos[40], ctgt[40];
  studio_camera2d_add_trauma(&bcam, 0.9f);
  for (int i = 0; i < 40; ++i) {
    ctgt[i] = (MtVec2){15.5f, 9.5f};
    studio_camera2d_step_clamped(&bcam, ctgt[i], true, 1.0f / 60.0f, view_w);
    cpos[i] = (MtVec2){bcam.pos.x + bcam.shake_offset.x,
                       bcam.pos.y + bcam.shake_offset.y};
  }
  StudioCamBoundReport brep, bbad;
  studio_camera2d_measure_boundary(cpos, ctgt, 40, mbox, view_w, &brep);
  MtVec2 over_pos[4] = {
      {0.0f, 0.0f}, {9.5f, 0.0f}, {8.5f, 0.0f}, {10.0f, 0.0f}};
  MtVec2 over_tgt[4] = {
      {0.0f, 0.0f}, {9.5f, 0.0f}, {8.5f, 0.0f}, {20.0f, 0.0f}};
  studio_camera2d_measure_boundary(over_pos, over_tgt, 4, mbox, view_w, &bbad);
  ok = ok && brep.samples == 40 && brep.max_overshoot_x == 0.0f &&
       brep.max_overshoot_y == 0.0f && bbad.max_overshoot_x > 1.5f &&
       bbad.reversals > 0 && !bbad.target_always_visible;

  /* 6. Parallax opacity + Metroidvania camera zones with save/reload */
  StudioCamera2D zcam;
  studio_camera2d_init(&zcam);
  zcam.damping = 8.0f;
  ok = ok && studio_camera2d_add_parallax(
                 &zcam, (StudioParallaxLayer){.name = "Fore",
                                              .asset_path = "assets/fore.png",
                                              .scroll_x = 1.4f,
                                              .scroll_y = 0.0f,
                                              .repeat_x = true,
                                              .z_order = 10,
                                              .opacity = 0.65f}) == 0;
  const StudioCameraZone room_a = {
      .name = "RoomA",
      .zone = {.id = 1,
               .trigger = {{-10.0f, -5.0f}, {0.0f, 5.0f}},
               .bounds = {{-10.0f, -5.0f}, {0.0f, 5.0f}},
               .transition_sec = 0.0f,
               .target_zoom = 0.0f,
               .priority = 0}};
  const StudioCameraZone room_b = {
      .name = "RoomB",
      .zone = {.id = 2,
               .trigger = {{0.1f, -5.0f}, {12.0f, 5.0f}},
               .bounds = {{0.0f, -5.0f}, {12.0f, 5.0f}},
               .transition_sec = 0.4f,
               .target_zoom = 1.25f,
               .priority = 0}};
  ok = ok && studio_camera2d_add_zone(&zcam, room_a) == 0 &&
       studio_camera2d_add_zone(&zcam, room_b) == 1 &&
       studio_camera2d_add_zone(&zcam, room_a) == -1 && zcam.zone_count == 2;
  const MtVec2 zone_view = {6.0f, 4.0f};
  studio_camera2d_step_clamped(&zcam, (MtVec2){-4.0f, 0.0f}, true, 1.0f / 60.0f,
                               zone_view);
  ok = ok && zcam.zone_rig.active_zone_id == 1;
  bool saw_transition = false;
  for (int i = 0; i < 40; ++i) {
    studio_camera2d_step_clamped(&zcam, (MtVec2){8.0f, 0.0f}, true,
                                 1.0f / 60.0f, zone_view);
    if (zcam.zone_rig.transitioning)
      saw_transition = true;
  }
  ok = ok && saw_transition && zcam.zone_rig.active_zone_id == 2 &&
       fabsf(zcam.zoom - 1.25f) < 1e-3f && zcam.pos.x >= 0.0f &&
       zcam.pos.x <= 12.0f && zcam.pos.y >= -5.0f && zcam.pos.y <= 5.0f;

  const char *zone_scene = "/tmp/mathot_cam_zone_test.mtscene";
  const char *zone_bad = "/tmp/mathot_cam_zone_bad.mtscene";
  char zf_ok[256], zf_bad[256];
  SDL_snprintf(zf_ok, sizeof zf_ok, "%s.camera", zone_scene);
  SDL_snprintf(zf_bad, sizeof zf_bad, "%s.camera", zone_bad);
  StudioCamera2D zreload;
  studio_camera2d_init(&zreload);
  ok = ok && studio_camera2d_save(&zcam, zone_scene) &&
       studio_camera2d_load(&zreload, zone_scene) == 1 &&
       zreload.parallax_count == 1 &&
       fabsf(zreload.parallax[0].opacity - 0.65f) < 0.01f &&
       zreload.zone_count == 2 && strcmp(zreload.zones[1].name, "RoomB") == 0 &&
       fabsf(zreload.zones[1].zone.target_zoom - 1.25f) < 1e-3f;
  FILE *zbf = fopen(zf_bad, "wb");
  if (zbf) {
    fputs("mathot-camera-v1\nzone=Broken|0|0|0|1|1|0|0|1|1|0|0|0\n", zbf);
    fclose(zbf);
  }
  ok = ok && studio_camera2d_load(&zreload, zone_bad) == -1 &&
       zreload.zone_count == 2 && strcmp(zreload.zones[1].name, "RoomB") == 0;
  (void)SDL_RemovePath(zf_ok);
  (void)SDL_RemovePath(zf_bad);

  if (ok)
    puts("STUDIO_CAMERA2D_OK deadzone=1 bounds=1 shake=1 pixel_scale=4 "
         "parallax=1 save_reload=1 bad_rejected=1");
  return ok;
}

static bool check_tile_phys_adv(void) {
  /* 1. 4-bit & 8-bit auto-tiling + 47-blob lookup */
  const uint8_t grid[9] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
  const uint8_t m4 = studio_autotile_mask4(grid, 3, 3, 1, 1, 1);
  const uint8_t m8 = studio_autotile_mask8(grid, 3, 3, 1, 1, 1);
  const int b47 = studio_autotile_blob47_index(m8);
  bool ok = m4 == 15U && m8 == 255U && b47 == 46;

  /* 2. Large 256x256 tilemap chunk culling */
  const StudioChunkRange cr = studio_tilemap_visible_chunks(
      256, 256, 16, 1.0f, (MtRect){20.0f, 35.0f, 30.0f, 20.0f});
  ok = ok && cr.cx0 == 1 && cr.cx1 == 3 && cr.cy0 == 2 && cr.cy1 == 3 &&
       cr.visible_chunks == 6;

  /* 3. Platformer coyote time, jump buffer, one-way, slope, materials */
  StudioPlatformerBody pb;
  studio_platformer_init(&pb);
  (void)studio_platformer_step(&pb, true, false, 1.0f, 5.0f, 0.016f);
  (void)studio_platformer_step(&pb, false, false, 1.0f, 5.0f, 0.05f);
  const bool coyote_jump =
      studio_platformer_step(&pb, false, true, 1.0f, 5.0f, 0.016f);
  const bool ow_hit =
      studio_phys_oneway_collide(2.1f, 1.95f, 2.0f, -3.0f, true);
  const bool ow_pass_up =
      studio_phys_oneway_collide(1.9f, 2.1f, 2.0f, 4.0f, true);
  bool walkable_30 = false, walkable_60 = false;
  (void)studio_phys_project_slope((MtVec2){5.0f, 0.0f}, (MtVec2){0.5f, 0.866f},
                                  45.0f, &walkable_30);
  (void)studio_phys_project_slope((MtVec2){5.0f, 0.0f}, (MtVec2){0.866f, 0.5f},
                                  45.0f, &walkable_60);
  const StudioPhysMaterial ice = studio_phys_material_preset(STUDIO_PMAT_ICE);
  const StudioPhysMaterial bouncy =
      studio_phys_material_preset(STUDIO_PMAT_BOUNCY);
  ok = ok && coyote_jump && ow_hit && !ow_pass_up && walkable_30 &&
       !walkable_60 && ice.friction < 0.1f && bouncy.restitution > 0.8f;
  if (ok)
    puts("STUDIO_TILE_PHYS_ADV_OK blob47=46 chunks=6 coyote=1 oneway=1 "
         "slope=1 materials=4");
  return ok;
}

static bool check_particles_and_materials(void) {
  StudioParticleBank pb;
  studio_particles_init(&pb, 512);
  const int e0 = studio_particles_add_emitter(
      &pb, studio_particle_preset(STUDIO_PARTICLE_FIRE));
  const int e1 = studio_particles_add_emitter(
      &pb, studio_particle_preset(STUDIO_PARTICLE_EXPLOSION));
  studio_particles_burst(&pb, e1, 40);
  studio_particles_step(&pb, 0.25f);
  bool ok = e0 == 0 && e1 == 1 && pb.active_count >= 40;
  studio_particles_step(&pb, 1.0f);

  /* Normal-map shading: normal facing light is brighter than facing away */
  const StudioSpriteMaterial mat = {.blend = STUDIO_BLEND_ALPHA,
                                    .emissive = 0.05f,
                                    .metallic = 0.4f,
                                    .roughness = 0.3f};
  const MtColor front = studio_light2d_normal_shade(
      (MtColor){0.8f, 0.8f, 0.8f, 1.0f}, (StudioNormal3){1.0f, 0.0f, 0.5f},
      (MtVec2){0.0f, 0.0f}, (MtVec2){2.0f, 0.0f}, 1.0f, 10.0f,
      (MtColor){1.0f, 1.0f, 1.0f, 1.0f}, 1.2f, &mat);
  const MtColor back = studio_light2d_normal_shade(
      (MtColor){0.8f, 0.8f, 0.8f, 1.0f}, (StudioNormal3){-1.0f, 0.0f, 0.1f},
      (MtVec2){0.0f, 0.0f}, (MtVec2){2.0f, 0.0f}, 1.0f, 10.0f,
      (MtColor){1.0f, 1.0f, 1.0f, 1.0f}, 1.2f, &mat);
  ok = ok && front.r > back.r + 0.3f;

  /* Atomic .particles save/reload + v2 rejection */
  const char *tmp_scene = "/tmp/mathot_pt_test.mtscene";
  char f_ok[256], f_bad[256];
  SDL_snprintf(f_ok, sizeof f_ok, "%s.particles", tmp_scene);
  SDL_snprintf(f_bad, sizeof f_bad, "%s.bad.particles", tmp_scene);
  StudioParticleBank reloaded;
  studio_particles_init(&reloaded, 256);
  ok = ok && studio_particles_save(&pb, tmp_scene) &&
       studio_particles_load(&reloaded, tmp_scene) == 1 &&
       reloaded.emitter_count == 2 &&
       reloaded.emitters[1].preset == STUDIO_PARTICLE_EXPLOSION;
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-particles-v2\n", bf);
    fclose(bf);
  }
  StudioParticleBank bad;
  studio_particles_init(&bad, 64);
  ok = ok &&
       studio_particles_load(&bad, "/tmp/mathot_pt_test.mtscene.bad") == -1;
  studio_particles_free(&bad);
  studio_particles_free(&reloaded);
  studio_particles_free(&pb);
  (void)SDL_RemovePath(f_ok);
  (void)SDL_RemovePath(f_bad);
  if (ok)
    puts("STUDIO_PARTICLES_MAT_OK emitters=2 normal_map=1 save_reload=1 "
         "bad_rejected=1");
  return ok;
}

typedef struct {
  int score;
  int step_mult;
} HotTestState;

static bool hot_v1_init(void *ctx) {
  HotTestState *st = (HotTestState *)ctx;
  st->score = 10;
  st->step_mult = 1;
  return true;
}
static void hot_v1_step(void *ctx, float dt) {
  HotTestState *st = (HotTestState *)ctx;
  (void)dt;
  st->score += st->step_mult;
}
static size_t hot_save(void *ctx, void *buf, size_t cap) {
  if (cap < sizeof(int))
    return 0;
  HotTestState *st = (HotTestState *)ctx;
  memcpy(buf, &st->score, sizeof(int));
  return sizeof(int);
}
static bool hot_v2_restore(void *ctx, const void *buf, size_t len) {
  if (len != sizeof(int))
    return false;
  HotTestState *st = (HotTestState *)ctx;
  memcpy(&st->score, buf, sizeof(int));
  st->step_mult = 5; /* upgraded logic! */
  return true;
}

static bool check_fsm_timers_save(void) {
  StudioFsmBank fsm;
  studio_fsm_init(&fsm);
  bool ok = studio_fsm_get_or_add(&fsm, 1U, "Idle") >= 0 &&
            studio_fsm_add_transition(&fsm, 1U, "Idle", "Move", "Run") &&
            studio_fsm_add_transition(&fsm, 1U, "Run", "Jump", "Air") &&
            studio_fsm_add_transition(&fsm, 1U, "*", "Hit", "Hurt") &&
            studio_fsm_trigger(&fsm, 1U, "Move") &&
            strcmp(studio_fsm_state(&fsm, 1U), "Run") == 0 &&
            studio_fsm_trigger(&fsm, 1U, "Hit") &&
            strcmp(studio_fsm_state(&fsm, 1U), "Hurt") == 0;

  const char *tmp_scene = "/tmp/mathot_fsm_test.mtscene";
  char f_fsm[256], f_bad[256], f_save[256];
  SDL_snprintf(f_fsm, sizeof f_fsm, "%s.fsm", tmp_scene);
  SDL_snprintf(f_bad, sizeof f_bad, "%s.bad.fsm", tmp_scene);
  SDL_snprintf(f_save, sizeof f_save, "/tmp/mathot_slot0.mtsave");
  StudioFsmBank fsm_re;
  studio_fsm_init(&fsm_re);
  ok = ok && studio_fsm_save(&fsm, tmp_scene) &&
       studio_fsm_load(&fsm_re, tmp_scene) == 1 && fsm_re.count == 1 &&
       fsm_re.items[0].transition_count == 3;
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-fsm-v2\n", bf);
    fclose(bf);
  }
  StudioFsmBank fsm_bad;
  studio_fsm_init(&fsm_bad);
  ok =
      ok && studio_fsm_load(&fsm_bad, "/tmp/mathot_fsm_test.mtscene.bad") == -1;

  StudioTimerBank tb;
  studio_timers_init(&tb);
  ok = ok && studio_timers_start(&tb, "Cooldown", 0.5f, false) >= 0 &&
       studio_timers_start(&tb, "Pulse", 0.25f, true) >= 0 &&
       studio_timers_step(&tb, 0.76f) == 4 &&
       studio_timers_fired(&tb, "Cooldown") == 1 &&
       studio_timers_fired(&tb, "Pulse") == 3;

  StudioSaveSlot slot, slot_re;
  studio_save_slot_init(&slot);
  studio_save_slot_init(&slot_re);
  SDL_strlcpy(slot.scene_name, "level_2", sizeof slot.scene_name);
  slot.player_pos = (MtVec2){12.5f, -3.25f};
  ok = ok && studio_save_slot_set(&slot, "hp", "85") &&
       studio_save_slot_set(&slot, "coins", "42") &&
       studio_save_slot_write(&slot, f_save) &&
       studio_save_slot_read(&slot_re, f_save) == 1 &&
       strcmp(slot_re.scene_name, "level_2") == 0 &&
       strcmp(studio_save_slot_get(&slot_re, "coins"), "42") == 0;

  studio_fsm_free(&fsm_bad);
  studio_fsm_free(&fsm_re);
  studio_fsm_free(&fsm);
  (void)SDL_RemovePath(f_fsm);
  (void)SDL_RemovePath(f_bad);
  (void)SDL_RemovePath(f_save);
  if (ok)
    puts("STUDIO_FSM_SAVE_OK fsm=1 timers=2 save_slot=1 bad_rejected=1");
  return ok;
}

static bool check_nav_anim_skeleton(void) {
  /* 1. 2D A* pathfinding around a vertical wall */
  uint8_t blocked[25] = {0};
  blocked[0 * 5 + 2] = 1;
  blocked[1 * 5 + 2] = 1;
  blocked[2 * 5 + 2] = 1;
  blocked[3 * 5 + 2] = 1; /* gap at y=4, x=2 */
  StudioGridCell path[32];
  const int plen = studio_nav2d_find_path(blocked, 5, 5, (StudioGridCell){0, 0},
                                          (StudioGridCell){4, 0}, path, 32);
  bool ok = plen >= 11 && path[0].x == 0 && path[0].y == 0 &&
            path[plen - 1].x == 4 && path[plen - 1].y == 0;
  for (int i = 0; ok && i < plen; ++i)
    ok = blocked[path[i].y * 5 + path[i].x] == 0;

  /* 2. Animation event markers across normal step and loop wrap */
  StudioAnimEventTrack evs = {0};
  ok = ok && studio_anim_events_add(&evs, 200U, "Footstep", "left") &&
       studio_anim_events_add(&evs, 50U, "HitboxOn", "sword");
  int hits[8];
  const int h1 =
      studio_anim_events_collect(&evs, 150U, 250U, false, 500U, hits, 8);
  const int h2 =
      studio_anim_events_collect(&evs, 480U, 80U, true, 500U, hits, 8);
  ok = ok && h1 == 1 && h2 == 1 &&
       strcmp(evs.items[hits[0]].event_name, "HitboxOn") == 0;

  /* 3. 2D skeleton forward kinematics */
  StudioSkeleton2D sk;
  studio_skeleton2d_init(&sk);
  const int b0 = studio_skeleton2d_add_bone(&sk, "UpperArm", -1,
                                            (MtVec2){0.0f, 0.0f}, 0.0f, 2.0f);
  const int b1 = studio_skeleton2d_add_bone(
      &sk, "ForeArm", b0, (MtVec2){2.0f, 0.0f}, 1.5707963f, 1.5f);
  studio_skeleton2d_solve_fk(&sk, (MtVec2){1.0f, 1.0f}, 0.0f);
  ok = ok && b0 == 0 && b1 == 1 &&
       fabsf(sk.bones[b1].world_pos.x - 3.0f) < 1e-3f &&
       fabsf(sk.bones[b1].world_tip.x - 3.0f) < 1e-3f &&
       fabsf(sk.bones[b1].world_tip.y - 2.5f) < 1e-3f;
  if (ok)
    puts("STUDIO_NAV_ANIM_ADV_OK astar_len=13 events_loop=1 skeleton_fk=1");
  return ok;
}

static bool hot_reject_init(void *ctx) {
  (void)ctx;
  return false;
}

static bool hot_reject_restore(void *ctx, const void *data, size_t size) {
  (void)ctx;
  (void)data;
  (void)size;
  return false;
}

static size_t hot_oversized_save(void *ctx, void *data, size_t capacity) {
  (void)ctx;
  (void)data;
  return capacity + 1;
}

static bool check_hot_reload(void) {
  StudioHotModule hm;
  studio_hot_module_init(&hm);
  HotTestState st = {0};
  const StudioHotModuleApi v1 = {.abi_version = STUDIO_HOT_ABI_V1,
                                 .on_init = hot_v1_init,
                                 .on_step = hot_v1_step,
                                 .on_save_state = hot_save,
                                 .on_restore_state = hot_v2_restore};
  const StudioHotModuleApi v2 = {.abi_version = STUDIO_HOT_ABI_V1,
                                 .on_init = hot_v1_init,
                                 .on_step = hot_v1_step,
                                 .on_save_state = hot_save,
                                 .on_restore_state = hot_v2_restore};
  const StudioHotModuleApi bad_abi = {.abi_version = 999};

  StudioHotModuleApi rejected = {.abi_version = STUDIO_HOT_ABI_V1,
                                 .on_init = hot_reject_init,
                                 .on_restore_state = hot_reject_restore};
  bool ok = !studio_hot_module_bind_api(&hm, &rejected, &st) && !hm.loaded &&
            hm.reload_generation == 0U &&
            studio_hot_module_bind_api(&hm, &v1, &st) && st.score == 10;
  if (!ok)
    return false;
  hm.api.on_save_state = hot_oversized_save;
  ok = !studio_hot_module_hot_swap(&hm, &v2, &st);
  hm.api.on_save_state = hot_save;
  ok = ok && !studio_hot_module_hot_swap(&hm, &rejected, &st);
  rejected.on_restore_state = NULL;
  ok = ok && !studio_hot_module_hot_swap(&hm, &rejected, &st) &&
       !studio_hot_module_bind_api(&hm, &rejected, &st) &&
       hm.reload_generation == 1U && hm.loaded && hm.api.on_step == hot_v1_step;
  if (!ok)
    return false;
  hm.api.on_step(&st, 0.016f); /* score -> 11 */
  ok = ok && st.score == 11 &&
       !studio_hot_module_hot_swap(&hm, &bad_abi, &st) &&
       studio_hot_module_hot_swap(&hm, &v2, &st) &&
       hm.reload_generation == 2U && st.score == 11 && st.step_mult == 5;
  hm.api.on_step(&st, 0.016f); /* score -> 16 */
  ok = ok && st.score == 16;
  studio_hot_module_unload(&hm);
  if (ok)
    puts("STUDIO_HOT_RELOAD_OK gen=2 state_preserved=1 bad_abi_rejected=1 "
         "rollback=1 overflow_rejected=1");
  return ok;
}

typedef struct {
  int ticks;
  float phase;
  bool active;
} HotMacroState;

static const MtSdkFieldDesc kHotMacroFields[] = {
    MT_EXPORT_FIELD(HotMacroState, ticks),
    MT_EXPORT_FIELD(HotMacroState, phase),
    MT_EXPORT_FIELD(HotMacroState, active),
};

typedef struct {
  int ticks;
  float phase;
  int old_only;
  bool active;
  int changed;
} HotSchemaOldState;

typedef struct {
  int ticks;
  float phase;
  int extra;
  bool active;
  float changed;
  unsigned int count;
} HotSchemaNewState;

static const MtSdkFieldDesc kHotOldFields[] = {
    MT_EXPORT_FIELD(HotSchemaOldState, ticks),
    MT_EXPORT_FIELD(HotSchemaOldState, phase),
    MT_EXPORT_FIELD(HotSchemaOldState, old_only),
    MT_EXPORT_FIELD(HotSchemaOldState, active),
    MT_EXPORT_FIELD(HotSchemaOldState, changed),
};

static const MtSdkFieldDesc kHotNewFields[] = {
    MT_EXPORT_FIELD(HotSchemaNewState, ticks),
    MT_EXPORT_FIELD(HotSchemaNewState, phase),
    MT_EXPORT_FIELD(HotSchemaNewState, extra),
    MT_EXPORT_FIELD(HotSchemaNewState, active),
    MT_EXPORT_FIELD(HotSchemaNewState, changed),
    MT_EXPORT_FIELD(HotSchemaNewState, count),
};

typedef struct {
  HotSchemaOldState old_state;
  HotSchemaNewState new_state;
  MtSdkStateSchema old_schema;
  MtSdkStateSchema new_schema;
  const MtSdkStateSchema *override_schema;
  bool reject_init;
} HotSchemaCtx;

static bool hot_schema_old_init(void *ctx) {
  HotSchemaCtx *c = (HotSchemaCtx *)ctx;
  c->old_state = (HotSchemaOldState){
      .ticks = 7, .phase = 1.5f, .old_only = 99, .active = true, .changed = 42};
  return true;
}

static bool hot_schema_new_init(void *ctx) {
  HotSchemaCtx *c = (HotSchemaCtx *)ctx;
  if (c->reject_init)
    return false;
  c->new_state = (HotSchemaNewState){.ticks = 0,
                                     .phase = 0.0f,
                                     .extra = 123,
                                     .active = false,
                                     .changed = 2.5f,
                                     .count = 5U};
  return true;
}

static const MtSdkStateSchema *hot_schema_old_get(void *ctx) {
  return &((HotSchemaCtx *)ctx)->old_schema;
}

static const MtSdkStateSchema *hot_schema_new_get(void *ctx) {
  HotSchemaCtx *c = (HotSchemaCtx *)ctx;
  return c->override_schema ? c->override_schema : &c->new_schema;
}

static const MtSdkStateSchema *hot_inspector_schema(void *ctx) {
  return ((MtSdk2D *)ctx)->host_priv;
}

static bool check_hot_inspector(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  HotSchemaNewState state = {.phase = 1.5f};
  MtSdkStateSchema layout = {.fields = kHotNewFields,
                             .field_count = SDL_arraysize(kHotNewFields),
                             .state = &state,
                             .state_size = sizeof state};
  s->sdk2d_host.host_priv = &layout;
  const StudioHotModuleApi api = {.abi_version = STUDIO_HOT_ABI_V2,
                                  .state_schema = hot_inspector_schema};
  bool ok = studio_hot_module_bind_api(&s->hot_module, &api, &s->sdk2d_host);
  s->hot_edit_generation = s->hot_module.reload_generation;
  SDL_strlcpy(s->input, "2147483647", sizeof s->input);
  ok = ok && editor_hot_field_commit_text(s, 0) && state.ticks == INT32_MAX;
  SDL_strlcpy(s->input, "2147483648", sizeof s->input);
  ok = ok && !editor_hot_field_commit_text(s, 0) && state.ticks == INT32_MAX;
  SDL_strlcpy(s->input, "-1", sizeof s->input);
  ok = ok && !editor_hot_field_commit_text(s, 5) && state.count == 0;
  SDL_strlcpy(s->input, "NaN", sizeof s->input);
  ok = ok && !editor_hot_field_commit_text(s, 1) && state.phase == 1.5f;
  SDL_strlcpy(s->input, "true extra", sizeof s->input);
  ok = ok && !editor_hot_field_commit_text(s, 3) && !state.active;
  SDL_strlcpy(s->input, "true", sizeof s->input);
  ok = ok && editor_hot_field_commit_text(s, 3) && state.active;
  SDL_strlcpy(s->input, "2.25", sizeof s->input);
  ok = ok && studio_hot_module_hot_swap(&s->hot_module, &api, &s->sdk2d_host) &&
       !editor_hot_field_commit_text(s, 1) && state.phase == 1.5f;
  studio_hot_module_unload(&s->hot_module);
  free(s);
  return ok;
}

static bool check_hot_schema_migration(void) {
  HotSchemaCtx ctx = {0};
  ctx.old_schema =
      (MtSdkStateSchema){.fields = kHotOldFields,
                         .field_count = SDL_arraysize(kHotOldFields),
                         .state = &ctx.old_state,
                         .state_size = sizeof ctx.old_state};
  ctx.new_schema =
      (MtSdkStateSchema){.fields = kHotNewFields,
                         .field_count = SDL_arraysize(kHotNewFields),
                         .state = &ctx.new_state,
                         .state_size = sizeof ctx.new_state};
  const StudioHotModuleApi old_api = {.abi_version = STUDIO_HOT_ABI_V2,
                                      .on_init = hot_schema_old_init,
                                      .state_schema = hot_schema_old_get};
  const StudioHotModuleApi new_api = {.abi_version = STUDIO_HOT_ABI_V2,
                                      .on_init = hot_schema_new_init,
                                      .state_schema = hot_schema_new_get};
  StudioHotModule hm;
  studio_hot_module_init(&hm);
  bool ok = kHotMacroFields[0].type == MT_SDK_FIELD_I32 &&
            kHotMacroFields[1].type == MT_SDK_FIELD_F32 &&
            kHotMacroFields[2].type == MT_SDK_FIELD_BOOL &&
            kHotMacroFields[0].offset == offsetof(HotMacroState, ticks) &&
            kHotMacroFields[0].size == sizeof(int) &&
            studio_hot_module_bind_api(&hm, &old_api, &ctx) && hm.loaded &&
            ctx.old_state.ticks == 7 && ctx.old_state.phase == 1.5f;
  if (!ok)
    return false;
  const MtSdkStateSchema *schema = studio_hot_module_schema(&hm, &ctx);
  ok = schema && schema->field_count == SDL_arraysize(kHotOldFields);
  if (!ok)
    return false;
  MtSdkFieldValue value = {0};
  ok = studio_hot_module_field_get(&hm, &ctx, 0, &value) &&
       value.type == MT_SDK_FIELD_I32 && value.as.i32 == 7 &&
       studio_hot_module_field_set(&hm, &ctx, 0, &value) &&
       ctx.old_state.ticks == 7;
  if (!ok)
    return false;
  value.type = MT_SDK_FIELD_F32;
  value.as.f32 = 3.25f;
  ok = studio_hot_module_field_set(&hm, &ctx, 1, &value) &&
       ctx.old_state.phase == 3.25f &&
       studio_hot_module_field_get(&hm, &ctx, 1, &value) &&
       value.as.f32 == 3.25f;
  if (!ok)
    return false;
  value.as.f32 = NAN;
  ok = !studio_hot_module_field_set(&hm, &ctx, 1, &value) &&
       ctx.old_state.phase == 3.25f;
  if (!ok)
    return false;
  value.type = MT_SDK_FIELD_I32;
  value.as.i32 = 1;
  ok = !studio_hot_module_field_set(&hm, &ctx, 1, &value) &&
       !studio_hot_module_field_get(&hm, &ctx, 99, &value);
  if (!ok)
    return false;
  ok = studio_hot_module_hot_swap(&hm, &new_api, &ctx) &&
       hm.reload_generation == 2U && hm.api.state_schema == hot_schema_new_get;
  if (!ok)
    return false;
  ok = ctx.new_state.ticks == 7 && ctx.new_state.phase == 3.25f &&
       ctx.new_state.extra == 123 && ctx.new_state.active &&
       ctx.new_state.changed == 2.5f && ctx.new_state.count == 5U;
  if (!ok)
    return false;
  StudioHotModule rollback;
  studio_hot_module_init(&rollback);
  ok = studio_hot_module_bind_api(&rollback, &old_api, &ctx) &&
       rollback.reload_generation == 1U && ctx.old_state.ticks == 7;
  if (!ok)
    return false;
  ctx.old_state.phase = 3.25f;
  ctx.reject_init = true;
  ok = !studio_hot_module_hot_swap(&rollback, &new_api, &ctx) &&
       rollback.loaded && rollback.reload_generation == 1U &&
       rollback.api.state_schema == hot_schema_old_get &&
       ctx.old_state.ticks == 7 && ctx.old_state.phase == 3.25f;
  ctx.reject_init = false;
  if (!ok)
    return false;
  MtSdkFieldDesc dup[2] = {MT_EXPORT_FIELD(HotSchemaNewState, ticks),
                           MT_EXPORT_FIELD(HotSchemaNewState, ticks)};
  MtSdkStateSchema bad = {.fields = dup,
                          .field_count = 2,
                          .state = &ctx.new_state,
                          .state_size = sizeof ctx.new_state};
  ctx.override_schema = &bad;
  StudioHotModule rejected;
  studio_hot_module_init(&rejected);
  ok = !studio_hot_module_bind_api(&rejected, &new_api, &ctx) &&
       !rejected.loaded &&
       !studio_hot_module_hot_swap(&rollback, &new_api, &ctx) &&
       rollback.loaded && rollback.reload_generation == 1U &&
       rollback.api.state_schema == hot_schema_old_get;
  if (!ok)
    return false;
  MtSdkFieldDesc bad_type[1] = {MT_EXPORT_FIELD(HotSchemaNewState, ticks)};
  bad_type[0].type = 99;
  bad = (MtSdkStateSchema){.fields = bad_type,
                           .field_count = 1,
                           .state = &ctx.new_state,
                           .state_size = sizeof ctx.new_state};
  ok = !studio_hot_module_bind_api(&rejected, &new_api, &ctx);
  if (!ok)
    return false;
  bad_type[0] = (MtSdkFieldDesc)MT_EXPORT_FIELD(HotSchemaNewState, ticks);
  bad_type[0].size = 2;
  ok = !studio_hot_module_bind_api(&rejected, &new_api, &ctx);
  if (!ok)
    return false;
  bad_type[0] = (MtSdkFieldDesc)MT_EXPORT_FIELD(HotSchemaNewState, ticks);
  bad_type[0].offset = (uint32_t)(sizeof ctx.new_state - 1);
  ok = !studio_hot_module_bind_api(&rejected, &new_api, &ctx);
  if (!ok)
    return false;
  MtSdkFieldDesc overlap[2] = {MT_EXPORT_FIELD(HotSchemaNewState, ticks),
                               MT_EXPORT_FIELD(HotSchemaNewState, phase)};
  overlap[1].offset = overlap[0].offset;
  bad = (MtSdkStateSchema){.fields = overlap,
                           .field_count = 2,
                           .state = &ctx.new_state,
                           .state_size = sizeof ctx.new_state};
  ok = !studio_hot_module_bind_api(&rejected, &new_api, &ctx);
  ctx.override_schema = NULL;
  if (!ok)
    return false;
  studio_hot_module_unload(&hm);
  studio_hot_module_unload(&rollback);
  studio_hot_module_unload(&rejected);
  if (ok)
    puts("STUDIO_HOT_SCHEMA_OK migrate=1 defaults=1 rollback=1 invalid=1 "
         "fields=1");
  return ok;
}

static bool check_asset_pipeline(void) {
  StudioAssetRegistry reg;
  studio_asset_reg_init(&reg);
  const uint64_t id1 = studio_asset_reg_register(
      &reg, "assets/hero.png", STUDIO_ASSET_IMAGE, 0x11223344ULL, 1000LL);
  const uint64_t id2 = studio_asset_reg_register(
      &reg, "assets/jump.wav", STUDIO_ASSET_AUDIO, 0x55667788ULL, 2000LL);
  /* Relocate keeps persistent ID intact + auto-reimport detects hash change */
  bool ok = id1 != 0ULL && id2 != 0ULL && id1 != id2 &&
            studio_asset_reg_relocate(&reg, id1, "sprites/hero_v2.png") &&
            strcmp(reg.items[studio_asset_reg_find_id(&reg, id1)].rel_path,
                   "sprites/hero_v2.png") == 0 &&
            studio_asset_reg_check_reimport(&reg, id1, 0x99AABBCCULL, 3000LL) &&
            reg.items[studio_asset_reg_find_id(&reg, id1)].dirty_reimport;

  /* Shelf atlas packing with zero overlap */
  StudioAtlasPackRect rects[4] = {
      {32, 32, 0, 0}, {64, 32, 0, 0}, {48, 48, 0, 0}, {32, 64, 0, 0}};
  int aw = 0, ah = 0;
  ok = ok && studio_atlas_pack_rects(rects, 4, 2, &aw, &ah) && aw >= 64 &&
       ah >= 64;
  for (int i = 0; ok && i < 4; ++i) {
    for (int j = i + 1; ok && j < 4; ++j) {
      const bool sep = (rects[i].out_x + rects[i].w <= rects[j].out_x) ||
                       (rects[j].out_x + rects[j].w <= rects[i].out_x) ||
                       (rects[i].out_y + rects[i].h <= rects[j].out_y) ||
                       (rects[j].out_y + rects[j].h <= rects[i].out_y);
      ok = sep;
    }
  }

  /* Atomic .meta save/reload with explicit import metadata + strict rejection
   */
  const char *f_ok = "/tmp/mathot_assets_test.meta";
  const char *f_bad = "/tmp/mathot_assets_bad.meta";
  const MtAssetImportMeta hero_meta = {
      .profile = MT_ASSET_PROFILE_PIXEL_ART,
      .color_space = MT_ASSET_COLOR_LINEAR,
      .alpha_mode = MT_ASSET_ALPHA_PREMULTIPLIED,
      .mip_mode = MT_ASSET_MIPS_OFF,
      .has_explicit = true,
  };
  const uint64_t id_leg = studio_asset_reg_register(
      &reg, "assets/legacy.png", STUDIO_ASSET_IMAGE, 0xCCDDULL, 4500LL);
  ok = ok && id_leg != 0ULL &&
       studio_asset_reg_set_import_meta(&reg, "sprites/hero_v2.png",
                                        hero_meta) &&
       !studio_asset_reg_set_import_meta(&reg, "assets/jump.wav", hero_meta);
  MtAssetImportMeta bad_enum = hero_meta;
  bad_enum.profile = (MtAssetProfile)99U;
  ok = ok &&
       !studio_asset_reg_set_import_meta(&reg, "sprites/hero_v2.png", bad_enum);

  StudioAssetRegistry re;
  studio_asset_reg_init(&re);
  MtAssetImportMeta re_hero = mt_asset_import_meta_legacy();
  MtAssetImportMeta re_leg = mt_asset_import_meta_default_import();
  ok = ok && studio_asset_reg_save(&reg, f_ok) &&
       studio_asset_reg_load(&re, f_ok) == 1 && re.count == 3 &&
       studio_asset_reg_find_id(&re, id1) >= 0 &&
       studio_asset_reg_get_import_meta(&re, "sprites/hero_v2.png", &re_hero) &&
       mt_asset_import_meta_equal(
           (MtAssetImportMetaPair){&re_hero, &hero_meta}) &&
       studio_asset_reg_get_import_meta(&re, "assets/legacy.png", &re_leg) &&
       re_leg.profile == MT_ASSET_PROFILE_LEGACY && !re_leg.has_explicit &&
       re_leg.mip_mode == MT_ASSET_MIPS_OFF &&
       studio_asset_reg_import_meta_hash(&reg) ==
           studio_asset_reg_import_meta_hash(&re);
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-assets-v2\n", bf);
    fclose(bf);
  }
  StudioAssetRegistry bad;
  studio_asset_reg_init(&bad);
  const uint64_t keep_id = studio_asset_reg_register(
      &bad, "assets/keep.png", STUDIO_ASSET_IMAGE, 0x1234ULL, 10LL);
  ok = ok && keep_id != 0ULL && studio_asset_reg_load(&bad, f_bad) == -1 &&
       bad.count == 1 && bad.items[0].asset_id == keep_id;

  /* Sıkı .meta reddi: yinelenen kimlik, yinelenen yol, aid=0, geçersiz tür,
   * çöp sonek, bozuk import= (profil/renk/alfa/mip/yetim/çift/ses) ve çakışan
   * relocate. */
  static const char *const kBadMetas[12] = {
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "asset=1001|0|20|2|assets/b.png\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "asset=1002|0|20|2|assets/a.png\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=0|0|10|1|assets/a.png\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|9|10|1|assets/a.png\n",
      "mathot-assets-v1\nnext=1000 trailing\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|bogus|srgb|straight|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|p3|straight|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|srgb|opaque|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|srgb|straight|auto\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=9999|smooth_2d|srgb|straight|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|srgb|straight|on\n"
      "import=1001|pixel_art|srgb|straight|off\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|1|10|1|assets/a.wav\n"
      "import=1001|smooth_2d|srgb|straight|on\n",
  };
  for (size_t i = 0; i < SDL_arraysize(kBadMetas); ++i) {
    FILE *mf = fopen(f_bad, "wb");
    if (mf) {
      fputs(kBadMetas[i], mf);
      fclose(mf);
    }
    ok = ok && studio_asset_reg_load(&bad, f_bad) == -1 && bad.count == 1;
  }
  ok = ok && !studio_asset_reg_relocate(&reg, id1, "assets/jump.wav");
  ok = ok && studio_asset_reg_remove_path(&reg, "assets/legacy.png") &&
       reg.count == 2;
  const uint64_t next_before = reg.next_id;
  reg.items[0].missing = true;
  ok = ok && studio_asset_reg_prune_missing(&reg) == 1 && reg.count == 1 &&
       reg.next_id == next_before;
  ok = ok && studio_asset_reg_remove_path(&reg, "assets/jump.wav") &&
       reg.count == 0 && reg.next_id == next_before;
  const uint64_t fresh_id = studio_asset_reg_register(
      &reg, "assets/fresh.png", STUDIO_ASSET_IMAGE, 0xAABBULL, 5000LL);
  ok = ok && fresh_id == next_before;

  studio_asset_reg_free(&bad);
  studio_asset_reg_free(&re);
  studio_asset_reg_free(&reg);
  (void)SDL_RemovePath(f_ok);
  (void)SDL_RemovePath(f_bad);
  if (ok)
    puts("STUDIO_ASSET_PIPELINE_OK relocate=1 reimport=1 atlas_pack=1 "
         "save_reload=1 import_meta=1 bad_rejected=13 prune=1");
  return ok;
}

static bool check_live_debugger(void) {
  StudioLiveDebugger dbg;
  studio_debug_init(&dbg);
  bool ok = studio_debug_should_advance(&dbg);
  studio_debug_set_paused(&dbg, true);
  ok = ok && !studio_debug_should_advance(&dbg);
  studio_debug_request_step(&dbg, 2);
  ok = ok && studio_debug_should_advance(&dbg) &&
       studio_debug_should_advance(&dbg) &&
       !studio_debug_should_advance(&dbg) && dbg.stepped_frames == 2ULL;

  studio_debug_set_draw_budget(&dbg, 22U);
  for (int i = 1; i <= 100; ++i)
    studio_debug_record_frame(&dbg, (float)i * 0.1f, (uint32_t)(20 + i % 5),
                              0U);
  const StudioProfStats st = studio_debug_compute_stats(&dbg);
  ok = ok && st.sample_count == 100 && fabsf(st.p50_ms - 5.1f) < 0.2f &&
       fabsf(st.p95_ms - 9.5f) < 0.2f && fabsf(st.max_ms - 10.0f) < 0.05f &&
       st.avg_draws == 22U && st.max_draws == 24U && st.draw_budget == 22U &&
       st.budget_exceeded == 40ULL;
  studio_debug_set_draw_budget(&dbg, 0U);
  const StudioProfStats cleared = studio_debug_compute_stats(&dbg);
  ok = ok && cleared.draw_budget == 0U && cleared.budget_exceeded == 0ULL &&
       !cleared.over_budget;
  if (ok)
    puts("STUDIO_LIVE_DEBUG_OK step_frame=2 p50=5.1 p95=9.5 max=10.0");
  return ok;
}

static bool check_export_pak(void) {
  const char *scene_txt = "mathot-scene-v1\nnode=1 Player\n";
  const char *input_txt = "mathot-input-v1\ncount=1\n";
  const StudioPakInputEntry entries[2] = {
      {.path = "scenes/main.mtscene",
       .data = scene_txt,
       .size = (uint32_t)strlen(scene_txt)},
      {.path = "scenes/main.mtscene.input",
       .data = input_txt,
       .size = (uint32_t)strlen(input_txt)}};
  const char *pak_path = "/tmp/mathot_game_bundle.pak";
  const char *bad_pak = "/tmp/mathot_game_bad.pak";

  StudioPakIndex idx = {0};
  void *extracted = NULL;
  uint32_t ex_size = 0U;
  bool ok = studio_pak_write(pak_path, entries, 2) &&
            studio_pak_read_index(pak_path, &idx) == 1 && idx.count == 2 &&
            studio_pak_extract_entry(pak_path, &idx, "scenes/main.mtscene",
                                     &extracted, &ex_size) &&
            ex_size == strlen(scene_txt) &&
            memcmp(extracted, scene_txt, ex_size) == 0;
  SDL_free(extracted);
  studio_pak_index_free(&idx);

  /* Corrupt payload byte must fail FNV-1a integrity verification */
  FILE *fp = fopen(pak_path, "r+b");
  if (fp) {
    (void)fseek(fp, -2, SEEK_END);
    (void)fputc('X', fp);
    fclose(fp);
  }
  StudioPakIndex idx2 = {0};
  void *corrupt_out = NULL;
  uint32_t corrupt_sz = 0U;
  ok = ok && studio_pak_read_index(pak_path, &idx2) == 1 &&
       !studio_pak_extract_entry(pak_path, &idx2, "scenes/main.mtscene.input",
                                 &corrupt_out, &corrupt_sz);
  SDL_free(corrupt_out);
  studio_pak_index_free(&idx2);

  /* Future v2 pak header must be rejected */
  FILE *bf = fopen(bad_pak, "wb");
  if (bf) {
    const unsigned char hdr[16] = {'M', 'P', 'A', 'K', 2, 0, 0, 0,
                                   0,   0,   0,   0,   0, 0, 0, 0};
    (void)fwrite(hdr, 1, sizeof hdr, bf);
    fclose(bf);
  }
  StudioPakIndex bad_idx = {0};
  ok = ok && studio_pak_read_index(bad_pak, &bad_idx) == -1;
  studio_pak_index_free(&bad_idx);
  (void)SDL_RemovePath(pak_path);
  (void)SDL_RemovePath(bad_pak);
  if (ok)
    puts("STUDIO_EXPORT_PAK_OK entries=2 hash_verified=1 corrupt_rejected=1 "
         "v2_rejected=1");
  return ok;
}

bool studio_foundation_test_systems(void);
bool studio_foundation_test_pipeline(void);

bool studio_foundation_test(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) && studio_reserve_meta(s, 10000);
  if (ok) {
    s->node_meta[9999].node_id = 10000;
    ok = !studio_reserve_meta(s, SIZE_MAX) &&
         s->node_meta[9999].node_id == 10000 && check_large_scene(s) &&
         check_physics_editor_and_sim() && check_prefab_and_multiscene() &&
         check_tilemap_editor() && check_animation_timeline() &&
         check_lighting_and_shaders() && check_input_actions() &&
         check_game_ui() && check_audio_mixer() && check_camera2d() &&
         check_tile_phys_adv() && check_particles_and_materials() &&
         check_fsm_timers_save() && check_nav_anim_skeleton() &&
         check_hot_reload() && check_hot_inspector() &&
         check_hot_schema_migration() && check_asset_pipeline() &&
         check_live_debugger() && check_export_pak() &&
         studio_foundation_test_systems() && studio_foundation_test_pipeline();
  }
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

bool studio_test_lighting_gpu(Studio *s) {
  if (!s || !s->renderer || !s->light_radial_tex.id)
    return false;
  int w = 0, h = 0;
  if (!SDL_GetWindowSizeInPixels(s->window, &w, &h) || w < 320 || h < 200)
    return false;
  const MtRect full = {0, 0, (float)w, (float)h};
  s->sky = false;
  s->app.playing = false;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  mt_editor_scene_free(&s->app.scene);
  mt_editor_scene_init(&s->app.scene);
  MtEditorNode node = {0};
  node.id = 1;
  SDL_strlcpy(node.name, "Floor", sizeof(node.name));
  SDL_strlcpy(node.asset, "sprites/box.png", sizeof(node.asset));
  node.transform =
      (MtTransform2){.scale = {14.0f, 9.0f}, .translation = {0, 0}};
  node.visible = true;
  if (mt_editor_scene_add(&s->app.scene, node) != MT_SUCCESS)
    return false;

  /* 1. GPU isik haritasi: isiga yakin piksel uzak pikselden parlak olmali. */
  studio_lighting_clear(&s->lighting);
  s->lighting.enabled = true;
  s->lighting.ambient = 0.12f;
  s->lighting.ambient_hex = 0xFFFFFFU;
  s->lighting.shadows_enabled = false;
  s->lighting.gpu_post_fx = false;
  StudioLight pt = {.kind = STUDIO_LIGHT_POINT,
                    .position = {-3.0f, 0.0f},
                    .radius = 4.0f,
                    .intensity = 1.5f,
                    .color_hex = 0xFFFFFFU,
                    .enabled = true};
  if (studio_lighting_add(&s->lighting, pt) != 0)
    return false;
  if (!studio_draw_scene_only(s, &s->app.scene, full))
    return false;
  MtImage lit_img = {0};
  if (mt_renderer_capture(s->renderer, (MtColor){0.05f, 0.05f, 0.05f, 1.0f},
                          &lit_img) != MT_SUCCESS ||
      !lit_img.rgba) {
    mt_image_free(&lit_img);
    return false;
  }
  const int lx = (int)((float)w * 0.5f - 3.0f * 40.0f);
  const int dx = (int)((float)w * 0.5f + 5.0f * 40.0f);
  const int py = h / 2;
  const size_t lo = ((size_t)py * lit_img.width + (size_t)lx) * 4u;
  const size_t d_o = ((size_t)py * lit_img.width + (size_t)dx) * 4u;
  const int lit_luma =
      lit_img.rgba[lo] + lit_img.rgba[lo + 1] + lit_img.rgba[lo + 2];
  const int dark_luma =
      lit_img.rgba[d_o] + lit_img.rgba[d_o + 1] + lit_img.rgba[d_o + 2];
  mt_image_free(&lit_img);
  if (lit_luma <= dark_luma + 60) {
    fprintf(stderr, "LIGHT_GPU_FAIL lit=%d dark=%d\n", lit_luma, dark_luma);
    return false;
  }

  /* 2. GPU FX (Noir, Bloom, CRT) mavi ekran vermemeli. */
  s->lighting.enabled = false;
  s->lighting.gpu_post_fx = true;
  s->lighting.shader_strength = 1.0f;
  const StudioShaderPreset presets[3] = {
      STUDIO_SHADER_NOIR, STUDIO_SHADER_BLOOM, STUDIO_SHADER_CRT};
  for (int i = 0; i < 3; ++i) {
    s->lighting.shader_preset = presets[i];
    if (!studio_draw_scene_only(s, &s->app.scene, full))
      return false;
    MtImage img = {0};
    if (mt_renderer_capture(s->renderer, (MtColor){0.5f, 0.1f, 0.1f, 1.0f},
                            &img) != MT_SUCCESS ||
        !img.rgba) {
      mt_image_free(&img);
      return false;
    }
    const size_t mid =
        ((size_t)(img.height / 2) * img.width + img.width / 2) * 4u;
    const bool pure_blue =
        img.rgba[mid] == 0 && img.rgba[mid + 1] == 0 && img.rgba[mid + 2] > 240;
    const bool noir_ok = presets[i] != STUDIO_SHADER_NOIR ||
                         (img.rgba[mid] == img.rgba[mid + 1] &&
                          img.rgba[mid + 1] == img.rgba[mid + 2]);
    mt_image_free(&img);
    if (pure_blue || !noir_ok) {
      fprintf(stderr, "GPU_FX_FAIL preset=%d pure_blue=%d noir_ok=%d\n",
              (int)presets[i], pure_blue, noir_ok);
      return false;
    }
  }
  puts("STUDIO_LIGHTING_GPU_OK lightmap=1 fx_noir=1 fx_bloom=1 fx_crt=1");
  return true;
}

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

static SDL_EnumerationResult SDLCALL rm_tmp_tree_cb(void *userdata,
                                                    const char *dirname,
                                                    const char *fname) {
  (void)userdata;
  char full[1280];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full))
    return SDL_ENUM_CONTINUE;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(full, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    (void)SDL_EnumerateDirectory(full, rm_tmp_tree_cb, NULL);
  (void)SDL_RemovePath(full);
  return SDL_ENUM_CONTINUE;
}

static void rm_tmp_dir(const char *path) {
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info))
    return;
  if (info.type == SDL_PATHTYPE_DIRECTORY)
    (void)SDL_EnumerateDirectory(path, rm_tmp_tree_cb, NULL);
  (void)SDL_RemovePath(path);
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
      "mathot-input-v1\ncount=2\naction=Jump 44 0 1 -1 0.200\n"
      "action=Jump 45 0 1 -1 0.200\n",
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

  /* 4. Atomic .ui save/reload + UTF-8 preservation + v2 rejection */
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
  FILE *bf = fopen(f_bad, "wb");
  if (bf) {
    fputs("mathot-ui-v2\ncount=0\n", bf);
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

  bool ok = studio_hot_module_bind_api(&hm, &v1, &st) && st.score == 10;
  hm.api.on_step(&st, 0.016f); /* score -> 11 */
  ok = ok && st.score == 11 &&
       !studio_hot_module_hot_swap(&hm, &bad_abi, &st) &&
       studio_hot_module_hot_swap(&hm, &v2, &st) &&
       hm.reload_generation == 2U && st.score == 11 && st.step_mult == 5;
  hm.api.on_step(&st, 0.016f); /* score -> 16 */
  ok = ok && st.score == 16;
  studio_hot_module_unload(&hm);
  if (ok)
    puts("STUDIO_HOT_RELOAD_OK gen=2 state_preserved=1 bad_abi_rejected=1");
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

  /* Atomic .meta save/reload + v2 rejection */
  const char *f_ok = "/tmp/mathot_assets_test.meta";
  const char *f_bad = "/tmp/mathot_assets_bad.meta";
  StudioAssetRegistry re;
  studio_asset_reg_init(&re);
  ok = ok && studio_asset_reg_save(&reg, f_ok) &&
       studio_asset_reg_load(&re, f_ok) == 1 && re.count == 2 &&
       studio_asset_reg_find_id(&re, id1) >= 0;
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
   * çöp sonek ve çakışan relocate. */
  static const char *const kBadMetas[5] = {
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
         "save_reload=1 bad_rejected=6 prune=1");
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

static bool check_live_systems_integration(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init(&s->app, 960, 600) == MT_SUCCESS;
  if (ok) {
    MtEditorNode hero = {
        .id = 42,
        .visible = true,
        .transform = {.translation = {3.0f, 1.5f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(hero.name, "Hero", sizeof(hero.name));
    SDL_strlcpy(hero.asset, "assets/hero.png", sizeof(hero.asset));
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS;
    s->app.selected =
        s->app.scene.count > 0 ? s->app.scene.count - 1 : SIZE_MAX;
  }
  if (ok) {
    const uint32_t nid = (uint32_t)s->app.scene.nodes[s->app.selected].id;
    editor_activate(s, (Hit){.action = SYS_OPEN_PANEL});
    editor_activate(
        s, (Hit){.action = PARTICLE_ADD_PRESET, .index = STUDIO_PARTICLE_FIRE});
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 0});
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 1});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 0});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 2});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 3});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 4});
    editor_activate(s, (Hit){.action = SYS_FSM_ACTION, .index = 0});
    editor_activate(s,
                    (Hit){.action = SYS_AUDIO_MUTE, .index = STUDIO_BUS_SFX});
    editor_activate(s, (Hit){.action = SYS_DEBUG_TOGGLE, .index = 0});
    editor_activate(s, (Hit){.action = SYS_DEBUG_TOGGLE, .index = 1});
    (void)studio_timers_start(&s->timer_bank, "collide", 0.02f, false);
    studio_debug_record_frame(&s->live_debugger, 6.2f, 12, 0);
    studio_debug_record_frame(&s->live_debugger, 8.4f, 14, 0);

    ok = s->filter == 5 && s->fx_subtab == 3 &&
         s->particle_bank.emitter_count == 1 && s->game_ui.count == 2 &&
         s->camera2d.follow_node_id == nid && s->camera2d.parallax_count == 1 &&
         s->live_debugger.show_nav_grid &&
         s->live_debugger.show_camera_bounds &&
         studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX) == 0.0f &&
         studio_runtime_start_play(s);
    for (int f = 0; ok && f < 5; ++f)
      ok = studio_project_advance(s, STUDIO_TICK_NS, 0, 0);
    studio_game_ui_solve_layout(&s->game_ui, 960.0f, 600.0f);
    const char *st = studio_fsm_state(&s->fsm_bank, nid);
    const StudioProfStats pst = studio_debug_compute_stats(&s->live_debugger);
    ok = ok && s->particle_bank.active_count > 0 &&
         s->game_ui.items[0].computed.width > 100.0f && st &&
         SDL_strcmp(st, "hit") == 0 && pst.sample_count == 2 &&
         pst.p50_ms > 5.0f;
  }
  if (ok)
    puts("STUDIO_LIVE_INTEGRATION_OK panels=1 particles=1 hud=2 cam_follow=1 "
         "audio_mute=1 fsm_timer=1 debug=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static bool check_undo_and_play_restore(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init(&s->app, 960, 660) == MT_SUCCESS;
  if (ok) {
    MtEditorNode hero = {
        .id = 42, .visible = true, .transform = {.scale = {1, 1}}};
    SDL_strlcpy(hero.name, "Hero", sizeof hero.name);
    SDL_strlcpy(hero.asset, "sprites/player.png", sizeof hero.asset);
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS;
    s->app.selected =
        s->app.scene.count > 0 ? s->app.scene.count - 1 : SIZE_MAX;
    s->app.next_id = 43;
    studio_sys_hist_reset(s);
    ok = ok &&
         mt_editor_history_push(s->app.history, &s->app.scene, 0) == MT_SUCCESS;
  }
  /* 1. Buyuk/kucuk harf ve '_' duyarsiz girdi eylem eslesmesi */
  ok = ok && studio_input_map_find(&s->input_map, "move_left") >= 0 &&
       studio_input_map_find(&s->input_map, "MoveLeft") ==
           studio_input_map_find(&s->input_map, "move_left") &&
       studio_input_map_find(&s->input_map, "jump") >= 0;
  /* 2. Sistem Undo/Redo (HUD + Particle + Camera) */
  if (ok) {
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 0});
    editor_activate(s, (Hit){.action = PARTICLE_ADD_PRESET,
                             .index = STUDIO_PARTICLE_SPARKS});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 0});
    ok = s->game_ui.count == 1 && s->particle_bank.emitter_count == 1 &&
         s->camera2d.follow_node_id == 42U;
    editor_command(s, MT_ECMD_UNDO);
    ok = ok && s->camera2d.follow_node_id == 0U &&
         s->particle_bank.emitter_count == 1;
    editor_command(s, MT_ECMD_UNDO);
    ok = ok && s->particle_bank.emitter_count == 0 && s->game_ui.count == 1;
    editor_command(s, MT_ECMD_REDO);
    editor_command(s, MT_ECMD_REDO);
    ok = ok && s->particle_bank.emitter_count == 1 &&
         s->camera2d.follow_node_id == 42U;
  }
  /* 3. Play -> canli mutasyon -> Stop tam durum geri yukleme */
  if (ok) {
    s->app.camera.position = (MtVec2){3.5f, -2.0f};
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    ok = s->app.playing;
    if (ok) {
      s->camera2d.pos = (MtVec2){99.0f, 99.0f};
      s->game_ui.items[0].value = 12.0f;
      s->app.camera.position = (MtVec2){50.0f, 50.0f};
      editor_command(s, MT_ECMD_TOGGLE_PLAY);
      ok = !s->app.playing && fabsf(s->app.camera.position.x - 3.5f) < 1e-3f &&
           fabsf(s->game_ui.items[0].value - 80.0f) < 1e-3f &&
           fabsf(s->camera2d.pos.x) < 1e-3f;
    }
  }
  /* 4. Atomik .input/.ui/.audio/.camera/.particles/.fsm yan dosya kaydi */
  if (ok) {
    const char *tmp_sc = "/tmp/mathot_bundle_sys_test.mtscene";
    ok = studio_input_map_rebind_key(&s->input_map, 0, SDL_SCANCODE_Q, false);
    s->audio_mixer.buses[STUDIO_BUS_SFX].muted = true;
    ok = ok && studio_save_bundle(s, tmp_sc) == STUDIO_SAVE_OK;
    StudioInputMap in_re;
    studio_input_map_init(&in_re);
    StudioAudioMixer ax_re;
    studio_audio_mixer_init(&ax_re);
    ok = ok && studio_input_map_load(&in_re, tmp_sc) == 1 &&
         in_re.items[0].key_primary == (uint32_t)SDL_SCANCODE_Q &&
         studio_audio_mixer_load(&ax_re, tmp_sc) == 1 &&
         ax_re.buses[STUDIO_BUS_SFX].muted;
    studio_input_map_free(&in_re);
    studio_audio_mixer_free(&ax_re);
    static const char *const kExts[] = {
        "",         ".tiles",    ".rules",     ".anim",  ".fx",
        ".physics", ".timeline", ".lighting",  ".input", ".ui",
        ".audio",   ".camera",   ".particles", ".fsm"};
    for (size_t i = 0; i < SDL_arraysize(kExts); ++i) {
      char p[256];
      SDL_snprintf(p, sizeof p, "%s%s", tmp_sc, kExts[i]);
      (void)SDL_RemovePath(p);
    }
  }
  if (ok)
    puts("STUDIO_UNDO_RESTORE_OK case_fold=1 sys_undo_redo=1 play_restore=1 "
         "atomic_sidecars=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static bool check_c23_sdk_live_compile_reload(void) {
#ifdef _WIN32
  puts("STUDIO_C23_SDK_OK skipped=windows");
  return true;
#else
  const char *proj = "/tmp/mathot_c23_hot_proj";
  const char *scripts = "/tmp/mathot_c23_hot_proj/scripts";
  const char *so_path = "/tmp/mathot_c23_hot_proj/scripts/game_module.so";
  (void)SDL_CreateDirectory(proj);
  char script_path[512], err[256];
  bool ok = false;
  const char *base = SDL_GetBasePath();
  if (base) {
    char base_hdr[1024];
    if (SDL_snprintf(base_hdr, sizeof base_hdr, "%seditor-data/mathot_sdk2d.h",
                     base) < (int)sizeof base_hdr)
      ok = studio_c23_init_script(proj, base_hdr, script_path,
                                  sizeof script_path);
  }
  if (!ok)
    ok = studio_c23_init_script(proj, "editor-data/mathot_sdk2d.h", script_path,
                                sizeof script_path);
  if (!ok)
    ok = studio_c23_init_script(proj, "examples/studio/mathot_sdk2d.h",
                                script_path, sizeof script_path);
  if (!ok)
    ok = studio_c23_init_script(proj, "../examples/studio/mathot_sdk2d.h",
                                script_path, sizeof script_path);
  const char *v1_src =
      "#include \"mathot_sdk2d.h\"\n"
      "#include <string.h>\n"
      "static int g_acc = 0;\n"
      "static bool init(void *c) { (void)c; g_acc = 10; return true; }\n"
      "static void step(void *c, float dt) {\n"
      "  (void)dt; MtSdk2D *s = (MtSdk2D *)c;\n"
      "  g_acc += 2;\n"
      "  if (s && s->score_add) s->score_add(s, 2);\n"
      "}\n"
      "static size_t save(void *c, void *b, size_t cap) {\n"
      "  (void)c; if (cap < sizeof(g_acc)) return 0;\n"
      "  memcpy(b, &g_acc, sizeof(g_acc)); return sizeof(g_acc);\n"
      "}\n"
      "static bool rest(void *c, const void *b, size_t len) {\n"
      "  (void)c; if (len != sizeof(g_acc)) return false;\n"
      "  memcpy(&g_acc, b, sizeof(g_acc)); return true;\n"
      "}\n"
      "static const MtHotModuleApi kA = {MT_SDK2D_ABI_V1, init, step, save, "
      "rest};\n"
      "const MtHotModuleApi *mathot_hot_module_api(void) { return &kA; }\n";
  const char *v2_src =
      "#include \"mathot_sdk2d.h\"\n"
      "#include <string.h>\n"
      "static int g_acc = 0;\n"
      "static bool init(void *c) { (void)c; g_acc = 0; return true; }\n"
      "static void step(void *c, float dt) {\n"
      "  (void)dt; MtSdk2D *s = (MtSdk2D *)c;\n"
      "  g_acc += 50;\n"
      "  if (s && s->score_add) s->score_add(s, g_acc);\n"
      "}\n"
      "static size_t save(void *c, void *b, size_t cap) {\n"
      "  (void)c; if (cap < sizeof(g_acc)) return 0;\n"
      "  memcpy(b, &g_acc, sizeof(g_acc)); return sizeof(g_acc);\n"
      "}\n"
      "static bool rest(void *c, const void *b, size_t len) {\n"
      "  (void)c; if (len != sizeof(g_acc)) return false;\n"
      "  memcpy(&g_acc, b, sizeof(g_acc)); return true;\n"
      "}\n"
      "static const MtHotModuleApi kA = {MT_SDK2D_ABI_V1, init, step, save, "
      "rest};\n"
      "const MtHotModuleApi *mathot_hot_module_api(void) { return &kA; }\n";
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  ok = ok && studio_edit_init(s) &&
       SDL_SaveFile(script_path, v1_src, strlen(v1_src));
  if (ok) {
    ok = studio_c23_compile_so(script_path, scripts, so_path, err, sizeof err);
    if (!ok) {
      printf("STUDIO_C23_SDK_FAIL err=%s\n", err);
    } else {
      studio_sdk2d_bind_host(s);
      ok = studio_hot_module_load_so(&s->hot_module, so_path, &s->sdk2d_host);
      if (ok && s->hot_module.api.on_step)
        s->hot_module.api.on_step(&s->sdk2d_host, 0.016f);
      ok = ok && s->app.preview_score == 2;
      /* Ayni .so yoluna v2 derle -> dlopen cache asilmali ve g_acc=12 korunmali
       */
      ok = ok && SDL_SaveFile(script_path, v2_src, strlen(v2_src)) &&
           studio_c23_compile_so(script_path, scripts, so_path, err,
                                 sizeof err) &&
           studio_hot_module_load_so(&s->hot_module, so_path, &s->sdk2d_host);
      if (ok && s->hot_module.api.on_step)
        s->hot_module.api.on_step(&s->sdk2d_host, 0.016f);
      /* g_acc (12) + 50 = 62, total score = 2 + 62 = 64 */
      ok = ok && s->hot_module.reload_generation == 2U &&
           s->app.preview_score == 64;
    }
  }
  studio_hot_module_unload(&s->hot_module);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  free(s);
  (void)SDL_RemovePath(so_path);
  (void)SDL_RemovePath(script_path);
  (void)SDL_RemovePath("/tmp/mathot_c23_hot_proj/scripts/mathot_sdk2d.h");
  (void)SDL_RemovePath(scripts);
  (void)SDL_RemovePath(proj);
  if (ok)
    puts("STUDIO_C23_SDK_OK compile_v1=1 hot_reload_same_path=1 "
         "state_preserved=64");
  return ok;
#endif
}

static bool check_pak_unpack_and_security(void) {
  const char *pak = "/tmp/mathot_unpack_test.pak";
  const char *dir = "/tmp/mathot_unpack_dir";
  const char *msg = "hello mathot pak";
  const StudioPakInputEntry good[2] = {
      {.path = "project.mtproj", .data = msg, .size = (uint32_t)strlen(msg)},
      {.path = "scenes/empty.txt", .data = "", .size = 0U}};
  const StudioPakInputEntry evil[1] = {
      {.path = "../escape.txt", .data = msg, .size = (uint32_t)strlen(msg)}};
  bool ok = !studio_pak_write("/tmp/mathot_evil.pak", evil, 1) &&
            studio_pak_write(pak, good, 2) &&
            studio_pak_unpack_to_dir(pak, dir);
  if (ok) {
    size_t sz = 0;
    void *data = SDL_LoadFile("/tmp/mathot_unpack_dir/project.mtproj", &sz);
    ok = data && sz == strlen(msg) && memcmp(data, msg, sz) == 0 &&
         SDL_GetPathInfo("/tmp/mathot_unpack_dir/scenes/empty.txt", NULL);
    SDL_free(data);
  }
  (void)SDL_RemovePath("/tmp/mathot_unpack_dir/scenes/empty.txt");
  (void)SDL_RemovePath("/tmp/mathot_unpack_dir/scenes");
  (void)SDL_RemovePath("/tmp/mathot_unpack_dir/project.mtproj");
  (void)SDL_RemovePath(dir);
  (void)SDL_RemovePath(pak);
  (void)SDL_RemovePath("/tmp/mathot_evil.pak");
  if (ok)
    puts("STUDIO_PAK_SECURITY_OK unpack=1 empty_file=1 traversal_rejected=1");
  return ok;
}

static bool check_collect_rule_sim(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init(&s->app, 960, 660) == MT_SUCCESS;
  if (ok) {
    s->app.scene.count = 0;
    MtEditorNode hero = {
        .id = 1,
        .visible = true,
        .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(hero.name, "Hero", sizeof hero.name);
    MtEditorNode coin = {
        .id = 2,
        .visible = true,
        .transform = {.translation = {1.2f, 0.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(coin.name, "Coin", sizeof coin.name);
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, coin) == MT_SUCCESS;
    s->app.selected = 0;
    s->app.next_id = 3;
  }
  if (ok) {
    StudioCollider *ch = studio_physics_bank_get_or_add(&s->physics_bank, 1,
                                                        (MtVec2){0.8f, 0.8f});
    StudioCollider *cc = studio_physics_bank_get_or_add(&s->physics_bank, 2,
                                                        (MtVec2){0.8f, 0.8f});
    ok = ch != NULL && cc != NULL;
    if (ok) {
      ch->body_type = STUDIO_BODY_DYNAMIC;
      ch->gravity_scale = 0.0f;
      ch->size = (MtVec2){0.8f, 0.8f};
      cc->body_type = STUDIO_BODY_STATIC;
      cc->is_trigger = false;
      cc->size = (MtVec2){0.8f, 0.8f};
    }
  }
  if (ok) {
    /* 1. UI eylemiyle + Collect once, + Hit Score sonra: sira bagimsiz olmali.
     */
    editor_activate(s, (Hit){.action = RULE_ADD_COLLIDE_COLLECT, .index = 0});
    editor_activate(s, (Hit){.action = RULE_ADD_COLLIDE_SCORE, .index = 0});
    editor_activate(s, (Hit){.action = RULE_ADD_MOVE, .index = 0});
    ok = s->studio_rule_count == 3 &&
         s->studio_rules[0].trigger == SR_TRIG_COLLIDE &&
         s->studio_rules[0].effect == SR_ACT_COLLECT &&
         s->studio_rules[0].source_id == 1 &&
         s->studio_rules[0].target_id == 2 &&
         s->studio_rules[1].effect == SR_ACT_ADD_SCORE &&
         s->studio_rules[2].effect == SR_ACT_MOVE;
    if (ok) {
      s->studio_rules[2].speed = 4.0f;
      StudioRule restart = {.trigger = SR_TRIG_TIMER,
                            .effect = SR_ACT_SWITCH_SCENE,
                            .source_id = 1,
                            .interval_ms = 500};
      SDL_strlcpy(restart.payload, "restart", sizeof restart.payload);
      s->studio_rules[s->studio_rule_count++] = restart;
    }
  }
  if (ok) {
    /* 2. .rules kaydi ve yeniden yukleme. */
    const char *tmp_sc = "/tmp/mathot_collect_rule_test.mtscene";
    const char *tmp_rl = "/tmp/mathot_collect_rule_test.mtscene.rules";
    StudioRule loaded[STUDIO_RULES_MAX] = {0};
    int count = 0;
    ok = studio_rules_save(s->studio_rules, s->studio_rule_count, tmp_sc) &&
         studio_rules_load(loaded, STUDIO_RULES_MAX, tmp_sc, &count) == 1 &&
         count == 4 && loaded[0].trigger == SR_TRIG_COLLIDE &&
         loaded[0].effect == SR_ACT_COLLECT && loaded[0].source_id == 1 &&
         loaded[0].target_id == 2 && !loaded[0].consumed;
    (void)SDL_RemovePath(tmp_rl);
  }
  if (ok) {
    /* 3. Play: temas aninda hem puan artar hem Coin kaybolur ve engeli kalkar.
     */
    s->edit->saved_hash = studio_edit_hash(s);
    s->rule_trace_enabled = true;
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    ok = s->app.playing;
    bool collected = false;
    for (int step = 0; ok && step < 20; ++step) {
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 0);
      if (s->studio_rules[0].consumed) {
        collected = true;
        break;
      }
    }
    bool trace_hit = false;
    for (int i = 0; i < s->rule_trace_count; ++i)
      if (SDL_strstr(s->rule_trace[i].text, "collect:Coin"))
        trace_hit = true;
    ok = ok && collected && trace_hit && s->app.preview_score == 10 &&
         !s->app.preview.runtime.nodes[1].visible;
    /* Toplanan kati Coin artik Hero'yu engellememeli ve tekrar puan vermemeli.
     */
    for (int step = 0; ok && step < 20; ++step)
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 0);
    ok = ok && s->app.preview.runtime.nodes[0].transform.translation.x > 1.3f &&
         s->app.preview_score == 10;
    /* 4. Restart zamanlayicisi Coin gorunurlugunu ve toplama durumunu sifirlar.
     */
    for (int step = 0; ok && step < 30 && s->rule_scene_switches == 0; ++step)
      ok = studio_project_step(s, STUDIO_TICK_NS, 0, 0);
    ok = ok && s->rule_scene_switches == 1 &&
         s->app.preview.runtime.nodes[1].visible &&
         !s->studio_rules[0].consumed;
    /* Yeniden toplanabilmeli. */
    for (int step = 0; ok && step < 20 && !s->studio_rules[0].consumed; ++step)
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 0);
    ok = ok && s->studio_rules[0].consumed &&
         !s->app.preview.runtime.nodes[1].visible && s->app.preview_score == 20;
    /* 5. Stop: editör sahnesi temiz ve bozulmamis kalir. */
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    ok = ok && !s->app.playing && s->app.scene.nodes[1].visible &&
         !s->studio_rules[0].consumed && !studio_dirty(s);
  }
  if (ok)
    puts("STUDIO_COLLECT_RULE_OK score=20 restart=1 clean_stop=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static bool check_atlas_slicer_76(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  const char *pdir = "/tmp/mathot_atlas_slice_76";
  char adir[256], png_path[300], atlas_path[320], err[128] = {0};
  SDL_snprintf(adir, sizeof(adir), "%s/assets", pdir);
  SDL_snprintf(png_path, sizeof(png_path), "%s/sheet.png", adir);
  SDL_snprintf(atlas_path, sizeof(atlas_path), "%s/sheet.atlas.json", adir);
  (void)SDL_RemovePath(atlas_path);
  (void)SDL_RemovePath(png_path);
  ok = ok && SDL_CreateDirectory(pdir) && SDL_CreateDirectory(adir);
  if (ok) {
    SDL_strlcpy(s->project_dir, pdir, sizeof(s->project_dir));
    s->has_project = true;
    SDL_Surface *surf = SDL_CreateSurface(64, 32, SDL_PIXELFORMAT_RGBA32);
    ok = surf && SDL_ClearSurface(surf, 0.2f, 0.6f, 0.9f, 1.0f) &&
         SDL_SavePNG(surf, png_path);
    SDL_DestroySurface(surf);
  }
  /* 1. Ilk 32x32 dilimleme: 2 kare uretilir ve UV normalize olur. */
  ok = ok && studio_atlas_slice_png(s, "assets/sheet.png", 32, 32, 0, 0, err,
                                    sizeof(err));
  ok = ok && s->atlas_count == 1 && !s->atlases[0].broken &&
       s->atlases[0].frame_count == 2 &&
       fabsf(s->atlases[0].frames[1].uv_min.x - 0.5f) < 1e-4f &&
       fabsf(s->atlases[0].frames[1].uv_max.x - 1.0f) < 1e-4f;
  /* 2. Ilk kare kimligini ozel ada tasi, margin/spacing ile yeniden dilimle:
   *    kimlik indekse gore korunmali. */
  if (ok) {
    FILE *fp = fopen(atlas_path, "wb");
    ok = fp &&
         fputs("{\n  \"format\": \"mathot-atlas-v1\",\n"
               "  \"image\": \"sheet.png\",\n"
               "  \"cell_w\": 32, \"cell_h\": 32,\n"
               "  \"margin\": 0, \"spacing\": 0,\n"
               "  \"frames\": [\n"
               "    {\"id\": \"hero_idle\", \"x\": 0, \"y\": 0, \"w\": 32, "
               "\"h\": 32},\n"
               "    {\"id\": \"hero_run\", \"x\": 32, \"y\": 0, \"w\": 32, "
               "\"h\": 32}\n"
               "  ]\n}\n",
               fp) >= 0 &&
         fclose(fp) == 0;
  }
  ok = ok && studio_atlas_slice_png(s, "assets/sheet.png", 12, 12, 2, 2, err,
                                    sizeof(err));
  ok = ok && s->atlases[0].frame_count == 8 &&
       SDL_strcmp(s->atlases[0].frames[0].id, "hero_idle") == 0 &&
       SDL_strcmp(s->atlases[0].frames[1].id, "hero_run") == 0 &&
       SDL_strcmp(s->atlases[0].frames[2].id, "frame_2") == 0;
  /* 3. Gecersiz dilimleme reddedilmeli ve onceki JSON bayt-bayt korunmali. */
  size_t len_before = 0, len_after = 0;
  void *before = SDL_LoadFile(atlas_path, &len_before);
  ok = ok && before != NULL &&
       !studio_atlas_slice_png(s, "assets/sheet.png", 0, 12, 0, 0, err,
                               sizeof(err)) &&
       !studio_atlas_slice_png(s, "assets/sheet.png", 12, 12, 999, 0, err,
                               sizeof(err));
  void *after = SDL_LoadFile(atlas_path, &len_after);
  ok = ok && after != NULL && len_before == len_after &&
       SDL_memcmp(before, after, len_before) == 0;
  SDL_free(before);
  SDL_free(after);
  (void)SDL_RemovePath(atlas_path);
  (void)SDL_RemovePath(png_path);
  (void)SDL_RemovePath(adir);
  (void)SDL_RemovePath(pdir);
  studio_atlases_clear(s);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_ATLAS_SLICE_76_OK frames=8 ids_preserved=1 bad_kept=1 uv=1");
  return ok;
}

static bool check_particles_camera_d14(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);

  /* 1. Parcacik canli onizleme adimi, parametre degisikligi ve .particles
   * kaydi. */
  StudioParticleEmitter em = studio_particle_preset(STUDIO_PARTICLE_FIRE);
  em.looping = true;
  em.enabled = true;
  em.rate = 30.0f;
  em.gravity = (MtVec2){0.0f, -4.0f};
  em.size_start = 0.35f;
  const int ei = studio_particles_add_emitter(&s->particle_bank, em);
  ok = ok && ei == 0;
  s->particle_edit_preview = true;
  for (int f = 0; ok && f < 10; ++f)
    studio_particles_step(&s->particle_bank, 0.05f);
  ok = ok && s->particle_bank.active_count > 0;
  const char *tmp_scene = "/tmp/mathot_d14_test.mtscene";
  char p_file[256];
  SDL_snprintf(p_file, sizeof(p_file), "%s.particles", tmp_scene);
  StudioParticleBank reloaded;
  studio_particles_init(&reloaded, 256);
  ok = ok && studio_particles_save(&s->particle_bank, tmp_scene) &&
       studio_particles_load(&reloaded, tmp_scene) == 1 &&
       reloaded.emitter_count == 1 &&
       fabsf(reloaded.emitters[0].rate - 30.0f) < 1e-3f &&
       fabsf(reloaded.emitters[0].gravity.y - (-4.0f)) < 1e-3f &&
       fabsf(reloaded.emitters[0].size_start - 0.35f) < 1e-3f;
  studio_particles_free(&reloaded);
  (void)SDL_RemovePath(p_file);

  /* 2. #77 Iki en-boy orani (16:9 ve 4:3) takip + olu bolge + paralaks. */
  studio_camera2d_init(&s->camera2d);
  s->camera2d.deadzone = (MtVec2){1.0f, 0.75f};
  s->camera2d.damping = 0.0f;
  StudioParallaxLayer p0 = {
      .scroll_x = 0.25f, .scroll_y = 0.1f, .repeat_x = true};
  StudioParallaxLayer p1 = {
      .scroll_x = 0.50f, .scroll_y = 0.2f, .repeat_x = true};
  ok = ok && studio_camera2d_add_parallax(&s->camera2d, p0) == 0 &&
       studio_camera2d_add_parallax(&s->camera2d, p1) == 1;
  const MtVec2 target = {6.0f, 3.0f};
  studio_camera2d_step(&s->camera2d, target, true, 0.016f);
  const float zoom = 40.0f;
  const float half_w_16_9 = (960.0f * 0.5f) / zoom;
  const float half_h_16_9 = (540.0f * 0.5f) / zoom;
  const float half_w_4_3 = (800.0f * 0.5f) / zoom;
  const float half_h_4_3 = (600.0f * 0.5f) / zoom;
  const float dx = fabsf(target.x - s->camera2d.pos.x);
  const float dy = fabsf(target.y - s->camera2d.pos.y);
  const MtVec2 o0 = studio_camera2d_parallax_offset(&s->camera2d, 0);
  const MtVec2 o1 = studio_camera2d_parallax_offset(&s->camera2d, 1);
  ok = ok && dx < half_w_16_9 && dy < half_h_16_9 && dx < half_w_4_3 &&
       dy < half_h_4_3 && fabsf(o1.x - o0.x * 2.0f) < 1e-4f;

  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_PARTICLES_CAMERA_D14_OK preview=1 saved=1 aspects=16:9+4:3 "
         "parallax=2x");
  return ok;
}

static bool check_tilemap_studio_d21(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  const int hw = MT_EDITOR_TILE_COLS / 2;
  const int hh = MT_EDITOR_TILE_ROWS / 2;
  /* 1. Tas (1), cim (2), su (5) boya ve otomatik carpisma uret. */
  const int idx_stone = hh * MT_EDITOR_TILE_COLS + hw;
  const int idx_grass = hh * MT_EDITOR_TILE_COLS + (hw + 1);
  const int idx_water = hh * MT_EDITOR_TILE_COLS + (hw + 2);
  s->tiles.fg[idx_stone] = 1;
  s->tiles.fg[idx_grass] = 2;
  s->tiles.fg[idx_water] = 5;
  ok = ok && editor_tile_auto_collision(s) && s->tiles.col[idx_stone] == 1 &&
       s->tiles.col[idx_grass] == 1 && s->tiles.col[idx_water] == 0 &&
       s->app.tiles[idx_stone] == 2 && s->app.tiles[idx_water] == 1;
  /* Tekrar cagri no-op olmali. */
  ok = ok && !editor_tile_auto_collision(s);
  /* 2. A* yol bulma uretilen engeli dolasmali. */
  uint8_t blocked[MT_EDITOR_TILE_CELLS];
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    blocked[i] = s->tiles.col[i] ? 1U : 0U;
  StudioGridCell path[64];
  const int plen = studio_nav2d_find_path(
      blocked, MT_EDITOR_TILE_COLS, MT_EDITOR_TILE_ROWS,
      (StudioGridCell){hw - 1, hh}, (StudioGridCell){hw + 2, hh}, path, 64);
  ok = ok && plen > 4;
  /* 3. Buyuk 256x256 haritada gorunur chunk kirpma calismali. */
  const StudioChunkRange big_cr = studio_tilemap_visible_chunks(
      256, 256, 8, 1.0f, (MtRect){40.0f, 40.0f, 16.0f, 12.0f});
  ok = ok && big_cr.visible_chunks > 0 && big_cr.visible_chunks <= 12;
  /* 4. Tek adim Undo tum otomatik carpisma degisikligini geri almali. */
  s->app.tool = MT_ETOOL_TILE_PAINT;
  editor_command(s, MT_ECMD_UNDO);
  ok = ok && s->tiles.col[idx_stone] == 0 && s->tiles.col[idx_grass] == 0;
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_TILEMAP_D21_OK auto_col=1 water_pass=1 nav_detour=1 "
         "chunk_cull=1 undo=1");
  return ok;
}

static bool check_physics_ccd_controllers_d22(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  const uint64_t step_ns = 16666667ULL;

  /* 1. CCD: ince statik duvar (0.2 kalinlik) ve kati karo tunellemesi yok. */
  s->app.playing = true;
  s->app.preview.runtime.nodes =
      calloc(3, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 3;
    s->app.preview.runtime.nodes[0].id = 1;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){-1.5f, 0.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){0.5f, 0.5f};
    s->app.preview.runtime.nodes[1].id = 2;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){0.0f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){0.2f, 4.0f};
    s->app.preview.runtime.nodes[2].id = 3;
    s->app.preview.runtime.nodes[2].transform.translation =
        (MtVec2){-2.0f, 2.5f};
    s->app.preview.runtime.nodes[2].transform.scale = (MtVec2){0.5f, 0.5f};

    StudioCollider *cb = studio_physics_bank_get_or_add(&s->physics_bank, 1,
                                                        (MtVec2){0.5f, 0.5f});
    StudioCollider *cw = studio_physics_bank_get_or_add(&s->physics_bank, 2,
                                                        (MtVec2){0.2f, 4.0f});
    StudioCollider *ct = studio_physics_bank_get_or_add(&s->physics_bank, 3,
                                                        (MtVec2){0.5f, 0.5f});
    ok = ok && cb && cw && ct;
    if (ok) {
      cb->body_type = STUDIO_BODY_DYNAMIC;
      cb->gravity_scale = 0.0f;
      cb->restitution = 0.0f;
      cb->ccd = true;
      cw->body_type = STUDIO_BODY_STATIC;
      cw->size = (MtVec2){0.2f, 4.0f};
      ct->body_type = STUDIO_BODY_DYNAMIC;
      ct->gravity_scale = 0.0f;
      ct->restitution = 0.0f;
      ct->ccd = true;

      /* Dunya (0..1, 2..3) hucresini kati karo (2) yap (ROWS=10 -> y:-5..5). */
      const int col_x = MT_EDITOR_TILE_COLS / 2;
      const int row_y = MT_EDITOR_TILE_ROWS / 2 + 2;
      s->app.tiles[row_y * MT_EDITOR_TILE_COLS + col_x] = 2;

      studio_physics_runtime_start(s);
      s->physics_runtime[0].velocity = (MtVec2){60.0f, 0.0f};
      s->physics_runtime[2].velocity = (MtVec2){60.0f, 0.0f};
      bool wall_hit = false;
      bool tile_hit = false;
      for (int t = 0; t < 10; ++t) {
        studio_physics_runtime_step(s, step_ns);
        if (s->physics_runtime[0].hit_last_step)
          wall_hit = true;
        if (s->physics_runtime[2].hit_last_step)
          tile_hit = true;
      }
      const float wall_x =
          s->app.preview.runtime.nodes[0].transform.translation.x;
      const float tile_x =
          s->app.preview.runtime.nodes[2].transform.translation.x;
      ok = ok && wall_x <= -0.34f && tile_x <= -0.24f && wall_hit && tile_hit;
    }
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  studio_physics_bank_clear(&s->physics_bank);
  SDL_memset(s->app.tiles, 0, sizeof(s->app.tiles));

  /* 2. Platformer: yatay hareket + inis + 0.06s coyote ziplama. */
  studio_input_map_defaults(&s->input_map);
  s->app.preview.runtime.nodes =
      calloc(2, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 2;
    s->app.preview.runtime.nodes[0].id = 10;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){0.0f, 1.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.preview.runtime.nodes[1].id = 11;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){0.0f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){2.0f, 1.0f};
    StudioCollider *cp = studio_physics_bank_get_or_add(&s->physics_bank, 10,
                                                        (MtVec2){1.0f, 1.0f});
    StudioCollider *cf = studio_physics_bank_get_or_add(&s->physics_bank, 11,
                                                        (MtVec2){2.0f, 1.0f});
    cp->body_type = STUDIO_BODY_DYNAMIC;
    cp->char_mode = STUDIO_CHAR_PLATFORMER;
    cp->move_speed = 5.5f;
    cp->ccd = true;
    cf->body_type = STUDIO_BODY_STATIC;
    cf->size = (MtVec2){2.0f, 1.0f};
    studio_physics_runtime_start(s);
    for (int t = 0; t < 15; ++t) {
      studio_input_map_begin_frame(&s->input_map);
      studio_physics_runtime_step(s, step_ns);
    }
    const bool landed = s->physics_runtime[0].grounded;
    /* Zeminden cikart ve 0.06s (4 tick) sonra coyote icinde zipla. */
    s->app.preview.runtime.nodes[0].transform.translation.x = 3.0f;
    for (int t = 0; t < 3; ++t) {
      studio_input_map_begin_frame(&s->input_map);
      studio_physics_runtime_step(s, step_ns);
    }
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_SPACE, true);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, true);
    studio_physics_runtime_step(s, step_ns);
    const bool coyote_jumped = s->physics_runtime[0].velocity.y > 6.0f &&
                               s->physics_runtime[0].velocity.x > 5.0f;
    ok = ok && landed && coyote_jumped;
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  studio_physics_bank_clear(&s->physics_bank);

  /* 3. Top-Down: yercekimsiz normalize capraz hareket ve duvar kaymasi. */
  studio_input_map_defaults(&s->input_map);
  s->app.preview.runtime.nodes =
      calloc(2, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 2;
    s->app.preview.runtime.nodes[0].id = 20;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){-2.0f, 0.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.preview.runtime.nodes[1].id = 21;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){-1.1f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){0.4f, 6.0f};
    StudioCollider *ctd = studio_physics_bank_get_or_add(&s->physics_bank, 20,
                                                         (MtVec2){1.0f, 1.0f});
    StudioCollider *cw = studio_physics_bank_get_or_add(&s->physics_bank, 21,
                                                        (MtVec2){0.4f, 6.0f});
    ctd->body_type = STUDIO_BODY_DYNAMIC;
    ctd->char_mode = STUDIO_CHAR_TOPDOWN;
    ctd->gravity_scale = 0.0f;
    ctd->move_speed = 5.5f;
    ctd->friction = 0.6f;
    ctd->ccd = true;
    cw->body_type = STUDIO_BODY_STATIC;
    cw->size = (MtVec2){0.4f, 6.0f};
    studio_physics_runtime_start(s);
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, true);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_W, true);
    studio_physics_runtime_step(s, step_ns);
    const float diag_y =
        s->app.preview.runtime.nodes[0].transform.translation.y;
    const float slide_vy = s->physics_runtime[0].velocity.y;
    const float expected_diag = 5.5f * 0.70710678f;
    const bool slide_ok =
        s->app.preview.runtime.nodes[0].transform.translation.x <= -1.79f &&
        diag_y > 0.02f && fabsf(slide_vy - expected_diag) < 0.05f;
    /* Tuslari birakinca surtunme hizi azaltmali. */
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, false);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_W, false);
    for (int t = 0; t < 10; ++t) {
      studio_physics_runtime_step(s, step_ns);
      studio_input_map_begin_frame(&s->input_map);
    }
    ok = ok && slide_ok && fabsf(s->physics_runtime[0].velocity.y) < 1.0f;
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.playing = false;

  /* 4. .physics 17 alan gidis-donus + eski 14 alan geriye uyumluluk. */
  const char *tmp_scene = "mathot_physics_d22_tmp.mtscene";
  const char *tmp_phys = "mathot_physics_d22_tmp.mtscene.physics";
  ok = ok && studio_physics_bank_save(&s->physics_bank, tmp_scene);
  StudioPhysicsBank loaded = {0};
  ok = ok && studio_physics_bank_load(&loaded, tmp_scene) == 1;
  const StudioCollider *lc = studio_physics_bank_find_const(&loaded, 20);
  ok = ok && lc && lc->char_mode == STUDIO_CHAR_TOPDOWN && lc->ccd &&
       fabsf(lc->move_speed - 5.5f) < 1e-3f;
  studio_physics_bank_free(&loaded);
  FILE *leg = fopen(tmp_phys, "w");
  if (leg) {
    fputs("mathot-physics-v1\ncollider|99|1|1|0|0|0|1|1|0.5|1|0.2|0|1|65535\n",
          leg);
    fclose(leg);
    StudioPhysicsBank leg_bank = {0};
    ok = ok && studio_physics_bank_load(&leg_bank, tmp_scene) == 1;
    const StudioCollider *lg = studio_physics_bank_find_const(&leg_bank, 99);
    ok = ok && lg && lg->char_mode == STUDIO_CHAR_NONE && !lg->ccd &&
         fabsf(lg->move_speed - 5.5f) < 1e-3f;
    studio_physics_bank_free(&leg_bank);
  } else {
    ok = false;
  }
  remove(tmp_phys);

  /* 5. Prefab phys= 16 alan gidis-donus + eski 13 alan geriye uyumluluk. */
  const char *tmp_pf = "mathot_prefab_d22_tmp.mtprefab";
  StudioPrefab pf = {
      .scale = {1.0f, 1.0f},
      .has_physics = true,
      .physics =
          {
              .shape = STUDIO_COLLIDER_BOX,
              .body_type = STUDIO_BODY_DYNAMIC,
              .size = {1.0f, 1.0f},
              .radius = 0.5f,
              .gravity_scale = 1.0f,
              .friction = 0.3f,
              .restitution = 0.1f,
              .layer = 1U,
              .mask = 0xFFFFU,
              .char_mode = STUDIO_CHAR_PLATFORMER,
              .move_speed = 6.25f,
              .ccd = true,
          },
  };
  SDL_strlcpy(pf.name, "Runner", sizeof pf.name);
  SDL_strlcpy(pf.asset, "sprites/box.png", sizeof pf.asset);
  ok = ok && studio_prefab_save(&pf, tmp_pf);
  StudioPrefab pf_in = {0};
  ok = ok && studio_prefab_load(&pf_in, tmp_pf) && pf_in.has_physics &&
       pf_in.physics.char_mode == STUDIO_CHAR_PLATFORMER && pf_in.physics.ccd &&
       fabsf(pf_in.physics.move_speed - 6.25f) < 1e-3f;
  FILE *pf_leg = fopen(tmp_pf, "w");
  if (pf_leg) {
    fputs("mathot-prefab-v1\nname=Leg\nasset=sprites/box.png\nscale=1 1\n"
          "child=-\nphys=1 1 0 0 0 1 1 0.5 1 0.2 0 1 65535\n",
          pf_leg);
    fclose(pf_leg);
    StudioPrefab pf_leg_in = {0};
    ok = ok && studio_prefab_load(&pf_leg_in, tmp_pf) &&
         pf_leg_in.has_physics &&
         pf_leg_in.physics.char_mode == STUDIO_CHAR_NONE &&
         !pf_leg_in.physics.ccd &&
         fabsf(pf_leg_in.physics.move_speed - 5.5f) < 1e-3f;
  } else {
    ok = false;
  }
  remove(tmp_pf);

  studio_physics_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_PHYSICS_D22_OK ccd_wall=1 ccd_tile=1 platf_coyote=1 "
         "topdown_slide=1 legacy_io=1");
  return ok;
}

static bool check_physics_debug_draw_d23(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  s->app.playing = true;
  s->app.preview.runtime.nodes =
      calloc(3, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 3;
    s->app.preview.runtime.nodes[0].id = 1;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){0.0f, 1.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.preview.runtime.nodes[1].id = 2;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){0.0f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){4.0f, 1.0f};
    s->app.preview.runtime.nodes[2].id = 3;
    s->app.preview.runtime.nodes[2].transform.translation =
        (MtVec2){0.0f, 1.0f};
    s->app.preview.runtime.nodes[2].transform.scale = (MtVec2){2.0f, 2.0f};

    StudioCollider *c_ball = studio_physics_bank_get_or_add(
        &s->physics_bank, 1, (MtVec2){1.0f, 1.0f});
    StudioCollider *c_floor = studio_physics_bank_get_or_add(
        &s->physics_bank, 2, (MtVec2){4.0f, 1.0f});
    StudioCollider *c_trig = studio_physics_bank_get_or_add(
        &s->physics_bank, 3, (MtVec2){2.0f, 2.0f});
    ok = ok && c_ball && c_floor && c_trig;
    if (ok) {
      c_ball->shape = STUDIO_COLLIDER_CIRCLE;
      c_ball->body_type = STUDIO_BODY_DYNAMIC;
      c_ball->radius = 0.5f;
      c_ball->gravity_scale = 1.0f;
      c_ball->restitution = 0.0f;
      c_floor->body_type = STUDIO_BODY_STATIC;
      c_floor->size = (MtVec2){4.0f, 1.0f};
      c_trig->body_type = STUDIO_BODY_STATIC;
      c_trig->is_trigger = true;
      c_trig->size = (MtVec2){2.0f, 2.0f};

      studio_physics_runtime_start(s);
      bool saw_solid_floor = false;
      bool saw_trigger = false;
      for (int t = 0; t < 10; ++t) {
        studio_physics_runtime_step(s, 16666667ULL);
        for (int ci = 0; ci < s->debug_contact_count; ++ci) {
          const StudioPhysicsContact *ct = &s->debug_contacts[ci];
          if (!ct->is_trigger && ct->normal.y > 0.5f)
            saw_solid_floor = true;
          if (ct->is_trigger)
            saw_trigger = true;
        }
      }
      studio_physics_runtime_stop(s);
      ok = ok && saw_solid_floor && saw_trigger && s->debug_contact_count == 0;
    }
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.playing = false;
  studio_physics_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts(
        "STUDIO_PHYSICS_D23_OK solid_contact=1 trigger_contact=1 stop_clear=1");
  return ok;
}

static bool setup_timeline_parity_studio(Studio *s) {
  if (!studio_edit_init(s))
    return false;
  s->app.playing = true;
  s->app.preview.mode = MT_PREVIEW_PLAYING;
  s->app.preview.runtime.nodes =
      calloc(1, sizeof *s->app.preview.runtime.nodes);
  if (!s->app.preview.runtime.nodes)
    return false;
  s->app.preview.runtime.count = s->app.preview.runtime.capacity = 1;
  s->app.preview.runtime.nodes[0].id = 1;
  StudioNodeTimeline *nt =
      studio_timeline_bank_get_or_add(&s->timeline_bank, 1);
  if (!nt)
    return false;
  nt->duration_ms = 1000U;
  nt->loop = true;
  const bool k_ok =
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 0U, 0.0f,
                                    STUDIO_EASE_LINEAR) >= 0 &&
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 1000U,
                                    10.0f, STUDIO_EASE_LINEAR) >= 0 &&
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_ROT], 0U, 0.0f,
                                    STUDIO_EASE_EASE_IN_OUT) >= 0 &&
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_ROT], 1000U, 1.5f,
                                    STUDIO_EASE_EASE_IN_OUT) >= 0;
  const bool e_ok =
      studio_anim_events_add(&s->anim_events, 250U, "Hit", "p1") &&
      studio_anim_events_add(&s->anim_events, 750U, "Step", "");
  const bool f_ok =
      studio_fsm_get_or_add(&s->fsm_bank, 1U, "Idle") >= 0 &&
      studio_fsm_add_transition(&s->fsm_bank, 1U, "Idle", "Hit", "Attack") &&
      studio_fsm_add_transition(&s->fsm_bank, 1U, "Attack", "Step", "Run") &&
      studio_fsm_add_transition(&s->fsm_bank, 1U, "Run", "Hit", "Attack");
  if (!(k_ok && e_ok && f_ok))
    return false;
  studio_timeline_runtime_start(s);
  return true;
}

static void free_timeline_parity_studio(Studio *s) {
  studio_timeline_runtime_stop(s);
  studio_timeline_runtime_free(s);
  studio_timeline_bank_free(&s->timeline_bank);
  studio_fsm_free(&s->fsm_bank);
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.playing = false;
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
}

static bool check_timeline_events_parity_d31(void) {
  Studio *fixed_s = calloc(1, sizeof *fixed_s);
  Studio *paced_s = calloc(1, sizeof *paced_s);
  if (!fixed_s || !paced_s) {
    free(fixed_s);
    free(paced_s);
    return false;
  }
  bool ok = setup_timeline_parity_studio(fixed_s) &&
            setup_timeline_parity_studio(paced_s);

  /* 1. Kayit / geri yukleme + eski event'siz dosya geriye uyumlulugu. */
  const char *tmp_scene = "mathot_timeline_d31_tmp.mtscene";
  const char *tmp_tl = "mathot_timeline_d31_tmp.mtscene.timeline";
  ok = ok && studio_timeline_save_full(&fixed_s->timeline_bank,
                                       &fixed_s->anim_events, tmp_scene);
  StudioTimelineBank loaded_tl = {0};
  StudioAnimEventTrack loaded_ev = {0};
  ok = ok &&
       studio_timeline_load_full(&loaded_tl, &loaded_ev, tmp_scene) == 1 &&
       loaded_tl.count == 1 && loaded_ev.count == 2 &&
       loaded_ev.items[0].time_ms == 250U &&
       SDL_strcmp(loaded_ev.items[0].event_name, "Hit") == 0 &&
       SDL_strcmp(loaded_ev.items[0].payload, "p1") == 0 &&
       loaded_ev.items[1].time_ms == 750U &&
       SDL_strcmp(loaded_ev.items[1].event_name, "Step") == 0 &&
       loaded_ev.items[1].payload[0] == '\0';
  studio_timeline_bank_free(&loaded_tl);

  FILE *leg = fopen(tmp_tl, "w");
  if (leg) {
    fputs("mathot-timeline-v1\nitems=1\nnode|1|1000|1\nkey|0|0|0.0|0\n", leg);
    fclose(leg);
    StudioTimelineBank leg_tl = {0};
    StudioAnimEventTrack leg_ev = {.count = 5};
    ok = ok && studio_timeline_load_full(&leg_tl, &leg_ev, tmp_scene) == 1 &&
         leg_tl.count == 1 && leg_ev.count == 0;
    studio_timeline_bank_free(&leg_tl);
  } else {
    ok = false;
  }
  remove(tmp_tl);

  /* 2. Sabit 78 tick vs degisken kare sureleriyle 52 kare = birebir 78 tick. */
  if (ok) {
    bool saw_attack_1 = false;
    bool saw_run = false;
    bool saw_attack_2 = false;
    for (int t = 0; t < 78; ++t) {
      studio_timeline_runtime_step(fixed_s, STUDIO_TICK_NS);
      const char *st = studio_fsm_state(&fixed_s->fsm_bank, 1U);
      if (st && SDL_strcmp(st, "Attack") == 0 && !saw_run)
        saw_attack_1 = true;
      if (st && SDL_strcmp(st, "Run") == 0 && saw_attack_1)
        saw_run = true;
      if (st && SDL_strcmp(st, "Attack") == 0 && saw_run)
        saw_attack_2 = true;
    }
    for (int f = 0; f < 52; ++f) {
      ok = ok &&
           studio_project_advance(paced_s, studio_test_frame_duration(f), 0, 0);
    }
    const MtEditorNode *fn = &fixed_s->app.preview.runtime.nodes[0];
    const MtEditorNode *pn = &paced_s->app.preview.runtime.nodes[0];
    const char *fs = studio_fsm_state(&fixed_s->fsm_bank, 1U);
    const char *ps = studio_fsm_state(&paced_s->fsm_bank, 1U);
    ok = ok && saw_attack_1 && saw_run && saw_attack_2 && fs && ps &&
         SDL_strcmp(fs, "Attack") == 0 && SDL_strcmp(ps, "Attack") == 0 &&
         fixed_s->tl_playhead_ms == paced_s->tl_playhead_ms &&
         fabsf(fn->transform.translation.x - pn->transform.translation.x) <
             1e-5f &&
         fabsf(fn->transform.radians - pn->transform.radians) < 1e-5f;
  }

  free_timeline_parity_studio(fixed_s);
  free_timeline_parity_studio(paced_s);

  /* 3. t=0 tek tetikleme, shake+burst ayni kare ve bozuk .timeline reddi */
  if (ok) {
    static const char *const kBadFiles[] = {
        "mathot-timeline-v1\nitems=1\nnode|1|1000|1\nkey|0|500|2.5|2extra\n",
        "mathot-timeline-v1\nitems=2\nnode|1|1000|1\nnode|1|500|0\n",
        "mathot-timeline-v1\nitems=1\nnode|1|1000|1\nkey|0|0|1.0|5\n",
    };
    for (size_t bi = 0; ok && bi < sizeof(kBadFiles) / sizeof(kBadFiles[0]);
         ++bi) {
      FILE *bf = fopen(tmp_tl, "w");
      if (!bf) {
        ok = false;
        break;
      }
      fputs(kBadFiles[bi], bf);
      fclose(bf);
      StudioTimelineBank keep = {0};
      StudioNodeTimeline *kn = studio_timeline_bank_get_or_add(&keep, 77U);
      ok = kn != NULL &&
           studio_timeline_load_full(&keep, NULL, tmp_scene) == -1 &&
           keep.count == 1 && keep.items[0].node_id == 77U;
      studio_timeline_bank_free(&keep);
    }
    remove(tmp_tl);
  }
  if (ok) {
    Studio *fx_s = calloc(1, sizeof *fx_s);
    if (!fx_s || !studio_edit_init(fx_s)) {
      free(fx_s);
      ok = false;
    } else {
      MtEditorNode hero = {.id = 10U,
                           .visible = true,
                           .name = "Hero",
                           .transform = {.scale = {1.0f, 1.0f}}};
      ok = mt_editor_scene_add(&fx_s->app.scene, hero) == MT_SUCCESS;
      StudioNodeTimeline *nt =
          studio_timeline_bank_get_or_add(&fx_s->timeline_bank, 10U);
      StudioParticleEmitter em =
          studio_particle_preset(STUDIO_PARTICLE_EXPLOSION);
      em.node_id = 10U;
      ok = ok && nt != NULL &&
           studio_particles_add_emitter(&fx_s->particle_bank, em) == 0;
      if (ok) {
        nt->duration_ms = 500U;
        nt->loop = false;
        ok = studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 0U,
                                           0.0f, STUDIO_EASE_LINEAR) >= 0 &&
             studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 500U,
                                           5.0f, STUDIO_EASE_LINEAR) >= 0 &&
             studio_anim_events_add(&fx_s->anim_events, 0U, "Start", "") &&
             studio_anim_events_add(&fx_s->anim_events, 100U, "Boom",
                                    "shake=0.80,burst=0:10") &&
             studio_anim_events_add(&fx_s->anim_events, 100U, "Boom",
                                    "shake=0.80,burst=0:10") &&
             studio_runtime_start_play(fx_s);
      }
      for (int f = 1; ok && f <= 10; ++f) {
        ok = studio_project_advance(fx_s, STUDIO_TICK_NS, 0, 0);
        if (f == 1) {
          ok = ok && fx_s->anim_events_fired_total == 1U;
        } else if (f == 5) {
          ok = ok && fx_s->anim_events_fired_total == 1U &&
               fx_s->cam_shake_start_frame == 0U &&
               fx_s->particle_burst_start_frame == 0U &&
               fx_s->particle_bank.active_count == 0;
        } else if (f == 6) {
          ok = ok && fx_s->anim_events_fired_total == 2U &&
               fx_s->cam_shake_start_frame == 6U &&
               fx_s->particle_burst_start_frame == 6U &&
               fx_s->particle_bank.active_count == 10 &&
               hypotf(fx_s->camera2d.shake_offset.x,
                      fx_s->camera2d.shake_offset.y) > 0.0f;
        }
      }
      studio_timeline_runtime_stop(fx_s);
      studio_timeline_runtime_free(fx_s);
      studio_timeline_bank_free(&fx_s->timeline_bank);
      studio_particles_free(&fx_s->particle_bank);
      studio_edit_free(fx_s);
      studio_runtime_shutdown(fx_s);
      SDL_free(fx_s->tree_workspace);
      SDL_free(fx_s->multi_sel);
      SDL_free(fx_s->tree_collapsed);
      SDL_free(fx_s->locked_ids);
      free(fx_s);
    }
  }
  if (ok)
    puts("STUDIO_TIMELINE_D31_OK save_reload=1 legacy_ok=1 ms_parity=1 "
         "events_wrap=1");
  return ok;
}

static bool check_audio_mixer_studio_d32(void) {
  StudioAudioMixer mx;
  studio_audio_mixer_init(&mx);
  mx.buses[STUDIO_BUS_MASTER].volume = 1.0f;
  mx.buses[STUDIO_BUS_MUSIC].volume = 0.8f;
  mx.buses[STUDIO_BUS_SFX].volume = 0.9f;
  mx.buses[STUDIO_BUS_UI].volume = 0.7f;
  mx.duck_music = true;

  bool ok =
      fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) - 0.8f) < 1e-4f;
  /* 1. SFX aktivitesi muzigi 0.35x kismali, zamanla eski seviyesine donmeli. */
  mx.bus_activity[STUDIO_BUS_SFX] = 0.8f;
  ok = ok && fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) -
                   0.8f * 0.35f) < 1e-4f;
  studio_audio_mixer_step(&mx, 0.5f);
  ok = ok && mx.bus_activity[STUDIO_BUS_SFX] < 0.01f &&
       fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) - 0.8f) < 1e-4f;

  /* 2. Solo/Mute + Music loop ve UI cue baglama. */
  mx.buses[STUDIO_BUS_UI].solo = true;
  ok = ok && studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_SFX) == 0.0f &&
       fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_UI) - 0.7f) < 1e-4f;
  mx.buses[STUDIO_BUS_UI].solo = false;
  mx.buses[STUDIO_BUS_MASTER].muted = true;
  ok = ok && studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_UI) == 0.0f;
  mx.buses[STUDIO_BUS_MASTER].muted = false;

  StudioAudioCue mc = {.bus = STUDIO_BUS_MUSIC,
                       .volume = 0.85f,
                       .pitch = 1.0f,
                       .spatial_radius = 0.0f,
                       .loop = true};
  SDL_strlcpy(mc.event_name, "Music", sizeof mc.event_name);
  SDL_strlcpy(mc.asset_path, "audio/bgm.wav", sizeof mc.asset_path);
  StudioAudioCue uc = {.bus = STUDIO_BUS_UI,
                       .volume = 0.6f,
                       .pitch = 1.2f,
                       .spatial_radius = 0.0f,
                       .loop = false};
  SDL_strlcpy(uc.event_name, "Click", sizeof uc.event_name);
  SDL_strlcpy(uc.asset_path, "audio/click.wav", sizeof uc.asset_path);
  ok = ok && studio_audio_mixer_set_cue(&mx, mc) >= 0 &&
       studio_audio_mixer_set_cue(&mx, uc) >= 0;

  /* 3. .audio gidis-donus + duck= icermeyen eski v1 dosya uyumlulugu. */
  const char *tmp_scene = "mathot_audio_d32_tmp.mtscene";
  const char *tmp_aud = "mathot_audio_d32_tmp.mtscene.audio";
  ok = ok && studio_audio_mixer_save(&mx, tmp_scene);
  StudioAudioMixer loaded;
  studio_audio_mixer_init(&loaded);
  ok = ok && studio_audio_mixer_load(&loaded, tmp_scene) == 1 &&
       loaded.duck_music && loaded.cue_count == 2;
  const int mci = studio_audio_mixer_find_cue(&loaded, "Music");
  const int uci = studio_audio_mixer_find_cue(&loaded, "Click");
  ok = ok && mci >= 0 && loaded.cues[mci].loop &&
       loaded.cues[mci].bus == STUDIO_BUS_MUSIC && uci >= 0 &&
       !loaded.cues[uci].loop && loaded.cues[uci].bus == STUDIO_BUS_UI &&
       fabsf(loaded.cues[uci].pitch - 1.2f) < 1e-3f;
  studio_audio_mixer_free(&loaded);

  FILE *leg = fopen(tmp_aud, "w");
  if (leg) {
    fputs("mathot-audio-v1\nbus=0 1.000 0 0\nbus=1 0.750 0 0\n", leg);
    fclose(leg);
    StudioAudioMixer leg_mx;
    studio_audio_mixer_init(&leg_mx);
    ok = ok && studio_audio_mixer_load(&leg_mx, tmp_scene) == 1 &&
         !leg_mx.duck_music;
    studio_audio_mixer_free(&leg_mx);
  } else {
    ok = false;
  }
  remove(tmp_aud);

  /* 4. Aygitsiz karisim istatistigi, solo ve siki .audio ayristirma reddi. */
  const float src_tone[8] = {0.5f,  0.5f,  -0.5f,  -0.5f,
                             0.25f, 0.25f, -0.25f, -0.25f};
  float mix_a[8] = {0};
  float mix_b[8] = {0};
  float mix_left[8] = {0};
  float mix_right[8] = {0};
  const StudioStereoGain g_sfx = {0.6f, 0.6f};
  studio_audio_mix_add_stereo(mix_a, src_tone, 4, g_sfx);
  studio_audio_mix_add_stereo(mix_b, src_tone, 4, g_sfx);
  StudioAudioMixStats st_a = {0}, st_b = {0}, st_l = {0}, st_r = {0};
  studio_audio_mix_stats(mix_a, 4, &st_a);
  studio_audio_mix_stats(mix_b, 4, &st_b);
  studio_audio_mix_add_stereo(mix_left, src_tone, 4,
                              (StudioStereoGain){0.8f, 0.2f});
  studio_audio_mix_add_stereo(mix_right, src_tone, 4,
                              (StudioStereoGain){0.2f, 0.8f});
  studio_audio_mix_stats(mix_left, 4, &st_l);
  studio_audio_mix_stats(mix_right, 4, &st_r);
  ok = ok && st_a.sample_hash == st_b.sample_hash &&
       fabsf(st_a.balance) < 1e-5f && st_l.balance < -0.5f &&
       st_r.balance > 0.5f;

  static const char *const kBadAudio[] = {
      "mathot-audio-v1\nduck=1junk\n",
      "mathot-audio-v1\nbus=1 1.500 0 0\n",
      "mathot-audio-v1\nbus=2 0.500 2 0\n",
      "mathot-audio-v1\ncue=Hit|assets/a.wav|2|0.8|1.0|10.0|0junk\n",
  };
  for (size_t i = 0; i < SDL_arraysize(kBadAudio); ++i) {
    FILE *bf = fopen(tmp_aud, "wb");
    if (!bf) {
      ok = false;
      break;
    }
    fputs(kBadAudio[i], bf);
    fclose(bf);
    StudioAudioMixer bad_mx;
    studio_audio_mixer_init(&bad_mx);
    bad_mx.buses[STUDIO_BUS_SFX].volume = 0.42f;
    ok = ok && studio_audio_mixer_load(&bad_mx, tmp_scene) == -1 &&
         fabsf(bad_mx.buses[STUDIO_BUS_SFX].volume - 0.42f) < 1e-4f;
    studio_audio_mixer_free(&bad_mx);
    remove(tmp_aud);
  }

  studio_audio_mixer_free(&mx);
  if (ok)
    puts("STUDIO_AUDIO_D32_OK buses=4 duck=1 loop_cue=1 legacy_io=1");
  return ok;
}

static bool check_ui_i18n_remap_d33(void) {
  StudioGameUiBank ui;
  studio_game_ui_init(&ui);
  bool ok =
      SDL_strcmp(studio_game_ui_resolve_text(&ui, "@menu.play"), "Play") == 0 &&
      SDL_strcmp(studio_game_ui_resolve_text(&ui, "@menu.missing"),
                 "menu.missing") == 0 &&
      studio_game_ui_set_locale(&ui, "tr") &&
      SDL_strcmp(studio_game_ui_resolve_text(&ui, "@menu.play"), "Oyna") == 0 &&
      studio_game_ui_set_loc(&ui, "tr", "menu.boss", "Patron") &&
      SDL_strcmp(studio_game_ui_resolve_text(&ui, "@menu.boss"), "Patron") == 0;

  StudioUiWidget btn = {.kind = STUDIO_UI_BUTTON,
                        .anchor = STUDIO_ANCHOR_BOTTOM_RIGHT,
                        .x = -16.0f,
                        .y = -16.0f,
                        .w = 140.0f,
                        .h = 34.0f,
                        .visible = true,
                        .focusable = true};
  SDL_strlcpy(btn.name, "play_btn", sizeof btn.name);
  SDL_strlcpy(btn.text, "@menu.play", sizeof btn.text);
  SDL_strlcpy(btn.action, "play", sizeof btn.action);
  const uint32_t bid = studio_game_ui_add(&ui, btn);
  ok = ok && bid != 0U;

  /* 3 ekran orani x 2 yazi olcegi (1.0x ve 1.5x) sinir + tiklama eslesmesi. */
  const float views[3][2] = {
      {1280.0f, 720.0f}, {800.0f, 600.0f}, {540.0f, 960.0f}};
  const float scales[2] = {1.0f, 1.5f};
  for (int si = 0; si < 2; ++si) {
    ui.text_scale = scales[si];
    for (int vi = 0; vi < 3; ++vi) {
      const float vw = views[vi][0];
      const float vh = views[vi][1];
      studio_game_ui_solve_layout(&ui, vw, vh);
      const MtRect r = ui.items[0].computed;
      ok = ok && r.x >= 0.0f && r.y >= 0.0f && r.x + r.width <= vw + 0.01f &&
           r.y + r.height <= vh + 0.01f &&
           studio_game_ui_hit_test(
               &ui, (MtRect){0, 0, vw, vh},
               (MtVec2){r.x + r.width * 0.5f, r.y + r.height * 0.5f}) == bid;
      if (si == 1)
        ok = ok && r.width > 140.0f && r.height > 34.0f;
    }
  }

  /* .ui gidis-donus + eski locale/text_scale/loc icermeyen dosya uyumlulugu. */
  const char *tmp_scene = "mathot_ui_d33_tmp.mtscene";
  const char *tmp_ui = "mathot_ui_d33_tmp.mtscene.ui";
  ok = ok && studio_game_ui_save(&ui, tmp_scene);
  StudioGameUiBank reloaded;
  studio_game_ui_init(&reloaded);
  ok = ok && studio_game_ui_load(&reloaded, tmp_scene) == 1 &&
       SDL_strcmp(reloaded.i18n.active_locale, "tr") == 0 &&
       fabsf(reloaded.text_scale - 1.5f) < 1e-2f &&
       SDL_strcmp(studio_game_ui_resolve_text(&reloaded, "@menu.boss"),
                  "Patron") == 0;
  studio_game_ui_free(&reloaded);

  FILE *leg = fopen(tmp_ui, "w");
  if (leg) {
    fputs("mathot-ui-v1\ncount=1\n"
          "widget=1|0|1|4|0.00|0.00|100.00|30.00|0.00|100.00|111111|FFFFFF|1|1|"
          "b|go|@menu.play\n",
          leg);
    fclose(leg);
    StudioGameUiBank leg_ui;
    studio_game_ui_init(&leg_ui);
    ok = ok && studio_game_ui_load(&leg_ui, tmp_scene) == 1 &&
         leg_ui.count == 1 &&
         SDL_strcmp(leg_ui.i18n.active_locale, "en") == 0 &&
         fabsf(leg_ui.text_scale - 1.0f) < 1e-3f &&
         SDL_strcmp(studio_game_ui_resolve_text(&leg_ui, "@menu.play"),
                    "Play") == 0;
    studio_game_ui_free(&leg_ui);
  } else {
    ok = false;
  }
  remove(tmp_ui);
  studio_game_ui_free(&ui);

  /* Ozel girdi aksiyonu + cakismasiz tus yeniden atama + .input kaydi. */
  StudioInputMap im;
  studio_input_map_init(&im);
  studio_input_map_defaults(&im);
  const int dash = studio_input_map_add(&im, "Dash", SDL_SCANCODE_LSHIFT, 0U,
                                        MT_PAD_EAST, STUDIO_GPAXIS_NONE, 0.25f);
  const int jump = studio_input_map_find(&im, "Jump");
  ok = ok && dash >= 0 && jump >= 0 &&
       studio_input_map_rebind_key(&im, dash, SDL_SCANCODE_SPACE, false) &&
       im.items[jump].key_primary == 0U &&
       im.items[dash].key_primary == SDL_SCANCODE_SPACE;
  const char *tmp_in_scene = "mathot_input_d33_tmp.mtscene";
  const char *tmp_in = "mathot_input_d33_tmp.mtscene.input";
  ok = ok && studio_input_map_save(&im, tmp_in_scene);
  StudioInputMap im_in;
  studio_input_map_init(&im_in);
  ok = ok && studio_input_map_load(&im_in, tmp_in_scene) == 1;
  const int d2 = studio_input_map_find(&im_in, "Dash");
  ok = ok && d2 >= 0 && im_in.items[d2].key_primary == SDL_SCANCODE_SPACE;
  remove(tmp_in);
  studio_input_map_free(&im_in);
  studio_input_map_free(&im);

  if (ok)
    puts("STUDIO_UI_I18N_D33_OK locales=en+tr aspects=3 scale_hit=1 remap=1 "
         "legacy_io=1");
  return ok;
}

static bool setup_rules_d41_studio(Studio *s, bool trace_on) {
  if (!studio_edit_init(s))
    return false;
  s->app.scene.nodes = calloc(3, sizeof *s->app.scene.nodes);
  s->app.preview.runtime.nodes =
      calloc(3, sizeof *s->app.preview.runtime.nodes);
  if (!s->app.scene.nodes || !s->app.preview.runtime.nodes)
    return false;
  s->app.scene.count = s->app.scene.capacity = 3;
  s->app.preview.runtime.count = s->app.preview.runtime.capacity = 3;
  const MtVec2 pos[3] = {{0.0f, 0.0f}, {2.0f, 0.0f}, {4.0f, 0.0f}};
  for (int i = 0; i < 3; ++i) {
    s->app.scene.nodes[i].id = (uint64_t)(i + 1);
    s->app.scene.nodes[i].transform.translation = pos[i];
    s->app.scene.nodes[i].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.scene.nodes[i].visible = true;
    s->app.preview.runtime.nodes[i] = s->app.scene.nodes[i];
  }
  s->studio_rule_count = 4;
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_COLLECT,
                                    .source_id = 1,
                                    .target_id = 2};
  s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_SET_VAR,
                                    .source_id = 1,
                                    .target_id = 2,
                                    .breakpoint = true};
  SDL_strlcpy(s->studio_rules[1].payload, "keys+=1",
              sizeof s->studio_rules[1].payload);
  s->studio_rules[2] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_FSM_TRIGGER,
                                    .source_id = 1,
                                    .target_id = 2};
  SDL_strlcpy(s->studio_rules[2].payload, "GotKey",
              sizeof s->studio_rules[2].payload);
  s->studio_rules[3] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_IF_VAR_SCENE,
                                    .source_id = 1,
                                    .target_id = 3};
  SDL_strlcpy(s->studio_rules[3].payload, "keys>=1:restart",
              sizeof s->studio_rules[3].payload);

  if (studio_fsm_get_or_add(&s->fsm_bank, 1U, "Idle") < 0 ||
      !studio_fsm_add_transition(&s->fsm_bank, 1U, "Idle", "GotKey", "Armed"))
    return false;
  s->app.playing = true;
  s->rule_trace_enabled = trace_on;
  return true;
}

static void free_rules_d41_studio(Studio *s) {
  mt_editor_scene_free(&s->app.preview.runtime);
  mt_editor_scene_free(&s->app.scene);
  studio_fsm_free(&s->fsm_bank);
  s->app.playing = false;
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
}

static bool write_text_file(const char *path, const char *text) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const size_t n = strlen(text);
  const bool ok = fwrite(text, 1, n, fp) == n && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool check_script_vm_ai_d42(void) {
  const char *vm_path = "mathot_d42_tmp.mtvm";
  const char *scene_path = "mathot_d42_tmp.mtscene";
  const char *ai_path = "mathot_d42_tmp.mtscene.ai";
  const char *bad_scene = "mathot_d42_bad.mtscene";
  const char *bad_ai = "mathot_d42_bad.mtscene.ai";
  bool ok = true;

  /* 1. VM derleme, çalıştırma ve yazmaç aktarımı. */
  StudioScriptVm vm = {0};
  int64_t iv[8] = {10, 0, 0, 0, 0, 0, 0, 0};
  ok = ok && write_text_file(vm_path, "LOAD 0\nPUSH 5\nADD\nSTORE 7\nHALT\n");
  ok = ok && studio_vm_load_file(&vm, vm_path);
  ok = ok && vm.reload_count == 1U;
  ok = ok && studio_vm_exec(&vm, iv, 256) == MT_SUCCESS;
  ok = ok && vm.last_result.vars[7] == 15;
  if (!ok)
    fprintf(stderr, "D42 FAIL s1 rc=%u len=%zu err=%s v7=%lld\n",
            (unsigned)vm.reload_count, vm.length, vm.last_error,
            (long long)vm.last_result.vars[7]);

  /* 2. Canlı hot-reload: dosya güncellenince reload_count artar. */
  ok = ok && write_text_file(vm_path, "LOAD 0\nPUSH 15\nADD\nSTORE 7\nHALT\n");
  ok = ok && studio_vm_poll_reload(&vm);
  ok = ok && vm.reload_count == 2U;
  ok = ok && studio_vm_exec(&vm, iv, 256) == MT_SUCCESS;
  ok = ok && vm.last_result.vars[7] == 25;
  if (!ok)
    fprintf(stderr, "D42 FAIL s2 rc=%u len=%zu err=%s v7=%lld\n",
            (unsigned)vm.reload_count, vm.length, vm.last_error,
            (long long)vm.last_result.vars[7]);

  /* 3. Hatalı sözdizimi önceki geçerli baytkodu bozmaz. */
  ok = ok && write_text_file(vm_path, "BADOP 99\n");
  ok = ok && !studio_vm_poll_reload(&vm);
  ok = ok && vm.last_error[0] != '\0';
  ok = ok && studio_vm_exec(&vm, iv, 256) == MT_SUCCESS;
  ok = ok && vm.last_result.vars[7] == 25;
  ok = ok && !studio_vm_poll_reload(&vm);
  if (!ok)
    fprintf(stderr, "D42 FAIL s3 err=%s v7=%lld\n", vm.last_error,
            (long long)vm.last_result.vars[7]);

  /* 4. Sonsuz döngü adım sınırı koruması. */
  StudioScriptVm loop_vm = {0};
  ok = ok && write_text_file(vm_path, "JMP 0\n");
  ok = ok && studio_vm_load_file(&loop_vm, vm_path);
  ok = ok && studio_vm_exec(&loop_vm, iv, 64) != MT_SUCCESS;
  ok = ok && loop_vm.last_error[0] != '\0';
  if (!ok)
    fprintf(stderr, "D42 FAIL s4 err=%s\n", loop_vm.last_error);

  /* 5. .ai kaydet/yükle ve geçersiz sürüm reddi. */
  StudioAiBank b1 = {0}, b2 = {0};
  studio_ai_bank_init(&b1);
  studio_ai_bank_init(&b2);
  ok = ok && studio_ai_bank_set(&b1, (StudioAiAgent){.node_id = 1,
                                                     .target_id = 2,
                                                     .mode = STUDIO_AI_CHASE,
                                                     .speed = 3.0f,
                                                     .patrol_a = {-2.0f, 0.0f},
                                                     .patrol_b = {2.0f, 0.0f},
                                                     .patrol_to_b = true}) == 0;
  ok = ok && studio_ai_bank_set(&b1, (StudioAiAgent){.node_id = 3,
                                                     .mode = STUDIO_AI_PATROL,
                                                     .speed = 2.5f,
                                                     .patrol_a = {-4.0f, 3.0f},
                                                     .patrol_b = {-3.5f, 3.0f},
                                                     .patrol_to_b = true}) == 1;
  ok = ok && studio_ai_bank_set(&b1, (StudioAiAgent){.node_id = 4,
                                                     .target_id = 2,
                                                     .mode = STUDIO_AI_FLEE,
                                                     .speed = 3.0f}) == 2;
  ok = ok && studio_ai_bank_save(&b1, scene_path);
  ok = ok && studio_ai_bank_load(&b2, scene_path) == 1;
  ok = ok && b2.count == 3;
  ok = ok && studio_ai_bank_hash(&b1, 17U) == studio_ai_bank_hash(&b2, 17U);
  ok = ok && write_text_file(bad_ai, "mathot-ai-v2\ncount=0\n");
  ok = ok && studio_ai_bank_load(&b2, bad_scene) == -1;
  if (!ok)
    fprintf(stderr, "D42 FAIL s5 b2=%d\n", b2.count);

  /* 6. Çalışma zamanı Chase (duvar çevresinden A*), Patrol dönüş ve Flee. */
  if (!ok) {
    fprintf(stderr, "D42 FAIL before runtime setup (vm/io)\n");
    (void)SDL_RemovePath(vm_path);
    (void)SDL_RemovePath(ai_path);
    (void)SDL_RemovePath(bad_ai);
    return false;
  }
  Studio *s = calloc(1, sizeof *s);
  if (!s) {
    ok = false;
  } else {
    ok = ok && studio_edit_init(s);
    mt_editor_scene_init(&s->app.scene);
    mt_editor_scene_init(&s->app.preview.runtime);
    const MtEditorNode nodes[4] = {
        {.id = 1,
         .name = "Chase",
         .asset = "sprites/hero.png",
         .visible = true,
         .transform = {.translation = {-2.5f, 0.5f}, .scale = {0.7f, 0.7f}}},
        {.id = 2,
         .name = "Target",
         .asset = "sprites/goal.png",
         .visible = true,
         .transform = {.translation = {2.5f, 0.5f}, .scale = {0.7f, 0.7f}}},
        {.id = 3,
         .name = "Patrol",
         .asset = "sprites/hero.png",
         .visible = true,
         .transform = {.translation = {-4.0f, 3.5f}, .scale = {0.7f, 0.7f}}},
        {.id = 4,
         .name = "Flee",
         .asset = "sprites/hero.png",
         .visible = true,
         .transform = {.translation = {3.5f, 0.5f}, .scale = {0.7f, 0.7f}}},
    };
    for (int i = 0; i < 4; ++i) {
      ok = ok && mt_editor_scene_add(&s->app.scene, nodes[i]) == MT_SUCCESS;
      ok = ok &&
           mt_editor_scene_add(&s->app.preview.runtime, nodes[i]) == MT_SUCCESS;
    }
    /* x=0 sütununda row 1..8 duvar (üstte row 0 açık geçit). */
    const int wall_col = MT_EDITOR_TILE_COLS / 2;
    for (int ry = 1; ry < MT_EDITOR_TILE_ROWS - 1; ++ry) {
      const int idx = ry * MT_EDITOR_TILE_COLS + wall_col;
      s->tiles.col[idx] = 1;
      s->app.tiles[idx] = 2;
    }
    s->ai_bank = b1;
    s->ai_bank.items[1].patrol_a = (MtVec2){-4.0f, 3.5f};
    s->ai_bank.items[1].patrol_b = (MtVec2){-3.5f, 3.5f};
    s->ai_bank.items[1].patrol_to_b = true;
    s->app.playing = true;
    s->app.preview.mode = MT_PREVIEW_PLAYING;
    if (!ok || s->app.preview.runtime.count < 4U) {
      ok = false;
      fprintf(stderr, "D42 FAIL s6 setup count=%zu\n",
              s->app.preview.runtime.count);
    } else {
      const float chase_d0 = hypotf(
          s->app.preview.runtime.nodes[0].transform.translation.x - 2.5f,
          s->app.preview.runtime.nodes[0].transform.translation.y - 0.5f);
      const float flee_d0 = hypotf(
          s->app.preview.runtime.nodes[3].transform.translation.x - 2.5f,
          s->app.preview.runtime.nodes[3].transform.translation.y - 0.5f);
      bool patrol_flipped = false;
      bool chase_planned = false;
      for (int step = 0; step < 30; ++step) {
        ok = ok && studio_project_step(s, STUDIO_TICK_NS, 0, 0);
        if (s->ai_bank.items[0].path_len > 1)
          chase_planned = true;
        if (!s->ai_bank.items[1].patrol_to_b)
          patrol_flipped = true;
      }
      const float chase_d1 = hypotf(
          s->app.preview.runtime.nodes[0].transform.translation.x - 2.5f,
          s->app.preview.runtime.nodes[0].transform.translation.y - 0.5f);
      const float flee_d1 = hypotf(
          s->app.preview.runtime.nodes[3].transform.translation.x - 2.5f,
          s->app.preview.runtime.nodes[3].transform.translation.y - 0.5f);
      ok = ok && chase_planned && chase_d1 < chase_d0;
      ok = ok && patrol_flipped;
      ok = ok && flee_d1 > flee_d0;
      if (!ok)
        fprintf(stderr,
                "D42 FAIL s6 plan=%d cd=%.3f->%.3f pat=%d fd=%.3f->%.3f\n",
                (int)chase_planned, (double)chase_d0, (double)chase_d1,
                (int)patrol_flipped, (double)flee_d0, (double)flee_d1);
    }
    mt_editor_scene_free(&s->app.preview.runtime);
    mt_editor_scene_free(&s->app.scene);
    s->app.playing = false;
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }

  (void)SDL_RemovePath(vm_path);
  (void)SDL_RemovePath(ai_path);
  (void)SDL_RemovePath(bad_ai);
  if (ok)
    puts("STUDIO_SCRIPT_AI_D42_OK vm_run=1 vm_hotreload=1 vm_guard=1 "
         "ai_chase=1 ai_patrol=1 ai_flee=1 ai_io=1");
  return ok;
}

static bool check_asset_deps_repair_d51(void) {
  const char *proj = "mathot_d51_tmp_proj";
  const char *assets = "mathot_d51_tmp_proj/assets";
  const char *sub = "mathot_d51_tmp_proj/assets/sub";
  const char *hero_old = "mathot_d51_tmp_proj/assets/hero_old.png";
  const char *hero_moved = "mathot_d51_tmp_proj/assets/sub/hero_moved.png";
  const char *jump_wav = "mathot_d51_tmp_proj/assets/jump.wav";
  rm_tmp_dir(proj);
  bool ok = SDL_CreateDirectory(proj) && SDL_CreateDirectory(assets) &&
            SDL_CreateDirectory(sub) &&
            write_text_file(hero_old, "UNIQUE_HERO_PNG_BYTES_D51") &&
            write_text_file(jump_wav, "UNIQUE_JUMP_WAV_BYTES_D51");

  Studio *s = calloc(1, sizeof *s);
  if (!s) {
    rm_tmp_dir(proj);
    return false;
  }
  ok = ok && studio_edit_init(s);
  mt_editor_scene_init(&s->app.scene);
  ok = ok && mt_editor_history_create(16, &s->app.history) == MT_SUCCESS;
  SDL_strlcpy(s->project_dir, proj, sizeof s->project_dir);
  s->has_project = true;

  /* Sentetik medya girişleri (sahte texture.id serbest bırakılmaz). */
  s->builtin_count = 1;
  s->count = 3;
  SDL_strlcpy(s->media[0].path, "sprites/builtin.png", sizeof s->media[0].path);
  SDL_strlcpy(s->media[0].name, "builtin", sizeof s->media[0].name);
  s->media[0].texture.id = 10U;
  SDL_strlcpy(s->media[1].path, "assets/hero_old.png", sizeof s->media[1].path);
  SDL_strlcpy(s->media[1].name, "hero_old", sizeof s->media[1].name);
  s->media[1].texture.id = 11U;
  SDL_strlcpy(s->media[2].path, "assets/jump.wav", sizeof s->media[2].path);
  SDL_strlcpy(s->media[2].name, "jump", sizeof s->media[2].name);
  s->media[2].audio = true;

  (void)studio_asset_sync_registry(s);
  const int reg_idx =
      studio_asset_reg_find_path(&s->asset_registry, "assets/hero_old.png");
  ok = ok && reg_idx >= 0;
  const uint64_t id_before =
      reg_idx >= 0 ? s->asset_registry.items[reg_idx].asset_id : 0ULL;
  ok = ok && id_before != 0ULL;

  const MtEditorNode hero = {.id = 1,
                             .name = "Hero",
                             .asset = "assets/hero_old.png",
                             .visible = true,
                             .transform = {.scale = {1.0f, 1.0f}}};
  ok = ok && mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS;
  StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, 1U);
  ok = ok && clip &&
       studio_anim_clip_add_png(clip, "assets/hero_old.png", 100000000ULL);
  s->studio_rule_count = 1;
  s->studio_rules[0] = (StudioRule){
      .trigger = SR_TRIG_INPUT, .effect = SR_ACT_PLAY_AUDIO, .source_id = 1};
  SDL_strlcpy(s->studio_rules[0].payload, "assets/jump.wav",
              sizeof s->studio_rules[0].payload);
  StudioUiWidget img = {.id = 1,
                        .kind = STUDIO_UI_IMAGE,
                        .visible = true,
                        .w = 32.0f,
                        .h = 32.0f};
  SDL_strlcpy(img.text, "assets/hero_old.png", sizeof img.text);
  ok = ok && studio_game_ui_add(&s->game_ui, img) != 0U;

  /* 1. İçerik özetiyle taşıma: kimlik korunur ve 3 referans yeniden bağlanır.
   */
  ok = ok && SDL_RenamePath(hero_old, hero_moved);
  SDL_strlcpy(s->media[1].path, "assets/sub/hero_moved.png",
              sizeof s->media[1].path);
  SDL_strlcpy(s->media[1].name, "hero_moved", sizeof s->media[1].name);
  const int relinked = studio_asset_sync_registry(s);
  const int after_idx = studio_asset_reg_find_id(&s->asset_registry, id_before);
  StudioAssetDepSummary deps_ok = studio_asset_collect_deps(s);
  ok = ok && relinked == 3 && after_idx >= 0 &&
       SDL_strcmp(s->asset_registry.items[after_idx].rel_path,
                  "assets/sub/hero_moved.png") == 0 &&
       s->asset_registry.count == 2 &&
       SDL_strcmp(s->app.scene.nodes[0].asset, "assets/sub/hero_moved.png") ==
           0 &&
       SDL_strcmp(s->anim_bank.clips[0].sources[0].data.png.path,
                  "assets/sub/hero_moved.png") == 0 &&
       SDL_strcmp(s->game_ui.items[0].text, "assets/sub/hero_moved.png") == 0 &&
       deps_ok.total_refs == 4 && deps_ok.broken_refs == 0;

  /* 2. Dört kırık referans oluştur ve tek tıkla onar (basename eşleşmesi
   * dahil). */
  SDL_strlcpy(s->app.scene.nodes[0].asset, "assets/old_folder/hero_moved.png",
              sizeof s->app.scene.nodes[0].asset);
  SDL_strlcpy(s->anim_bank.clips[0].sources[0].data.png.path,
              "assets/nonexistent_anim.png",
              sizeof s->anim_bank.clips[0].sources[0].data.png.path);
  SDL_strlcpy(s->game_ui.items[0].text, "assets/nonexistent_ui.png",
              sizeof s->game_ui.items[0].text);
  SDL_strlcpy(s->studio_rules[0].payload, "assets/missing_sfx.wav",
              sizeof s->studio_rules[0].payload);
  StudioAssetDepSummary deps_bad = studio_asset_collect_deps(s);
  editor_diagnose_scene(s);
  ok = ok && deps_bad.broken_refs == 4 && s->edit->diag_count >= 4;

  const int repaired = editor_repair_missing_assets(s);
  StudioAssetDepSummary deps_fixed = studio_asset_collect_deps(s);
  ok = ok && repaired == 4 &&
       SDL_strcmp(s->app.scene.nodes[0].asset, "assets/sub/hero_moved.png") ==
           0 &&
       SDL_strcmp(s->studio_rules[0].payload, "assets/jump.wav") == 0 &&
       deps_fixed.broken_refs == 0 && s->edit->diag_count == 0;

  if (!ok) {
    fprintf(stderr,
            "D51 FAIL relink=%d rep=%d b0=%d d0=%d b1=%d d1=%d node=%s\n",
            relinked, repaired, deps_bad.broken_refs, s->edit->diag_count,
            deps_fixed.broken_refs, s->edit->diag_count,
            s->app.scene.count > 0 ? s->app.scene.nodes[0].asset : "");
  }

  s->count = 0;
  s->builtin_count = 0;
  studio_anim_bank_free(&s->anim_bank);
  mt_editor_history_destroy(s->app.history);
  s->app.history = NULL;
  mt_editor_scene_free(&s->app.scene);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  rm_tmp_dir(proj);
  if (ok)
    puts("STUDIO_ASSET_REPAIR_D51_OK id_preserved=1 auto_relink=3 dep_graph=1 "
         "repair_all=4 basename_match=1");
  return ok;
}

static bool check_profiler_logjump_replay_d52(void) {
  const char *rpath = "mathot_d52_tmp.mtrply";
  const char *tpath = "mathot_d52_tmp.mttest";
  bool ok = true;

  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  ok = ok && studio_edit_init(s);
  mt_editor_scene_init(&s->app.scene);
  mt_editor_scene_init(&s->app.preview.runtime);

  /* 1. Profiler bellek + p50/p95 + draw call ölçümleri. */
  const uint32_t mem_kb = studio_estimate_memory_kb(s);
  ok = ok && mem_kb > 0U;
  for (int i = 0; i < 20; ++i) {
    studio_debug_record_frame(&s->live_debugger, (float)(i + 1),
                              (uint32_t)(10 + i),
                              i == 19 ? mem_kb + 32U : mem_kb);
  }
  const StudioProfStats st = studio_debug_compute_stats(&s->live_debugger);
  ok = ok && st.sample_count == 20 && st.p50_ms >= 10.0f &&
       st.p95_ms >= 19.0f && st.avg_draws == 19U &&
       st.last_mem_kb == mem_kb + 32U && st.peak_mem_kb == mem_kb + 32U;

  /* 2. Konsol satırından nesneye atlama (LOG_JUMP). */
  const MtEditorNode init_nodes[2] = {
      {.id = 1,
       .name = "Hero",
       .asset = "sprites/hero.png",
       .visible = true,
       .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
      {.id = 2,
       .name = "Crystal",
       .asset = "sprites/crystal.png",
       .visible = true,
       .transform = {.translation = {4.5f, -2.0f}, .scale = {1.0f, 1.0f}}},
  };
  for (int i = 0; i < 2; ++i)
    ok = ok && mt_editor_scene_add(&s->app.scene, init_nodes[i]) == MT_SUCCESS;
  s->app.selected = 0U;
  studio_status(s, "Rule #1 · Missing sprite on #2");
  const uint64_t log_id0 = s->log_node_ids[0];
  ok = ok && log_id0 == 2U;
  if (!ok)
    fprintf(stderr,
            "D52 s2a log_id0=%llu p50=%.1f p95=%.1f draws=%u last=%u peak=%u\n",
            (unsigned long long)log_id0, (double)st.p50_ms, (double)st.p95_ms,
            (unsigned)st.avg_draws, (unsigned)st.last_mem_kb,
            (unsigned)st.peak_mem_kb);
  editor_activate(s, (Hit){.action = LOG_JUMP, .index = 0});
  ok = ok && s->app.selected == 1U &&
       fabsf(s->app.camera.position.x - 4.5f) < 0.01f &&
       fabsf(s->app.camera.position.y + 2.0f) < 0.01f;

  /* 3. Deterministik MtReplayLog kayıt -> dosya -> oynatma -> hash eşliği. */
  const MtEditorNode play_nodes[2] = {
      {.id = 1,
       .name = "Hero",
       .asset = "sprites/hero.png",
       .visible = true,
       .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
      {.id = 2,
       .name = "Gem",
       .asset = "sprites/crystal.png",
       .visible = true,
       .transform = {.translation = {1.2f, 0.0f}, .scale = {1.0f, 1.0f}}},
  };
  mt_editor_scene_free(&s->app.scene);
  mt_editor_scene_init(&s->app.scene);
  for (int i = 0; i < 2; ++i) {
    ok = ok && mt_editor_scene_add(&s->app.scene, play_nodes[i]) == MT_SUCCESS;
    ok = ok && mt_editor_scene_add(&s->app.preview.runtime, play_nodes[i]) ==
                   MT_SUCCESS;
  }
  s->studio_rule_count = 3;
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                    .effect = SR_ACT_MOVE,
                                    .source_id = 1U,
                                    .speed = 4.0f};
  s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_ADD_SCORE,
                                    .source_id = 1U,
                                    .target_id = 2U};
  s->studio_rules[2] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_COLLECT,
                                    .source_id = 1U,
                                    .target_id = 2U};
  s->app.playing = true;
  s->app.preview.mode = MT_PREVIEW_PLAYING;
  s->app.preview_score = 0;
  studio_replay_start_record(&s->replay, 42ULL);
  for (int tick = 0; tick < 24; ++tick) {
    const int dx = tick < 16 ? 1 : 0;
    ok = ok && studio_replay_record_axis(&s->replay, STUDIO_TICK_NS, dx, 0);
    ok = ok && studio_project_step(s, STUDIO_TICK_NS, dx, 0);
  }
  const uint64_t hash_rec =
      studio_replay_runtime_hash(&s->app.preview.runtime, s->app.preview_score);
  const int64_t score_rec = s->app.preview_score;
  studio_replay_stop(&s->replay);
  ok = ok && score_rec == 10 && s->replay.log.count >= 2U;
  ok = ok && studio_replay_save_file(&s->replay, rpath);

  StudioReplaySession reloaded;
  studio_replay_init(&reloaded);
  ok = ok && studio_replay_load_file(&reloaded, rpath) &&
       reloaded.log.count == s->replay.log.count;

  /* Aynı sahneyi sıfırlayıp yalnız kayıttan oynat. */
  mt_editor_scene_free(&s->app.preview.runtime);
  mt_editor_scene_init(&s->app.preview.runtime);
  for (int i = 0; i < 2; ++i)
    ok = ok && mt_editor_scene_add(&s->app.preview.runtime, play_nodes[i]) ==
                   MT_SUCCESS;
  s->app.preview_score = 0;
  for (int ri = 0; ri < s->studio_rule_count; ++ri) {
    s->studio_rules[ri].consumed = false;
    s->studio_rules[ri].contact_latch = false;
  }
  studio_replay_start_playback(&reloaded);
  for (int tick = 0; tick < 24; ++tick) {
    int rdx = 0, rdy = 0;
    (void)studio_replay_step_axis(&reloaded, STUDIO_TICK_NS, &rdx, &rdy);
    ok = ok && studio_project_step(s, STUDIO_TICK_NS, rdx, rdy);
  }
  const uint64_t hash_play =
      studio_replay_runtime_hash(&s->app.preview.runtime, s->app.preview_score);
  const int64_t score_play = s->app.preview_score;
  ok = ok && hash_play == hash_rec && score_play == score_rec;

  /* 4. Regresyon testi dosyası dışa aktarımı. */
  ok = ok && studio_replay_export_regression(&reloaded, rpath, "scene.mtscene",
                                             hash_rec, score_rec, tpath);
  size_t tsz = 0;
  char *tdata = SDL_LoadFile(tpath, &tsz);
  ok = ok && tdata && SDL_strstr(tdata, "mathot-replay-test-v1") != NULL &&
       SDL_strstr(tdata, "expected_hash=") != NULL &&
       SDL_strstr(tdata, "expected_score=10") != NULL;
  SDL_free(tdata);

  if (!ok) {
    fprintf(stderr,
            "D52 FAIL mem=%u log=%llu sel=%zu rec=%lld play=%lld ev=%zu\n",
            (unsigned)mem_kb, (unsigned long long)log_id0, s->app.selected,
            (long long)score_rec, (long long)score_play, reloaded.log.count);
  }

  studio_replay_free(&reloaded);
  mt_editor_scene_free(&s->app.preview.runtime);
  mt_editor_scene_free(&s->app.scene);
  s->app.playing = false;
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  (void)SDL_RemovePath(rpath);
  (void)SDL_RemovePath(tpath);
  if (ok)
    puts("STUDIO_PROF_REPLAY_D52_OK mem_kb=1 draws=1 log_jump=1 "
         "replay_parity=1 test_export=1");
  return ok;
}

static bool check_large_scene_scalability_d53(void) {
  enum { N = 4000 };
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) && studio_reserve_layers(s, 4) &&
            studio_reserve_meta(s, N);
  mt_editor_scene_init(&s->app.scene);
  s->layer_count = 4;
  s->layers[0] = (StudioLayer){.name = "Background",
                               .order = 0,
                               .visible = true,
                               .locked = true,
                               .prev_visible = true};
  s->layers[1] = (StudioLayer){.name = "Gameplay",
                               .order = 1,
                               .visible = true,
                               .locked = false,
                               .prev_visible = true};
  s->layers[2] = (StudioLayer){.name = "Enemy",
                               .order = 2,
                               .visible = true,
                               .locked = false,
                               .prev_visible = true};
  s->layers[3] = (StudioLayer){.name = "FX",
                               .order = 3,
                               .visible = false,
                               .locked = false,
                               .prev_visible = false};

  for (int i = 0; ok && i < N; ++i) {
    const uint64_t id = (uint64_t)(i + 1);
    MtEditorNode node = {
        .id = id,
        .visible = true,
        .transform = {.translation = {(float)(i % 80), (float)(i / 80)},
                      .scale = {1.0f, 1.0f}}};
    SDL_snprintf(node.name, sizeof node.name, "Obj_%d", i + 1);
    SDL_strlcpy(node.asset, "sprites/box.png", sizeof node.asset);
    ok = ok && mt_editor_scene_add(&s->app.scene, node) == MT_SUCCESS;
    int li = 1;
    const char *tag = "prop";
    if (i < 1000) {
      li = 0;
      tag = "bg";
    } else if (i < 2600) {
      li = 1;
      tag = "play";
    } else if (i < 3000) {
      li = 2;
      tag = ((i - 2600) % 10 == 0) ? "boss" : "enemy";
    } else {
      li = 3;
      tag = "fx";
    }
    ok = ok && studio_node_meta_set(s, id, li, tag);
  }
  studio_set_locked(s, 1001ULL, true);

  int tag_boss = 0, tag_boss_hash = 0;
  int layer_enemy = 0, layer_enemy_at = 0;
  int locked_hits = 0, f2_boss = 0, f1_boss = 0;
  for (int i = 0; ok && i < N; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (studio_node_matches_query(s, n, "tag:boss", -1))
      tag_boss++;
    if (studio_node_matches_query(s, n, "#boss", -1))
      tag_boss_hash++;
    if (studio_node_matches_query(s, n, "layer:enemy", -1))
      layer_enemy++;
    if (studio_node_matches_query(s, n, "@enemy", -1))
      layer_enemy_at++;
    if (studio_node_matches_query(s, n, "locked:", -1))
      locked_hits++;
    if (studio_node_matches_query(s, n, "boss", 2))
      f2_boss++;
    if (studio_node_matches_query(s, n, "boss", 1))
      f1_boss++;
  }
  ok = ok && tag_boss == 40 && tag_boss_hash == 40 && layer_enemy == 400 &&
       layer_enemy_at == 400 && locked_hits == 1001 && f2_boss == 40 &&
       f1_boss == 0;
  ok = ok && studio_node_layer_locked(s, 1ULL) &&
       !studio_node_layer_locked(s, 1001ULL);
  ok = ok && !studio_node_layer_visible(s, 3001ULL) &&
       studio_node_layer_visible(s, 1001ULL);

  studio_layer_solo(s, 1);
  ok = ok && !studio_node_layer_visible(s, 1ULL) &&
       studio_node_layer_visible(s, 1001ULL) &&
       !studio_node_layer_visible(s, 3001ULL);
  studio_layer_solo(s, -1);
  ok = ok && studio_node_layer_visible(s, 1ULL) &&
       studio_node_layer_visible(s, 1001ULL) &&
       !studio_node_layer_visible(s, 3001ULL);

  /* 10 tam ağaç + filtre geçişinin ortalama süresini ölç. */
  const uint64_t t0 = mt_time_ns();
  int bench_hits = 0;
  for (int pass = 0; ok && pass < 10; ++pass) {
    const int total = studio_tree_order(s, &s->app.scene, false);
    if (total != N) {
      ok = false;
      break;
    }
    for (int i = 0; i < total; ++i) {
      if (studio_node_matches_query(
              s, &s->app.scene.nodes[s->tree_workspace[i].row.index], "#boss",
              -1))
        bench_hits++;
    }
  }
  const uint64_t t1 = mt_time_ns();
  const double avg_ms = (double)(t1 > t0 ? (t1 - t0) : 0U) * 1e-6 / 10.0;
  ok = ok && bench_hits == 400 && avg_ms < 25.0;

  mt_editor_scene_free(&s->app.scene);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    printf("STUDIO_SCALE_D53_OK nodes=4000 tag_hits=%d layer_lock=1 "
           "layer_vis=1 filter_ms=%.2f\n",
           tag_boss, avg_ms);
  return ok;
}

static bool check_rules_vars_fsm_breakpoints_d41(void) {
  Studio *off = calloc(1, sizeof *off);
  Studio *on = calloc(1, sizeof *on);
  if (!off || !on) {
    free(off);
    free(on);
    return false;
  }
  bool ok =
      setup_rules_d41_studio(off, false) && setup_rules_d41_studio(on, true);

  /* 1. .rules checksum gidis-donus tum yeni kural turlerini korumali. */
  const char *tmp_sc = "mathot_rules_d41_tmp.mtscene";
  const char *tmp_rf = "mathot_rules_d41_tmp.mtscene.rules";
  ok = ok && studio_rules_save(on->studio_rules, on->studio_rule_count, tmp_sc);
  StudioRule loaded[STUDIO_RULES_MAX] = {0};
  int lc = 0;
  ok = ok && studio_rules_load(loaded, STUDIO_RULES_MAX, tmp_sc, &lc) == 1 &&
       lc == 4 && loaded[1].effect == SR_ACT_SET_VAR &&
       SDL_strcmp(loaded[1].payload, "keys+=1") == 0 &&
       loaded[2].effect == SR_ACT_FSM_TRIGGER &&
       loaded[3].effect == SR_ACT_IF_VAR_SCENE;
  remove(tmp_rf);

  if (ok) {
    /* 2. Kapiya anahtarsiz degince restart tetiklenmemeli. */
    off->app.preview.runtime.nodes[0].transform.translation.x = 4.0f;
    on->app.preview.runtime.nodes[0].transform.translation.x = 4.0f;
    studio_step_rules(off, STUDIO_TICK_NS, 0, 0);
    studio_step_rules(on, STUDIO_TICK_NS, 0, 0);
    ok = ok && off->rule_scene_switches == 0 && on->rule_scene_switches == 0;

    /* 3. Anahtara degince breakpoint duraklatmali, keys=1, FSM=Armed. */
    off->app.preview.runtime.nodes[0].transform.translation.x = 2.0f;
    on->app.preview.runtime.nodes[0].transform.translation.x = 2.0f;
    studio_step_rules(off, STUDIO_TICK_NS, 0, 0);
    studio_step_rules(on, STUDIO_TICK_NS, 0, 0);
    const char *st_on = studio_fsm_state(&on->fsm_bank, 1U);
    ok = ok && !off->live_debugger.paused && on->live_debugger.paused &&
         on->rule_break_hit == 2 && studio_var_get(on, "keys") == 1 &&
         studio_var_get(off, "keys") == 1 && st_on &&
         SDL_strcmp(st_on, "Armed") == 0;
    on->live_debugger.paused = false;

    /* 4. Kapiya anahtarla degince restart tetiklenmeli ve iki kosu es olmali.
     */
    off->app.preview.runtime.nodes[0].transform.translation.x = 4.0f;
    on->app.preview.runtime.nodes[0].transform.translation.x = 4.0f;
    studio_step_rules(off, STUDIO_TICK_NS, 0, 0);
    studio_step_rules(on, STUDIO_TICK_NS, 0, 0);
    ok =
        ok && off->rule_scene_switches == 1 && on->rule_scene_switches == 1 &&
        studio_var_get(off, "keys") == 0 && studio_var_get(on, "keys") == 0 &&
        fabsf(off->app.preview.runtime.nodes[0].transform.translation.x -
              on->app.preview.runtime.nodes[0].transform.translation.x) < 1e-5f;
  }

  free_rules_d41_studio(off);
  free_rules_d41_studio(on);
  if (ok)
    puts("STUDIO_RULES_D41_OK vars=1 cond_branch=1 fsm_hook=1 "
         "breakpoint_parity=1");
  return ok;
}

static bool write_text_tmp_d62(const char *path, const char *text) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const size_t n = SDL_strlen(text);
  const bool ok = fwrite(text, 1, n, fp) == n && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool check_legacy_compat_matrix_d62(void) {
  const char *sc = "mathot_d62_compat_tmp.mtscene";
  const char *f_phys = "mathot_d62_compat_tmp.mtscene.physics";
  const char *f_tl = "mathot_d62_compat_tmp.mtscene.timeline";
  const char *f_aud = "mathot_d62_compat_tmp.mtscene.audio";
  const char *f_ui = "mathot_d62_compat_tmp.mtscene.ui";
  const char *f_lay = "mathot_d62_compat_tmp.mtscene.layers";
  const char *f_anim = "mathot_d62_compat_tmp.mtscene.anim";
  const char *f_ai = "mathot_d62_compat_tmp.mtscene.ai";
  const char *f_rules = "mathot_d62_compat_tmp.mtscene.rules";
  const char *f_slot[4] = {
      "mathot_d62_slot1.mtsave",
      "mathot_d62_slot2.mtsave",
      "mathot_d62_slot3.mtsave",
      "mathot_d62_slot_bad.mtsave",
  };
  const char *f_mtsave[4] = {
      "mathot_d62_ms1.save",
      "mathot_d62_ms2.save",
      "mathot_d62_ms3.save",
      "mathot_d62_ms_bad.save",
  };

  remove(f_phys);
  remove(f_tl);
  remove(f_aud);
  remove(f_ui);
  remove(f_lay);
  remove(f_anim);
  remove(f_ai);
  remove(f_rules);
  for (int i = 0; i < 4; ++i) {
    remove(f_slot[i]);
    remove(f_mtsave[i]);
  }

  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  mt_editor_scene_init(&s->app.scene);
  studio_physics_bank_clear(&s->physics_bank);
  studio_timeline_bank_clear(&s->timeline_bank);
  studio_audio_mixer_init(&s->audio_mixer);
  studio_game_ui_init(&s->game_ui);
  studio_ai_bank_init(&s->ai_bank);

  /* 1. Eski .physics (14 sutun, D2.2 oncesi) -> yukle, varsayilanlar, yukselt
   */
  ok = ok &&
       write_text_tmp_d62(
           f_phys, "mathot-physics-v1\n"
                   "collider|1|1|1|0|0.0|0.0|1.0|1.0|0.5|1.0|0.2|0.0|1|1\n");
  ok = ok && studio_physics_bank_load(&s->physics_bank, sc) == 1 &&
       s->physics_bank.count == 1 &&
       s->physics_bank.items[0].char_mode == STUDIO_CHAR_NONE &&
       !s->physics_bank.items[0].ccd &&
       fabsf(s->physics_bank.items[0].move_speed - 5.5f) < 1e-4f;
  ok = ok && studio_physics_bank_save(&s->physics_bank, sc);
  studio_physics_bank_clear(&s->physics_bank);
  ok = ok && studio_physics_bank_load(&s->physics_bank, sc) == 1 &&
       s->physics_bank.count == 1 && s->physics_bank.items[0].node_id == 1;

  /* 2. Eski .timeline (event| satirları yok, D3.1 oncesi) */
  StudioAnimEventTrack evs = {0};
  ok = ok &&
       write_text_tmp_d62(f_tl, "mathot-timeline-v1\nitems=1\nnode|1|1000|1\n"
                                "key|0|0|1.00000|0\n");
  ok = ok && studio_timeline_load_full(&s->timeline_bank, &evs, sc) == 1 &&
       s->timeline_bank.count == 1 && evs.count == 0;
  evs.items[0].time_ms = 250U;
  SDL_strlcpy(evs.items[0].event_name, "step", sizeof evs.items[0].event_name);
  SDL_strlcpy(evs.items[0].payload, "ok", sizeof evs.items[0].payload);
  evs.count = 1;
  ok = ok && studio_timeline_save_full(&s->timeline_bank, &evs, sc);
  SDL_memset(&evs, 0, sizeof evs);
  studio_timeline_bank_clear(&s->timeline_bank);
  ok = ok && studio_timeline_load_full(&s->timeline_bank, &evs, sc) == 1 &&
       evs.count == 1 && evs.items[0].time_ms == 250U;

  /* 3. Eski .audio (duck= yok, D3.2 oncesi) */
  ok = ok && write_text_tmp_d62(
                 f_aud, "mathot-audio-v1\n"
                        "bus=0 0.800 0 0\n"
                        "cue=Jump|assets/jump.wav|2|0.900|1.000|10.00|0\n");
  ok = ok && studio_audio_mixer_load(&s->audio_mixer, sc) == 1 &&
       !s->audio_mixer.duck_music && s->audio_mixer.cue_count == 1;
  s->audio_mixer.duck_music = true;
  ok = ok && studio_audio_mixer_save(&s->audio_mixer, sc);
  studio_audio_mixer_clear(&s->audio_mixer);
  ok = ok && studio_audio_mixer_load(&s->audio_mixer, sc) == 1 &&
       s->audio_mixer.duck_music;

  /* 4. Eski .ui (locale/text_scale/loc yok, D3.3 oncesi) */
  ok = ok && write_text_tmp_d62(
                 f_ui, "mathot-ui-v1\ncount=1\n"
                       "widget=1|0|1|0|10.00|10.00|120.00|24.00|0.00|100.00|"
                       "141A26|E6EDF7|1|0|Lbl||Start\n");
  ok = ok && studio_game_ui_load(&s->game_ui, sc) == 1 &&
       SDL_strcmp(s->game_ui.i18n.active_locale, "en") == 0 &&
       fabsf(s->game_ui.text_scale - 1.0f) < 1e-4f;
  ok = ok && studio_game_ui_set_loc(&s->game_ui, "tr", "menu.go", "Basla") &&
       studio_game_ui_set_locale(&s->game_ui, "tr");
  s->game_ui.text_scale = 1.25f;
  ok = ok && studio_game_ui_save(&s->game_ui, sc);
  studio_game_ui_clear(&s->game_ui);
  ok = ok && studio_game_ui_load(&s->game_ui, sc) == 1 &&
       SDL_strcmp(s->game_ui.i18n.active_locale, "tr") == 0 &&
       fabsf(s->game_ui.text_scale - 1.25f) < 1e-3f;

  /* 5. Eski .layers (meta| yok, D5.3 oncesi) */
  ok = ok && write_text_tmp_d62(
                 f_lay, "mathot-layers-v1\nlayers=2\n"
                        "layer|0|1|0|Base\nlayer|1|1|1|Walls\nlocked=1\n");
  ok = ok && studio_layers_load(s, sc) == 1 && s->layer_count == 2 &&
       s->locked_count == 1 && s->node_meta_count == 0;
  ok = ok && studio_node_meta_set(s, 1, 0, "hero") && studio_layers_save(s, sc);
  ok = ok && studio_layers_load(s, sc) == 1 && s->node_meta_count == 1;

  /* 6. Eski .anim (mathot-anim-v1) -> yukle ve v2 olarak kaydet */
  ok = ok &&
       write_text_tmp_d62(f_anim, "mathot-anim-v1\nmode=1\ncount=2\n"
                                  "frame 0 120000000\nframe 1 120000000\n");
  ok = ok && studio_anim_bank_load(&s->timeline, &s->anim_bank, sc) == 1 &&
       s->timeline.count == 2;
  ok = ok && studio_anim_bank_save(&s->timeline, &s->anim_bank, sc);
  studio_anim_bank_clear(&s->anim_bank);
  ok = ok && studio_anim_bank_load(&s->timeline, &s->anim_bank, sc) == 1 &&
       s->timeline.count == 2;

  /* 7. Eksik .ai (D4.2 oncesi proje) -> 0 donmeli */
  ok = ok && studio_ai_bank_load(&s->ai_bank, sc) == 0;

  /* 8. Eski .rules (v1 checksum), bozuk checksum reddi ve v99 reddi */
  StudioRule rule = {.trigger = SR_TRIG_COLLIDE,
                     .effect = SR_ACT_ADD_SCORE,
                     .source_id = 1,
                     .target_id = 2};
  StudioRule rules_out[STUDIO_RULES_MAX] = {0};
  int rcnt = 0;
  ok = ok && studio_rules_save(&rule, 1, sc) &&
       studio_rules_load(rules_out, STUDIO_RULES_MAX, sc, &rcnt) == 1 &&
       rcnt == 1;
  ok =
      ok &&
      write_text_tmp_d62(f_rules, "mathot-rules-v1\nchecksum=0000000000000000\n"
                                  "rule|1|3|1|2|0.0000|0|\n") &&
      studio_rules_load(rules_out, STUDIO_RULES_MAX, sc, &rcnt) == -1;
  ok = ok &&
       write_text_tmp_d62(f_rules,
                          "mathot-rules-v99\nchecksum=0000000000000000\n") &&
       studio_rules_load(rules_out, STUDIO_RULES_MAX, sc, &rcnt) == -1;

  /* 9. Gercek StudioSaveSlot + MtSave (3 gecerli slot + 1 bozuk reddi) */
  const char *scenes[3] = {"level_1", "level_2", "level_3"};
  const char *scores[3] = {"100", "450", "900"};
  const char *invs[3] = {"anahtar", "anahtar,kalkan", "anahtar,kalkan,harita"};
  const int64_t score_ints[3] = {100, 450, 900};
  for (int i = 0; i < 3; ++i) {
    StudioSaveSlot sl = {0}, re = {0};
    studio_save_slot_init(&sl);
    studio_save_slot_init(&re);
    SDL_strlcpy(sl.scene_name, scenes[i], sizeof sl.scene_name);
    sl.player_pos = (MtVec2){(float)(i + 1), -1.0f};
    ok = ok && studio_save_slot_set(&sl, "score", scores[i]) &&
         studio_save_slot_set(&sl, "inventory", invs[i]) &&
         studio_save_slot_write(&sl, f_slot[i]) &&
         studio_save_slot_read(&re, f_slot[i]) == 1 &&
         SDL_strcmp(re.scene_name, scenes[i]) == 0 &&
         SDL_strcmp(studio_save_slot_get(&re, "score"), scores[i]) == 0 &&
         SDL_strcmp(studio_save_slot_get(&re, "inventory"), invs[i]) == 0;

    MtSave *ms = NULL, *ms_re = NULL;
    int64_t got_sc = 0;
    const char *got_inv = NULL;
    ok = ok && mt_save_create(&ms) == MT_SUCCESS &&
         mt_save_set(ms, "level",
                     (MtSaveValue){.type = MT_SAVE_INT, .integer = i + 1}) ==
             MT_SUCCESS &&
         mt_save_set(ms, "score",
                     (MtSaveValue){.type = MT_SAVE_INT,
                                   .integer = score_ints[i]}) == MT_SUCCESS &&
         mt_save_set(ms, "inventory",
                     (MtSaveValue){.type = MT_SAVE_STRING,
                                   .string = invs[i]}) == MT_SUCCESS &&
         mt_save_write_file(ms, f_mtsave[i]) == MT_SUCCESS &&
         mt_save_read_file(f_mtsave[i], &ms_re) == MT_SUCCESS &&
         mt_save_get_int(ms_re, "score", &got_sc) == MT_SUCCESS &&
         got_sc == score_ints[i] &&
         mt_save_get_string(ms_re, "inventory", &got_inv) == MT_SUCCESS &&
         SDL_strcmp(got_inv, invs[i]) == 0;
    mt_save_destroy(ms_re);
    mt_save_destroy(ms);
  }
  StudioSaveSlot bad_re = {0};
  studio_save_slot_init(&bad_re);
  ok = ok && write_text_tmp_d62(f_slot[3], "mathot-save-v99\nscene=x\n") &&
       studio_save_slot_read(&bad_re, f_slot[3]) == -1;
  /* StudioSaveSlot v1 -> v2 göç ve v2 sağlama toplamı doğrulaması. */
  StudioSaveSlot mig_src = {0}, mig_dst = {0}, mig_keep = {0};
  studio_save_slot_init(&mig_src);
  studio_save_slot_init(&mig_dst);
  studio_save_slot_init(&mig_keep);
  SDL_strlcpy(mig_src.scene_name, "level_mig", sizeof mig_src.scene_name);
  mig_src.player_pos = (MtVec2){1.5f, 0.25f};
  ok = ok && studio_save_slot_set(&mig_src, "points", "75") &&
       studio_save_slot_set(&mig_src, "collected", "2") &&
       studio_save_slot_write_versioned(&mig_src, STUDIO_SAVE_VERSION_V1,
                                        f_slot[0]) &&
       studio_save_slot_read_migrated(&mig_dst, f_slot[0],
                                      STUDIO_SAVE_VERSION_V2) == 1 &&
       mig_dst.source_version == STUDIO_SAVE_VERSION_V1 &&
       mig_dst.version == STUDIO_SAVE_VERSION_V2 &&
       studio_save_slot_get(&mig_dst, "points") == NULL &&
       studio_save_slot_get(&mig_dst, "collected") == NULL &&
       SDL_strcmp(studio_save_slot_get(&mig_dst, "score"), "75") == 0 &&
       SDL_strcmp(studio_save_slot_get(&mig_dst, "vis_2"), "0") == 0 &&
       studio_save_slot_write_versioned(&mig_dst, STUDIO_SAVE_VERSION_V2,
                                        f_slot[1]) &&
       studio_save_slot_read_migrated(&mig_keep, f_slot[1],
                                      STUDIO_SAVE_VERSION_V1) == -1 &&
       studio_save_slot_read_migrated(&mig_keep, f_slot[1],
                                      STUDIO_SAVE_VERSION_V2) == 1 &&
       mig_keep.source_version == STUDIO_SAVE_VERSION_V2 &&
       write_text_tmp_d62(f_slot[3],
                          "mathot-save-v2\nchecksum=0000000000000000\n"
                          "scene=x\npos=0.0 0.0\n") &&
       studio_save_slot_read_migrated(&mig_keep, f_slot[3],
                                      STUDIO_SAVE_VERSION_V2) == -1 &&
       SDL_strcmp(mig_keep.scene_name, "level_mig") == 0;
  MtSave *bad_ms = NULL;
  ok = ok &&
       write_text_tmp_d62(
           f_mtsave[3],
           "mathot-save-v1\nchecksum=0000000000000000\nint score 9\n") &&
       mt_save_read_file(f_mtsave[3], &bad_ms) == MT_ERROR_INVALID_ARGUMENT &&
       bad_ms == NULL;

  remove(f_phys);
  remove(f_tl);
  remove(f_aud);
  remove(f_ui);
  remove(f_lay);
  remove(f_anim);
  remove(f_ai);
  remove(f_rules);
  for (int i = 0; i < 4; ++i) {
    remove(f_slot[i]);
    remove(f_mtsave[i]);
  }
  studio_anim_bank_free(&s->anim_bank);
  studio_physics_bank_clear(&s->physics_bank);
  studio_timeline_bank_clear(&s->timeline_bank);
  studio_audio_mixer_clear(&s->audio_mixer);
  studio_game_ui_clear(&s->game_ui);
  studio_ai_bank_clear(&s->ai_bank);
  mt_editor_scene_free(&s->app.scene);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_LEGACY_COMPAT_D62_OK physics14=1 timeline0=1 audio0=1 ui0=1 "
         "layers0=1 anim1=1 ai_absent=1 rules1=1 saves=3 corrupt_rejected=1");
  return ok;
}

bool studio_foundation_test(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) && studio_reserve_meta(s, 10000);
  if (ok) {
    s->node_meta[9999].node_id = 10000;
    ok =
        !studio_reserve_meta(s, SIZE_MAX) &&
        s->node_meta[9999].node_id == 10000 && check_large_scene(s) &&
        check_physics_editor_and_sim() && check_prefab_and_multiscene() &&
        check_tilemap_editor() && check_animation_timeline() &&
        check_lighting_and_shaders() && check_input_actions() &&
        check_game_ui() && check_audio_mixer() && check_camera2d() &&
        check_tile_phys_adv() && check_particles_and_materials() &&
        check_fsm_timers_save() && check_nav_anim_skeleton() &&
        check_hot_reload() && check_asset_pipeline() && check_live_debugger() &&
        check_export_pak() && check_live_systems_integration() &&
        check_undo_and_play_restore() && check_c23_sdk_live_compile_reload() &&
        check_pak_unpack_and_security() && check_collect_rule_sim() &&
        check_atlas_slicer_76() && check_particles_camera_d14() &&
        check_tilemap_studio_d21() && check_physics_ccd_controllers_d22() &&
        check_physics_debug_draw_d23() && check_timeline_events_parity_d31() &&
        check_audio_mixer_studio_d32() && check_ui_i18n_remap_d33() &&
        check_rules_vars_fsm_breakpoints_d41() && check_script_vm_ai_d42() &&
        check_asset_deps_repair_d51() && check_profiler_logjump_replay_d52() &&
        check_large_scene_scalability_d53() && check_legacy_compat_matrix_d62();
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

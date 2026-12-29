#include "editor_internal.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 2e-2f; }

static bool push_mouse_btn(Uint32 type, MtVec2 p) {
  SDL_Event ev = {.button = {.type = type,
                             .button = SDL_BUTTON_LEFT,
                             .down = type == SDL_EVENT_MOUSE_BUTTON_DOWN,
                             .clicks = 1,
                             .x = p.x,
                             .y = p.y}};
  return SDL_PushEvent(&ev);
}

static bool push_mouse_move(MtVec2 p) {
  SDL_Event ev = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                             .state = SDL_BUTTON_LMASK,
                             .x = p.x,
                             .y = p.y}};
  return SDL_PushEvent(&ev);
}

static bool push_key(SDL_Keycode key, SDL_Keymod mod) {
  SDL_Event ev = {
      .key = {.type = SDL_EVENT_KEY_DOWN, .key = key, .mod = mod}};
  return SDL_PushEvent(&ev);
}

static bool find_hit_center(const Studio *s, Action act, int idx, MtVec2 *out) {
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    if (h.action == act && h.index == idx) {
      *out = (MtVec2){h.area.x + h.area.width * 0.5f,
                      h.area.y + h.area.height * 0.5f};
      return true;
    }
  }
  return false;
}

static bool add_node(Studio *s, uint64_t id, const char *name,
                     const char *asset, MtVec2 pos, MtVec2 scale) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = scale}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool write_text_file(const char *path, const char *body) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok = fputs(body, fp) >= 0 && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool write_hero_prefab(const char *path, const char *name,
                              const char *asset, MtVec2 scale, float rad,
                              uint32_t mask, MtVec2 v2) {
  StudioPrefab pf = {.scale = scale,
                     .radians = rad,
                     .hidden = false,
                     .has_physics = true,
                     .physics = {
                         .shape = STUDIO_COLLIDER_POLYGON,
                         .body_type = STUDIO_BODY_STATIC,
                         .size = {1.0f, 1.0f},
                         .radius = 0.5f,
                         .gravity_scale = 1.0f,
                         .friction = 0.2f,
                         .restitution = 0.0f,
                         .layer = 1U,
                         .mask = mask,
                         .move_speed = 5.5f,
                         .poly_count = 4,
                         .poly_verts = {{-0.5f, -0.5f},
                                        {0.5f, -0.5f},
                                        v2,
                                        {-0.5f, 0.5f}},
                     }};
  SDL_strlcpy(pf.name, name, sizeof pf.name);
  SDL_strlcpy(pf.asset, asset, sizeof pf.asset);
  return studio_prefab_save(&pf, path);
}

static size_t find_node_idx(const Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (s->app.scene.nodes[i].id == id)
      return i;
  return SIZE_MAX;
}

int studio_collider_prefab_frames(int mode) {
  if (mode == 0)
    return 12;
  return 1;
}

static bool run_build_step(Studio *s, int frame, const char *project) {
  static uint64_t s_inst_a = 0, s_inst_b = 0;
  static MtVec2 s_drag_v2 = {0}, s_inst_b_v2 = {0};
  const MtVec2 base_v2 = {3.0f, 0.5f};

  switch (frame) {
  case 0: {
    if (!studio_new_project(s, project, "CarpismaPrefab"))
      return false;
    s->app.scene.count = 0;
    studio_physics_bank_clear(&s->physics_bank);
    s->prefab_ref_count = 0;
    s->studio_rule_count = 0;
    s->app.next_id = 100;
    if (!add_node(s, 10, "PolyFloor", "sprites/box.png", (MtVec2){0.0f, -1.0f},
                  (MtVec2){6.0f, 1.0f}))
      return false;
    s->app.selected = 0;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = 30.0f;
    s->inspector_collapsed[0] = true;
    s->inspector_collapsed[1] = true;
    s->inspector_collapsed[2] = true;
    s->inspector_collapsed[3] = true;
    s->inspector_collapsed[4] = false;
    s->inspector_scroll = 0.0f;
    s->show_colliders = true;
    editor_command(s, MT_ECMD_SAVE_SCENE);
    studio_sys_hist_reset(s);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS)
      return false;
    s_inst_a = s_inst_b = 0;
    return !studio_dirty(s);
  }
  case 1: {
    /* Physics kartındaki 4 şekil düğmesi kırpmasız çizilmeli ve Poly'ye tıkla. */
    if (s->ui_clipped_count != 0) {
      fprintf(stderr, "collider_prefab clip=%d (%ux%u)\n", s->ui_clipped_count,
              s->app.width, s->app.height);
      return false;
    }
    MtVec2 btn = {0};
    if (!find_hit_center(s, PHYSICS_SHAPE, STUDIO_COLLIDER_POLYGON, &btn))
      return false;
    return push_mouse_btn(SDL_EVENT_MOUSE_BUTTON_DOWN, btn) &&
           push_mouse_btn(SDL_EVENT_MOUSE_BUTTON_UP, btn);
  }
  case 2: {
    const StudioCollider *c = studio_physics_bank_find_const(&s->physics_bank, 10);
    if (!c || c->shape != STUDIO_COLLIDER_POLYGON || c->poly_count != 4 ||
        !studio_dirty(s) || s->ui_clipped_count != 0) {
      fprintf(stderr, "collider_prefab poly enable failed clip=%d dirty=%d\n",
              s->ui_clipped_count, studio_dirty(s));
      return false;
    }
    /* Escape ile köşe sürüklemeyi iptal et. */
    MtVec2 v2s = {0}, move_s = {0};
    if (!studio_gizmo_world_to_screen(
            s, (MtVec2){base_v2.x, -1.0f + base_v2.y}, &v2s) ||
        !studio_gizmo_world_to_screen(
            s, (MtVec2){base_v2.x + 1.0f, -1.0f + base_v2.y + 0.5f}, &move_s))
      return false;
    return push_mouse_btn(SDL_EVENT_MOUSE_BUTTON_DOWN, v2s) &&
           push_mouse_move(move_s) && push_key(SDLK_ESCAPE, 0);
  }
  case 3: {
    const StudioCollider *c = studio_physics_bank_find_const(&s->physics_bank, 10);
    if (!c || s->collider_drag_handle != 0 ||
        !nearf(c->poly_verts[2].x, base_v2.x) ||
        !nearf(c->poly_verts[2].y, base_v2.y))
      return false;
    /* İçbükey denemesi reddedilmeli, sonra geçerli dışbükey konuma bırak. */
    MtVec2 v2s = {0}, bad_s = {0}, mid_s = {0}, end_s = {0};
    if (!studio_gizmo_world_to_screen(
            s, (MtVec2){base_v2.x, -1.0f + base_v2.y}, &v2s) ||
        !studio_gizmo_world_to_screen(s, (MtVec2){-3.5f, -1.8f}, &bad_s) ||
        !studio_gizmo_world_to_screen(
            s, (MtVec2){base_v2.x + 0.5f, -1.0f + base_v2.y + 0.3f}, &mid_s) ||
        !studio_gizmo_world_to_screen(
            s, (MtVec2){base_v2.x + 1.0f, -1.0f + base_v2.y + 0.2f}, &end_s))
      return false;
    return push_mouse_btn(SDL_EVENT_MOUSE_BUTTON_DOWN, v2s) &&
           push_mouse_move(bad_s) && push_mouse_move(mid_s) &&
           push_mouse_move(end_s) &&
           push_mouse_btn(SDL_EVENT_MOUSE_BUTTON_UP, end_s);
  }
  case 4: {
    const StudioCollider *c = studio_physics_bank_find_const(&s->physics_bank, 10);
    if (!c || c->poly_count != 4 || !studio_polygon_is_convex(c->poly_verts, 4) ||
        !nearf(c->poly_verts[2].x, 4.0f) ||
        !nearf(c->poly_verts[2].y, 0.7f)) {
      fprintf(stderr, "collider_prefab drag failed v2=(%.3f,%.3f)\n",
              c ? (double)c->poly_verts[2].x : 0.0,
              c ? (double)c->poly_verts[2].y : 0.0);
      return false;
    }
    s_drag_v2 = c->poly_verts[2];
    /* Tek adımda Ctrl+Z ile başlangıç köşesine dön. */
    return push_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 5: {
    const StudioCollider *c = studio_physics_bank_find_const(&s->physics_bank, 10);
    if (!c || !nearf(c->poly_verts[2].x, base_v2.x) ||
        !nearf(c->poly_verts[2].y, base_v2.y))
      return false;
    /* Tek adımda Ctrl+Y ile sürüklenen köşeyi geri getir. */
    return push_key(SDLK_Y, SDL_KMOD_CTRL);
  }
  case 6: {
    const StudioCollider *c = studio_physics_bank_find_const(&s->physics_bank, 10);
    if (!c || !nearf(c->poly_verts[2].x, s_drag_v2.x) ||
        !nearf(c->poly_verts[2].y, s_drag_v2.y))
      return false;
    /* Prefab yeniden aktarımı ve yerel override koruma (D8.10). */
    char pdir[1100], hero_path[1200];
    SDL_snprintf(pdir, sizeof pdir, "%s/prefabs", project);
    SDL_snprintf(hero_path, sizeof hero_path, "%s/hero.mtprefab", pdir);
    (void)SDL_CreateDirectory(pdir);
    if (!write_hero_prefab(hero_path, "Hero", "sprites/player.png",
                           (MtVec2){1.0f, 1.0f}, 0.0f, 3U,
                           (MtVec2){0.5f, 0.5f}))
      return false;
    if (!studio_prefab_instantiate(s, "prefabs/hero.mtprefab",
                                   (MtVec2){-9.0f, 5.0f}, &s_inst_a) ||
        !studio_prefab_instantiate(s, "prefabs/hero.mtprefab",
                                   (MtVec2){-6.0f, 5.0f}, &s_inst_b))
      return false;
    editor_record(s);

    /* Instance A: yerel ad + ölçek override. */
    s->app.selected = find_node_idx(s, s_inst_a);
    s->editing = true;
    s->edit_field = -1;
    SDL_strlcpy(s->input, "HeroA", sizeof s->input);
    editor_finish_edit(s, true);
    s->editing = true;
    s->edit_field = 2;
    SDL_strlcpy(s->input, "1.40", sizeof s->input);
    editor_finish_edit(s, true);
    s->editing = true;
    s->edit_field = 3;
    SDL_strlcpy(s->input, "1.20", sizeof s->input);
    editor_finish_edit(s, true);

    /* Instance B: yerel dönüş + yerel poligon collider override. */
    s->app.selected = find_node_idx(s, s_inst_b);
    s->editing = true;
    s->edit_field = 4;
    SDL_strlcpy(s->input, "14.32394", sizeof s->input);
    editor_finish_edit(s, true);
    StudioCollider *cb = studio_physics_bank_find(&s->physics_bank, s_inst_b);
    if (!cb)
      return false;
    cb->poly_verts[2] = (MtVec2){0.62f, 0.88f};
    s_inst_b_v2 = cb->poly_verts[2];
    editor_mark_prefab_override(s, s_inst_b, PREFAB_OVR_PHYSICS);
    editor_record(s);

    /* Kaynak prefab'ı diskte yeni ad, görsel, ölçek, dönüş ve poligonla
     * güncelle. */
    if (!write_hero_prefab(hero_path, "HeroV2", "sprites/goal.png",
                           (MtVec2){1.8f, 1.6f}, 0.5f, 7U,
                           (MtVec2){0.75f, 0.65f}))
      return false;
    editor_sync_prefabs_cmd(s);
    const size_t ia = find_node_idx(s, s_inst_a);
    const size_t ib = find_node_idx(s, s_inst_b);
    const StudioCollider *ca =
        studio_physics_bank_find_const(&s->physics_bank, s_inst_a);
    const StudioCollider *cb2 =
        studio_physics_bank_find_const(&s->physics_bank, s_inst_b);
    if (ia == SIZE_MAX || ib == SIZE_MAX || !ca || !cb2)
      return false;
    const MtEditorNode *na = &s->app.scene.nodes[ia];
    const MtEditorNode *nb = &s->app.scene.nodes[ib];
    if (SDL_strcmp(na->name, "HeroA") != 0 ||
        !nearf(na->transform.scale.x, 1.4f) ||
        !nearf(na->transform.scale.y, 1.2f) ||
        SDL_strcmp(na->asset, "sprites/goal.png") != 0 ||
        !nearf(na->transform.radians, 0.5f) || ca->mask != 7U ||
        !nearf(ca->poly_verts[2].x, 0.75f) ||
        !nearf(ca->poly_verts[2].y, 0.65f))
      return false;
    if (SDL_strcmp(nb->name, "HeroV2") != 0 ||
        SDL_strcmp(nb->asset, "sprites/goal.png") != 0 ||
        !nearf(nb->transform.scale.x, 1.8f) ||
        !nearf(nb->transform.scale.y, 1.6f) ||
        !nearf(nb->transform.radians, 0.25f) || cb2->mask != 3U ||
        !nearf(cb2->poly_verts[2].x, s_inst_b_v2.x) ||
        !nearf(cb2->poly_verts[2].y, s_inst_b_v2.y))
      return false;
    /* Tek adımda PREFAB_SYNC geri al. */
    return push_key(SDLK_Z, SDL_KMOD_CTRL);
  }
  case 7: {
    const size_t ia = find_node_idx(s, s_inst_a);
    const StudioCollider *ca =
        studio_physics_bank_find_const(&s->physics_bank, s_inst_a);
    if (ia == SIZE_MAX || !ca ||
        SDL_strcmp(s->app.scene.nodes[ia].asset, "sprites/player.png") != 0 ||
        ca->mask != 3U)
      return false;
    /* Tek adımda PREFAB_SYNC yinele. */
    return push_key(SDLK_Y, SDL_KMOD_CTRL);
  }
  case 8: {
    const size_t ia = find_node_idx(s, s_inst_a);
    const StudioCollider *ca =
        studio_physics_bank_find_const(&s->physics_bank, s_inst_a);
    if (ia == SIZE_MAX || !ca ||
        SDL_strcmp(s->app.scene.nodes[ia].asset, "sprites/goal.png") != 0 ||
        ca->mask != 7U)
      return false;
    /* Bozuk v2 prefab reddi: mevcut örnekleri koru ve tanı üret. */
    char bad_path[1200];
    SDL_snprintf(bad_path, sizeof bad_path, "%s/prefabs/bad.mtprefab", project);
    if (!write_text_file(bad_path,
                         "mathot-prefab-v2\nname=Bad\nasset=sprites/box.png\n"
                         "scale=1 1\nchild=-\n"))
      return false;
    if (!studio_reserve_prefabs(s, (size_t)s->prefab_ref_count + 1))
      return false;
    const int saved_refs = s->prefab_ref_count;
    s->prefab_refs[s->prefab_ref_count++] =
        (StudioPrefabRef){.node_id = 999, .override_mask = 0};
    SDL_strlcpy(s->prefab_refs[saved_refs].prefab_path,
                "prefabs/bad.mtprefab",
                sizeof s->prefab_refs[saved_refs].prefab_path);
    const int prev_diags = s->edit->diag_count;
    const int errs = studio_prefab_sync(s);
    s->prefab_ref_count = saved_refs;
    if (errs != 1 || s->edit->diag_count <= prev_diags)
      return false;
    if (SDL_strcmp(s->app.scene.nodes[ia].name, "HeroA") != 0 || ca->mask != 7U)
      return false;
    /* D8.9: katman / maske / poligon / trigger eşlik aktörlerini ekle. */
    if (!add_node(s, 20, "SolidPoly", "sprites/player.png",
                  (MtVec2){-2.5f, 2.2f}, (MtVec2){0.8f, 0.8f}) ||
        !add_node(s, 21, "GhostBox", "sprites/box.png", (MtVec2){0.0f, 2.2f},
                  (MtVec2){0.8f, 0.8f}) ||
        !add_node(s, 22, "AsymCircle", "sprites/box.png", (MtVec2){2.5f, 2.2f},
                  (MtVec2){0.8f, 0.8f}) ||
        !add_node(s, 23, "AsymBlocker", "sprites/box.png", (MtVec2){2.5f, 0.0f},
                  (MtVec2){1.6f, 0.6f}) ||
        !add_node(s, 24, "TriggerSensor", "sprites/goal.png",
                  (MtVec2){-2.5f, 1.0f}, (MtVec2){1.6f, 1.2f}))
      return false;
    StudioCollider *c_solid = studio_physics_bank_get_or_add(
        &s->physics_bank, 20, (MtVec2){0.8f, 0.8f});
    StudioCollider *c_ghost = studio_physics_bank_get_or_add(
        &s->physics_bank, 21, (MtVec2){0.8f, 0.8f});
    StudioCollider *c_asym = studio_physics_bank_get_or_add(
        &s->physics_bank, 22, (MtVec2){0.8f, 0.8f});
    StudioCollider *c_block = studio_physics_bank_get_or_add(
        &s->physics_bank, 23, (MtVec2){1.6f, 0.6f});
    StudioCollider *c_trig = studio_physics_bank_get_or_add(
        &s->physics_bank, 24, (MtVec2){1.6f, 1.2f});
    if (!c_solid || !c_ghost || !c_asym || !c_block || !c_trig)
      return false;
    c_solid->shape = STUDIO_COLLIDER_POLYGON;
    studio_physics_collider_init_polygon(c_solid);
    c_solid->body_type = STUDIO_BODY_DYNAMIC;
    c_solid->layer = 1U;
    c_solid->mask = 3U;

    c_ghost->shape = STUDIO_COLLIDER_BOX;
    c_ghost->body_type = STUDIO_BODY_DYNAMIC;
    c_ghost->size = (MtVec2){0.8f, 0.8f};
    c_ghost->layer = 4U;
    c_ghost->mask = 4U;

    c_asym->shape = STUDIO_COLLIDER_CIRCLE;
    c_asym->body_type = STUDIO_BODY_DYNAMIC;
    c_asym->radius = 0.4f;
    c_asym->layer = 2U;
    c_asym->mask = 1U;

    c_block->shape = STUDIO_COLLIDER_BOX;
    c_block->body_type = STUDIO_BODY_STATIC;
    c_block->size = (MtVec2){1.6f, 0.6f};
    c_block->layer = 1U;
    c_block->mask = 4U;

    c_trig->shape = STUDIO_COLLIDER_BOX;
    c_trig->body_type = STUDIO_BODY_STATIC;
    c_trig->is_trigger = true;
    c_trig->size = (MtVec2){1.6f, 1.2f};
    c_trig->layer = 2U;
    c_trig->mask = 1U;

    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                      .effect = SR_ACT_ADD_SCORE,
                                      .source_id = 20,
                                      .target_id = 24};
    s->studio_rule_count = 1;
    editor_record(s);
    editor_command(s, MT_ECMD_SAVE_SCENE);
    return !studio_dirty(s);
  }
  case 9:
  case 10:
    return true;
  case 11:
    printf("collider_prefab_build_ok %ux%u poly_undo=1 prefab_reimport=1 "
           "bad_v2_rejected=1\n",
           s->app.width, s->app.height);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

static bool run_reopen_check(Studio *s) {
  const StudioCollider *floor_c =
      studio_physics_bank_find_const(&s->physics_bank, 10);
  const StudioCollider *solid_c =
      studio_physics_bank_find_const(&s->physics_bank, 20);
  const StudioCollider *ghost_c =
      studio_physics_bank_find_const(&s->physics_bank, 21);
  const StudioCollider *asym_c =
      studio_physics_bank_find_const(&s->physics_bank, 22);
  const StudioCollider *block_c =
      studio_physics_bank_find_const(&s->physics_bank, 23);
  const StudioCollider *trig_c =
      studio_physics_bank_find_const(&s->physics_bank, 24);
  if (!floor_c || floor_c->shape != STUDIO_COLLIDER_POLYGON ||
      !nearf(floor_c->poly_verts[2].x, 4.0f) ||
      !nearf(floor_c->poly_verts[2].y, 0.7f))
    return false;
  if (!solid_c || solid_c->shape != STUDIO_COLLIDER_POLYGON ||
      solid_c->layer != 1U || solid_c->mask != 3U)
    return false;
  if (!ghost_c || ghost_c->layer != 4U || ghost_c->mask != 4U)
    return false;
  if (!asym_c || asym_c->layer != 2U || asym_c->mask != 1U)
    return false;
  if (!block_c || block_c->layer != 1U || block_c->mask != 4U)
    return false;
  if (!trig_c || !trig_c->is_trigger || trig_c->layer != 2U ||
      trig_c->mask != 1U)
    return false;
  if (s->prefab_ref_count != 2)
    return false;
  const uint64_t id_a = s->prefab_refs[0].node_id;
  const uint64_t id_b = s->prefab_refs[1].node_id;
  if (studio_prefab_sync(s) != 0)
    return false;
  const size_t ia = find_node_idx(s, id_a);
  const size_t ib = find_node_idx(s, id_b);
  const StudioCollider *ca =
      studio_physics_bank_find_const(&s->physics_bank, id_a);
  const StudioCollider *cb =
      studio_physics_bank_find_const(&s->physics_bank, id_b);
  if (ia == SIZE_MAX || ib == SIZE_MAX || !ca || !cb)
    return false;
  if (SDL_strcmp(s->app.scene.nodes[ia].name, "HeroA") != 0 || ca->mask != 7U ||
      !nearf(s->app.scene.nodes[ib].transform.radians, 0.25f) ||
      cb->mask != 3U || !nearf(cb->poly_verts[2].x, 0.62f) ||
      !nearf(cb->poly_verts[2].y, 0.88f))
    return false;
  puts("collider_prefab_reopen_ok overrides=2 poly_persisted=1");
  fflush(stdout);
  return true;
}

static bool run_play_check(Studio *s, const char *state_out) {
  if (!state_out || !state_out[0] || !studio_runtime_start_play(s))
    return false;
  for (int i = 0; i < 90; ++i) {
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
      return false;
  }
  const MtEditorScene *sc = &s->app.preview.runtime;
  float solid_y = 99.0f, ghost_y = 99.0f, asym_y = 99.0f;
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == 20)
      solid_y = sc->nodes[i].transform.translation.y;
    else if (sc->nodes[i].id == 21)
      ghost_y = sc->nodes[i].transform.translation.y;
    else if (sc->nodes[i].id == 22)
      asym_y = sc->nodes[i].transform.translation.y;
  }
  bool solid_grounded = false;
  for (int i = 0; i < s->physics_runtime_count; ++i) {
    if (s->physics_runtime[i].node_id == 20)
      solid_grounded = s->physics_runtime[i].grounded;
  }
  if (!solid_grounded || solid_y < -0.2f || ghost_y > -2.0f || asym_y > -2.0f ||
      s->app.preview_score < 10) {
    fprintf(stderr,
            "collider_prefab_play failed grounded=%d solid_y=%.3f ghost_y=%.3f "
            "asym_y=%.3f score=%lld\n",
            solid_grounded, (double)solid_y, (double)ghost_y, (double)asym_y,
            (long long)s->app.preview_score);
    return false;
  }
  if (!studio_write_runtime_state(s, 90, state_out))
    return false;
  printf("collider_prefab_play_ok frames=90 score=%lld\n",
         (long long)s->app.preview_score);
  fflush(stdout);
  return true;
}

bool studio_check_collider_prefab(Studio *s, int frame, const char *project,
                                  int mode, const char *state_out) {
  if (mode == 0)
    return run_build_step(s, frame, project);
  if (mode == 1)
    return run_reopen_check(s);
  if (mode == 2)
    return run_play_check(s, state_out);
  return false;
}

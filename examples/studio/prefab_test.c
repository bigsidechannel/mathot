#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-3f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

bool studio_check_prefab(Studio *s, int step, const char *proj_dir,
                         bool verify) {
  char pdir[1024], kale_path[1100], da_path[1100], db_path[1100];
  char s1_path[1100], s2_path[1100];
  SDL_snprintf(pdir, sizeof(pdir), "%s/prefabs", proj_dir);
  SDL_snprintf(kale_path, sizeof(kale_path), "%s/kale.mtprefab", pdir);
  SDL_snprintf(da_path, sizeof(da_path), "%s/dongu_a.mtprefab", pdir);
  SDL_snprintf(db_path, sizeof(db_path), "%s/dongu_b.mtprefab", pdir);
  SDL_snprintf(s1_path, sizeof(s1_path), "%s/scenes/main.mtscene", proj_dir);
  SDL_snprintf(s2_path, sizeof(s2_path), "%s/scenes/level2.mtscene", proj_dir);

  if (verify) {
    if (step == 0)
      return studio_open_project(s, proj_dir);
    if (step == 1) {
      MtEditorScene s1 = {0}, s2 = {0};
      mt_editor_scene_init(&s1);
      mt_editor_scene_init(&s2);
      const bool ok = mt_editor_scene_load(s1_path, &s1) == MT_SUCCESS &&
                      mt_editor_scene_load(s2_path, &s2) == MT_SUCCESS &&
                      s1.count == 1 && s2.count == 1 &&
                      nearf(s1.nodes[0].transform.scale.x, 1.5f) &&
                      SDL_strcmp(s1.nodes[0].asset, "sprites/goal.png") == 0 &&
                      nearf(s2.nodes[0].transform.scale.x, 2.5f) &&
                      SDL_strcmp(s2.nodes[0].asset, "sprites/goal.png") == 0 &&
                      nearf(s2.nodes[0].transform.translation.x, 0.0f);
      mt_editor_scene_free(&s1);
      mt_editor_scene_free(&s2);
      if (!ok)
        return false;
      printf("prefab_verify_ok s1_scale=1.50 s2_scale=2.50 asset=goal\n");
      fflush(stdout);
    }
    return true;
  }

  if (step == 0) {
    if (!studio_new_project(s, proj_dir, "Prefab Proje"))
      return false;
    if (!SDL_CreateDirectory(pdir))
      return false;

    /* 1. Kaynak prefab (v1) + dongu prefablari */
    StudioPrefab kale = {.scale = {1.0f, 1.0f}};
    SDL_strlcpy(kale.name, "Kale", sizeof(kale.name));
    SDL_strlcpy(kale.asset, "sprites/box.png", sizeof(kale.asset));
    StudioPrefab da = {.scale = {1.0f, 1.0f}};
    SDL_strlcpy(da.name, "DonguA", sizeof(da.name));
    SDL_strlcpy(da.asset, "sprites/box.png", sizeof(da.asset));
    SDL_strlcpy(da.child_prefab, "prefabs/dongu_b.mtprefab",
                sizeof(da.child_prefab));
    StudioPrefab db = {.scale = {1.0f, 1.0f}};
    SDL_strlcpy(db.name, "DonguB", sizeof(db.name));
    SDL_strlcpy(db.asset, "sprites/box.png", sizeof(db.asset));
    SDL_strlcpy(db.child_prefab, "prefabs/dongu_a.mtprefab",
                sizeof(db.child_prefab));
    if (!studio_prefab_save(&kale, kale_path) ||
        !studio_prefab_save(&da, da_path) || !studio_prefab_save(&db, db_path))
      return false;

    /* 2. Sahne 1: yerel override yok */
    MtEditorNode n1 = {
        .id = 1, .visible = true, .transform = {.scale = {1.0f, 1.0f}}};
    SDL_strlcpy(n1.name, "Kale", sizeof(n1.name));
    SDL_strlcpy(n1.asset, "sprites/box.png", sizeof(n1.asset));
    if (mt_editor_scene_add(&s->app.scene, n1) != MT_SUCCESS)
      return false;
    s->prefab_refs[0] = (StudioPrefabRef){.node_id = 1, .override_mask = 0};
    SDL_strlcpy(s->prefab_refs[0].prefab_path, "prefabs/kale.mtprefab",
                sizeof(s->prefab_refs[0].prefab_path));
    s->prefab_ref_count = 1;
    if (mt_editor_scene_save(&s->app.scene, s1_path) != MT_SUCCESS ||
        !studio_prefab_refs_save(s->prefab_refs, 1, s1_path))
      return false;

    /* 3. Sahne 2: yerel scale=(2.5, 2.5) override */
    s->app.scene.nodes[0].transform.scale = (MtVec2){2.5f, 2.5f};
    s->prefab_refs[0].override_mask = PREFAB_OVR_SCALE;
    if (mt_editor_scene_save(&s->app.scene, s2_path) != MT_SUCCESS ||
        !studio_prefab_refs_save(s->prefab_refs, 1, s2_path))
      return false;

    /* 4. Kaynak prefab'i degistir: scale=1.5, asset=sprites/goal.png */
    kale.scale = (MtVec2){1.5f, 1.5f};
    SDL_strlcpy(kale.asset, "sprites/goal.png", sizeof(kale.asset));
    if (!studio_prefab_save(&kale, kale_path))
      return false;

    /* 5. Sahne 1 esitle ve kaydet */
    MtEditorScene tmp1 = {0};
    mt_editor_scene_init(&tmp1);
    if (mt_editor_scene_load(s1_path, &tmp1) != MT_SUCCESS) {
      mt_editor_scene_free(&tmp1);
      return false;
    }
    mt_editor_scene_free(&s->app.scene);
    s->app.scene = tmp1;
    if (studio_prefab_refs_load(s->prefab_refs, STUDIO_PREFAB_REFS_MAX, s1_path,
                                &s->prefab_ref_count) != 1)
      return false;
    if (studio_prefab_sync(s) != 0 ||
        !nearf(s->app.scene.nodes[0].transform.scale.x, 1.5f) ||
        SDL_strcmp(s->app.scene.nodes[0].asset, "sprites/goal.png") != 0 ||
        mt_editor_scene_save(&s->app.scene, s1_path) != MT_SUCCESS)
      return false;

    /* 6. Sahne 2 esitle -> yerel scale=2.50 korunmali, asset guncellenmeli */
    MtEditorScene tmp2 = {0};
    mt_editor_scene_init(&tmp2);
    if (mt_editor_scene_load(s2_path, &tmp2) != MT_SUCCESS) {
      mt_editor_scene_free(&tmp2);
      return false;
    }
    mt_editor_scene_free(&s->app.scene);
    s->app.scene = tmp2;
    if (studio_prefab_refs_load(s->prefab_refs, STUDIO_PREFAB_REFS_MAX, s2_path,
                                &s->prefab_ref_count) != 1)
      return false;
    if (studio_prefab_sync(s) != 0 ||
        !nearf(s->app.scene.nodes[0].transform.scale.x, 2.5f) ||
        SDL_strcmp(s->app.scene.nodes[0].asset, "sprites/goal.png") != 0)
      return false;
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;
    s->app.scene.nodes[0].transform.translation = (MtVec2){9.0f, 9.0f};
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;
    /* Geri al ile (0, 0) konumuna don */
    return send_key(SDLK_Z);
  }
  if (step == 1) {
    if (!nearf(s->app.scene.nodes[0].transform.translation.x, 0.0f) ||
        !nearf(s->app.scene.nodes[0].transform.scale.x, 2.5f))
      return false;
    if (mt_editor_scene_save(&s->app.scene, s2_path) != MT_SUCCESS)
      return false;

    /* 7. Kopuk baglanti ve dongu tanisi */
    s->diag_count = 0;
    s->prefab_refs[1] = (StudioPrefabRef){.node_id = 10, .override_mask = 0};
    SDL_strlcpy(s->prefab_refs[1].prefab_path, "prefabs/yok.mtprefab",
                sizeof(s->prefab_refs[1].prefab_path));
    s->prefab_refs[2] = (StudioPrefabRef){.node_id = 11, .override_mask = 0};
    SDL_strlcpy(s->prefab_refs[2].prefab_path, "prefabs/dongu_a.mtprefab",
                sizeof(s->prefab_refs[2].prefab_path));
    s->prefab_ref_count = 3;
    const int errs = studio_prefab_sync(s);
    if (errs != 2 || s->diag_count < 2 || s->diags[0].node_id != 10 ||
        s->diags[1].node_id != 11 ||
        !SDL_strstr(s->diags[0].message, "Kopuk prefab") ||
        !SDL_strstr(s->diags[1].message, "Prefab dongusu"))
      return false;
    printf("prefab_build_ok errs=%d diag0=%llu diag1=%llu\n", errs,
           (unsigned long long)s->diags[0].node_id,
           (unsigned long long)s->diags[1].node_id);
    fflush(stdout);
  }
  return true;
}

#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool near(float a, float b) { return fabsf(a - b) <= 0.02f; }

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool is_rule_hit_action(Action a) {
  switch (a) {
  case RULE_ADD_MOVE:
  case RULE_ADD_COLLIDE_AUDIO:
  case RULE_ADD_COLLIDE_SCORE:
  case RULE_ADD_COLLIDE_COLLECT:
  case RULE_ADD_TIMER_SCENE:
  case RULE_CLEAR:
  case RULE_UNDO:
  case RULE_TRACE_TOGGLE:
  case RULE_DECREASE:
  case RULE_INCREASE:
  case RULE_NEXT_SOURCE:
  case RULE_NEXT_TARGET:
  case RULE_NEXT_AUDIO:
  case RULE_NEXT_SCENE:
  case RULE_DELETE:
  case RULE_MOVE_UP:
  case RULE_MOVE_DOWN:
    return true;
  default:
    return false;
  }
}

static bool rules_ui_hits_ok(const Studio *s) {
  if (s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  MtRect rule_rects[64];
  int rn = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    const MtRect r = s->edit->hits[i].area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f)
      return false;
    if (!is_rule_hit_action(s->edit->hits[i].action))
      continue;
    for (int j = 0; j < rn; ++j)
      if (rects_overlap(r, rule_rects[j]))
        return false;
    if (rn < 64)
      rule_rects[rn++] = r;
  }
  return studio_test_hit(s, RULE_ADD_MOVE, 0, NULL) &&
         studio_test_hit(s, RULE_ADD_COLLIDE_AUDIO, 0, NULL) &&
         studio_test_hit(s, RULE_ADD_COLLIDE_SCORE, 0, NULL) &&
         studio_test_hit(s, RULE_ADD_COLLIDE_COLLECT, 0, NULL) &&
         studio_test_hit(s, RULE_ADD_TIMER_SCENE, 0, NULL) &&
         studio_test_hit(s, RULE_CLEAR, 0, NULL) &&
         studio_test_hit(s, RULE_UNDO, 0, NULL) &&
         studio_test_hit(s, RULE_TRACE_TOGGLE, 0, NULL) &&
         studio_test_hit(s, RULE_NEXT_SOURCE, 0, NULL) &&
         studio_test_hit(s, RULE_DECREASE, 0, NULL) &&
         studio_test_hit(s, RULE_INCREASE, 0, NULL) &&
         studio_test_hit(s, RULE_MOVE_DOWN, 0, NULL) &&
         studio_test_hit(s, RULE_DELETE, 0, NULL) &&
         studio_test_hit(s, RULE_NEXT_SOURCE, 1, NULL) &&
         studio_test_hit(s, RULE_NEXT_TARGET, 1, NULL) &&
         studio_test_hit(s, RULE_NEXT_AUDIO, 1, NULL) &&
         studio_test_hit(s, RULE_MOVE_UP, 1, NULL) &&
         studio_test_hit(s, RULE_MOVE_DOWN, 1, NULL) &&
         studio_test_hit(s, RULE_DELETE, 1, NULL) &&
         studio_test_hit(s, RULE_NEXT_SOURCE, 2, NULL) &&
         studio_test_hit(s, RULE_NEXT_TARGET, 2, NULL) &&
         studio_test_hit(s, RULE_MOVE_UP, 2, NULL) &&
         studio_test_hit(s, RULE_DELETE, 2, NULL);
}

static bool drop_file(const char *path) {
  SDL_Event e = {.drop = {.type = SDL_EVENT_DROP_FILE, .data = path}};
  return SDL_PushEvent(&e);
}

static bool capture_editor_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw(s))
      return false;
    if (mt_renderer_capture(s->renderer, clear_bg, &img) != MT_SUCCESS)
      return false;
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}

static int find_media_idx(const Studio *s, const char *path) {
  for (int i = 0; i < s->count; ++i) {
    if (SDL_strcmp(s->media[i].path, path) == 0)
      return i;
  }
  return -1;
}

static int find_folder_idx(const Studio *s, const char *path) {
  for (int i = 0; i < s->edit->folder_count; ++i) {
    if (SDL_strcmp(s->edit->folders[i].path, path) == 0)
      return i;
  }
  return -1;
}

static bool drag_asset_to_world(const Studio *s, const char *path, float wx,
                                float wy) {
  const int idx = find_media_idx(s, path);
  if (idx < 0 || s->media[idx].broken || s->media[idx].audio)
    return false;
  MtVec2 card = {0}, target = {0};
  return studio_test_hit(s, ASSET, idx, &card) &&
         studio_test_world_point(s, (MtVec2){wx, wy}, &target) &&
         studio_test_drag(card, target, SDL_BUTTON_LEFT);
}

static bool cycle_png_to_path(const Studio *s, const char *target_path) {
  const int target = find_media_idx(s, target_path);
  if (target < 0 || s->media[target].audio || s->media[target].broken)
    return false;
  int cur = studio_active_png_index(s);
  if (cur < 0)
    return false;
  if (cur == target)
    return true;
  int clicks = 0;
  for (int tries = 0; tries < s->count; ++tries) {
    int next = -1;
    for (int step = 1; step <= s->count; ++step) {
      const int cand = (cur + step) % s->count;
      if (!s->media[cand].audio && !s->media[cand].broken) {
        next = cand;
        break;
      }
    }
    if (next < 0)
      return false;
    ++clicks;
    cur = next;
    if (cur == target)
      break;
  }
  if (cur != target)
    return false;
  for (int i = 0; i < clicks; ++i) {
    if (!studio_test_click(s, ANIM_NEXT_PNG, 0))
      return false;
  }
  return true;
}

static bool verify_scene_ready(const Studio *s) {
  if (!s->has_project || s->edit->project_scene_count != 2 ||
      !SDL_strstr(s->scene_path, "main.mtscene") || s->app.scene.count != 3)
    return false;
  const MtEditorNode *hero = &s->app.scene.nodes[0];
  const MtEditorNode *beacon = &s->app.scene.nodes[1];
  const MtEditorNode *prop = &s->app.scene.nodes[2];
  if (hero->id != 1 || SDL_strcmp(hero->name, "Hero") != 0 ||
      SDL_strcmp(hero->asset, "assets/png_a.png") != 0 ||
      !near(hero->transform.translation.x, -2.5f) ||
      !near(hero->transform.translation.y, 0.0f) ||
      !near(hero->transform.scale.x, 1.5f) ||
      !near(hero->transform.scale.y, 1.5f))
    return false;
  if (beacon->id != 2 || SDL_strcmp(beacon->name, "Beacon") != 0 ||
      SDL_strcmp(beacon->asset, "assets/atlas_sheet.png") != 0 ||
      !near(beacon->transform.translation.x, 0.5f) ||
      !near(beacon->transform.translation.y, 0.0f) ||
      !near(beacon->transform.scale.x, 1.5f) ||
      !near(beacon->transform.scale.y, 1.5f))
    return false;
  if (prop->id != 3 || SDL_strcmp(prop->name, "Prop") != 0 ||
      SDL_strcmp(prop->asset, "assets/prop.png") != 0 ||
      !near(prop->transform.translation.x, 0.0f) ||
      !near(prop->transform.translation.y, 2.5f) ||
      !near(prop->transform.scale.x, 1.0f) ||
      !near(prop->transform.scale.y, 1.0f))
    return false;
  if (s->anim_bank.count != 2)
    return false;
  const StudioAnimClip *hc = studio_anim_bank_find_const(&s->anim_bank, 1);
  const StudioAnimClip *bc = studio_anim_bank_find_const(&s->anim_bank, 2);
  if (!hc || hc->count != 2 || hc->mode != MT_ANIM_LOOP ||
      hc->frames[0].duration_ns != UINT64_C(150000000) ||
      hc->frames[1].duration_ns != UINT64_C(200000000) ||
      hc->sources[0].kind != STUDIO_ANIM_SRC_PNG_PATH ||
      hc->sources[1].kind != STUDIO_ANIM_SRC_PNG_PATH ||
      SDL_strcmp(hc->sources[0].data.png.path, "assets/png_a.png") != 0 ||
      SDL_strcmp(hc->sources[1].data.png.path, "assets/png_b.png") != 0)
    return false;
  if (!bc || bc->count != 2 || bc->mode != MT_ANIM_LOOP ||
      bc->frames[0].duration_ns != UINT64_C(150000000) ||
      bc->frames[1].duration_ns != UINT64_C(200000000) ||
      bc->sources[0].kind != STUDIO_ANIM_SRC_ATLAS_ID ||
      bc->sources[1].kind != STUDIO_ANIM_SRC_ATLAS_ID ||
      SDL_strcmp(bc->sources[0].data.atlas.atlas_path,
                 "assets/atlas_hero.atlas.json") != 0 ||
      SDL_strcmp(bc->sources[0].data.atlas.frame_id, "pose_a") != 0 ||
      SDL_strcmp(bc->sources[1].data.atlas.atlas_path,
                 "assets/atlas_hero.atlas.json") != 0 ||
      SDL_strcmp(bc->sources[1].data.atlas.frame_id, "pose_b") != 0)
    return false;
  if (studio_anim_bank_find_const(&s->anim_bank, 3) != NULL)
    return false;
  if (s->studio_rule_count != 3)
    return false;
  const StudioRule *r0 = &s->studio_rules[0];
  const StudioRule *r1 = &s->studio_rules[1];
  const StudioRule *r2 = &s->studio_rules[2];
  if (r0->trigger != SR_TRIG_INPUT || r0->effect != SR_ACT_MOVE ||
      r0->source_id != 1 || !near(r0->speed, 4.0f))
    return false;
  if (r1->trigger != SR_TRIG_COLLIDE || r1->effect != SR_ACT_PLAY_AUDIO ||
      r1->source_id != 1 || r1->target_id != 2 ||
      SDL_strcmp(r1->payload, "assets/hit.wav") != 0)
    return false;
  if (r2->trigger != SR_TRIG_COLLIDE || r2->effect != SR_ACT_ADD_SCORE ||
      r2->source_id != 1 || r2->target_id != 2)
    return false;
  const int wav_idx = find_media_idx(s, "assets/hit.wav");
  const StudioAtlasFrame *f0 =
      studio_atlas_find_frame(s, "assets/atlas_hero.atlas.json", "pose_a");
  const StudioAtlasFrame *f1 =
      studio_atlas_find_frame(s, "assets/atlas_hero.atlas.json", "pose_b");
  return wav_idx >= 0 && s->media[wav_idx].audio && !s->media[wav_idx].broken &&
         f0 && f0->texture.id != 0 && f1 && f1->texture.id != 0;
}

static bool check_delivery_build(Studio *s, int step, bool compact,
                                 char **args) {
  const char *proj_dir = args[0];
  const char *prop_png = args[1];
  const char *png_a = args[2];
  const char *png_b = args[3];
  const char *atlas_json = args[4];
  const char *hit_wav = args[5];
  const char *shot_png = args[6];

  switch (step) {
  case 0:
    if (!studio_new_project(s, proj_dir, "Entegre Oyun"))
      return false;
    if (!s->has_project || s->app.scene.count != 0 ||
        s->edit->project_scene_count != 1 || studio_dirty(s))
      return false;
    /* Gerçek SDL dosya bırakma olaylarıyla PNG, WAV ve Atlas içe aktar. */
    return drop_file(prop_png) && drop_file(png_a) && drop_file(png_b) &&
           drop_file(hit_wav) && drop_file(atlas_json) &&
           (s->app.grid_snap || studio_test_key(SDLK_G));
  case 1: {
    const int p_i = find_media_idx(s, "assets/prop.png");
    const int a_i = find_media_idx(s, "assets/png_a.png");
    const int b_i = find_media_idx(s, "assets/png_b.png");
    const int s_i = find_media_idx(s, "assets/atlas_sheet.png");
    const int w_i = find_media_idx(s, "assets/hit.wav");
    if (!s->app.grid_snap || p_i < 0 || a_i < 0 || b_i < 0 || s_i < 0 ||
        w_i < 0 || s->media[p_i].broken || s->media[a_i].broken ||
        s->media[b_i].broken || s->media[s_i].broken || !s->media[w_i].audio ||
        s->media[w_i].broken ||
        !studio_atlas_find_frame(s, "assets/atlas_hero.atlas.json", "pose_a") ||
        !studio_atlas_find_frame(s, "assets/atlas_hero.atlas.json", "pose_b"))
      return false;
    /* Gerçek UI: File menüsünden yeni sahne (+ scene2.mtscene). */
    return studio_test_click(s, SHELL_MENU, 1);
  }
  case 2:
    return s->shell_menu == 1 && studio_test_click(s, SCENE_NEW, 0);
  case 3: {
    if (s->edit->project_scene_count != 2 ||
        !SDL_strstr(s->scene_path, "scene2.mtscene") || s->app.scene.count != 0)
      return false;
    const int fi = find_folder_idx(s, "assets");
    return fi >= 0 && studio_test_click(s, FOLDER_SELECT, fi);
  }
  case 4:
    if (SDL_strcmp(s->asset_folder, "assets") != 0)
      return false;
    return drag_asset_to_world(s, "assets/prop.png", 0.0f, 0.0f);
  case 5:
    if (s->app.scene.count != 1 ||
        SDL_strcmp(s->app.scene.nodes[0].asset, "assets/prop.png") != 0 ||
        !studio_dirty(s))
      return false;
    return studio_test_key(SDLK_S);
  case 6:
    if (studio_dirty(s))
      return false;
    /* Gerçek UI: File -> Next Scene ile main.mtscene sahnesine dön. */
    return studio_test_click(s, SHELL_MENU, 1);
  case 7:
    return s->shell_menu == 1 && studio_test_click(s, SCENE_NEXT, 0);
  case 8:
    if (!SDL_strstr(s->scene_path, "main.mtscene") || s->app.scene.count != 0 ||
        studio_dirty(s) || SDL_strcmp(s->asset_folder, "assets") != 0)
      return false;
    return drag_asset_to_world(s, "assets/png_a.png", -2.5f, 0.0f);
  case 9:
    return s->app.scene.count == 1 && s->app.selected == 0 &&
           studio_test_edit(s, RENAME, 0, "Hero");
  case 10:
    return studio_test_edit(s, PROPERTY, 2, "1.5");
  case 11:
    return studio_test_edit(s, PROPERTY, 3, "1.5");
  case 12:
    return near(s->app.scene.nodes[0].transform.scale.x, 1.5f) &&
           near(s->app.scene.nodes[0].transform.scale.y, 1.5f) &&
           drag_asset_to_world(s, "assets/atlas_sheet.png", 0.5f, 0.0f);
  case 13:
    return s->app.scene.count == 2 && s->app.selected == 1 &&
           studio_test_edit(s, RENAME, 0, "Beacon");
  case 14:
    return studio_test_edit(s, PROPERTY, 2, "1.5");
  case 15:
    return studio_test_edit(s, PROPERTY, 3, "1.5");
  case 16:
    return near(s->app.scene.nodes[1].transform.scale.x, 1.5f) &&
           near(s->app.scene.nodes[1].transform.scale.y, 1.5f) &&
           drag_asset_to_world(s, "assets/prop.png", 0.0f, 2.5f);
  case 17:
    return s->app.scene.count == 3 && s->app.selected == 2 &&
           studio_test_edit(s, RENAME, 0, "Prop");
  case 18:
    return SDL_strcmp(s->app.scene.nodes[2].name, "Prop") == 0 &&
           studio_test_click(s, SELECT, 0) &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ANIMATION);
  case 19:
    if (s->app.selected != 0 || s->filter != 4)
      return false;
    return cycle_png_to_path(s, "assets/png_a.png");
  case 20:
    if (s->selected_asset != find_media_idx(s, "assets/png_a.png"))
      return false;
    return studio_test_click(s, ANIM_ADD_PNG, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0);
  case 21: {
    const StudioAnimClip *hc = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!hc || hc->count != 1 ||
        hc->frames[0].duration_ns != UINT64_C(150000000) ||
        SDL_strcmp(hc->sources[0].data.png.path, "assets/png_a.png") != 0)
      return false;
    return cycle_png_to_path(s, "assets/png_b.png");
  }
  case 22:
    if (s->selected_asset != find_media_idx(s, "assets/png_b.png"))
      return false;
    return studio_test_click(s, ANIM_ADD_PNG, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0) &&
           studio_test_click(s, ANIM_MODE, 0);
  case 23: {
    const StudioAnimClip *hc = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!hc || hc->count != 2 || hc->mode != MT_ANIM_LOOP ||
        hc->frames[1].duration_ns != UINT64_C(200000000) ||
        SDL_strcmp(hc->sources[1].data.png.path, "assets/png_b.png") != 0)
      return false;
    /* Ayrı nesne (Beacon) üzerine 2 karelik kararlı ID Atlas klibi bağla. */
    return studio_test_click(s, SELECT, 1);
  }
  case 24: {
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (s->app.selected != 1 || ai < 0 || fi < 0 ||
        SDL_strcmp(s->atlases[ai].path, "assets/atlas_hero.atlas.json") != 0 ||
        SDL_strcmp(s->atlases[ai].frames[fi].id, "pose_a") != 0)
      return false;
    return studio_test_click(s, ANIM_ADD_ATLAS, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0);
  }
  case 25: {
    const StudioAnimClip *bc = studio_anim_bank_find_const(&s->anim_bank, 2);
    if (!bc || bc->count != 1 ||
        bc->frames[0].duration_ns != UINT64_C(150000000) ||
        SDL_strcmp(bc->sources[0].data.atlas.frame_id, "pose_a") != 0)
      return false;
    return studio_test_click(s, ANIM_NEXT_ATLAS_FRAME, 0);
  }
  case 26: {
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0 ||
        SDL_strcmp(s->atlases[ai].frames[fi].id, "pose_b") != 0)
      return false;
    return studio_test_click(s, ANIM_ADD_ATLAS, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0) &&
           studio_test_click(s, ANIM_MODE, 0);
  }
  case 27: {
    const StudioAnimClip *bc = studio_anim_bank_find_const(&s->anim_bank, 2);
    if (!bc || bc->count != 2 || bc->mode != MT_ANIM_LOOP ||
        bc->frames[1].duration_ns != UINT64_C(200000000) ||
        SDL_strcmp(bc->sources[1].data.atlas.frame_id, "pose_b") != 0)
      return false;
    /* Hero'yu seç ve Rules sekmesine geç. */
    return studio_test_click(s, SELECT, 0) &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES);
  }
  case 28:
    if (s->app.selected != 0 || s->filter != 6)
      return false;
    return studio_test_click(s, RULE_ADD_MOVE, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_AUDIO, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_SCORE, 0);
  case 29:
    if (s->studio_rule_count != 3 || !near(s->studio_rules[0].speed, 3.0f))
      return false;
    if (!studio_test_click(s, RULE_INCREASE, 0))
      return false;
    if (s->studio_rules[1].target_id != 2 &&
        !studio_test_click(s, RULE_NEXT_TARGET, 1))
      return false;
    if (s->studio_rules[2].target_id != 2 &&
        !studio_test_click(s, RULE_NEXT_TARGET, 2))
      return false;
    return true;
  case 30:
    if (!verify_scene_ready(s) || !studio_dirty(s) || s->show_log ||
        s->filter != 6 || s->ui_clipped_count != 0 || !rules_ui_hits_ok(s)) {
      fprintf(stderr,
              "delivery build step 30 (Rules): ready=%d dirty=%d show_log=%d "
              "filter=%d clipped=%d hits_ok=%d\n",
              verify_scene_ready(s) ? 1 : 0, studio_dirty(s) ? 1 : 0,
              s->show_log ? 1 : 0, s->filter, s->ui_clipped_count,
              rules_ui_hits_ok(s) ? 1 : 0);
      return false;
    }
    return studio_test_key(SDLK_S);
  case 31:
    if (!s->opened || studio_dirty(s) || !verify_scene_ready(s) ||
        s->show_log || s->filter != 6 || s->ui_clipped_count != 0 ||
        !rules_ui_hits_ok(s)) {
      fprintf(stderr,
              "delivery build step 31 (Rules): opened=%d dirty=%d ready=%d "
              "show_log=%d filter=%d clipped=%d hits_ok=%d status=%s\n",
              s->opened ? 1 : 0, studio_dirty(s) ? 1 : 0,
              verify_scene_ready(s) ? 1 : 0, s->show_log ? 1 : 0, s->filter,
              s->ui_clipped_count, rules_ui_hits_ok(s) ? 1 : 0, s->app.status);
      return false;
    }
    if (!capture_editor_png(s, shot_png)) {
      fprintf(stderr, "delivery build step 31: capture_editor_png failed\n");
      return false;
    }
    printf("DELIVERY_BUILD_OK compact=%d size=%ux%u scenes=%d nodes=%zu "
           "clips=%d rules=%d tab=rules rules_hits_ok=1 clipped=%d\n",
           compact ? 1 : 0, s->app.width, s->app.height,
           s->edit->project_scene_count, s->app.scene.count, s->anim_bank.count,
           s->studio_rule_count, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

static bool check_delivery_reopen_export(Studio *s, int step, char **args) {
  static char ver_path[1280], empty_base[1280], stage_path[1280];
  static void *saved_ver = NULL;
  static size_t saved_ver_len = 0;
  const char *out_dir = args[1];

  switch (step) {
  case 0:
    if (studio_dirty(s) || !verify_scene_ready(s))
      return false;
    /* Yeni süreçte scene2.mtscene roundtrip doğrulaması (File -> Next Scene).
     */
    return studio_test_click(s, SHELL_MENU, 1);
  case 1:
    return s->shell_menu == 1 && studio_test_click(s, SCENE_NEXT, 0);
  case 2:
    if (!SDL_strstr(s->scene_path, "scene2.mtscene") ||
        s->app.scene.count != 1 ||
        SDL_strcmp(s->app.scene.nodes[0].asset, "assets/prop.png") != 0 ||
        studio_dirty(s))
      return false;
    return studio_test_click(s, SHELL_MENU, 1);
  case 3:
    return s->shell_menu == 1 && studio_test_click(s, SCENE_NEXT, 0);
  case 4:
    if (!verify_scene_ready(s) || studio_dirty(s))
      return false;
    /* TEST-ONLY: OS klasör seçici yerine hedef paket çıkış yolunu belirle. */
    SDL_strlcpy(s->edit->export_out_dir, out_dir,
                sizeof(s->edit->export_out_dir));
    SDL_snprintf(ver_path, sizeof(ver_path), "%s/VERSION.txt", out_dir);
    SDL_snprintf(empty_base, sizeof(empty_base), "%s.empty_base", out_dir);
    SDL_snprintf(stage_path, sizeof(stage_path), "%s.tmp", out_dir);
    /* Gerçek UI: File -> Package Game. */
    return studio_test_click(s, SHELL_MENU, 1);
  case 5:
    return s->shell_menu == 1 && studio_test_click(s, EXPORT_GAME, 0);
  case 6:
    SDL_free(saved_ver);
    saved_ver = SDL_LoadFile(ver_path, &saved_ver_len);
    if (!saved_ver || saved_ver_len == 0)
      return false;
    /* TEST-ONLY: Eksik oynatıcı hata enjeksiyonu ile Tools -> Package Game
     * korumasını doğrula. */
    (void)SDL_CreateDirectory(empty_base);
    SDL_strlcpy(s->edit->export_base_override, empty_base,
                sizeof(s->edit->export_base_override));
    return studio_test_click(s, SHELL_MENU, 4);
  case 7:
    return s->shell_menu == 4 && studio_test_click(s, EXPORT_GAME, 0);
  case 8: {
    size_t len = 0;
    void *now = SDL_LoadFile(ver_path, &len);
    const bool preserved = now != NULL && len == saved_ver_len &&
                           SDL_memcmp(now, saved_ver, len) == 0;
    SDL_free(now);
    SDL_free(saved_ver);
    saved_ver = NULL;
    s->edit->export_base_override[0] = '\0';
    (void)SDL_RemovePath(empty_base);
    if (!preserved || SDL_GetPathInfo(stage_path, NULL) ||
        !SDL_strstr(s->app.status, "missing"))
      return false;
    printf("DELIVERY_REOPEN_EXPORT_OK scenes=2 nodes=3 clips=2 rules=3 "
           "file_export=1 tools_guard=1\n");
    fflush(stdout);
    return true;
  }
  default:
    return false;
  }
}

static bool sample_world_rgba(const MtImage *img, MtCamera2 cam, float wx,
                              float wy, uint8_t out_rgba[4]) {
  if (!img || !img->rgba || img->width == 0 || img->height == 0)
    return false;
  const float cx = (float)img->width * 0.5f;
  const float cy = (float)img->height * 0.5f;
  const int px = (int)lroundf(cx + (wx - cam.position.x) * cam.zoom);
  const int py = (int)lroundf(cy - (wy - cam.position.y) * cam.zoom);
  if (px < 0 || py < 0 || (uint32_t)px >= img->width ||
      (uint32_t)py >= img->height)
    return false;
  const size_t off = ((size_t)py * (size_t)img->width + (size_t)px) * 4U;
  SDL_memcpy(out_rgba, img->rgba + off, 4U);
  return true;
}

static bool color_is_red(const uint8_t c[4]) {
  return c[3] > 200 && c[0] > 180 && c[1] < 80 && c[2] < 80;
}

static bool color_is_green(const uint8_t c[4]) {
  return c[3] > 200 && c[1] > 180 && c[0] < 80 && c[2] < 80;
}

static bool color_is_blue(const uint8_t c[4]) {
  return c[3] > 200 && c[2] > 180 && c[0] < 80 && c[1] < 80;
}

static bool color_is_yellow(const uint8_t c[4]) {
  return c[3] > 200 && c[0] > 180 && c[1] > 180 && c[2] < 80;
}

static bool color_is_cyan(const uint8_t c[4]) {
  return c[3] > 200 && c[0] < 100 && c[1] > 160 && c[2] > 180;
}

static bool check_delivery_parity(Studio *s, int step, char **args) {
  if (step != 0)
    return false;
  const char *trace_path = args[1];
  if (studio_dirty(s) || !verify_scene_ready(s))
    return false;

  /* TEST-ONLY: Bağımsız oyuncu kamerasıyla birebir aynı görünüm oranı. */
  s->home_zoom =
      fminf((float)s->app.width / 16.0f, (float)s->app.height / 9.0f);
  s->app.camera = (MtCamera2){.zoom = s->home_zoom};

  if (mt_editor_app_command(&s->app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS)
    return false;
  studio_anim_runtime_start(s);

  FILE *fp = fopen(trace_path, "w");
  if (!fp)
    return false;

  const MtRect full = {0, 0, (float)s->app.width, (float)s->app.height};
  bool ok = s->anim_runtime_count == 2;
  bool colors_ok = true;
  for (int f = 0; ok && f < 24; ++f) {
    ok = studio_project_advance(s, STUDIO_TICK_NS, 1, 0);
    if (!ok)
      break;
    for (int i = 0; i < s->anim_runtime_count; ++i) {
      char line[512];
      studio_anim_format_trace_line(s, f, &s->anim_runtime[i], line,
                                    sizeof(line));
      fprintf(fp, "%s\n", line);
    }
    studio_trace_frame(s);
    if (f == 0 || f == 12 || f == 23) {
      MtImage img = {0};
      if (!studio_draw_scene_only(s, &s->app.preview.runtime, full) ||
          mt_renderer_capture(s->renderer, (MtColor){.009f, .012f, .018f, 1},
                              &img) != MT_SUCCESS) {
        mt_image_free(&img);
        ok = false;
        break;
      }
      const MtVec2 hpos = s->app.preview.runtime.nodes[0].transform.translation;
      const MtVec2 bpos = s->app.preview.runtime.nodes[1].transform.translation;
      const MtVec2 ppos = s->app.preview.runtime.nodes[2].transform.translation;
      uint8_t hc[4] = {0}, bc[4] = {0}, pc[4] = {0};
      const bool got =
          sample_world_rgba(&img, s->app.camera, hpos.x, hpos.y, hc) &&
          sample_world_rgba(&img, s->app.camera, bpos.x, bpos.y, bc) &&
          sample_world_rgba(&img, s->app.camera, ppos.x, ppos.y, pc);
      mt_image_free(&img);
      const bool expect_first = (f != 12);
      const bool frame_ok =
          got && (expect_first ? color_is_red(hc) : color_is_green(hc)) &&
          (expect_first ? color_is_blue(bc) : color_is_yellow(bc)) &&
          color_is_cyan(pc);
      if (!frame_ok)
        colors_ok = false;
    }
  }
  fclose(fp);
  const bool audio_stream_ok = s->sound != NULL;
  const int audio_fires = s->rule_audio_fires;
  const int64_t final_score = s->app.preview_score;
  studio_anim_runtime_stop(s);
  if (mt_editor_app_command(&s->app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS)
    ok = false;
  if (!ok || !colors_ok || !audio_stream_ok || audio_fires != 1 ||
      final_score != 10 || s->app.playing || studio_dirty(s) ||
      !verify_scene_ready(s))
    return false;
  printf("DELIVERY_PARITY_EDITOR_OK frames=24 clips=2 audio_fires=%d "
         "audio_stream=1 score=%lld colors_ok=1\n",
         audio_fires, (long long)final_score);
  fflush(stdout);
  return true;
}

static bool has_diag_substr(const Studio *s, const char *needle) {
  for (int i = 0; i < s->edit->diag_count; ++i) {
    if (SDL_strstr(s->edit->diags[i].message, needle) != NULL)
      return true;
  }
  return false;
}

static bool check_delivery_missing(Studio *s, int step, char **args) {
  const char *needle = args[1];
  if (step == 0)
    return studio_test_key(SDLK_SPACE);
  if (step == 1) {
    if (!s->app.playing || s->edit->diag_count <= 0 || s->filter != 3 ||
        !has_diag_substr(s, needle))
      return false;
    printf("DELIVERY_MISSING_OK needle=%s diag_count=%d\n", needle,
           s->edit->diag_count);
    fflush(stdout);
    return true;
  }
  return false;
}

static bool check_delivery_save_fail(Studio *s, int step) {
  static char p_scene[1120], p_anim[1120], p_rules[1120];
  static void *orig_scene = NULL, *orig_anim = NULL, *orig_rules = NULL;
  static size_t len_scene = 0, len_anim = 0, len_rules = 0;

  switch (step) {
  case 0:
    if (studio_dirty(s) || !verify_scene_ready(s))
      return false;
    SDL_snprintf(p_scene, sizeof(p_scene), "%s", s->scene_path);
    SDL_snprintf(p_anim, sizeof(p_anim), "%s.anim", s->scene_path);
    SDL_snprintf(p_rules, sizeof(p_rules), "%s.rules", s->scene_path);
    SDL_free(orig_scene);
    SDL_free(orig_anim);
    SDL_free(orig_rules);
    orig_scene = SDL_LoadFile(p_scene, &len_scene);
    orig_anim = SDL_LoadFile(p_anim, &len_anim);
    orig_rules = SDL_LoadFile(p_rules, &len_rules);
    if (!orig_scene || !orig_anim || !orig_rules)
      return false;
    /* TEST-ONLY: Sahne, animasyon ve kural üzerinde kirli durum oluşturup
     * .anim atomik commit (4) hatası enjekte et; gerçek S tuşuyla kaydetmeyi
     * dene. */
    s->app.scene.nodes[2].transform.translation.y = 3.25f;
    s->anim_bank.clips[0].frames[0].duration_ns = UINT64_C(333000000);
    s->studio_rules[0].speed = 7.0f;
    s->edit->save_fail_commit = 4;
    return studio_dirty(s) && studio_test_key(SDLK_S);
  case 1: {
    s->edit->save_fail_commit = 0;
    size_t l1 = 0, l2 = 0, l3 = 0;
    void *n1 = SDL_LoadFile(p_scene, &l1);
    void *n2 = SDL_LoadFile(p_anim, &l2);
    void *n3 = SDL_LoadFile(p_rules, &l3);
    const bool same = n1 && n2 && n3 && l1 == len_scene && l2 == len_anim &&
                      l3 == len_rules && SDL_memcmp(n1, orig_scene, l1) == 0 &&
                      SDL_memcmp(n2, orig_anim, l2) == 0 &&
                      SDL_memcmp(n3, orig_rules, l3) == 0;
    SDL_free(n1);
    SDL_free(n2);
    SDL_free(n3);
    if (!same || !studio_dirty(s) || !SDL_strstr(s->app.status, "Failed"))
      return false;
    /* TEST-ONLY: .rules atomik commit (3) hata enjeksiyonu. */
    s->edit->save_fail_commit = 3;
    return studio_test_key(SDLK_S);
  }
  case 2: {
    s->edit->save_fail_commit = 0;
    size_t l1 = 0, l2 = 0, l3 = 0;
    void *n1 = SDL_LoadFile(p_scene, &l1);
    void *n2 = SDL_LoadFile(p_anim, &l2);
    void *n3 = SDL_LoadFile(p_rules, &l3);
    const bool same = n1 && n2 && n3 && l1 == len_scene && l2 == len_anim &&
                      l3 == len_rules && SDL_memcmp(n1, orig_scene, l1) == 0 &&
                      SDL_memcmp(n2, orig_anim, l2) == 0 &&
                      SDL_memcmp(n3, orig_rules, l3) == 0;
    SDL_free(n1);
    SDL_free(n2);
    SDL_free(n3);
    SDL_free(orig_scene);
    SDL_free(orig_anim);
    SDL_free(orig_rules);
    orig_scene = orig_anim = orig_rules = NULL;
    if (!same || !studio_dirty(s) || !SDL_strstr(s->app.status, "Failed"))
      return false;
    printf("DELIVERY_SAVE_FAIL_OK anim_preserved=1 rules_preserved=1 "
           "scene_preserved=1 dirty_kept=1\n");
    fflush(stdout);
    return true;
  }
  default:
    return false;
  }
}

bool studio_check_delivery(Studio *s, int step, int mode, bool compact,
                           char **args) {
  switch (mode) {
  case 0:
    return check_delivery_build(s, step, compact, args);
  case 1:
    return check_delivery_reopen_export(s, step, args);
  case 2:
    return check_delivery_parity(s, step, args);
  case 3:
    return check_delivery_missing(s, step, args);
  case 4:
    return check_delivery_save_fail(s, step);
  default:
    return false;
  }
}

#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-3f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

bool studio_check_multi(Studio *s, int step, const char *proj_dir,
                        bool reload) {
  if (reload) {
    if (step == 0)
      return studio_open_project(s, proj_dir);
    if (step == 1) {
      if (s->app.scene.count != 5)
        return false;
      const MtEditorNode *n = s->app.scene.nodes;
      /* Kimlikler (1..5), ebeveyn (B->A) ve hizali+tasinmis konumlar */
      if (n[0].id != 1 || n[1].id != 2 || n[1].parent_id != 1 || n[2].id != 3 ||
          n[3].id != 4 || n[4].id != 5 || n[4].visible)
        return false;
      if (!nearf(n[0].transform.translation.x, 0.25f) ||
          !nearf(n[1].transform.translation.x, 0.25f) ||
          !nearf(n[2].transform.translation.x, 0.25f))
        return false;
      /* Y araligi korunmus (A: -0.5, B: 0.5, C: 1.5 -> aralik 1.0) */
      if (!nearf(n[0].transform.translation.y, -0.5f) ||
          !nearf(n[1].transform.translation.y, 0.5f) ||
          !nearf(n[2].transform.translation.y, 1.5f))
        return false;
      /* Kilitli ve gizli nesneler dokunulmamis */
      if (!nearf(n[3].transform.translation.x, 0.5f) ||
          !nearf(n[4].transform.translation.x, 0.5f))
        return false;
      printf("multi_reload_ok ids=1..5 parent=2->1 x=0.25 gap=1.00 "
             "locked_x=0.50 hidden_x=0.50\n");
      fflush(stdout);
    }
    return true;
  }

  if (step == 0) {
    if (!studio_new_project(s, proj_dir, "Çoklu Seçim"))
      return false;
    MtEditorNode nodes[5] = {
        {.id = 1,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {-1.0f, 0.0f}, .scale = {1, 1}}},
        {.id = 2,
         .parent_id = 1,
         .visible = true,
         .transform = {.translation = {0.5f, 1.0f}, .scale = {1, 1}}},
        {.id = 3,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {2.0f, 2.0f}, .scale = {1, 1}}},
        {.id = 4,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {0.5f, 0.5f}, .scale = {1, 1}}},
        {.id = 5,
         .parent_id = 0,
         .visible = false,
         .transform = {.translation = {0.5f, 0.5f}, .scale = {1, 1}}},
    };
    const char *names[5] = {"A", "B", "C", "Kilitli", "Gizli"};
    for (int i = 0; i < 5; ++i) {
      SDL_strlcpy(nodes[i].name, names[i], sizeof(nodes[i].name));
      SDL_strlcpy(nodes[i].asset, "sprites/player.png", sizeof(nodes[i].asset));
      if (mt_editor_scene_add(&s->app.scene, nodes[i]) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 6;
    studio_set_locked(s, 4, true);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;

    /* Kaydirilmis ve yakinlastirilmis kamera */
    s->app.camera.position = (MtVec2){0.5f, 0.75f};
    s->app.camera.zoom = 110.0f;

    /* Kutuyla secim: A, B, C secilmeli; Kilitli(4) ve Gizli(5) secilmemeli */
    const int count = studio_sel_box(s, s->layout.viewport, false);
    if (count != 3 || !studio_is_selected(s, 1) || !studio_is_selected(s, 2) ||
        !studio_is_selected(s, 3) || studio_is_selected(s, 4) ||
        studio_is_selected(s, 5))
      return false;

    /* Secimden cikarma ve geri ekleme; kilitli/gizli ekleme reddi */
    studio_sel_toggle(s, 3);
    studio_sel_toggle(s, 4);
    studio_sel_toggle(s, 5);
    if (s->multi_sel_count != 2 || studio_is_selected(s, 3) ||
        studio_is_selected(s, 4) || studio_is_selected(s, 5))
      return false;
    studio_sel_toggle(s, 3);
    if (s->multi_sel_count != 3 || !studio_is_selected(s, 3))
      return false;

    /* Sol kenara hizala (-1.0) -> tek islem */
    if (!studio_align_selected(s, 0))
      return false;
    if (!nearf(s->app.scene.nodes[0].transform.translation.x, -1.0f) ||
        !nearf(s->app.scene.nodes[1].transform.translation.x, -1.0f) ||
        !nearf(s->app.scene.nodes[2].transform.translation.x, -1.0f) ||
        !nearf(s->app.scene.nodes[3].transform.translation.x, 0.5f))
      return false;
    /* Tek Z ile hizalamayi geri al */
    return send_key(SDLK_Z);
  }
  if (step == 1) {
    /* Hizalama tek adimda geri alinmis olmali */
    if (!nearf(s->app.scene.nodes[1].transform.translation.x, 0.5f) ||
        !nearf(s->app.scene.nodes[2].transform.translation.x, 2.0f))
      return false;
    /* Tek Y ile hizalamayi yinele */
    return send_key(SDLK_Y);
  }
  if (step == 2) {
    if (!nearf(s->app.scene.nodes[1].transform.translation.x, -1.0f) ||
        !nearf(s->app.scene.nodes[2].transform.translation.x, -1.0f))
      return false;
    /* Grubu (+1.25, -0.50) tasi -> (-1.0 -> 0.25) */
    if (!studio_move_selected(s, (MtVec2){1.25f, -0.50f}))
      return false;
    if (!nearf(s->app.scene.nodes[0].transform.translation.x, 0.25f) ||
        !nearf(s->app.scene.nodes[2].transform.translation.x, 0.25f) ||
        !nearf(s->app.scene.nodes[3].transform.translation.x, 0.5f))
      return false;
    return send_key(SDLK_Z);
  }
  if (step == 3) {
    if (!nearf(s->app.scene.nodes[0].transform.translation.x, -1.0f) ||
        !nearf(s->app.scene.nodes[2].transform.translation.x, -1.0f))
      return false;
    return send_key(SDLK_Y);
  }
  if (step == 4) {
    if (!nearf(s->app.scene.nodes[0].transform.translation.x, 0.25f) ||
        !nearf(s->app.scene.nodes[2].transform.translation.x, 0.25f))
      return false;
    return send_key(SDLK_S);
  }
  if (step == 6) {
    if (studio_dirty(s))
      return false;
    printf("multi_save_ok count=%d x=0.25\n", s->multi_sel_count);
    fflush(stdout);
  }
  return true;
}

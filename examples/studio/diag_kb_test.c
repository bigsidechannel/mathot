#include "editor_internal.h"
#include <math.h>
#include <stdio.h>

static bool push_key(SDL_Keycode key, SDL_Keymod mods) {
  SDL_Event ev = {.key = {.type = SDL_EVENT_KEY_DOWN,
                          .key = key,
                          .scancode = SDL_GetScancodeFromKey(key, NULL),
                          .mod = mods,
                          .down = 1}};
  return SDL_PushEvent(&ev);
}

static bool push_text(const char *txt) {
  SDL_Event ev = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = txt}};
  return SDL_PushEvent(&ev);
}

static bool rect_eq(MtRect a, MtRect b) {
  return fabsf(a.x - b.x) < 0.5f && fabsf(a.y - b.y) < 0.5f &&
         fabsf(a.width - b.width) < 0.5f && fabsf(a.height - b.height) < 0.5f;
}

static bool focus_matches_hit(const Studio *s, Action action, int index) {
  if (!s->focus_visible)
    return false;
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    if (h.action == action && h.index == index &&
        rect_eq(h.area, s->focus_rect))
      return true;
  }
  return false;
}

static bool setup_scene(Studio *s, const char *project) {
  if (!studio_new_project(s, project, "DiagKlavye"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;

  MtEditorNode grp = {
      .id = 201U,
      .visible = true,
      .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
  SDL_strlcpy(grp.name, "Group", sizeof grp.name);
  SDL_strlcpy(grp.asset, "sprites/player.png", sizeof grp.asset);

  MtEditorNode child = {
      .id = 202U,
      .parent_id = 201U,
      .visible = true,
      .transform = {.translation = {2.0f, -1.0f}, .scale = {0.01f, 0.01f}}};
  SDL_strlcpy(child.name, "BrokenScale", sizeof child.name);
  SDL_strlcpy(child.asset, "sprites/player.png", sizeof child.asset);

  MtEditorNode missing = {
      .id = 203U,
      .visible = true,
      .transform = {.translation = {-2.0f, 1.0f}, .scale = {1.0f, 1.0f}}};
  SDL_strlcpy(missing.name, "MissingArt", sizeof missing.name);
  SDL_strlcpy(missing.asset, "assets/missing_hero.png", sizeof missing.asset);

  if (mt_editor_scene_add(&s->app.scene, grp) != MT_SUCCESS ||
      mt_editor_scene_add(&s->app.scene, child) != MT_SUCCESS ||
      mt_editor_scene_add(&s->app.scene, missing) != MT_SUCCESS)
    return false;
  s->app.next_id = 204U;
  s->app.selected = 0U;
  studio_tree_toggle_collapse(s, 201U);

  s->studio_rules[0] = (StudioRule){
      .trigger = SR_TRIG_INPUT, .effect = SR_ACT_MOVE, .source_id = 999U};
  s->studio_rule_count = 1;

  return studio_tree_is_collapsed(s, 201U) &&
         mt_editor_history_push(s->app.history, &s->app.scene, 0U) ==
             MT_SUCCESS;
}

/* İsabet alanını gerçek ekran görüntüsündeki odak çerçevesiyle karşılaştır. */
static bool capture_focus(Studio *s, const char *shots, const char *label) {
  if (!shots)
    return true;
  const MtRect rect = s->focus_rect;
  char path[1280];
  const int len = SDL_snprintf(path, sizeof(path), "%s/%s-%dx%d.png", shots,
                               label, (int)s->app.width, (int)s->app.height);
  if (len < 1 || len >= (int)sizeof(path) || SDL_GetPathInfo(path, NULL) ||
      !studio_test_capture_png(s, path) || !s->focus_visible ||
      !rect_eq(rect, s->focus_rect) || s->ui_clipped_count)
    return false;
  printf("DIAG_FOCUS %s %d %d %d %d\n", label, (int)rect.x, (int)rect.y,
         (int)rect.width, (int)rect.height);
  return true;
}

int studio_diag_kb_frames(void) { return 34; }

bool studio_check_diag_kb(Studio *s, int frame, const char *project,
                          bool reopen, const char *shots) {
  if (s->ui_clipped_count != 0) {
    fprintf(stderr, "diag_kb frame=%d clipped=%d\n", frame,
            s->ui_clipped_count);
    return false;
  }

  if (reopen) {
    if (frame == 0) {
      if (s->app.scene.count != 3U)
        return false;
      const MtEditorNode *n202 = &s->app.scene.nodes[1];
      const MtEditorNode *n203 = &s->app.scene.nodes[2];
      const Media *m = studio_find(s, n203->asset);
      if (n202->id != 202U || fabsf(n202->transform.scale.x - 1.5f) > 1e-3f ||
          fabsf(n202->transform.scale.y - 1.5f) > 1e-3f || !m || m->broken ||
          m->audio) {
        fprintf(stderr, "diag_kb reopen mismatch\n");
        return false;
      }
      return push_key(SDLK_SPACE, 0);
    }
    if (!s->app.playing || s->edit->diag_count != 0 || s->edit->diag_focus) {
      fprintf(stderr, "diag_kb reopen play playing=%d diags=%d focus=%d\n",
              s->app.playing ? 1 : 0, s->edit->diag_count,
              s->edit->diag_focus ? 1 : 0);
      return false;
    }
    printf("diag_kb_reopen_ok %dx%d\n", (int)s->app.width, (int)s->app.height);
    fflush(stdout);
    return true;
  }

  switch (frame) {
  case 0:
    if (!setup_scene(s, project))
      return false;
    return push_key(SDLK_SPACE, 0);
  case 1:
    if (!s->app.playing || !s->show_log || s->filter != 3 ||
        s->edit->diag_count != 3 || !s->edit->diag_focus ||
        s->edit->diag_selected != 0 || !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    return push_key(SDLK_DOWN, 0);
  case 2:
    if (studio_input_map_find(&s->input_map, "MoveDown") < 0 ||
        studio_input_map_held(&s->input_map, "MoveDown"))
      return false;
    if (s->edit->diag_selected != 1 || !focus_matches_hit(s, DIAG_JUMP, 1))
      return false;
    return push_key(SDLK_DOWN, 0);
  case 3:
    if (s->edit->diag_selected != 2 || s->edit->diags[2].node_id != 0U ||
        !focus_matches_hit(s, DIAG_JUMP, 2))
      return false;
    return push_key(SDLK_RETURN, 0);
  case 4:
    if (s->app.playing || s->edit->diag_focus || s->app.selected != 0U ||
        !focus_matches_hit(s, SELECT, 0))
      return false;
    /* Sahne düzeyi kural hatasını kaldırıp 2 nesne hatasıyla yeniden oynat. */
    editor_delete_rule(s, 0);
    return s->studio_rule_count == 0 && push_key(SDLK_SPACE, 0);
  case 5:
    if (!s->app.playing || s->edit->diag_count != 2 || !s->edit->diag_focus ||
        s->edit->diag_selected != 0 || !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    return push_key(SDLK_ESCAPE, 0);
  case 6:
    if (s->app.playing || s->edit->diag_focus ||
        s->edit->pending != PENDING_NONE || s->quit_now ||
        !focus_matches_hit(s, SELECT, 0))
      return false;
    return push_key(SDLK_F7, SDL_KMOD_SHIFT);
  case 7:
    if (s->app.playing || !s->edit->diag_focus || s->edit->diag_count != 2 ||
        s->edit->diag_selected != 0 || !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    return push_key(SDLK_TAB, 0);
  case 8:
    if (s->edit->diag_selected != 1 || !focus_matches_hit(s, DIAG_JUMP, 1))
      return false;
    return push_key(SDLK_TAB, SDL_KMOD_SHIFT);
  case 9:
    if (s->edit->diag_selected != 0 || !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    s->hide_left = true;
    SDL_strlcpy(s->tree_filter, "does-not-match", sizeof s->tree_filter);
    studio_apply_layout(s);
    return push_key(SDLK_RETURN, 0);
  case 10:
    if (s->edit->diag_focus || s->hide_left || s->tree_filter[0] != '\0' ||
        studio_tree_is_collapsed(s, 201U) || s->app.selected != 1U ||
        s->app.scene.nodes[1].id != 202U ||
        fabsf(s->app.camera.position.x - 2.0f) > 1e-3f ||
        fabsf(s->app.camera.position.y + 1.0f) > 1e-3f ||
        !focus_matches_hit(s, SELECT, 1))
      return false;
    s->hide_right = true;
    s->inspector_scroll = 500.0f;
    s->inspector_collapsed[0] = true;
    studio_apply_layout(s);
    return push_key(SDLK_F3, 0);
  case 11:
    if (!s->editing || s->edit_field != 0 || s->hide_right ||
        s->inspector_collapsed[0] || !focus_matches_hit(s, PROPERTY, 0))
      return false;
    return push_key(SDLK_TAB, 0);
  case 12:
    if (!s->editing || s->edit_field != 1 ||
        !focus_matches_hit(s, PROPERTY, 1) ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 2.0f) > 1e-3f)
      return false;
    return push_key(SDLK_TAB, 0);
  case 13:
    if (!s->editing || s->edit_field != 2 ||
        !focus_matches_hit(s, PROPERTY, 2) ||
        fabsf(s->app.scene.nodes[1].transform.translation.y + 1.0f) > 1e-3f)
      return false;
    return capture_focus(s, shots, "scale") && push_text("1.5") &&
           push_key(SDLK_TAB, 0);
  case 14:
    if (!s->editing || s->edit_field != 3 ||
        !focus_matches_hit(s, PROPERTY, 3) ||
        fabsf(s->app.scene.nodes[1].transform.scale.x - 1.5f) > 1e-3f)
      return false;
    return push_text("1.5") && push_key(SDLK_RETURN, 0);
  case 15:
    if (s->editing ||
        fabsf(s->app.scene.nodes[1].transform.scale.y - 1.5f) > 1e-3f ||
        s->edit->diag_count != 1)
      return false;
    return push_key(SDLK_Z, 0);
  case 16:
    if (fabsf(s->app.scene.nodes[1].transform.scale.y - 0.01f) > 1e-3f ||
        s->edit->diag_count != 2)
      return false;
    return push_key(SDLK_Y, 0);
  case 17:
    if (fabsf(s->app.scene.nodes[1].transform.scale.y - 1.5f) > 1e-3f ||
        s->edit->diag_count != 1)
      return false;
    return push_key(SDLK_F7, SDL_KMOD_SHIFT);
  case 18:
    if (!s->edit->diag_focus || s->edit->diag_count != 1 ||
        s->edit->diag_selected != 0 || s->edit->diags[0].node_id != 203U ||
        !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    return push_key(SDLK_RETURN, 0);
  case 19:
    if (s->edit->diag_focus || s->app.selected != 2U ||
        !focus_matches_hit(s, SELECT, 2))
      return false;
    studio_set_locked(s, 203U, true);
    return push_key(SDLK_F3, SDL_KMOD_SHIFT) && push_key(SDLK_F3, 0) &&
           push_key(SDLK_F2, 0);
  case 20:
    if (s->editing || s->edit->diag_count != 1 ||
        SDL_strcmp(s->app.scene.nodes[2].asset, "assets/missing_hero.png"))
      return false;
    studio_set_locked(s, 203U, false);
    return push_key(SDLK_F3, SDL_KMOD_SHIFT);
  case 21: {
    const Media *m = studio_find(s, s->app.scene.nodes[2].asset);
    if (!m || m->broken || m->audio || s->edit->diag_count != 0)
      return false;
    /* İkinci bağlama sağlam resmi değiştirmemeli veya fazladan geri alma
     * kaydı oluşturmamalı. */
    return push_key(SDLK_F3, SDL_KMOD_SHIFT) && push_key(SDLK_Z, 0);
  }
  case 22:
    if (s->edit->diag_count != 1 ||
        SDL_strcmp(s->app.scene.nodes[2].asset, "assets/missing_hero.png"))
      return false;
    return push_key(SDLK_Y, 0);
  case 23:
    if (s->edit->diag_count != 0)
      return false;
    return push_key(SDLK_F2, 0);
  case 24:
    if (!s->editing || s->edit_field != -1 || !focus_matches_hit(s, RENAME, 0))
      return false;
    return push_key(SDLK_TAB, SDL_KMOD_SHIFT);
  case 25:
    if (!s->editing || s->edit_field != 4 || !focus_matches_hit(s, PROPERTY, 4))
      return false;
    return push_text("60") && push_key(SDLK_ESCAPE, 0);
  case 26:
    if (s->editing || fabsf(s->app.scene.nodes[2].transform.radians) > 1e-5f)
      return false;
    s->studio_rule_count = DIAG_MAX;
    for (int i = 0; i < DIAG_MAX; ++i)
      s->studio_rules[i] = (StudioRule){
          .trigger = SR_TRIG_INPUT, .effect = SR_ACT_MOVE, .source_id = 999U};
    return push_key(SDLK_SPACE, 0);
  case 27:
    if (!s->app.playing || s->edit->diag_count != DIAG_MAX ||
        !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    return push_key(SDLK_UP, 0);
  case 28:
    if (s->offset <= 0 || !focus_matches_hit(s, DIAG_JUMP, DIAG_MAX - 1))
      return false;
    return capture_focus(s, shots, "diagnostics") && push_key(SDLK_DOWN, 0);
  case 29:
    if (s->offset != 0 || !focus_matches_hit(s, DIAG_JUMP, 0))
      return false;
    return push_key(SDLK_SPACE, 0);
  case 30:
    if (s->app.playing || s->edit->diag_focus)
      return false;
    s->studio_rule_count = 0;
    return push_key(SDLK_F7, SDL_KMOD_SHIFT);
  case 31:
    if (!s->edit->diag_focus || s->edit->diag_count != 0 ||
        s->edit->diag_selected != -1 || !focus_matches_hit(s, FILTER, 3))
      return false;
    return capture_focus(s, shots, "empty") && push_key(SDLK_ESCAPE, 0) &&
           push_key(SDLK_S, 0);
  case 32:
    if (studio_dirty(s) || s->edit->diag_focus ||
        s->edit->pending != PENDING_NONE || s->quit_now)
      return false;
    return push_key(SDLK_SPACE, 0);
  case 33:
    if (!s->app.playing || s->edit->diag_count != 0 || s->edit->diag_focus)
      return false;
    if (!editor_key(s, SDLK_SPACE, 0) || s->app.playing)
      return false;
    printf("diag_kb_save_ok %dx%d\n", (int)s->app.width, (int)s->app.height);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

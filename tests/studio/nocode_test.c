#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool drop_file(const char *path) {
  SDL_Event e = {.drop = {.type = SDL_EVENT_DROP_FILE, .data = path}};
  return SDL_PushEvent(&e);
}

static bool place_image(Studio *s, const char *path, float x) {
  const Media *m = studio_find(s, path);
  MtVec2 card, target;
  return m && !m->broken &&
         studio_test_hit(s, ASSET, (int)(m - s->media), &card) &&
         studio_test_world_point(s, (MtVec2){x, -0.5f}, &target) &&
         studio_test_drag(card, target, SDL_BUTTON_LEFT);
}

static bool edit_node(const Studio *s, size_t index, const char *name) {
  /* 16×12 görsellerin genişliğini Özellikler panelinden 1 birime indir. */
  return s->app.scene.count == index + 1 && s->app.selected == index &&
         studio_test_edit(s, RENAME, 0, name) &&
         studio_test_edit(s, PROPERTY, 2, "1");
}

static bool node_matches(const MtEditorNode *n, const char *name,
                         const char *path, float x) {
  return n->visible && SDL_strcmp(n->name, name) == 0 &&
         SDL_strcmp(n->asset, path) == 0 && n->transform.translation.x == x &&
         n->transform.translation.y == -0.5f && n->transform.scale.x == 1.0f &&
         n->transform.scale.y == 1.0f;
}

static bool example_scene(const Studio *s) {
  const MtEditorScene *scene = &s->app.scene;
  return scene->count == 2 &&
         node_matches(&scene->nodes[0], "Oyuncu", "assets/red.png", -2.5f) &&
         node_matches(&scene->nodes[1], "Hedef", "assets/green.png", 0) &&
         s->tiles.col[4 * MT_EDITOR_TILE_COLS + 9] == 1;
}

/* Her kareyi sunumdan sonra ölç. Oynatma durumunu test değiştirmez. */
static bool check_frame(const Studio *s, NocodeTest *test, int frame) {
  const MtEditorPreview *preview = &s->app.preview;
  static const int steps[] = {0, 3, 5, 6};
  const int tick =
      test->paced ? (frame - 1) / 4 * 6 + steps[(frame - 1) % 4] : frame;
  if (!s->app.playing || preview->mode != MT_PREVIEW_PLAYING ||
      s->edit->diag_count || preview->runtime.count != 2 ||
      preview->step_count != (uint64_t)tick ||
      preview->elapsed_ns != (uint64_t)tick * STUDIO_TICK_NS)
    return false;
  studio_trace_frame(s);
  const MtVec2 player = preview->runtime.nodes[0].transform.translation;
  const MtVec2 goal = preview->runtime.nodes[1].transform.translation;
  /* 4 birim/sn ile ilk temas 23. adımda, engel 45. adımda.
   * Zamanlayıcı her iki hızda da 48. adımda başlangıca döndürür. */
  const float speed = test->slow ? 1.0f : 4.0f;
  const float expected =
      fminf(0.5f, -2.5f + speed * (float)(tick % 48) / 60.0f);
  const int contacts = !test->slow && tick >= 23;
  if (!isfinite(player.x) || fabsf(player.x - expected) > 0.0001f ||
      player.y != -0.5f || goal.x != 0 || goal.y != -0.5f ||
      s->rule_audio_fires != contacts ||
      s->app.preview_score != 10 * contacts ||
      s->rule_scene_switches != (tick >= 48))
    return false;
  test->max_x = fmaxf(test->max_x, player.x);
  if (frame < test->frame_count)
    return true;
  printf("%s max_x=%.3f final_x=%.3f audio=%d score=%lld restarts=%d\n",
         test->play_only ? "nocode_play" : "nocode_build", (double)test->max_x,
         (double)player.x, s->rule_audio_fires, (long long)s->app.preview_score,
         s->rule_scene_switches);
  return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
}

static bool example_rules(const Studio *s, bool slow) {
  const StudioRule *rules = s->studio_rules;
  if (s->studio_rule_count != 4 || s->app.rule_count != 0)
    return false;
  for (int i = 0; i < 4; ++i)
    if (rules[i].source_id != 1)
      return false;
  return rules[0].trigger == SR_TRIG_INPUT && rules[0].effect == SR_ACT_MOVE &&
         rules[0].speed == (slow ? 1.0f : 4.0f) &&
         rules[1].trigger == SR_TRIG_COLLIDE &&
         rules[1].effect == SR_ACT_PLAY_AUDIO && rules[1].target_id == 2 &&
         SDL_strcmp(rules[1].payload, "assets/tone.wav") == 0 &&
         rules[2].trigger == SR_TRIG_COLLIDE &&
         rules[2].effect == SR_ACT_ADD_SCORE && rules[2].target_id == 2 &&
         rules[3].trigger == SR_TRIG_TIMER &&
         rules[3].effect == SR_ACT_SWITCH_SCENE &&
         rules[3].interval_ms == 800 &&
         SDL_strcmp(rules[3].payload, "restart") == 0;
}

static bool stopped(const Studio *s, bool slow) {
  return !s->app.playing && !studio_dirty(s) && example_scene(s) &&
         example_rules(s, slow);
}

bool studio_check_nocode(Studio *s, int step, char **args, NocodeTest *test) {
  const MtEditorApp *a = &s->app;
  const int frame = step - test->first_frame + 1;
  if (frame > test->frame_count)
    return stopped(s, test->slow);
  if (frame > 0)
    return check_frame(s, test, frame);
  if (frame == 0)
    return s->opened && stopped(s, test->slow) &&
           studio_find(s, "assets/red.png") &&
           studio_find(s, "assets/green.png") &&
           studio_find(s, "assets/tone.wav") &&
           studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);

  switch (step) {
  case 0:
    return s->has_project && a->scene.count == 0 && s->studio_rule_count == 0 &&
           !studio_dirty(s) && drop_file(args[1]) && drop_file(args[2]) &&
           drop_file(args[3]) && (a->grid_snap || studio_test_key(SDLK_G));
  case 1:
    return a->grid_snap && studio_find(s, "assets/tone.wav") &&
           place_image(s, "assets/red.png", -2.5f);
  case 2:
    return edit_node(s, 0, "Oyuncu");
  case 3:
    return node_matches(&a->scene.nodes[0], "Oyuncu", "assets/red.png",
                        -2.5f) &&
           place_image(s, "assets/green.png", 0);
  case 4:
    return edit_node(s, 1, "Hedef");
  case 5:
    return node_matches(&a->scene.nodes[1], "Hedef", "assets/green.png", 0) &&
           studio_test_key(SDLK_3);
  case 6: {
    MtVec2 cell;
    return a->tool == MT_ETOOL_COLLIDER_PAINT &&
           studio_test_world_point(s, (MtVec2){1.5f, -0.5f}, &cell) &&
           studio_test_click_at(cell) && studio_test_key(SDLK_1);
  }
  case 7:
    return a->tool == MT_ETOOL_SELECT && example_scene(s) &&
           studio_test_click(s, SELECT, 0) &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES);
  case 8:
    return a->selected == 0 && s->filter == 6 &&
           studio_test_click(s, RULE_ADD_MOVE, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_AUDIO, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_SCORE, 0) &&
           studio_test_click(s, RULE_ADD_TIMER_SCENE, 0);
  case 9:
    if (s->studio_rule_count != 4 || s->studio_rules[0].speed != 3.0f ||
        s->studio_rules[3].interval_ms != 200)
      return false;
    if (test->slow) {
      if (!studio_test_click(s, RULE_DECREASE, 0) ||
          !studio_test_click(s, RULE_DECREASE, 0))
        return false;
    } else if (!studio_test_click(s, RULE_INCREASE, 0))
      return false;
    for (int i = 0; i < 6; ++i)
      if (!studio_test_click(s, RULE_INCREASE, 3))
        return false;
    return true;
  case 10:
    return example_rules(s, test->slow) && studio_dirty(s) &&
           studio_test_key(SDLK_S);
  default:
    return false;
  }
}

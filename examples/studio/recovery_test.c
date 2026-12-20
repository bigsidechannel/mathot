#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-3f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

bool studio_check_recovery(Studio *s, int step, char **args, int mode) {
  const char *proj = args[0];
  if (mode == 1) {
    if (step == 0) {
      if (!studio_new_project(s, proj, "Kurtarma Projesi"))
        return false;
      MtEditorNode n = {.id = s->app.next_id++,
                        .visible = true,
                        .transform = {.scale = {1.0f, 1.0f}}};
      SDL_strlcpy(n.name, "Oyuncu", sizeof(n.name));
      SDL_strlcpy(n.asset, "sprites/player.png", sizeof(n.asset));
      if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
        return false;
      s->app.selected = 0;
      if (mt_editor_scene_save(&s->app.scene, s->scene_path) != MT_SUCCESS)
        return false;
      s->saved_hash = studio_scene_hash(&s->app.scene);
      s->app.scene.nodes[0].transform.translation = (MtVec2){4.25f, -1.50f};
      return studio_autosave_write(s) && studio_dirty(s);
    }
    if (step == 1) {
      if (!studio_autosave_exists(s->scene_path))
        return false;
      printf("recovery_prep_ok\n");
      fflush(stdout);
      return true;
    }
    return true;
  }

  if (mode == 2) {
    if (step == 0) {
      if (!studio_open_project(s, proj))
        return false;
      if (!s->has_recovery || s->app.scene.count != 1)
        return false;
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 0.0f) || !nearf(p.y, 0.0f))
        return false;
      studio_autosave_discard(s);
      return !s->has_recovery && !studio_autosave_exists(s->scene_path);
    }
    if (step == 1) {
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 0.0f) || !nearf(p.y, 0.0f))
        return false;
      printf("recovery_discard_ok x=%.2f y=%.2f\n", (double)p.x, (double)p.y);
      fflush(stdout);
      return true;
    }
    return true;
  }

  if (mode == 3) {
    if (step == 0) {
      if (!studio_open_project(s, proj))
        return false;
      if (!s->has_recovery || s->app.scene.count != 1)
        return false;
      const MtVec2 p0 = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p0.x, 0.0f) || !nearf(p0.y, 0.0f))
        return false;
      if (!studio_autosave_apply(s) || !studio_dirty(s))
        return false;
      return send_key(SDLK_S);
    }
    if (step == 1) {
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 4.25f) || !nearf(p.y, -1.50f))
        return false;
      if (studio_dirty(s) || studio_autosave_exists(s->scene_path))
        return false;
      printf("recovery_apply_ok x=%.2f y=%.2f\n", (double)p.x, (double)p.y);
      fflush(stdout);
      return true;
    }
    return true;
  }

  if (mode == 4) {
    if (step == 0) {
      if (!studio_open_project(s, proj))
        return false;
      if (SDL_strcmp(s->project.engine_version, "1.28.0") == 0) {
        MtEditorNode extra = {
            .id = s->app.next_id++,
            .visible = true,
            .transform = {.translation = {2.0f, 1.0f}, .scale = {1.0f, 1.0f}}};
        SDL_strlcpy(extra.name, "Tasindi", sizeof(extra.name));
        SDL_strlcpy(extra.asset, "sprites/goal.png", sizeof(extra.asset));
        if (mt_editor_scene_add(&s->app.scene, extra) != MT_SUCCESS)
          return false;
        s->studio_rules[0] = (StudioRule){
            .trigger = SR_TRIG_INPUT,
            .effect = SR_ACT_MOVE,
            .source_id = s->app.scene.nodes[0].id,
            .speed = 3.0f,
        };
        s->studio_rule_count = 1;
        return send_key(SDLK_S);
      }
      return true;
    }
    if (step == 1) {
      printf("migrate_state engine=%s nodes=%zu rules=%d\n",
             s->project.engine_version, s->app.scene.count,
             s->studio_rule_count);
      fflush(stdout);
      return true;
    }
    return true;
  }

  if (mode == 5) {
    if (step == 0)
      return studio_open_project(s, proj);
    if (step == 1) {
      printf("verify_state engine=%s nodes=%zu rules=%d\n",
             s->project.engine_version, s->app.scene.count,
             s->studio_rule_count);
      fflush(stdout);
      return true;
    }
    return true;
  }

  return false;
}

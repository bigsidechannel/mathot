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
      s->edit->saved_hash = studio_edit_hash(s);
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
      if (!s->edit->has_recovery || s->app.scene.count != 1)
        return false;
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      return nearf(p.x, 0.0f) && nearf(p.y, 0.0f);
    }
    if (step == 1) {
      MtVec2 p_apply = {0}, p_disc = {0};
      if (!s->edit->recovery_banner_drawn || !s->non_color_error_drawn)
        return false;
      if (!studio_test_hit(s, RECOVERY_APPLY, 0, &p_apply) ||
          !studio_test_hit(s, RECOVERY_DISCARD, 0, &p_disc))
        return false;
      if (!studio_inside(s->layout.viewport, p_apply) ||
          !studio_inside(s->layout.viewport, p_disc))
        return false;
      return send_key(SDLK_SPACE);
    }
    if (step == 2) {
      if (!s->app.playing || s->edit->recovery_banner_drawn)
        return false;
      return send_key(SDLK_SPACE);
    }
    if (step == 3) {
      if (s->app.playing || !s->edit->recovery_banner_drawn)
        return false;
      return studio_test_click(s, RECOVERY_DISCARD, 0);
    }
    if (step == 4) {
      if (s->edit->has_recovery || studio_autosave_exists(s->scene_path) ||
          studio_dirty(s))
        return false;
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 0.0f) || !nearf(p.y, 0.0f))
        return false;
      printf("recovery_discard_ok x=%.2f y=%.2f ui=1 play_guard=1\n",
             (double)p.x, (double)p.y);
      fflush(stdout);
      return true;
    }
    return true;
  }

  if (mode == 3) {
    if (step == 0) {
      if (!studio_open_project(s, proj))
        return false;
      if (!s->edit->has_recovery || s->app.scene.count != 1)
        return false;
      const MtVec2 p0 = s->app.scene.nodes[0].transform.translation;
      return nearf(p0.x, 0.0f) && nearf(p0.y, 0.0f);
    }
    if (step == 1) {
      if (!s->edit->recovery_banner_drawn)
        return false;
      return studio_test_click(s, RECOVERY_APPLY, 0);
    }
    if (step == 2) {
      if (s->edit->has_recovery || !studio_dirty(s))
        return false;
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 4.25f) || !nearf(p.y, -1.50f))
        return false;
      return send_key(SDLK_Z);
    }
    if (step == 3) {
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 0.0f) || !nearf(p.y, 0.0f))
        return false;
      return send_key(SDLK_Y);
    }
    if (step == 4) {
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 4.25f) || !nearf(p.y, -1.50f))
        return false;
      return send_key(SDLK_S);
    }
    if (step == 5) {
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      if (!nearf(p.x, 4.25f) || !nearf(p.y, -1.50f))
        return false;
      if (studio_dirty(s) || studio_autosave_exists(s->scene_path))
        return false;
      printf("recovery_apply_ok x=%.2f y=%.2f ui=1 undo=1 redo=1\n",
             (double)p.x, (double)p.y);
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
      const MtVec2 p = s->app.scene.count > 0
                           ? s->app.scene.nodes[0].transform.translation
                           : (MtVec2){0.0f, 0.0f};
      printf("verify_state engine=%s nodes=%zu rules=%d x=%.2f y=%.2f\n",
             s->project.engine_version, s->app.scene.count,
             s->studio_rule_count, (double)p.x, (double)p.y);
      fflush(stdout);
      return true;
    }
    return true;
  }

  if (mode == 6) {
    if (step == 0) {
      if (!studio_open_project(s, proj))
        return false;
      if (!s->edit->has_recovery || s->app.scene.count != 1)
        return false;
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      return nearf(p.x, 0.0f) && nearf(p.y, 0.0f);
    }
    if (step == 1) {
      if (!s->edit->recovery_banner_drawn)
        return false;
      char apath[1100];
      SDL_snprintf(apath, sizeof(apath), "%s.autosave", s->scene_path);
      FILE *f = fopen(apath, "wb");
      if (!f)
        return false;
      fputs("BOZUK_AUTOSAVE\n", f);
      fclose(f);
      return studio_test_click(s, RECOVERY_APPLY, 0);
    }
    if (step == 2) {
      if (s->edit->has_recovery || studio_dirty(s) || s->app.scene.count != 1)
        return false;
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      return nearf(p.x, 0.0f) && nearf(p.y, 0.0f);
    }
    if (step == 3) {
      const MtVec2 p = s->app.scene.nodes[0].transform.translation;
      printf("recovery_corrupt_ok preserved=1 x=%.2f y=%.2f\n", (double)p.x,
             (double)p.y);
      fflush(stdout);
      return true;
    }
    return true;
  }

  return false;
}

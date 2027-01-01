#include "studio.h"
#include <math.h>
#include <stdio.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

/* args: [0]=full_proj [1]=legacy_proj [2]=bad_ver_proj */
bool studio_check_persist(Studio *s, int step, char **args, bool reload) {
  MtEditorApp *a = &s->app;
  if (!reload) {
    if (step == 0) {
      /* Eski (yan dosyasız) nesne projesini veri kaybetmeden aç. */
      if (!studio_open_project(s, args[1]) || a->scene.count != 1 ||
          SDL_strcmp(a->scene.nodes[0].name, "EskiNesne") != 0)
        return false;
      const Media *legacy = studio_find(s, "assets/legacy.wav");
      char legacy_path[1280];
      SDL_snprintf(legacy_path, sizeof legacy_path, "%s/assets/legacy.wav",
                   args[1]);
      if (SDL_GetPathInfo(legacy_path, NULL) &&
          (!legacy || legacy->broken ||
           studio_asset_reg_find_path(&s->asset_registry, "assets/legacy.wav") <
               0))
        return false;
      const int before = s->asset_registry.count;
      if (studio_open_project(s, args[2]) ||
          s->asset_registry.count != before ||
          SDL_strcmp(s->project.name, "EskiProje") != 0)
        return false;
      /* Yeni tam proje oluştur: nesneler + karo + çarpışma + kurallar. */
      if (!studio_new_project(s, args[0], "Tam Proje") ||
          s->asset_registry.count != 0 || studio_find(s, "assets/legacy.wav"))
        return false;
      MtEditorNode n1 = {
          .id = 1,
          .visible = true,
          .transform = {.scale = {1.2f, 1.2f}, .translation = {-2.0f, -0.5f}}};
      SDL_strlcpy(n1.name, "Oyuncu", sizeof(n1.name));
      SDL_strlcpy(n1.asset, "sprites/player.png", sizeof(n1.asset));
      MtEditorNode n2 = {
          .id = 2,
          .visible = true,
          .transform = {.scale = {1.0f, 1.0f}, .translation = {0.0f, -0.5f}}};
      SDL_strlcpy(n2.name, "Hedef", sizeof(n2.name));
      SDL_strlcpy(n2.asset, "sprites/goal.png", sizeof(n2.asset));
      if (mt_editor_scene_add(&a->scene, n1) != MT_SUCCESS ||
          mt_editor_scene_add(&a->scene, n2) != MT_SUCCESS)
        return false;
      a->next_id = 3;
      a->selected = 0;
      s->tiles.bg[4 * MT_EDITOR_TILE_COLS + 6] = 1;
      s->tiles.col[4 * MT_EDITOR_TILE_COLS + 9] = 1; /* x=[1,2] duvar */
      studio_tiles_sync(s);
      s->studio_rule_count = 0;
      s->studio_rules[s->studio_rule_count++] =
          (StudioRule){.trigger = SR_TRIG_INPUT,
                       .effect = SR_ACT_MOVE,
                       .source_id = 1,
                       .speed = 4.0f};
      s->studio_rules[s->studio_rule_count++] =
          (StudioRule){.trigger = SR_TRIG_COLLIDE,
                       .effect = SR_ACT_ADD_SCORE,
                       .source_id = 1,
                       .target_id = 2};
      return push_key(SDLK_S);
    }
    if (step == 1)
      return s->opened && push_key(SDLK_SPACE);
    if (step == 2) {
      if (!a->playing)
        return false;
      mt_editor_preview_pause(&a->preview);
      for (int k = 0; k < 40; ++k) {
        studio_sim_step(a, UINT64_C(16666667), 0, 0);
        studio_step_rules(s, UINT64_C(16666667), 1, 0);
      }
      printf("persist_save x=%.4f score=%lld\n",
             (double)a->preview.runtime.nodes[0].transform.translation.x,
             (long long)a->preview_score);
      return a->preview_score == 10 && push_key(SDLK_SPACE);
    }
    if (step == 3)
      return !a->playing;
    return step == 4;
  }

  /* Yeni süreç: tam projeyi aç, desteklenmeyen sürümü reddet, kayıt hatasında
   * mevcut projeyi koru, oynatma sonucunu doğrula. */
  if (step == 0) {
    if (!studio_open_project(s, args[0]))
      return false;
    if (a->scene.count != 2 || !s->tiles.bg[4 * MT_EDITOR_TILE_COLS + 6] ||
        !s->tiles.col[4 * MT_EDITOR_TILE_COLS + 9] || s->studio_rule_count != 2)
      return false;
    /* Desteklenmeyen sürüm (mathot-rules-v99) reddedilmeli, açık proje
     * korunmalı. */
    if (studio_open_project(s, args[2]))
      return false;
    if (SDL_strcmp(s->project.name, "Tam Proje") != 0 || a->scene.count != 2 ||
        s->studio_rule_count != 2)
      return false;
    return push_key(SDLK_SPACE);
  }
  if (step == 1) {
    if (!a->playing)
      return false;
    mt_editor_preview_pause(&a->preview);
    for (int k = 0; k < 40; ++k) {
      studio_sim_step(a, UINT64_C(16666667), 0, 0);
      studio_step_rules(s, UINT64_C(16666667), 1, 0);
    }
    printf("persist_reload x=%.4f score=%lld\n",
           (double)a->preview.runtime.nodes[0].transform.translation.x,
           (long long)a->preview_score);
    return a->preview_score == 10 && push_key(SDLK_SPACE);
  }
  if (step == 2) {
    /* Kayıt hatasında yarım proje bırakma (salt okunur scenes/). */
    char scenes_dir[1280];
    SDL_snprintf(scenes_dir, sizeof(scenes_dir), "%s/scenes", args[0]);
#ifndef _WIN32
    if (chmod(scenes_dir, 0555) != 0)
      return false;
#endif
    return push_key(SDLK_N) && push_key(SDLK_S);
  }
  if (step == 3) {
    char scenes_dir[1280];
    SDL_snprintf(scenes_dir, sizeof(scenes_dir), "%s/scenes", args[0]);
#ifndef _WIN32
    (void)chmod(scenes_dir, 0755);
#endif
    return studio_dirty(s) && SDL_strstr(a->status, "Failed to save") != NULL;
  }
  return false;
}

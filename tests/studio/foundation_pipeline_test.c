#include "editor_internal.h"
#include "outliner.h"
#include "foundation_cleanup.h"
#include <mathot/editor_rules.h>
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
       loaded[3].effect == SR_ACT_SWITCH_SCENE &&
       loaded[3].condition.kind == MT_RULE_COND_VAR &&
       loaded[3].condition.op == MT_RULE_CMP_GE &&
       loaded[3].condition.int_value == 1 &&
       SDL_strcmp(loaded[3].condition.var_name, "keys") == 0 &&
       SDL_strcmp(loaded[3].payload, "restart") == 0;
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

static bool setup_rules_d122_studio(Studio *s) {
  if (!studio_edit_init(s))
    return false;
  s->app.scene.nodes = calloc(2, sizeof *s->app.scene.nodes);
  s->app.preview.runtime.nodes =
      calloc(2, sizeof *s->app.preview.runtime.nodes);
  if (!s->app.scene.nodes || !s->app.preview.runtime.nodes)
    return false;
  s->app.scene.count = s->app.scene.capacity = 2;
  s->app.preview.runtime.count = s->app.preview.runtime.capacity = 2;
  const MtVec2 pos[2] = {{0.0f, 0.0f}, {0.5f, 0.0f}};
  for (int i = 0; i < 2; ++i) {
    s->app.scene.nodes[i].id = (uint64_t)(i + 1);
    s->app.scene.nodes[i].transform.translation = pos[i];
    s->app.scene.nodes[i].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.scene.nodes[i].visible = true;
    s->app.preview.runtime.nodes[i] = s->app.scene.nodes[i];
  }
  s->app.playing = true;
  return true;
}

static void free_rules_d122_studio(Studio *s) {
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

static bool write_rules_header_d122(const char *path, const char *magic) {
  char head[64] = {0};
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  const size_t n = fread(head, 1, sizeof head - 1, fp);
  (void)fclose(fp);
  const size_t want = SDL_strlen(magic);
  return n >= want && SDL_strncmp(head, magic, want) == 0;
}

static bool write_rules_doc_d122(const char *path, const char *version,
                                 const char *body) {
  char text[512];
  const int n = SDL_snprintf(
      text, sizeof text, "mathot-rules-%s\nchecksum=%016llx\n%s", version,
      (unsigned long long)mt_rules_checksum(body, SDL_strlen(body)), body);
  if (n < 0 || (size_t)n >= sizeof text)
    return false;
  return write_text_tmp_d62(path, text);
}

static bool check_rules_v2_script_bridge_d122(void) {
  const char *sc = "mathot_d122_tmp.mtscene";
  const char *rf = "mathot_d122_tmp.mtscene.rules";
  const char *mt2 = "mathot_d122_tmp.mt2";
  const char *v1sc = "mathot_d122_v1_tmp.mtscene";
  const char *v1rf = "mathot_d122_v1_tmp.mtscene.rules";
  const char *badsc = "mathot_d122_bad_tmp.mtscene";
  const char *badrf = "mathot_d122_bad_tmp.mtscene.rules";
  remove(rf);
  remove(mt2);
  remove(v1rf);
  remove(badrf);

  bool ok = write_text_tmp_d62(
      mt2, "fn on_hit(bonus: int, mult_two: bool, cur_score: int) -> int {\n"
           "  let add: int = bonus;\n"
           "  if (mult_two) {\n"
           "    add = add * 2;\n"
           "  }\n"
           "  rule_add_score(add);\n"
           "  return cur_score + add;\n"
           "}\n");

  Studio *s = calloc(1, sizeof *s);
  if (!s) {
    remove(mt2);
    return false;
  }
  ok = ok && setup_rules_d122_studio(s);

  s->studio_rule_count = 1;
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_CALL_SCRIPT,
                                    .source_id = 1,
                                    .target_id = 2};
  SDL_strlcpy(s->studio_rules[0].payload,
              "mathot_d122_tmp.mt2#on_hit(15, true, $score)",
              sizeof s->studio_rules[0].payload);
  ok = ok && studio_rules_save(s->studio_rules, s->studio_rule_count, sc);
  ok = ok && write_rules_header_d122(rf, "mathot-rules-v2\nchecksum=");

  StudioRule loaded[STUDIO_RULES_MAX] = {0};
  int lc = 0;
  ok = ok && studio_rules_load(loaded, STUDIO_RULES_MAX, sc, &lc) == 1 &&
       lc == 1 && loaded[0].effect == SR_ACT_CALL_SCRIPT &&
       SDL_strcmp(loaded[0].payload,
                  "mathot_d122_tmp.mt2#on_hit(15, true, $score)") == 0;

  s->app.preview_score = 5;
  studio_step_rules(s, STUDIO_TICK_NS, 0, 0);
  ok = ok && s->rule_script_calls == 1U && s->rule_script_errors == 0U &&
       s->app.preview_score == 35 && s->rule_script_last_result == 35;

  MtRuleEntry mix[10] = {0};
  mix[0] = (MtRuleEntry){.trigger = MT_RULE_TRIG_INPUT,
                         .effect = MT_RULE_ACT_MOVE,
                         .source_id = 1,
                         .speed = 3.0f};
  mix[1] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_ADD_SCORE,
                         .source_id = 1,
                         .target_id = 2};
  mix[2] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_COLLECT,
                         .source_id = 1,
                         .target_id = 2};
  mix[3] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_PLAY_AUDIO,
                         .source_id = 1,
                         .target_id = 2};
  SDL_strlcpy(mix[3].payload, "assets/tone2.wav", sizeof mix[3].payload);
  mix[4] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_SET_VAR,
                         .source_id = 1,
                         .target_id = 2};
  SDL_strlcpy(mix[4].payload, "keys+=1", sizeof mix[4].payload);
  mix[5] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_IF_VAR_SCENE,
                         .source_id = 1,
                         .target_id = 2};
  SDL_strlcpy(mix[5].payload, "keys>=1:restart", sizeof mix[5].payload);
  mix[6] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_FSM_TRIGGER,
                         .source_id = 1,
                         .target_id = 2};
  SDL_strlcpy(mix[6].payload, "GotKey", sizeof mix[6].payload);
  mix[7] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_CALL_SCRIPT,
                         .source_id = 1,
                         .target_id = 2};
  SDL_strlcpy(mix[7].payload, "mathot_d122_tmp.mt2#on_hit(15, true, $score)",
              sizeof mix[7].payload);
  mix[8] = (MtRuleEntry){.trigger = MT_RULE_TRIG_TIMER,
                         .effect = MT_RULE_ACT_SWITCH_SCENE,
                         .interval_ms = 500U};
  SDL_strlcpy(mix[8].payload, "restart", sizeof mix[8].payload);
  mix[9] = (MtRuleEntry){.trigger = MT_RULE_TRIG_TIMER,
                         .effect = MT_RULE_ACT_ADD_SCORE,
                         .interval_ms = 250U};

  char *code = calloc(32768U, 1U);
  MtVm2Program *prog = calloc(1U, sizeof *prog);
  ok = ok && code && prog;
  if (ok) {
    size_t code_len = 0U;
    ok = mt_rules_export_script2(mix, 10U, &s->app.scene,
                                 (MtRuleTextOut){.buf = code,
                                                 .cap = 32768U,
                                                 .out_len = &code_len}) ==
             MT_SUCCESS &&
         code_len > 0U;
  }
  if (ok) {
    MtVm2HostBinding hosts[MT_RULES_BRIDGE_HOST_COUNT];
    const size_t hn =
        mt_rules_bridge_host_specs(hosts, MT_RULES_BRIDGE_HOST_COUNT);
    MtScript2Error err = {0};
    ok = hn == (size_t)MT_RULES_BRIDGE_HOST_COUNT &&
         mt_script2_compile(code, hosts, hn, prog, &err) == MT_SUCCESS;
  }
  free(code);
  free(prog);

  StudioRule v1[1] = {{.trigger = SR_TRIG_COLLIDE,
                       .effect = SR_ACT_ADD_SCORE,
                       .source_id = 1,
                       .target_id = 2}};
  ok = ok && studio_rules_save(v1, 1, v1sc);
  ok = ok && write_rules_header_d122(v1rf, "mathot-rules-v1\nchecksum=");
  remove(v1rf);

  StudioRule junk[STUDIO_RULES_MAX];
  int jc = 0;
  ok = ok &&
       write_rules_doc_d122(badrf, "v1", "rule|1|8|1|2|0.0000|0|a.mt2#f()\n");
  ok = ok && studio_rules_load(junk, STUDIO_RULES_MAX, badsc, &jc) == -1;
  remove(badrf);
  ok = ok && write_rules_doc_d122(badrf, "v2",
                                  "rule|1|8|1|2|0.0000|0|../evil.mt2#f()\n");
  ok = ok && studio_rules_load(junk, STUDIO_RULES_MAX, badsc, &jc) == -1;
  remove(badrf);

  free_rules_d122_studio(s);
  remove(rf);
  remove(mt2);
  if (ok)
    puts("STUDIO_RULES_V2_D122_OK calls=1 score=35 exported_compiled=1");
  return ok;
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

bool studio_foundation_test_pipeline(void) {
  return check_ui_i18n_remap_d33() && check_rules_vars_fsm_breakpoints_d41() &&
         check_rules_v2_script_bridge_d122() && check_script_vm_ai_d42() &&
         check_asset_deps_repair_d51() && check_profiler_logjump_replay_d52() &&
         check_large_scene_scalability_d53() &&
         check_legacy_compat_matrix_d62();
}

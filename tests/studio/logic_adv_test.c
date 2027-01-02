#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool la_write_text(const char *path, const char *body) {
  return SDL_SaveFile(path, body, SDL_strlen(body));
}

static bool la_add_node(Studio *s, uint64_t id, const char *name,
                        const char *asset, MtVec2 pos) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = {1.0f, 1.0f}}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool la_load_project_module(Studio *s) {
  char mod_path[1150];
#ifdef _WIN32
  const char *mod_name = "game_module.dll";
#else
  const char *mod_name = "game_module.so";
#endif
  if (SDL_snprintf(mod_path, sizeof mod_path, "%s/scripts/%s", s->project_dir,
                   mod_name) >= (int)sizeof mod_path) {
    return false;
  }
  studio_sdk2d_bind_host(s);
  return studio_hot_module_load_so(&s->hot_module, mod_path, &s->sdk2d_host);
}

static bool la_capture_png(Studio *s, const char *path) {
  const MtRect vp = {0.0f, 0.0f, 640.0f, 480.0f};
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  MtImage img = {0};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, &s->app.preview.runtime, vp))
      return false;
    if (mt_renderer_capture(s->renderer, clear, &img) != MT_SUCCESS) {
      mt_image_free(&img);
      return false;
    }
    if (img.rgba && img.width > 0U && img.height > 0U)
      break;
    mt_image_free(&img);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  if (!img.rgba || img.width == 0U || img.height == 0U) {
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

static bool la_capture_img(Studio *s, MtImage *out) {
  const MtRect vp = {0.0f, 0.0f, 640.0f, 480.0f};
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, &s->app.preview.runtime, vp))
      return false;
    if (mt_renderer_capture(s->renderer, clear, out) != MT_SUCCESS) {
      mt_image_free(out);
      return false;
    }
    if (out->rgba && out->width > 0U && out->height > 0U)
      return true;
    mt_image_free(out);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  return false;
}

static uint64_t la_images_diff(const MtImage *a, const MtImage *b) {
  if (!a || !b || !a->rgba || !b->rgba || a->width != b->width ||
      a->height != b->height) {
    return UINT64_MAX;
  }
  const size_t bytes = (size_t)a->width * a->height * 4U;
  uint64_t diffs = 0ULL;
  for (size_t i = 0; i < bytes; ++i) {
    if (a->rgba[i] != b->rgba[i])
      ++diffs;
  }
  return diffs;
}

static void la_stop_play(Studio *s) {
  if (s->app.playing) {
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }
  studio_replay_stop(&s->replay);
}

static bool la_run_replay(Studio *s, const char *replay_path, int ticks) {
  if (!studio_replay_load_file(&s->replay, replay_path))
    return false;
  studio_replay_start_playback(&s->replay);
  for (int t = 0; t < ticks; ++t) {
    studio_input_map_begin_frame(&s->input_map);
    int rdx = 0;
    int rdy = 0;
    uint32_t ract = 0U;
    (void)studio_replay_step_frame(&s->replay, STUDIO_TICK_NS, &rdx, &rdy,
                                   &ract);
    studio_replay_apply_to_input(&s->input_map, rdx, rdy, ract);
    if (!studio_project_advance(s, STUDIO_TICK_NS, rdx, rdy))
      return false;
  }
  return true;
}

static bool la_build(Studio *s, char **args) {
  const char *proj_dir = args[0];
  const char *red_png = args[1];
  const char *green_png = args[2];
  const char *out_prefix = args[3];

  if (!studio_new_project(s, proj_dir, "OyunMantigi"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->tiles = (TileSnap){0};
  studio_fsm_clear(&s->fsm_bank);
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_clear(&s->game_ui);
  studio_audio_mixer_clear(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);

  studio_import(s, red_png);
  studio_import(s, green_png);

  if (!la_add_node(s, 10U, "Hero", "assets/hero.png", (MtVec2){-3.0f, 0.0f}) ||
      !la_add_node(s, 11U, "CoinA", "assets/coin.png", (MtVec2){-1.0f, 0.0f}) ||
      !la_add_node(s, 12U, "CoinB", "assets/coin.png", (MtVec2){0.5f, 0.0f})) {
    fprintf(stderr, "logic_adv build: failed to add nodes\n");
    return false;
  }

  s->studio_rule_count = 6;
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                    .effect = SR_ACT_MOVE,
                                    .source_id = 10U,
                                    .speed = 4.0f};
  s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_ADD_SCORE,
                                    .source_id = 10U,
                                    .target_id = 11U};
  s->studio_rules[2] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_COLLECT,
                                    .source_id = 10U,
                                    .target_id = 11U};
  s->studio_rules[3] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_SET_VAR,
                                    .source_id = 10U,
                                    .target_id = 11U};
  SDL_strlcpy(s->studio_rules[3].payload, "keys+=1",
              sizeof s->studio_rules[3].payload);
  s->studio_rules[4] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_ADD_SCORE,
                                    .source_id = 10U,
                                    .target_id = 12U};
  s->studio_rules[5] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_COLLECT,
                                    .source_id = 10U,
                                    .target_id = 12U};

  if (studio_fsm_get_or_add(&s->fsm_bank, 10U, "Idle") < 0 ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Idle", "collide",
                                 "Armed") ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Armed", "boost",
                                 "Boosted") ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Idle", "boost",
                                 "Boosted")) {
    fprintf(stderr, "logic_adv build: failed to setup FSM\n");
    return false;
  }

  static const char *const kModuleSrc =
      "#include \"mathot_sdk2d.h\"\n"
      "#include <string.h>\n"
      "typedef struct { int boosts; int ticks; } ModState;\n"
      "static ModState g_mod;\n"
      "static bool mod_init(void *ctx) {\n"
      "  (void)ctx; g_mod = (ModState){0}; return true;\n"
      "}\n"
      "static void mod_step(void *ctx, float dt) {\n"
      "  (void)dt;\n"
      "  MtSdk2D *sdk = (MtSdk2D *)ctx;\n"
      "  if (!sdk || sdk->abi_version != MT_SDK2D_ABI_V1) return;\n"
      "  g_mod.ticks++;\n"
      "  if (sdk->input_pressed && sdk->input_pressed(sdk, \"Jump\")) {\n"
      "    g_mod.boosts++;\n"
      "    if (sdk->score_add) sdk->score_add(sdk, 5);\n"
      "    if (sdk->node_get_pos && sdk->node_set_pos) {\n"
      "      MtSdkVec2 p = sdk->node_get_pos(sdk, 10U);\n"
      "      p.y += 0.25f;\n"
      "      (void)sdk->node_set_pos(sdk, 10U, p);\n"
      "    }\n"
      "    if (sdk->fsm_trigger) (void)sdk->fsm_trigger(sdk, 10U, \"boost\");\n"
      "  }\n"
      "  if (sdk->input_held && sdk->input_held(sdk, \"Interact\")) {\n"
      "    if (sdk->score_add) sdk->score_add(sdk, 1);\n"
      "  }\n"
      "}\n"
      "static size_t mod_save(void *ctx, void *buf, size_t cap) {\n"
      "  (void)ctx;\n"
      "  if (!buf || cap < sizeof(g_mod)) return 0;\n"
      "  memcpy(buf, &g_mod, sizeof(g_mod)); return sizeof(g_mod);\n"
      "}\n"
      "static bool mod_restore(void *ctx, const void *buf, size_t len) {\n"
      "  (void)ctx;\n"
      "  if (!buf || len != sizeof(g_mod)) return false;\n"
      "  memcpy(&g_mod, buf, sizeof(g_mod)); return true;\n"
      "}\n"
      "static const MtHotModuleApi kApi = {\n"
      "    MT_SDK2D_ABI_V1, mod_init, mod_step, mod_save, mod_restore};\n"
      "#ifdef _WIN32\n"
      "__declspec(dllexport)\n"
      "#endif\n"
      "const MtHotModuleApi *mathot_hot_module_api(void) { return &kApi; }\n";

  char script_path[1150];
  if (!studio_c23_init_project_script(s) ||
      SDL_snprintf(script_path, sizeof script_path, "%s/scripts/game_module.c",
                   proj_dir) >= (int)sizeof script_path ||
      !la_write_text(script_path, kModuleSrc) ||
      !studio_c23_build_and_reload_project(s)) {
    fprintf(stderr, "logic_adv build: C23 module build failed (%s)\n",
            s->app.status);
    return false;
  }

  if (!editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "logic_adv build: save failed\n");
    return false;
  }

  const MtRect saved_vp = s->layout.viewport;
  s->layout.viewport = (MtRect){0.0f, 0.0f, 640.0f, 480.0f};
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->sky = true;

  /* 11.10: Kontrol noktasi (tick 24) uzerinden v1, v2, v99 ve bozuk v2 uret. */
  if (!studio_runtime_start_play(s)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  for (int t = 0; t < 24; ++t) {
    studio_input_map_begin_frame(&s->input_map);
    if (!studio_project_advance(s, STUDIO_TICK_NS, 1, 0)) {
      la_stop_play(s);
      s->layout.viewport = saved_vp;
      return false;
    }
  }
  const MtEditorNode *h_chk = &s->app.preview.runtime.nodes[0];
  const MtEditorNode *c1_chk = &s->app.preview.runtime.nodes[1];
  const MtEditorNode *c2_chk = &s->app.preview.runtime.nodes[2];
  const char *fsm_chk = studio_fsm_state(&s->fsm_bank, 10U);
  if (s->app.preview_score != 10 || studio_var_get(s, "keys") != 1 ||
      c1_chk->visible || !c2_chk->visible || !fsm_chk ||
      SDL_strcmp(fsm_chk, "Armed") != 0) {
    fprintf(stderr,
            "logic_adv build: bad checkpoint score=%lld keys=%lld c1=%d c2=%d "
            "fsm=%s\n",
            (long long)s->app.preview_score,
            (long long)studio_var_get(s, "keys"), c1_chk->visible ? 1 : 0,
            c2_chk->visible ? 1 : 0, fsm_chk ? fsm_chk : "null");
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    return false;
  }

  StudioSaveSlot slot_v2 = {0};
  StudioSaveSlot slot_v1 = {0};
  studio_save_slot_init(&slot_v1);
  char f_v1[1152], f_v2[1152], f_v99[1152], f_bad[1152], f_cont[1152],
      f_c23[1152], f_rec_state[1152], f_rec_png[1152];
  if (SDL_snprintf(f_v1, sizeof f_v1, "%s_save_v1.mtsave", out_prefix) >=
          (int)sizeof f_v1 ||
      SDL_snprintf(f_v2, sizeof f_v2, "%s_save_v2.mtsave", out_prefix) >=
          (int)sizeof f_v2 ||
      SDL_snprintf(f_v99, sizeof f_v99, "%s_save_v99.mtsave", out_prefix) >=
          (int)sizeof f_v99 ||
      SDL_snprintf(f_bad, sizeof f_bad, "%s_save_badchk.mtsave", out_prefix) >=
          (int)sizeof f_bad ||
      SDL_snprintf(f_cont, sizeof f_cont, "%s_cont.mtrply", out_prefix) >=
          (int)sizeof f_cont ||
      SDL_snprintf(f_c23, sizeof f_c23, "%s_c23.mtrply", out_prefix) >=
          (int)sizeof f_c23 ||
      SDL_snprintf(f_rec_state, sizeof f_rec_state, "%s_ed_rec.state",
                   out_prefix) >= (int)sizeof f_rec_state ||
      SDL_snprintf(f_rec_png, sizeof f_rec_png, "%s_ed_rec.png", out_prefix) >=
          (int)sizeof f_rec_png) {
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    return false;
  }

  char n10_buf[64], n12_buf[64];
  SDL_snprintf(n10_buf, sizeof n10_buf, "%.6f %.6f 1",
               (double)h_chk->transform.translation.x,
               (double)h_chk->transform.translation.y);
  SDL_snprintf(n12_buf, sizeof n12_buf, "%.6f %.6f 1",
               (double)c2_chk->transform.translation.x,
               (double)c2_chk->transform.translation.y);
  SDL_strlcpy(slot_v1.scene_name, s->scene_path, sizeof slot_v1.scene_name);
  slot_v1.player_pos = c2_chk->transform.translation;
  const bool save_ok =
      studio_save_slot_capture(s, &slot_v2) &&
      studio_save_slot_write_versioned(&slot_v2, STUDIO_SAVE_VERSION_V2,
                                       f_v2) &&
      studio_save_slot_set(&slot_v1, "points", "10") &&
      studio_save_slot_set(&slot_v1, "collected", "11") &&
      studio_save_slot_set(&slot_v1, "rv_keys", "1") &&
      studio_save_slot_set(&slot_v1, "fsm_10", "Armed") &&
      studio_save_slot_set(&slot_v1, "n_10", n10_buf) &&
      studio_save_slot_set(&slot_v1, "n_12", n12_buf) &&
      studio_save_slot_write_versioned(&slot_v1, STUDIO_SAVE_VERSION_V1,
                                       f_v1) &&
      la_write_text(f_v99, "mathot-save-v99\nscene=x\npos=0.0 0.0\n") &&
      la_write_text(f_bad, "mathot-save-v2\nchecksum=0000000000000000\n"
                           "scene=x\npos=0.0 0.0\n");
  la_stop_play(s);
  if (!save_ok) {
    fprintf(stderr, "logic_adv build: save fixture write failed\n");
    s->layout.viewport = saved_vp;
    return false;
  }

  /* 11.10 devam tekrar kaydi (30 kare). */
  studio_replay_start_record(&s->replay, 101ULL);
  for (int t = 0; t < 30; ++t) {
    const int dx = t < 22 ? 1 : 0;
    const uint32_t act = (t == 5 || t == 6) ? STUDIO_REPLAY_ACT_JUMP : 0U;
    if (!studio_replay_record_frame(&s->replay, STUDIO_TICK_NS, dx, 0, act)) {
      s->layout.viewport = saved_vp;
      return false;
    }
  }
  studio_replay_stop(&s->replay);
  if (!studio_replay_save_file(&s->replay, f_cont)) {
    s->layout.viewport = saved_vp;
    return false;
  }

  /* 11.11: C23 modulu ile 45 kare canli kosu ve kayit. */
  if (!studio_runtime_start_play(s)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  studio_replay_start_record(&s->replay, 20261230ULL);
  for (int t = 0; t < 45; ++t) {
    const int dx = t < 40 ? 1 : -1;
    uint32_t act = 0U;
    if (t == 20 || t == 21)
      act |= STUDIO_REPLAY_ACT_JUMP;
    if (t >= 22 && t <= 25)
      act |= STUDIO_REPLAY_ACT_INTERACT;
    studio_input_map_begin_frame(&s->input_map);
    studio_replay_apply_to_input(&s->input_map, dx, 0, act);
    if (!studio_replay_record_frame(&s->replay, STUDIO_TICK_NS, dx, 0, act) ||
        !studio_project_advance(s, STUDIO_TICK_NS, dx, 0)) {
      la_stop_play(s);
      s->layout.viewport = saved_vp;
      return false;
    }
  }
  const uint64_t rec_hash = studio_runtime_state_hash(s);
  const uint64_t rlog_hash = mt_replay_hash(&s->replay.log);
  const int64_t rec_score = s->app.preview_score;
  const int64_t rec_keys = studio_var_get(s, "keys");
  const float rec_y = s->app.preview.runtime.nodes[0].transform.translation.y;
  const char *rec_fsm = studio_fsm_state(&s->fsm_bank, 10U);
  studio_replay_stop(&s->replay);
  const bool rec_ok = rec_score == 29 && rec_keys == 1 && rec_y > 0.2f &&
                      rec_fsm && SDL_strcmp(rec_fsm, "Boosted") == 0 &&
                      studio_replay_save_file(&s->replay, f_c23) &&
                      studio_write_runtime_state(s, 45, f_rec_state) &&
                      la_capture_png(s, f_rec_png);
  la_stop_play(s);
  studio_hot_module_unload(&s->hot_module);
  s->layout.viewport = saved_vp;
  if (!rec_ok) {
    fprintf(stderr,
            "logic_adv build: rec fail score=%lld keys=%lld y=%.3f fsm=%s\n",
            (long long)rec_score, (long long)rec_keys, (double)rec_y,
            rec_fsm ? rec_fsm : "null");
    return false;
  }
  printf("LOGIC_ADV_BUILD_OK score=%lld keys=%lld fsm=%s rhash=%016llx "
         "shash=%016llx events=%zu\n",
         (long long)rec_score, (long long)rec_keys, rec_fsm,
         (unsigned long long)rlog_hash, (unsigned long long)rec_hash,
         s->replay.log.count);
  fflush(stdout);

  /* D15.8: Build second project with 18 persistent vars (4 types, 3 scopes)
   * + 4 non-persistent vars + C23 module + mid-run save + 4 negative saves. */
  char pv_proj[1152], pv_rply[1152], pv_cont[1152], pv_mid[1152],
      pv_live_st[1152], pv_bad_miss[1152], pv_bad_type[1152], pv_bad_cap[1152],
      pv_bad_trunc[1152];
  if (SDL_snprintf(pv_proj, sizeof pv_proj, "%s_pvars_proj", out_prefix) >=
          (int)sizeof pv_proj ||
      SDL_snprintf(pv_rply, sizeof pv_rply, "%s_pvars.mtrply", out_prefix) >=
          (int)sizeof pv_rply ||
      SDL_snprintf(pv_cont, sizeof pv_cont, "%s_pvars_cont.mtrply",
                   out_prefix) >= (int)sizeof pv_cont ||
      SDL_snprintf(pv_mid, sizeof pv_mid, "%s_pvars_mid.mtsave", out_prefix) >=
          (int)sizeof pv_mid ||
      SDL_snprintf(pv_live_st, sizeof pv_live_st, "%s_pvars_ed_live.state",
                   out_prefix) >= (int)sizeof pv_live_st ||
      SDL_snprintf(pv_bad_miss, sizeof pv_bad_miss, "%s_pvars_bad_miss.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_miss ||
      SDL_snprintf(pv_bad_type, sizeof pv_bad_type, "%s_pvars_bad_type.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_type ||
      SDL_snprintf(pv_bad_cap, sizeof pv_bad_cap, "%s_pvars_bad_cap.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_cap ||
      SDL_snprintf(pv_bad_trunc, sizeof pv_bad_trunc,
                   "%s_pvars_bad_trunc.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_trunc) {
    return false;
  }

  if (!studio_new_project(s, pv_proj, "PersistVarsD158"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->tiles = (TileSnap){0};
  studio_fsm_clear(&s->fsm_bank);
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_clear(&s->game_ui);
  studio_audio_mixer_clear(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);
  mt_var_store_init(&s->var_store);
  studio_import(s, red_png);
  studio_import(s, green_png);
  if (!la_add_node(s, 10U, "Hero", "assets/hero.png", (MtVec2){-2.0f, 0.0f}) ||
      !la_add_node(s, 20U, "Beacon", "assets/coin.png", (MtVec2){2.0f, 0.0f}) ||
      studio_fsm_get_or_add(&s->fsm_bank, 10U, "Idle") < 0 ||
      !studio_fsm_add_transition(&s->fsm_bank, 10U, "Idle", "boost",
                                 "Charged")) {
    return false;
  }
  s->studio_rule_count = 1;
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                    .effect = SR_ACT_MOVE,
                                    .source_id = 10U,
                                    .speed = 3.0f};

  for (size_t i = 0U; i < 18U; ++i) {
    char vname[32];
    if (i == 1U)
      SDL_strlcpy(vname, "score", sizeof vname);
    else
      SDL_snprintf(vname, sizeof vname, "pv_%02zu", i);
    MtVarSpec sp = {.name = vname, .persistent = true};
    if ((i % 3U) == 0U) {
      sp.scope = MT_VAR_SCOPE_PROJECT;
      sp.owner_node_id = 0U;
    } else if ((i % 3U) == 1U) {
      sp.scope = MT_VAR_SCOPE_SCENE;
      sp.owner_node_id = 0U;
    } else {
      sp.scope = MT_VAR_SCOPE_NODE;
      sp.owner_node_id = (i & 1U) == 0U ? 10U : 20U;
    }
    if ((i % 4U) == 0U) {
      sp.type = MT_VAR_BOOL;
      sp.initial_value = mt_var_value_bool(false);
    } else if ((i % 4U) == 1U) {
      sp.type = MT_VAR_INT64;
      sp.initial_value = mt_var_value_int64((int64_t)i);
    } else if ((i % 4U) == 2U) {
      sp.type = MT_VAR_FLOAT;
      sp.initial_value = mt_var_value_float(0.25f);
    } else {
      MtVarValue sv;
      if (mt_var_value_string("start", &sv) != MT_SUCCESS)
        return false;
      sp.type = MT_VAR_STRING;
      sp.initial_value = sv;
    }
    if (mt_var_define(&s->var_store, &sp, NULL) != MT_SUCCESS)
      return false;
  }
  {
    MtVarValue np_sv;
    if (mt_var_value_string("ephemeral", &np_sv) != MT_SUCCESS ||
        mt_var_define(&s->var_store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .name = "np_flag",
                                   .type = MT_VAR_BOOL,
                                   .initial_value = mt_var_value_bool(false),
                                   .persistent = false},
                      NULL) != MT_SUCCESS ||
        mt_var_define(&s->var_store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .name = "np_cnt",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(3),
                                   .persistent = false},
                      NULL) != MT_SUCCESS ||
        mt_var_define(&s->var_store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_NODE,
                                   .owner_node_id = 10U,
                                   .name = "np_rate",
                                   .type = MT_VAR_FLOAT,
                                   .initial_value = mt_var_value_float(1.5f),
                                   .persistent = false},
                      NULL) != MT_SUCCESS ||
        mt_var_define(&s->var_store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .name = "np_tag",
                                   .type = MT_VAR_STRING,
                                   .initial_value = np_sv,
                                   .persistent = false},
                      NULL) != MT_SUCCESS)
      return false;
  }

  static const char *const kPvModSrc =
      "#include \"mathot_sdk2d.h\"\n"
      "#include <stdio.h>\n"
      "static int g_step_cnt;\n"
      "static bool pv_init(void *ctx) { (void)ctx; g_step_cnt = 0; return "
      "true; }\n"
      "static void pv_step(void *ctx, float dt) {\n"
      "  (void)dt;\n"
      "  MtSdk2D *sdk = (MtSdk2D *)ctx;\n"
      "  if (!sdk || !sdk->var_find) return;\n"
      "  g_step_cnt++;\n"
      "  const bool jmp = sdk->input_pressed && sdk->input_pressed(sdk, "
      "\"Jump\");\n"
      "  const bool act = sdk->input_held && sdk->input_held(sdk, "
      "\"Interact\");\n"
      "  if (jmp && sdk->fsm_trigger) (void)sdk->fsm_trigger(sdk, 10U, "
      "\"boost\");\n"
      "  for (int i = 0; i < 18; ++i) {\n"
      "    char nm[32];\n"
      "    if (i == 1) snprintf(nm, sizeof nm, \"score\");\n"
      "    else snprintf(nm, sizeof nm, \"pv_%02d\", i);\n"
      "    const uint64_t id = sdk->var_find(sdk, nm);\n"
      "    if (id == 0ULL) continue;\n"
      "    if ((i % 4) == 0) {\n"
      "      if (jmp || act) (void)sdk->var_set_bool(sdk, id, ((i + "
      "g_step_cnt) & 1) != 0);\n"
      "    } else if ((i % 4) == 1) {\n"
      "      int64_t cur = 0;\n"
      "      if (sdk->var_get_i64 && sdk->var_get_i64(sdk, id, &cur)) {\n"
      "        const int64_t delta = (act ? 3 : 1) + (jmp ? 5 : 0);\n"
      "        (void)sdk->var_set_i64(sdk, id, cur + delta);\n"
      "      }\n"
      "    } else if ((i % 4) == 2) {\n"
      "      float cur = 0.0f;\n"
      "      if (sdk->var_get_f32 && sdk->var_get_f32(sdk, id, &cur))\n"
      "        (void)sdk->var_set_f32(sdk, id, cur + (act ? 0.5f : 0.125f));\n"
      "    } else {\n"
      "      char sv[64];\n"
      "      snprintf(sv, sizeof sv, \"st_%d_%d|%s\", i, g_step_cnt, act ? "
      "\"A\" : \"B\");\n"
      "      (void)sdk->var_set_str(sdk, id, sv);\n"
      "    }\n"
      "  }\n"
      "  (void)sdk->var_set_bool(sdk, sdk->var_find(sdk, \"np_flag\"), "
      "true);\n"
      "  (void)sdk->var_set_i64(sdk, sdk->var_find(sdk, \"np_cnt\"), 777);\n"
      "  (void)sdk->var_set_f32(sdk, sdk->var_find(sdk, \"np_rate\"), 9.25f);\n"
      "  (void)sdk->var_set_str(sdk, sdk->var_find(sdk, \"np_tag\"), "
      "\"dirty\");\n"
      "}\n"
      "static const MtHotModuleApi kApi = {\n"
      "    MT_SDK2D_ABI_V2, pv_init, pv_step, NULL, NULL, NULL};\n"
      "#ifdef _WIN32\n__declspec(dllexport)\n#endif\n"
      "const MtHotModuleApi *mathot_hot_module_api(void) { return &kApi; }\n";

  if (!studio_c23_init_project_script(s) ||
      SDL_snprintf(script_path, sizeof script_path, "%s/scripts/game_module.c",
                   pv_proj) >= (int)sizeof script_path ||
      !la_write_text(script_path, kPvModSrc) ||
      !studio_c23_build_and_reload_project(s) || !editor_save_current(s) ||
      studio_dirty(s)) {
    fprintf(stderr, "logic_adv build: pvars project save/build failed\n");
    return false;
  }

  s->layout.viewport = (MtRect){0.0f, 0.0f, 640.0f, 480.0f};
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  if (!studio_runtime_start_play(s)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  studio_replay_start_record(&s->replay, 20270102ULL);
  StudioSaveSlot mid_slot = {0};
  studio_save_slot_init(&mid_slot);
  bool pv_ok = true;
  for (int t = 0; pv_ok && t < 36; ++t) {
    const int dx = t < 24 ? 1 : -1;
    uint32_t act = 0U;
    if (t == 8 || t == 22)
      act |= STUDIO_REPLAY_ACT_JUMP;
    if (t >= 10 && t <= 16)
      act |= STUDIO_REPLAY_ACT_INTERACT;
    studio_input_map_begin_frame(&s->input_map);
    studio_replay_apply_to_input(&s->input_map, dx, 0, act);
    pv_ok =
        studio_replay_record_frame(&s->replay, STUDIO_TICK_NS, dx, 0, act) &&
        studio_project_advance(s, STUDIO_TICK_NS, dx, 0);
    if (pv_ok && t == 17) {
      studio_vars_sync_score(s);
      pv_ok = studio_save_slot_capture(s, &mid_slot) &&
              mid_slot.has_persistent_vars &&
              mid_slot.persistent_vars.count == 18U &&
              studio_save_slot_write_versioned(&mid_slot,
                                               STUDIO_SAVE_VERSION_V2, pv_mid);
    }
  }
  studio_replay_stop(&s->replay);
  pv_ok = pv_ok && studio_replay_save_file(&s->replay, pv_rply) &&
          studio_write_runtime_state(s, 36, pv_live_st);
  la_stop_play(s);
  studio_hot_module_unload(&s->hot_module);
  s->layout.viewport = saved_vp;

  /* Continuation replay (18 frames). */
  studio_replay_start_record(&s->replay, 20270103ULL);
  for (int t = 0; pv_ok && t < 18; ++t) {
    const int dx = t < 6 ? 1 : -1;
    const uint32_t act = (t == 4) ? STUDIO_REPLAY_ACT_JUMP : 0U;
    pv_ok = studio_replay_record_frame(&s->replay, STUDIO_TICK_NS, dx, 0, act);
  }
  studio_replay_stop(&s->replay);
  pv_ok = pv_ok && studio_replay_save_file(&s->replay, pv_cont);

  /* Write 4 negative saves: missing ID, type mismatch, cap overflow, truncated.
   */
  if (pv_ok) {
    StudioSaveSlot bad_m = mid_slot;
    bad_m.persistent_vars.items[bad_m.persistent_vars.count] =
        bad_m.persistent_vars.items[0];
    bad_m.persistent_vars.items[bad_m.persistent_vars.count].id = 999U;
    bad_m.persistent_vars.count++;
    StudioSaveSlot bad_t = mid_slot;
    bad_t.persistent_vars.items[1].type = MT_VAR_FLOAT;
    bad_t.persistent_vars.items[1].value = mt_var_value_float(4.5f);
    size_t mid_len = 0U;
    void *mid_raw = SDL_LoadFile(pv_mid, &mid_len);
    static const char *const kCapBody = "scene=main\npos=0 0\npvars=65\n";
    uint64_t cap_sum = 14695981039346656037ULL;
    for (size_t bi = 0U; kCapBody[bi] != '\0'; ++bi) {
      cap_sum ^= (uint64_t)(unsigned char)kCapBody[bi];
      cap_sum *= 1099511628211ULL;
    }
    char cap_doc[256];
    SDL_snprintf(cap_doc, sizeof cap_doc,
                 "mathot-save-v2\nchecksum=%016llx\n%s",
                 (unsigned long long)cap_sum, kCapBody);
    pv_ok = mid_raw != NULL && mid_len > 64U &&
            studio_save_slot_write_versioned(&bad_m, STUDIO_SAVE_VERSION_V2,
                                             pv_bad_miss) &&
            studio_save_slot_write_versioned(&bad_t, STUDIO_SAVE_VERSION_V2,
                                             pv_bad_type) &&
            la_write_text(pv_bad_cap, cap_doc) &&
            SDL_SaveFile(pv_bad_trunc, mid_raw, mid_len / 2U);
    SDL_free(mid_raw);
  }
  return pv_ok;
}

static bool la_reopen(Studio *s, char **args) {
  const char *proj_dir = args[0];
  const char *out_prefix = args[1];
  (void)proj_dir;

  if (!la_load_project_module(s)) {
    fprintf(stderr, "logic_adv reopen: failed to load C23 module\n");
    return false;
  }

  char f_v1[1152], f_v2[1152], f_v2_re[1152], f_v99[1152], f_bad[1152],
      f_cont[1152], f_c23[1152], f_ed_v1[1152], f_ed_v2[1152], f_ed_rep[1152];
  if (SDL_snprintf(f_v1, sizeof f_v1, "%s_save_v1.mtsave", out_prefix) >=
          (int)sizeof f_v1 ||
      SDL_snprintf(f_v2, sizeof f_v2, "%s_save_v2.mtsave", out_prefix) >=
          (int)sizeof f_v2 ||
      SDL_snprintf(f_v2_re, sizeof f_v2_re, "%s_save_v2_re.mtsave",
                   out_prefix) >= (int)sizeof f_v2_re ||
      SDL_snprintf(f_v99, sizeof f_v99, "%s_save_v99.mtsave", out_prefix) >=
          (int)sizeof f_v99 ||
      SDL_snprintf(f_bad, sizeof f_bad, "%s_save_badchk.mtsave", out_prefix) >=
          (int)sizeof f_bad ||
      SDL_snprintf(f_cont, sizeof f_cont, "%s_cont.mtrply", out_prefix) >=
          (int)sizeof f_cont ||
      SDL_snprintf(f_c23, sizeof f_c23, "%s_c23.mtrply", out_prefix) >=
          (int)sizeof f_c23 ||
      SDL_snprintf(f_ed_v1, sizeof f_ed_v1, "%s_ed_v1.state", out_prefix) >=
          (int)sizeof f_ed_v1 ||
      SDL_snprintf(f_ed_v2, sizeof f_ed_v2, "%s_ed_v2.state", out_prefix) >=
          (int)sizeof f_ed_v2 ||
      SDL_snprintf(f_ed_rep, sizeof f_ed_rep, "%s_ed_replay.state",
                   out_prefix) >= (int)sizeof f_ed_rep) {
    studio_hot_module_unload(&s->hot_module);
    return false;
  }

  /* Negatif kayit surum denetimleri. */
  StudioSaveSlot tmp_slot = {0};
  studio_save_slot_init(&tmp_slot);
  if (studio_save_slot_read_migrated(&tmp_slot, f_v99,
                                     STUDIO_SAVE_VERSION_V2) != -1 ||
      studio_save_slot_read_migrated(&tmp_slot, f_bad,
                                     STUDIO_SAVE_VERSION_V2) != -1 ||
      studio_save_slot_read_migrated(&tmp_slot, f_v2, STUDIO_SAVE_VERSION_V1) !=
          -1 ||
      studio_save_slot_read_migrated(&tmp_slot, f_v1, STUDIO_SAVE_VERSION_V1) !=
          1) {
    fprintf(stderr, "logic_adv reopen: save version guard failed\n");
    studio_hot_module_unload(&s->hot_module);
    return false;
  }

  const MtRect saved_vp = s->layout.viewport;
  s->layout.viewport = (MtRect){0.0f, 0.0f, 640.0f, 480.0f};
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->sky = true;

  /* 11.10 Run A: v1 -> v2 goc. */
  StudioSaveSlot sl_v1 = {0};
  studio_save_slot_init(&sl_v1);
  if (studio_save_slot_read_migrated(&sl_v1, f_v1, STUDIO_SAVE_VERSION_V2) !=
          1 ||
      sl_v1.source_version != STUDIO_SAVE_VERSION_V1 ||
      sl_v1.version != STUDIO_SAVE_VERSION_V2 ||
      !studio_save_slot_write_versioned(&sl_v1, STUDIO_SAVE_VERSION_V2,
                                        f_v2_re)) {
    fprintf(stderr, "logic_adv reopen: v1->v2 migration failed\n");
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  StudioSaveSlot sl_v2_re = {0};
  studio_save_slot_init(&sl_v2_re);
  if (studio_save_slot_read_migrated(&sl_v2_re, f_v2_re,
                                     STUDIO_SAVE_VERSION_V2) != 1 ||
      sl_v2_re.source_version != STUDIO_SAVE_VERSION_V2) {
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }

  MtImage img_v1 = {0};
  MtImage img_v2 = {0};
  if (!studio_runtime_start_play(s) || !studio_save_slot_apply(s, &sl_v1) ||
      !la_run_replay(s, f_cont, 30) ||
      !studio_write_runtime_state(s, 30, f_ed_v1) ||
      !la_capture_img(s, &img_v1)) {
    mt_image_free(&img_v1);
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  const uint64_t hash_v1 = studio_runtime_state_hash(s);
  const int64_t score_v1 = s->app.preview_score;
  la_stop_play(s);

  /* 11.10 Run B: dogrudan v2. */
  StudioSaveSlot sl_v2 = {0};
  studio_save_slot_init(&sl_v2);
  if (studio_save_slot_read_migrated(&sl_v2, f_v2, STUDIO_SAVE_VERSION_V2) !=
          1 ||
      sl_v2.source_version != STUDIO_SAVE_VERSION_V2 ||
      sl_v2.version != STUDIO_SAVE_VERSION_V2 ||
      !studio_runtime_start_play(s) || !studio_save_slot_apply(s, &sl_v2) ||
      !la_run_replay(s, f_cont, 30) ||
      !studio_write_runtime_state(s, 30, f_ed_v2) ||
      !la_capture_img(s, &img_v2)) {
    mt_image_free(&img_v1);
    mt_image_free(&img_v2);
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  const uint64_t hash_v2 = studio_runtime_state_hash(s);
  const int64_t score_v2 = s->app.preview_score;
  const uint64_t px_diff = la_images_diff(&img_v1, &img_v2);
  mt_image_free(&img_v1);
  mt_image_free(&img_v2);
  la_stop_play(s);
  if (hash_v1 != hash_v2 || score_v1 != score_v2 || px_diff != 0ULL) {
    fprintf(stderr,
            "logic_adv reopen: v1/v2 mismatch h1=%016llx h2=%016llx "
            "s1=%lld s2=%lld px_diff=%llu\n",
            (unsigned long long)hash_v1, (unsigned long long)hash_v2,
            (long long)score_v1, (long long)score_v2,
            (unsigned long long)px_diff);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  printf("LOGIC_ADV_SAVE_VER_OK v1_src=1 v2_src=2 score=%lld hash=%016llx "
         "px_diff=0 bad_rejected=3\n",
         (long long)score_v1, (unsigned long long)hash_v1);

  /* 11.11: C23 modulu ile 45 kare tekrar oynatma. */
  if (!studio_runtime_start_play(s) || !la_run_replay(s, f_c23, 45) ||
      !studio_write_runtime_state(s, 45, f_ed_rep)) {
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  const uint64_t rep_hash = studio_runtime_state_hash(s);
  const int64_t rep_score = s->app.preview_score;
  const int64_t rep_keys = studio_var_get(s, "keys");
  const char *rep_fsm = studio_fsm_state(&s->fsm_bank, 10U);
  la_stop_play(s);
  s->layout.viewport = saved_vp;
  studio_hot_module_unload(&s->hot_module);
  if (rep_score != 29 || rep_keys != 1 || !rep_fsm ||
      SDL_strcmp(rep_fsm, "Boosted") != 0) {
    fprintf(stderr,
            "logic_adv reopen: replay mismatch score=%lld keys=%lld fsm=%s\n",
            (long long)rep_score, (long long)rep_keys,
            rep_fsm ? rep_fsm : "null");
    return false;
  }
  printf("LOGIC_ADV_REPLAY_OK score=%lld keys=%lld fsm=%s hash=%016llx\n",
         (long long)rep_score, (long long)rep_keys, rep_fsm,
         (unsigned long long)rep_hash);
  fflush(stdout);

  /* D15.8: Reopen pvars_proj, verify .vars load, live_debug replay parity,
   * mid-save continuation with non-persistent reset, and 4 negative saves. */
  char pv_proj[1152], pv_rply[1152], pv_cont[1152], pv_mid[1152],
      pv_rep_st[1152], pv_cont_st[1152], pv_bad_miss[1152], pv_bad_type[1152],
      pv_bad_cap[1152], pv_bad_trunc[1152];
  if (SDL_snprintf(pv_proj, sizeof pv_proj, "%s_pvars_proj", out_prefix) >=
          (int)sizeof pv_proj ||
      SDL_snprintf(pv_rply, sizeof pv_rply, "%s_pvars.mtrply", out_prefix) >=
          (int)sizeof pv_rply ||
      SDL_snprintf(pv_cont, sizeof pv_cont, "%s_pvars_cont.mtrply",
                   out_prefix) >= (int)sizeof pv_cont ||
      SDL_snprintf(pv_mid, sizeof pv_mid, "%s_pvars_mid.mtsave", out_prefix) >=
          (int)sizeof pv_mid ||
      SDL_snprintf(pv_rep_st, sizeof pv_rep_st, "%s_pvars_ed_replay.state",
                   out_prefix) >= (int)sizeof pv_rep_st ||
      SDL_snprintf(pv_cont_st, sizeof pv_cont_st, "%s_pvars_ed_cont.state",
                   out_prefix) >= (int)sizeof pv_cont_st ||
      SDL_snprintf(pv_bad_miss, sizeof pv_bad_miss, "%s_pvars_bad_miss.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_miss ||
      SDL_snprintf(pv_bad_type, sizeof pv_bad_type, "%s_pvars_bad_type.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_type ||
      SDL_snprintf(pv_bad_cap, sizeof pv_bad_cap, "%s_pvars_bad_cap.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_cap ||
      SDL_snprintf(pv_bad_trunc, sizeof pv_bad_trunc,
                   "%s_pvars_bad_trunc.mtsave",
                   out_prefix) >= (int)sizeof pv_bad_trunc) {
    return false;
  }
  if (!studio_open_project(s, pv_proj) || s->var_store.count != 22U ||
      mt_var_count_persistent(&s->var_store) != 18U ||
      !la_load_project_module(s)) {
    fprintf(stderr, "logic_adv reopen: pvars project open/module failed\n");
    return false;
  }
  s->layout.viewport = (MtRect){0.0f, 0.0f, 640.0f, 480.0f};
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};

  /* 1. Full 36-frame replay via live_debug.c MtReplayLog. */
  if (!studio_runtime_start_play(s) || !la_run_replay(s, pv_rply, 36) ||
      !studio_write_runtime_state(s, 36, pv_rep_st)) {
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  const uint64_t pv_rep_hash = studio_runtime_state_hash(s);
  la_stop_play(s);

  /* 2. Mid-run save apply (after dirtying non-persistent vars) + 18-frame
   *    continuation replay + 4 negative save rejections. */
  StudioSaveSlot mid_sl = {0};
  studio_save_slot_init(&mid_sl);
  if (studio_save_slot_read_migrated(&mid_sl, pv_mid, STUDIO_SAVE_VERSION_V2) !=
          1 ||
      !mid_sl.has_persistent_vars || mid_sl.persistent_vars.count != 18U ||
      mt_var_reset_all(&s->var_store, MT_VAR_RESET_ALL, NULL) != MT_SUCCESS ||
      !studio_runtime_start_play(s)) {
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  /* Dirty non-persistent vars before apply and assert clean reset on apply. */
  const MtVarEntry *np_cnt = mt_var_find(
      &s->var_store,
      (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
      "np_cnt");
  if (!np_cnt ||
      mt_var_set(&s->var_store, np_cnt->id, mt_var_value_int64(999)) !=
          MT_SUCCESS ||
      !studio_save_slot_apply(s, &mid_sl) ||
      mt_var_get(&s->var_store, np_cnt->id)->current_value.as_int64 != 3) {
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  const uint64_t mid_hash_guard = studio_runtime_state_hash(s);
  StudioSaveSlot neg_sl = {0};
  studio_save_slot_init(&neg_sl);
  const bool neg_ok =
      studio_save_slot_read_migrated(&neg_sl, pv_bad_miss,
                                     STUDIO_SAVE_VERSION_V2) == 1 &&
      !studio_save_slot_apply(s, &neg_sl) &&
      studio_runtime_state_hash(s) == mid_hash_guard &&
      studio_save_slot_read_migrated(&neg_sl, pv_bad_type,
                                     STUDIO_SAVE_VERSION_V2) == 1 &&
      !studio_save_slot_apply(s, &neg_sl) &&
      studio_runtime_state_hash(s) == mid_hash_guard &&
      studio_save_slot_read_migrated(&neg_sl, pv_bad_cap,
                                     STUDIO_SAVE_VERSION_V2) == -1 &&
      studio_save_slot_read_migrated(&neg_sl, pv_bad_trunc,
                                     STUDIO_SAVE_VERSION_V2) == -1;
  if (!neg_ok || !la_run_replay(s, pv_cont, 18) ||
      !studio_write_runtime_state(s, 18, pv_cont_st)) {
    la_stop_play(s);
    s->layout.viewport = saved_vp;
    studio_hot_module_unload(&s->hot_module);
    return false;
  }
  const uint64_t pv_cont_hash = studio_runtime_state_hash(s);
  la_stop_play(s);
  s->layout.viewport = saved_vp;
  studio_hot_module_unload(&s->hot_module);
  printf("LOGIC_ADV_PVARS_D158_OK pvars=18 hash=%016llx cont_hash=%016llx "
         "bad_rejected=4\n",
         (unsigned long long)pv_rep_hash, (unsigned long long)pv_cont_hash);
  fflush(stdout);
  return true;
}

bool studio_check_logic_adv(Studio *s, bool reopen, char **args) {
  if (!s || !args || !args[0] || !args[1])
    return false;
  if (!reopen) {
    if (!args[2] || !args[3])
      return false;
    const bool ok = la_build(s, args);
    studio_replay_free(&s->replay);
    return ok;
  }
  const bool ok = la_reopen(s, args);
  studio_replay_free(&s->replay);
  return ok;
}

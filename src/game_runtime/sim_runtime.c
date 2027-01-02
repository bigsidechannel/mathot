#include "sim_internal.h"

static bool studio_needs_score_var(const Studio *s) {
  if (!s)
    return false;
  if (s->app.preview_score != 0 || s->score_var_id != 0U)
    return true;
  for (int i = 0; i < s->game_ui.count; ++i) {
    if (SDL_strcmp(s->game_ui.items[i].action, "bind:score") == 0)
      return true;
  }
  for (size_t i = 0U; i < s->game_ui.bindings.count; ++i) {
    const MtHudBinding *b = &s->game_ui.bindings.items[i];
    if (SDL_strcmp(b->var_name, "score") == 0)
      return true;
  }
  if (s->app.scene.count == 0U && s->app.preview.runtime.count == 0U)
    return false;
  if (s->fx.hud_h != MT_ALIGN_START || s->fx.hud_v != MT_ALIGN_START)
    return true;
  for (size_t i = 0U; i < s->app.rule_count; ++i) {
    if (s->app.rules[i].effect == MT_EFFECT_ADD_SCORE)
      return true;
  }
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    if (r->effect == SR_ACT_ADD_SCORE)
      return true;
    if (r->effect == SR_ACT_SET_VAR &&
        SDL_strncmp(r->payload, "score", 5) == 0 &&
        (r->payload[5] == '=' || r->payload[5] == '+' || r->payload[5] == '-'))
      return true;
  }
  return false;
}

void studio_vars_sync_score(Studio *s) {
  if (!s)
    return;
  if (s->var_store.next_id == 0U)
    mt_var_store_init(&s->var_store);
  const MtVarEntry *entry =
      s->score_var_id != 0U ? mt_var_get(&s->var_store, s->score_var_id) : NULL;
  if (!entry) {
    entry = mt_var_find(
        &s->var_store,
        (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
        "score");
    if (!entry)
      entry = mt_var_find(
          &s->var_store,
          (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
          "score");
    if (entry)
      s->score_var_id = entry->id;
  }
  if (!entry) {
    if (!studio_needs_score_var(s))
      return;
    uint64_t new_id = 0U;
    if (mt_var_define(&s->var_store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_INT64,
                                   .name = "score",
                                   .initial_value = mt_var_value_int64(
                                       s->app.preview_score)},
                      &new_id) != MT_SUCCESS)
      return;
    s->score_var_id = new_id;
    s->last_synced_score = s->app.preview_score;
    return;
  }
  if (entry->type != MT_VAR_INT64)
    return;
  if (s->app.preview_score != s->last_synced_score) {
    (void)mt_var_set(&s->var_store, entry->id,
                     mt_var_value_int64(s->app.preview_score));
    s->last_synced_score = s->app.preview_score;
  } else if (entry->current_value.as_int64 != s->last_synced_score) {
    s->app.preview_score = entry->current_value.as_int64;
    s->last_synced_score = entry->current_value.as_int64;
  }
}

void studio_sync_hud_bindings(Studio *s) {
  if (!s)
    return;
  studio_vars_sync_score(s);
  if (s->game_ui.count <= 0)
    return;
  (void)studio_game_ui_eval_bindings(&s->game_ui, &s->var_store);
}

bool studio_project_step(Studio *s, uint64_t step_ns, int dx, int dy) {
  if (!studio_sim_step(&s->app, step_ns, dx, dy))
    return false;
  studio_anim_runtime_step(s, step_ns);
  studio_timeline_runtime_step(s, step_ns);
  studio_physics_runtime_step(s, step_ns);
  studio_step_rules(s, step_ns, dx, dy);
  studio_step_engine_systems(s, step_ns);
  /* Evaluate HUD bindings AFTER rules, Script 2.0, C23 module, and VM writes
   * so every mutation is visible on the very same frame (0-frame lag). */
  studio_sync_hud_bindings(s);
  return true;
}

bool studio_vars_write_fp(const MtVarStore *store, FILE *fp) {
  if (!store || !fp)
    return false;
  char *buf = SDL_malloc(32768U);
  if (!buf)
    return false;
  size_t len = 0U;
  const bool ok =
      mt_var_store_format_text(store, buf, 32768U, &len) == MT_SUCCESS &&
      (len == 0U || fwrite(buf, 1U, len, fp) == len);
  SDL_free(buf);
  return ok;
}

bool studio_vars_save(const MtVarStore *store, const char *scene_path) {
  if (!store || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.vars", scene_path) >= (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_vars_write_fp(store, fp);
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, dst)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

int studio_vars_load(MtVarStore *store, const char *scene_path) {
  if (!store || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.vars", scene_path) >= (int)sizeof src)
    return -1;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(src, &info))
    return 0;
  if (info.type != SDL_PATHTYPE_FILE || info.size == 0 || info.size > 65536)
    return -1;
  size_t raw_len = 0U;
  char *raw = SDL_LoadFile(src, &raw_len);
  if (!raw || raw_len == 0U) {
    SDL_free(raw);
    return -1;
  }
  MtVarStore parsed;
  mt_var_store_init(&parsed);
  const MtResult res = mt_var_store_parse_text(raw, raw_len, &parsed, NULL);
  SDL_free(raw);
  if (res != MT_SUCCESS)
    return -1;
  *store = parsed;
  return 1;
}

uint64_t studio_runtime_state_hash(const Studio *s) {
  if (!s)
    return studio_replay_state_hash(NULL);
  const StudioRuntimeDigestInput in = {
      .scene = s->app.playing ? &s->app.preview.runtime : &s->app.scene,
      .vars = &s->var_store,
      .fsm = &s->fsm_bank,
      .score = s->app.preview_score};
  return studio_replay_state_hash(&in);
}

bool studio_write_runtime_state(const Studio *s, int frames, const char *path) {
  if (!s || !path || !path[0])
    return false;
  FILE *fp = fopen(path, "w");
  if (!fp)
    return false;
  bool ok = fprintf(fp, "frames %d\nscore %lld\nrules_audio %d\n", frames,
                    (long long)s->app.preview_score, s->rule_audio_fires) >= 0;
  const MtEditorScene *sc = &s->app.preview.runtime;
  for (size_t i = 0; ok && i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    ok = fprintf(fp, "node %llu %.4f %.4f %.4f %.4f %.4f %d\n",
                 (unsigned long long)n->id, (double)n->transform.translation.x,
                 (double)n->transform.translation.y,
                 (double)n->transform.scale.x, (double)n->transform.scale.y,
                 (double)n->transform.radians, n->visible ? 1 : 0) >= 0;
  }
  for (int i = 0; ok && i < s->physics_runtime_count; ++i) {
    const StudioPhysicsRuntime *rt = &s->physics_runtime[i];
    ok = fprintf(fp, "phys %llu %d %d %.4f %.4f\n",
                 (unsigned long long)rt->node_id, rt->grounded ? 1 : 0,
                 rt->hit_last_step ? 1 : 0, (double)rt->velocity.x,
                 (double)rt->velocity.y) >= 0;
  }
  if (ok && (s->rule_script_calls > 0U || s->rule_script_errors > 0U)) {
    ok = fprintf(fp, "script_rules calls=%u last=%lld errs=%u\n",
                 s->rule_script_calls, (long long)s->rule_script_last_result,
                 s->rule_script_errors) >= 0;
  }
  if (ok &&
      (s->anim_events_fired_total > 0U || s->cam_shake_start_frame > 0U ||
       s->particle_burst_start_frame > 0U ||
       s->particle_bank.active_count > 0 || s->camera2d.shake_trauma > 0.0f)) {
    ok =
        fprintf(fp,
                "anim_fx fired=%u ev_frame=%u cam_frame=%u pt_frame=%u "
                "particles=%d shake=%.4f shake_off=%.4f %.4f\n",
                s->anim_events_fired_total, s->anim_event_first_frame,
                s->cam_shake_start_frame, s->particle_burst_start_frame,
                s->particle_bank.active_count, (double)s->camera2d.shake_trauma,
                (double)s->camera2d.shake_offset.x,
                (double)s->camera2d.shake_offset.y) >= 0;
  }
  if (ok && (s->audio_mixer.cues_triggered > 0U ||
             s->audio_mixer.cue_count > 0 || s->rule_scene_switches > 0)) {
    ok =
        fprintf(fp,
                "audio_rt cues=%u stream=%d switched=%d last_l=%.4f "
                "last_r=%.4f bus_sfx=%.4f bus_mus=%.4f\n",
                s->audio_mixer.cues_triggered, s->sound != NULL ? 1 : 0,
                s->rule_scene_switches, (double)s->audio_mixer.last_stereo.left,
                (double)s->audio_mixer.last_stereo.right,
                (double)s->audio_mixer.bus_activity[STUDIO_BUS_SFX],
                (double)s->audio_mixer.bus_activity[STUDIO_BUS_MUSIC]) >= 0;
  }
  if (ok &&
      (s->game_ui.count > 0 || !studio_input_map_is_default(&s->input_map))) {
    ok =
        fprintf(fp,
                "input_ui_rt input_hash=%016llx ui_count=%d focused=%u "
                "ui_acts=%u last_act=%s ui_overflow=%d locale=%s scale=%.2f\n",
                (unsigned long long)studio_input_map_hash(
                    &s->input_map, 14695981039346656037ULL),
                s->game_ui.count, s->game_ui.focused_id, s->game_ui_activations,
                s->game_ui_last_action[0] ? s->game_ui_last_action : "-",
                s->game_ui_overflow_count,
                s->game_ui.i18n.active_locale[0] ? s->game_ui.i18n.active_locale
                                                 : "en",
                (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale
                                                      : 1.0f)) >= 0;
  }
  if (ok && (s->fsm_bank.count > 0 || s->rule_vars.count > 0 ||
             s->hot_module.loaded)) {
    ok = fprintf(fp, "logic_rt hot=%d fsm=%d vars=%d",
                 s->hot_module.loaded ? 1 : 0, s->fsm_bank.count,
                 s->rule_vars.count) >= 0;
    for (int i = 0; ok && i < s->fsm_bank.count; ++i) {
      ok = fprintf(fp, " f%u=%s", s->fsm_bank.items[i].node_id,
                   s->fsm_bank.items[i].current_state) >= 0;
    }
    for (int i = 0; ok && i < s->rule_vars.count; ++i) {
      ok = fprintf(fp, " v:%s=%lld", s->rule_vars.items[i].name,
                   (long long)s->rule_vars.items[i].value) >= 0;
    }
    if (ok)
      ok = fprintf(fp, "\n") >= 0;
  }
  if (ok && s->var_store.next_id != 0U) {
    MtVarPersistSnapshot psnap;
    mt_var_persist_init(&psnap);
    if (mt_var_persist_capture(&s->var_store, &psnap) == MT_SUCCESS &&
        psnap.count > 0U) {
      ok = fprintf(fp, "pvars count=%zu hash=%016llx\n", psnap.count,
                   (unsigned long long)mt_var_persist_hash(&psnap)) >= 0;
      for (size_t pi = 0U; ok && pi < psnap.count; ++pi) {
        char rec_buf[448];
        size_t rec_len = 0U;
        if (mt_var_persist_format_record(&psnap.items[pi], rec_buf,
                                         sizeof rec_buf,
                                         &rec_len) != MT_SUCCESS) {
          ok = false;
          break;
        }
        ok = fprintf(fp, "pvar %s\n", rec_buf) >= 0;
      }
    }
  }
  if (ok && s->asset_registry.count > 0) {
    int order[LIB_MAX];
    int mcount = 0;
    for (int i = 0; i < s->asset_registry.count && mcount < LIB_MAX; ++i) {
      const StudioAssetRecord *r = &s->asset_registry.items[i];
      if (!r->missing && r->kind == STUDIO_ASSET_IMAGE &&
          r->import_meta.has_explicit)
        order[mcount++] = i;
    }
    if (mcount > 0) {
      for (int i = 0; i < mcount; ++i) {
        for (int j = i + 1; j < mcount; ++j) {
          if (SDL_strcmp(s->asset_registry.items[order[i]].rel_path,
                         s->asset_registry.items[order[j]].rel_path) > 0) {
            const int tmp = order[i];
            order[i] = order[j];
            order[j] = tmp;
          }
        }
      }
      ok = fprintf(fp, "asset_meta count=%d hash=%016llx\n", mcount,
                   (unsigned long long)studio_asset_reg_import_meta_hash(
                       &s->asset_registry)) >= 0;
      for (int k = 0; ok && k < mcount; ++k) {
        const StudioAssetRecord *r = &s->asset_registry.items[order[k]];
        const char *pn = mt_asset_profile_name(r->import_meta.profile);
        const char *cn = mt_asset_color_space_name(r->import_meta.color_space);
        const char *an = mt_asset_alpha_mode_name(r->import_meta.alpha_mode);
        const char *mn = mt_asset_mip_mode_name(r->import_meta.mip_mode);
        ok = pn && cn && an && mn &&
             fprintf(fp, "ameta %s %s %s %s %s\n", r->rel_path, pn, cn, an,
                     mn) >= 0;
      }
    }
  }
  if (ok) {
    ok = fprintf(fp, "state_hash %016llx\n",
                 (unsigned long long)studio_runtime_state_hash(s)) >= 0;
  }
  if (ok && (ferror(fp) || fflush(fp) != 0))
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  return ok;
}

bool studio_project_advance(Studio *s, uint64_t elapsed_ns, int dx, int dy) {
  if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PLAYING)
    return true;
  if (s->live_debugger.paused &&
      !studio_debug_should_advance(&s->live_debugger))
    return true;
  /* Duraklayan pencerenin biriktirdiği süreyi tek karede tüketme. */
  const uint64_t limit = STUDIO_MAX_TICKS * STUDIO_TICK_NS;
  s->tick_remainder_ns += elapsed_ns < limit ? elapsed_ns : limit;
  while (s->tick_remainder_ns >= STUDIO_TICK_NS) {
    s->tick_remainder_ns -= STUDIO_TICK_NS;
    if (!studio_project_step(s, STUDIO_TICK_NS, dx, dy))
      return false;
  }
  return true;
}

uint64_t studio_test_frame_duration(int frame) {
  /* Dört sunumda 0, 3, 2 ve 1 adım. Kesirli süre kaybolmamalı. */
  static const uint64_t durations[] = {STUDIO_TICK_NS / 2,
                                       STUDIO_TICK_NS * 3 - STUDIO_TICK_NS / 2,
                                       STUDIO_TICK_NS * 2, STUDIO_TICK_NS};
  return frame >= 0 ? durations[frame % 4] : 0;
}

void studio_trace_frame(const Studio *s) {
  const MtEditorPreview *preview = &s->app.preview;
  if (!preview->runtime.count)
    return;
  const MtVec2 pos = preview->runtime.nodes[0].transform.translation;
  printf("project_frame=%llu ns=%llu x=%.6f y=%.6f audio=%d score=%lld "
         "restarts=%d\n",
         (unsigned long long)preview->step_count,
         (unsigned long long)preview->elapsed_ns, (double)pos.x, (double)pos.y,
         s->rule_audio_fires, (long long)s->app.preview_score,
         s->rule_scene_switches);
}

bool studio_runtime_start_play(Studio *s) {
  if (!s)
    return false;
  if (!s->app.playing) {
    if (mt_editor_preview_start(&s->app.scene, &s->app.preview) != MT_SUCCESS)
      return false;
    s->app.playing = true;
    s->app.dragging = false;
    s->app.preview_score = 0;
    s->last_synced_score = 0;
    if (s->var_store.next_id == 0U)
      mt_var_store_init(&s->var_store);
    (void)mt_var_reset_all(&s->var_store, MT_VAR_RESET_NON_PERSISTENT, NULL);
    if (s->score_var_id != 0U) {
      const MtVarEntry *sc = mt_var_get(&s->var_store, s->score_var_id);
      if (sc && sc->type == MT_VAR_INT64) {
        s->app.preview_score = sc->current_value.as_int64;
        s->last_synced_score = sc->current_value.as_int64;
      }
    }
    s->rule_vars.count = 0;
    s->rule_break_hit = 0;
    s->rule_script_calls = 0U;
    s->rule_script_last_result = 0;
    s->rule_script_errors = 0U;
    for (int ri = 0; ri < s->studio_rule_count; ++ri) {
      s->studio_rules[ri].consumed = false;
      s->studio_rules[ri].contact_latch = false;
    }
    for (int fi = 0; fi < s->fsm_bank.count; ++fi) {
      SDL_strlcpy(s->fsm_bank.items[fi].current_state,
                  s->fsm_bank.items[fi].initial_state,
                  sizeof s->fsm_bank.items[fi].current_state);
    }
    s->hot_poll_counter = 0U;
    if (s->hot_module.loaded && s->hot_module.api.on_init) {
      studio_sdk2d_bind_host(s);
      (void)s->hot_module.api.on_init(&s->sdk2d_host);
    }
    for (size_t i = 0; i < s->app.rule_count; ++i)
      s->app.rules[i].elapsed_ns = 0;
    s->camera2d.shake_seed = 0x5A17C2D1U;
    s->camera2d.shake_offset = (MtVec2){0.0f, 0.0f};
    s->audio_mixer.cues_triggered = 0U;
    s->audio_mixer.last_stereo = (StudioStereoGain){0.0f, 0.0f};
    SDL_memset(s->audio_mixer.bus_activity, 0,
               sizeof s->audio_mixer.bus_activity);
    s->particle_bank.rng_state = 0x13579BDFU;
    s->particle_bank.active_count = 0;
    if (s->particle_bank.pool && s->particle_bank.pool_capacity > 0) {
      SDL_memset(s->particle_bank.pool, 0,
                 (size_t)s->particle_bank.pool_capacity *
                     sizeof(StudioParticle));
    }
    for (int ei = 0; ei < s->particle_bank.emitter_count; ++ei)
      s->particle_bank.emitters[ei].spawn_accum = 0.0f;
  }
  studio_anim_runtime_start(s);
  studio_timeline_runtime_start(s);
  studio_physics_runtime_start(s);
  studio_input_map_reset_runtime(&s->input_map);
  s->game_ui.focused_id = 0U;
  s->game_ui_activations = 0U;
  s->game_ui_last_action[0] = '\0';
  s->game_ui_overflow_count = 0;
  s->nav_step_counter = 0U;
  s->nav_last_col_rev = s->tile_col_rev - 1U;
  s->ai_last_col_rev = s->tile_col_rev - 1U;
  if (s->camera2d.follow_node_id == 0)
    s->camera2d.pos = s->app.camera.position;
  studio_debug_set_paused(&s->live_debugger, false);
  studio_sync_hud_bindings(s);
  return true;
}

/* --- Anahtar kare zaman çizelgesi (StudioTimelineBank & Runtime) --- */

static MtEditorScene *sdk_scene(MtSdk2D *sdk) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s)
    return NULL;
  return s->app.playing ? &s->app.preview.runtime : &s->app.scene;
}

static const MtEditorScene *sdk_scene_const(const MtSdk2D *sdk) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s)
    return NULL;
  return s->app.playing ? &s->app.preview.runtime : &s->app.scene;
}

static size_t sdk_node_count(const MtSdk2D *sdk) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  return sc ? sc->count : 0;
}

static uint64_t sdk_node_id_at(const MtSdk2D *sdk, size_t index) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  return (sc && index < sc->count) ? sc->nodes[index].id : 0ULL;
}

static uint64_t sdk_node_find(const MtSdk2D *sdk, const char *name) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc || !name || !name[0])
    return 0ULL;
  for (size_t i = 0; i < sc->count; ++i) {
    if (SDL_strcmp(sc->nodes[i].name, name) == 0)
      return sc->nodes[i].id;
  }
  return 0ULL;
}

static MtSdkVec2 sdk_node_get_pos(const MtSdk2D *sdk, uint64_t id) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc)
    return (MtSdkVec2){0.0f, 0.0f};
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return (MtSdkVec2){sc->nodes[i].transform.translation.x,
                         sc->nodes[i].transform.translation.y};
  }
  return (MtSdkVec2){0.0f, 0.0f};
}

static bool sdk_node_set_pos(MtSdk2D *sdk, uint64_t id, MtSdkVec2 pos) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? studio_sim_find_node_by_id(sc, id) : NULL;
  if (!n || !isfinite(pos.x) || !isfinite(pos.y))
    return false;
  n->transform.translation = (MtVec2){pos.x, pos.y};
  return true;
}

static MtSdkVec2 sdk_node_get_scale(const MtSdk2D *sdk, uint64_t id) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc)
    return (MtSdkVec2){1.0f, 1.0f};
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return (MtSdkVec2){sc->nodes[i].transform.scale.x,
                         sc->nodes[i].transform.scale.y};
  }
  return (MtSdkVec2){1.0f, 1.0f};
}

static bool sdk_node_set_scale(MtSdk2D *sdk, uint64_t id, MtSdkVec2 scale) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? studio_sim_find_node_by_id(sc, id) : NULL;
  if (!n || !isfinite(scale.x) || !isfinite(scale.y) || scale.x == 0.0f ||
      scale.y == 0.0f)
    return false;
  n->transform.scale = (MtVec2){scale.x, scale.y};
  return true;
}

static float sdk_node_get_rot(const MtSdk2D *sdk, uint64_t id) {
  const MtEditorScene *sc = sdk_scene_const(sdk);
  if (!sc)
    return 0.0f;
  for (size_t i = 0; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return sc->nodes[i].transform.radians;
  }
  return 0.0f;
}

static bool sdk_node_set_rot(MtSdk2D *sdk, uint64_t id, float radians) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? studio_sim_find_node_by_id(sc, id) : NULL;
  if (!n || !isfinite(radians))
    return false;
  n->transform.radians = radians;
  return true;
}

static bool sdk_node_set_visible(MtSdk2D *sdk, uint64_t id, bool visible) {
  MtEditorScene *sc = sdk_scene(sdk);
  MtEditorNode *n = sc ? studio_sim_find_node_by_id(sc, id) : NULL;
  if (!n)
    return false;
  n->visible = visible;
  return true;
}

static bool sdk_input_held(const MtSdk2D *sdk, const char *action) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_input_map_held(&s->input_map, action) : false;
}

static bool sdk_input_pressed(const MtSdk2D *sdk, const char *action) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_input_map_pressed(&s->input_map, action) : false;
}

static bool sdk_input_released(const MtSdk2D *sdk, const char *action) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_input_map_released(&s->input_map, action) : false;
}

static MtSdkVec2 sdk_input_axis2d(const MtSdk2D *sdk, const char *nx,
                                  const char *px, const char *ny,
                                  const char *py) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s)
    return (MtSdkVec2){0.0f, 0.0f};
  const MtVec2 v = studio_input_map_axis2d(&s->input_map, nx, px, ny, py);
  return (MtSdkVec2){v.x, v.y};
}

static bool sdk_tile_is_solid(const MtSdk2D *sdk, float wx, float wy) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s || !isfinite(wx) || !isfinite(wy))
    return false;
  if (studio_map_solid_at(s->app.world_map, (MtVec2){wx, wy}))
    return true;
  if (fabsf(wx) > MT_EDITOR_TILE_COLS || fabsf(wy) > MT_EDITOR_TILE_ROWS)
    return false;
  const int col = (int)floorf(wx) + MT_EDITOR_TILE_COLS / 2;
  const int row = (int)floorf(wy) + MT_EDITOR_TILE_ROWS / 2;
  if (col < 0 || row < 0 || col >= MT_EDITOR_TILE_COLS ||
      row >= MT_EDITOR_TILE_ROWS)
    return false;
  const int idx = row * MT_EDITOR_TILE_COLS + col;
  return s->tiles.col[idx] != 0 || s->app.tiles[idx] == 2;
}

static bool sdk_nav_step_towards(MtSdk2D *sdk, uint64_t agent_id,
                                 uint64_t target_id, float speed, float dt) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  MtEditorScene *sc = sdk_scene(sdk);
  if (!s || !sc || dt <= 0.0f || speed <= 0.0f)
    return false;
  MtEditorNode *ag = studio_sim_find_node_by_id(sc, agent_id);
  const MtEditorNode *tg = studio_sim_find_node_by_id(sc, target_id);
  if (!ag || !tg)
    return false;
  const int hw = MT_EDITOR_TILE_COLS / 2;
  const int hh = MT_EDITOR_TILE_ROWS / 2;
  uint8_t blocked[MT_EDITOR_TILE_CELLS];
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    blocked[i] = studio_nav_blocked(s, i) ? 1U : 0U;
  const StudioGridCell start = {
      SDL_clamp((int)floorf(ag->transform.translation.x) + hw, 0,
                MT_EDITOR_TILE_COLS - 1),
      SDL_clamp((int)floorf(ag->transform.translation.y) + hh, 0,
                MT_EDITOR_TILE_ROWS - 1)};
  const StudioGridCell goal = {
      SDL_clamp((int)floorf(tg->transform.translation.x) + hw, 0,
                MT_EDITOR_TILE_COLS - 1),
      SDL_clamp((int)floorf(tg->transform.translation.y) + hh, 0,
                MT_EDITOR_TILE_ROWS - 1)};
  const int len =
      studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS, MT_EDITOR_TILE_ROWS,
                             start, goal, s->nav_path, 64);
  s->nav_path_len = len;
  if (len <= 1)
    return false;
  const MtVec2 wp = {(float)(s->nav_path[1].x - hw) + 0.5f,
                     (float)(s->nav_path[1].y - hh) + 0.5f};
  const float dx = wp.x - ag->transform.translation.x;
  const float dy = wp.y - ag->transform.translation.y;
  const float d = hypotf(dx, dy);
  if (d > 0.001f) {
    const float st = fminf(d, speed * dt);
    ag->transform.translation.x += (dx / d) * st;
    ag->transform.translation.y += (dy / d) * st;
  }
  return true;
}

static void sdk_camera_shake(MtSdk2D *sdk, float trauma) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    studio_camera2d_add_trauma(&s->camera2d, trauma);
}

static void sdk_camera_follow(MtSdk2D *sdk, uint64_t node_id) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    s->camera2d.follow_node_id = (uint32_t)node_id;
}

static void sdk_particles_burst(MtSdk2D *sdk, int emitter_idx, int count) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s)
    studio_particles_burst(&s->particle_bank, emitter_idx, count);
}

static bool sdk_audio_cue(MtSdk2D *sdk, const char *event_name, MtSdkVec2 pos,
                          bool spatial) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return s ? studio_play_spatial_cue(s, event_name, (MtVec2){pos.x, pos.y},
                                     spatial)
           : false;
}

static bool sdk_fsm_trigger(MtSdk2D *sdk, uint32_t node_id,
                            const char *event_name) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return s ? studio_fsm_trigger(&s->fsm_bank, node_id, event_name) : false;
}

static const char *sdk_fsm_state(const MtSdk2D *sdk, uint32_t node_id) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? studio_fsm_state(&s->fsm_bank, node_id) : NULL;
}

static bool sdk_ui_set_text(MtSdk2D *sdk, const char *widget_name,
                            const char *text) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s || !widget_name || !text)
    return false;
  for (int i = 0; i < s->game_ui.count; ++i) {
    if (SDL_strcmp(s->game_ui.items[i].name, widget_name) == 0) {
      SDL_strlcpy(s->game_ui.items[i].text, text,
                  sizeof s->game_ui.items[i].text);
      return true;
    }
  }
  return false;
}

static bool sdk_ui_set_value(MtSdk2D *sdk, const char *widget_name, float val) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s || !widget_name || !isfinite(val))
    return false;
  for (int i = 0; i < s->game_ui.count; ++i) {
    if (SDL_strcmp(s->game_ui.items[i].name, widget_name) == 0) {
      s->game_ui.items[i].value = val;
      return true;
    }
  }
  return false;
}

static void sdk_score_add(MtSdk2D *sdk, int64_t delta) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s) {
    s->app.preview_score += delta;
    studio_vars_sync_score(s);
  }
}

static int64_t sdk_score_get(const MtSdk2D *sdk) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  return s ? s->app.preview_score : 0;
}

static uint64_t sdk_var_find(const MtSdk2D *sdk, const char *name) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  if (!s || !name || !name[0])
    return 0ULL;
  const MtVarEntry *e = mt_var_find(
      &s->var_store,
      (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U}, name);
  if (!e)
    e = mt_var_find(
        &s->var_store,
        (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
        name);
  if (!e) {
    const MtVarEntry *node_hit = NULL;
    for (size_t i = 0U; i < s->var_store.count; ++i) {
      const MtVarEntry *cand = mt_var_at(&s->var_store, i);
      if (cand && cand->scope == MT_VAR_SCOPE_NODE &&
          SDL_strcmp(cand->name, name) == 0) {
        if (node_hit) {
          node_hit = NULL;
          break;
        }
        node_hit = cand;
      }
    }
    e = node_hit;
  }
  return e ? e->id : 0ULL;
}

static bool sdk_var_set_bool(MtSdk2D *sdk, uint64_t var_id, bool value) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return s && mt_var_set(&s->var_store, var_id, mt_var_value_bool(value)) ==
                  MT_SUCCESS;
}

static bool sdk_var_set_i64(MtSdk2D *sdk, uint64_t var_id, int64_t value) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (!s || mt_var_set(&s->var_store, var_id, mt_var_value_int64(value)) !=
                MT_SUCCESS)
    return false;
  if (var_id == s->score_var_id) {
    s->app.preview_score = value;
    s->last_synced_score = value;
  }
  return true;
}

static bool sdk_var_set_f32(MtSdk2D *sdk, uint64_t var_id, float value) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return s && mt_var_set(&s->var_store, var_id, mt_var_value_float(value)) ==
                  MT_SUCCESS;
}

static bool sdk_var_set_str(MtSdk2D *sdk, uint64_t var_id, const char *value) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  MtVarValue v;
  if (!s || mt_var_value_string(value, &v) != MT_SUCCESS)
    return false;
  return mt_var_set(&s->var_store, var_id, v) == MT_SUCCESS;
}

static bool sdk_var_get_bool(const MtSdk2D *sdk, uint64_t var_id, bool *out) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  MtVarValue v;
  if (!s || !out || mt_var_get_value(&s->var_store, var_id, &v) != MT_SUCCESS ||
      v.type != MT_VAR_BOOL)
    return false;
  *out = v.as_bool;
  return true;
}

static bool sdk_var_get_i64(const MtSdk2D *sdk, uint64_t var_id, int64_t *out) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  MtVarValue v;
  if (!s || !out || mt_var_get_value(&s->var_store, var_id, &v) != MT_SUCCESS ||
      v.type != MT_VAR_INT64)
    return false;
  *out = v.as_int64;
  return true;
}

static bool sdk_var_get_f32(const MtSdk2D *sdk, uint64_t var_id, float *out) {
  const Studio *s = sdk ? (const Studio *)sdk->host_priv : NULL;
  MtVarValue v;
  if (!s || !out || mt_var_get_value(&s->var_store, var_id, &v) != MT_SUCCESS ||
      v.type != MT_VAR_FLOAT)
    return false;
  *out = v.as_float;
  return true;
}

static bool sdk_switch_scene(MtSdk2D *sdk, const char *scene_name) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  return (s && scene_name && scene_name[0])
             ? studio_sim_switch_runtime_scene(s, scene_name)
             : false;
}

static void sdk_log_info(MtSdk2D *sdk, const char *message) {
  Studio *s = sdk ? (Studio *)sdk->host_priv : NULL;
  if (s && message)
    studio_status(s, message);
}

void studio_sdk2d_bind_host(Studio *s) {
  if (!s)
    return;
  s->sdk2d_host = (MtSdk2D){.abi_version = MT_SDK2D_ABI_V1,
                            .host_priv = s,
                            .node_count = sdk_node_count,
                            .node_id_at = sdk_node_id_at,
                            .node_find = sdk_node_find,
                            .node_get_pos = sdk_node_get_pos,
                            .node_set_pos = sdk_node_set_pos,
                            .node_get_scale = sdk_node_get_scale,
                            .node_set_scale = sdk_node_set_scale,
                            .node_get_rot = sdk_node_get_rot,
                            .node_set_rot = sdk_node_set_rot,
                            .node_set_visible = sdk_node_set_visible,
                            .input_held = sdk_input_held,
                            .input_pressed = sdk_input_pressed,
                            .input_released = sdk_input_released,
                            .input_axis2d = sdk_input_axis2d,
                            .tile_is_solid = sdk_tile_is_solid,
                            .nav_step_towards = sdk_nav_step_towards,
                            .camera_shake = sdk_camera_shake,
                            .camera_follow = sdk_camera_follow,
                            .particles_burst = sdk_particles_burst,
                            .audio_cue = sdk_audio_cue,
                            .fsm_trigger = sdk_fsm_trigger,
                            .fsm_state = sdk_fsm_state,
                            .ui_set_text = sdk_ui_set_text,
                            .ui_set_value = sdk_ui_set_value,
                            .score_add = sdk_score_add,
                            .score_get = sdk_score_get,
                            .switch_scene = sdk_switch_scene,
                            .log_info = sdk_log_info,
                            .host_abi_version = MT_SDK2D_ABI_V2,
                            .var_find = sdk_var_find,
                            .var_set_bool = sdk_var_set_bool,
                            .var_set_i64 = sdk_var_set_i64,
                            .var_set_f32 = sdk_var_set_f32,
                            .var_set_str = sdk_var_set_str,
                            .var_get_bool = sdk_var_get_bool,
                            .var_get_i64 = sdk_var_get_i64,
                            .var_get_f32 = sdk_var_get_f32};
}

static bool quick_save_path(const Studio *s, bool create_dir, char *out,
                            size_t cap) {
  if (s && s->has_project && s->project_dir[0]) {
    if (create_dir) {
      char saves_dir[1100];
      if (SDL_snprintf(saves_dir, sizeof saves_dir, "%s/saves",
                       s->project_dir) < (int)sizeof saves_dir)
        (void)SDL_CreateDirectory(saves_dir);
    }
    return SDL_snprintf(out, cap, "%s/saves/quick.mtsave", s->project_dir) <
           (int)cap;
  }
  return SDL_snprintf(out, cap, "/tmp/mathot_quicksave.mtsave") < (int)cap;
}

static bool save_slot_parse_i64(const char *s, int64_t *out) {
  if (!s || !s[0] || !out)
    return false;
  const char *p = s;
  if (*p == '-') {
    ++p;
    if (*p < '0' || *p > '9')
      return false;
  } else if (*p < '0' || *p > '9') {
    return false;
  }
  errno = 0;
  char *end = NULL;
  const long long v = strtoll(s, &end, 10);
  if (errno != 0 || !end || *end != '\0')
    return false;
  *out = (int64_t)v;
  return true;
}

static bool studio_var_store_has_name(const MtVarStore *store,
                                      const char *name) {
  if (!store || store->next_id == 0U || !name || !mt_var_name_valid(name))
    return false;
  return mt_var_find(
             store,
             (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
             name) != NULL ||
         mt_var_find(store,
                     (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT,
                                     .owner_node_id = 0U},
                     name) != NULL;
}

bool studio_save_slot_capture(const Studio *s, StudioSaveSlot *out) {
  if (!s || !out)
    return false;
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  StudioSaveSlot slot;
  studio_save_slot_init(&slot);
  slot.version = STUDIO_SAVE_VERSION_V2;
  SDL_strlcpy(slot.scene_name, s->scene_path[0] ? s->scene_path : "sample",
              sizeof slot.scene_name);
  if (sc->count > 0)
    slot.player_pos = sc->nodes[sc->count - 1].transform.translation;
  if (s->var_store.next_id != 0U) {
    if (mt_var_persist_capture(&s->var_store, &slot.persistent_vars) !=
        MT_SUCCESS)
      return false;
    if (slot.persistent_vars.count > 0U)
      slot.has_persistent_vars = true;
  }
  char val[STUDIO_SAVE_VAL_MAX];
  if (!slot.has_persistent_vars) {
    SDL_snprintf(val, sizeof val, "%lld", (long long)s->app.preview_score);
    if (!studio_save_slot_set(&slot, "score", val))
      return false;
  }
  for (int i = 0; i < s->fsm_bank.count; ++i) {
    char key[STUDIO_SAVE_KEY_MAX];
    SDL_snprintf(key, sizeof key, "fsm_%u", s->fsm_bank.items[i].node_id);
    if (!studio_save_slot_set(&slot, key, s->fsm_bank.items[i].current_state))
      return false;
  }
  for (int i = 0; i < s->rule_vars.count; ++i) {
    if (slot.has_persistent_vars &&
        studio_var_store_has_name(&s->var_store, s->rule_vars.items[i].name))
      continue;
    char key[STUDIO_SAVE_KEY_MAX];
    if (SDL_snprintf(key, sizeof key, "rv_%s", s->rule_vars.items[i].name) >=
        (int)sizeof key)
      return false;
    SDL_snprintf(val, sizeof val, "%lld",
                 (long long)s->rule_vars.items[i].value);
    if (!studio_save_slot_set(&slot, key, val))
      return false;
  }
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    char key[STUDIO_SAVE_KEY_MAX];
    SDL_snprintf(key, sizeof key, "n_%llu", (unsigned long long)n->id);
    SDL_snprintf(val, sizeof val, "%.6f %.6f %d",
                 (double)n->transform.translation.x,
                 (double)n->transform.translation.y, n->visible ? 1 : 0);
    if (!studio_save_slot_set(&slot, key, val))
      return false;
  }
  *out = slot;
  return true;
}

bool studio_save_slot_apply(Studio *s, const StudioSaveSlot *slot) {
  if (!s || !slot || !isfinite(slot->player_pos.x) ||
      !isfinite(slot->player_pos.y) || slot->var_count < 0 ||
      slot->var_count > STUDIO_SAVE_VAR_MAX ||
      slot->persistent_vars.count > (size_t)MT_VAR_PERSIST_MAX)
    return false;

  /* Pass 1: validate every slot field and persistent variable snapshot strictly
   * before mutating any live state so corrupt or incompatible saves roll back
   * atomically. */
  bool has_score = false;
  int64_t parsed_score = 0;
  bool has_rv = false;
  for (int vi = 0; vi < slot->var_count; ++vi) {
    const char *k = slot->vars[vi].key;
    const char *v = slot->vars[vi].value;
    if (SDL_strncmp(k, "n_", 2) == 0) {
      char *endp = NULL;
      const unsigned long long id = SDL_strtoull(k + 2, &endp, 10);
      if (endp == k + 2 || *endp != '\0' || id == 0ULL)
        return false;
      float nx = 0.0f;
      float ny = 0.0f;
      int vis = 1;
      int nread = 0;
      if (sscanf(v, "%f %f %d%n", &nx, &ny, &vis, &nread) != 3 ||
          v[nread] != '\0' || !isfinite(nx) || !isfinite(ny) ||
          (vis != 0 && vis != 1)) {
        return false;
      }
    } else if (SDL_strncmp(k, "vis_", 4) == 0) {
      char *endp = NULL;
      const unsigned long long id = SDL_strtoull(k + 4, &endp, 10);
      if (endp == k + 4 || *endp != '\0' || id == 0ULL)
        return false;
      if (SDL_strcmp(v, "0") != 0 && SDL_strcmp(v, "1") != 0)
        return false;
    } else if (SDL_strcmp(k, "score") == 0) {
      if (!save_slot_parse_i64(v, &parsed_score))
        return false;
      has_score = true;
    } else if (SDL_strncmp(k, "rv_", 3) == 0) {
      int64_t rv_val = 0;
      if (k[3] == '\0' || !save_slot_parse_i64(v, &rv_val))
        return false;
      has_rv = true;
    }
  }
  const bool apply_pvars =
      slot->has_persistent_vars || slot->persistent_vars.count > 0U;
  MtVarStore staged_vars;
  mt_var_store_init(&staged_vars);
  if (apply_pvars) {
    if (s->var_store.next_id != 0U)
      staged_vars = s->var_store;
    if (mt_var_persist_apply(&staged_vars, &slot->persistent_vars, NULL) !=
        MT_SUCCESS)
      return false;
  }

  /* Pass 2: commit all validated changes atomically. */
  MtEditorScene *sc = s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  if (sc->count > 0)
    sc->nodes[sc->count - 1].transform.translation = slot->player_pos;
  for (int vi = 0; vi < slot->var_count; ++vi) {
    const char *k = slot->vars[vi].key;
    const char *v = slot->vars[vi].value;
    if (SDL_strncmp(k, "n_", 2) == 0) {
      const unsigned long long id = SDL_strtoull(k + 2, NULL, 10);
      float nx = 0.0f;
      float ny = 0.0f;
      int vis = 1;
      (void)sscanf(v, "%f %f %d", &nx, &ny, &vis);
      MtEditorNode *n = studio_sim_find_node_by_id(sc, (uint64_t)id);
      if (n) {
        n->transform.translation = (MtVec2){nx, ny};
        n->visible = vis != 0;
      }
    } else if (SDL_strncmp(k, "vis_", 4) == 0) {
      const unsigned long long id = SDL_strtoull(k + 4, NULL, 10);
      MtEditorNode *n = studio_sim_find_node_by_id(sc, (uint64_t)id);
      if (n)
        n->visible = v[0] != '0';
    }
  }
  for (int ri = 0; ri < s->studio_rule_count; ++ri) {
    if (s->studio_rules[ri].target_id != 0U) {
      const MtEditorNode *tn = studio_sim_find_node_by_id(
          sc, (uint64_t)s->studio_rules[ri].target_id);
      if (tn && !tn->visible) {
        s->studio_rules[ri].consumed = true;
        s->studio_rules[ri].contact_latch = true;
      }
    }
  }
  for (int pi = 0; pi < s->physics_runtime_count; ++pi) {
    s->physics_runtime[pi].velocity = (MtVec2){0.0f, 0.0f};
    s->physics_runtime[pi].hit_last_step = false;
  }
  for (int i = 0; i < s->fsm_bank.count; ++i) {
    char key[STUDIO_SAVE_KEY_MAX];
    SDL_snprintf(key, sizeof key, "fsm_%u", s->fsm_bank.items[i].node_id);
    const char *st = studio_save_slot_get(slot, key);
    if (st && st[0])
      SDL_strlcpy(s->fsm_bank.items[i].current_state, st,
                  sizeof s->fsm_bank.items[i].current_state);
  }
  if (apply_pvars) {
    s->var_store = staged_vars;
    const MtVarEntry *sc_e = s->score_var_id != 0U
                                 ? mt_var_get(&s->var_store, s->score_var_id)
                                 : NULL;
    if (!sc_e) {
      sc_e = mt_var_find(
          &s->var_store,
          (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
          "score");
      if (!sc_e)
        sc_e = mt_var_find(
            &s->var_store,
            (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
            "score");
    }
    if (sc_e && sc_e->type == MT_VAR_INT64) {
      s->score_var_id = sc_e->id;
      s->app.preview_score = sc_e->current_value.as_int64;
      s->last_synced_score = sc_e->current_value.as_int64;
    } else if (has_score) {
      s->app.preview_score = parsed_score;
      s->last_synced_score = parsed_score;
    } else {
      s->app.preview_score = 0;
      s->last_synced_score = 0;
    }
    s->rule_vars.count = 0;
    if (has_rv) {
      for (int vi = 0; vi < slot->var_count; ++vi) {
        if (SDL_strncmp(slot->vars[vi].key, "rv_", 3) == 0 &&
            slot->vars[vi].key[3] != '\0') {
          int64_t rv_val = 0;
          (void)save_slot_parse_i64(slot->vars[vi].value, &rv_val);
          (void)studio_var_set(s, slot->vars[vi].key + 3, rv_val);
        }
      }
    }
  } else {
    if (has_score)
      s->app.preview_score = parsed_score;
    if (has_rv) {
      s->rule_vars.count = 0;
      for (int vi = 0; vi < slot->var_count; ++vi) {
        if (SDL_strncmp(slot->vars[vi].key, "rv_", 3) == 0 &&
            slot->vars[vi].key[3] != '\0') {
          int64_t rv_val = 0;
          (void)save_slot_parse_i64(slot->vars[vi].value, &rv_val);
          (void)studio_var_set(s, slot->vars[vi].key + 3, rv_val);
        }
      }
    }
  }
  studio_sync_hud_bindings(s);
  return true;
}

bool studio_quick_save_game(Studio *s) {
  if (!s)
    return false;
  studio_vars_sync_score(s);
  StudioSaveSlot slot;
  if (!studio_save_slot_capture(s, &slot))
    return false;
  char path[1150];
  if (!quick_save_path(s, true, path, sizeof path))
    return false;
  if (!studio_save_slot_write_versioned(&slot, STUDIO_SAVE_VERSION_V2, path)) {
    studio_status(s, "Quick save failed.");
    return false;
  }
  s->quick_save = slot;
  s->quick_save_valid = true;
  studio_status(s, "Quick save written (F5).");
  return true;
}

bool studio_quick_load_game(Studio *s) {
  if (!s)
    return false;
  char path[1150];
  if (!quick_save_path(s, false, path, sizeof path))
    return false;
  StudioSaveSlot slot;
  studio_save_slot_init(&slot);
  if (studio_save_slot_read_migrated(&slot, path, STUDIO_SAVE_VERSION_V2) !=
      1) {
    studio_status(s, "No valid quick save found (press F5 first).");
    return false;
  }
  if (!studio_save_slot_apply(s, &slot)) {
    studio_status(s, "Quick save data invalid.");
    return false;
  }
  s->quick_save = slot;
  s->quick_save_valid = true;
  studio_status(s, "Quick save loaded (F6).");
  return true;
}

bool studio_execute_ui_action(Studio *s, const char *action) {
  if (!s || !action || !action[0])
    return false;
  /* Sahne geçişi düğmeyi ve içindeki eylem metnini serbest bırakabilir. */
  char saved_action[sizeof s->game_ui_last_action];
  if (SDL_strlcpy(saved_action, action, sizeof saved_action) >=
      sizeof saved_action)
    return false;
  action = saved_action;
  bool ok = false;
  if (SDL_strcmp(action, "restart") == 0) {
    if (s->app.playing && s->scene_path[0]) {
      const char *relative = s->scene_path;
      const size_t len = SDL_strlen(s->project_dir);
      if (s->runtime_scene_switched && s->switched_scene[0] &&
          SDL_strcmp(s->switched_scene, "restart") != 0)
        relative = s->switched_scene;
      else if (len && SDL_strncmp(relative, s->project_dir, len) == 0 &&
               (relative[len] == '/' || relative[len] == '\\'))
        relative += len + 1;
      ok = studio_sim_switch_runtime_scene(s, relative);
    } else {
      s->app.preview_score = 0;
      ok = true;
    }
  } else if (SDL_strncmp(action, "scene:", 6) == 0 && s->app.playing) {
    ok = studio_sim_switch_runtime_scene(s, action + 6);
  } else if (SDL_strncmp(action, "fsm:", 4) == 0) {
    for (int i = 0; i < s->fsm_bank.count; ++i)
      ok = studio_fsm_trigger(&s->fsm_bank, s->fsm_bank.items[i].node_id,
                              action + 4) ||
           ok;
  } else if (SDL_strncmp(action, "audio:", 6) == 0) {
    ok = studio_play_spatial_cue(s, action + 6, s->app.camera.position, false);
  } else if (SDL_strcmp(action, "save_slot") == 0) {
    ok = studio_quick_save_game(s);
  } else if (SDL_strcmp(action, "load_slot") == 0) {
    ok = studio_quick_load_game(s);
  } else if (SDL_strcmp(action, "shake") == 0) {
    studio_camera2d_add_trauma(&s->camera2d, 0.7f);
    ok = true;
  } else if (SDL_strcmp(action, "pause") == 0) {
    studio_debug_set_paused(&s->live_debugger, !s->live_debugger.paused);
    ok = true;
  } else if (SDL_strcmp(action, "continue") == 0) {
    studio_debug_set_paused(&s->live_debugger, false);
    studio_status(s, "HUD action: Continue");
    ok = true;
  } else {
    studio_status(s, action);
    ok = true;
  }
  if (ok) {
    s->game_ui_activations++;
    SDL_strlcpy(s->game_ui_last_action, action, sizeof s->game_ui_last_action);
  }
  return ok;
}

bool studio_c23_init_project_script(Studio *s) {
  if (!s || !s->has_project || !s->project_dir[0]) {
    if (s)
      studio_status(s, "Open or create a project to initialize C23 SDK.");
    return false;
  }
  char hdr_src[1150] = {0};
  const char *base = SDL_GetBasePath();
  if (!base ||
      SDL_snprintf(hdr_src, sizeof hdr_src, "%seditor-data/mathot_sdk2d.h",
                   base) >= (int)sizeof hdr_src ||
      !SDL_GetPathInfo(hdr_src, NULL))
    SDL_strlcpy(hdr_src, "assets/editor/mathot_sdk2d.h", sizeof hdr_src);
  char script_path[1150];
  if (!studio_c23_init_script(s->project_dir, hdr_src, script_path,
                              sizeof script_path)) {
    studio_status(s, "Failed to initialize C23 game_module.c template.");
    return false;
  }
  char msg[1210];
  SDL_snprintf(msg, sizeof msg, "C23 SDK ready: %s", script_path);
  studio_status(s, msg);
  return true;
}

bool studio_c23_build_and_reload_project(Studio *s) {
  if (!s || !s->has_project || !s->project_dir[0]) {
    if (s)
      studio_status(s, "Open or create a project before building C23 module.");
    return false;
  }
  StudioC23Paths paths;
  if (!studio_c23_project_paths(s->project_dir, &paths) ||
      !studio_c23_init_project_script(s))
    return false;
  studio_sdk2d_bind_host(s);
  char err_buf[256];
  if (!studio_c23_build_module(&s->hot_module, &paths, &s->sdk2d_host, err_buf,
                               sizeof err_buf)) {
    studio_status(
        s, err_buf[0]
               ? err_buf
               : "C23 load failed. Check the entry point, ABI and state.");
    return false;
  }
  bool unused = false;
  (void)mt_hotreload_check(paths.script, &s->c23_src_stamp, &unused);
  char msg[128];
  SDL_snprintf(msg, sizeof msg, "C23 module loaded (gen=%u).",
               (unsigned)s->hot_module.reload_generation);
  studio_status(s, msg);
  return true;
}

void studio_runtime_shutdown(Studio *s) {
  if (!s)
    return;
  if (s->app.playing) {
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }
  studio_replay_free(&s->replay);
  studio_asset_reg_free(&s->asset_registry);
  studio_hot_module_unload(&s->hot_module);
  studio_fsm_free(&s->fsm_bank);
  studio_particles_free(&s->particle_bank);
  studio_audio_stop_all(s);
  studio_audio_mixer_free(&s->audio_mixer);
  studio_game_ui_free(&s->game_ui);
  studio_input_map_free(&s->input_map);
  studio_lighting_free(&s->lighting);
  studio_timeline_runtime_free(s);
  studio_timeline_bank_free(&s->timeline_bank);
  studio_physics_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  mt_editor_scene_free(&s->app.scene);
}

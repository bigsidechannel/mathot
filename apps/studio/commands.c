#include "editor_internal.h"
#include "outliner.h"
#include "rule_authoring.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void editor_cmd_push_diag(Studio *s, uint64_t node_id, const char *text) {
  if (s->edit->diag_count >= DIAG_MAX) {
    for (int i = 1; i < DIAG_MAX; ++i)
      s->edit->diags[i - 1] = s->edit->diags[i];
    s->edit->diag_count = DIAG_MAX - 1;
  }
  DiagEntry *e = &s->edit->diags[s->edit->diag_count++];
  e->node_id = node_id;
  SDL_strlcpy(e->message, text, sizeof(e->message));
}

MtEditorNode *editor_cmd_find_node_by_id(MtEditorScene *scene, uint64_t id) {
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

static void diagnose_rules(Studio *s) {
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    char msg[128];
    if (r->trigger < SR_TRIG_INPUT || r->trigger > SR_TRIG_VAR_CHANGED ||
        r->effect < SR_ACT_MOVE || r->effect > SR_ACT_CALL_SCRIPT ||
        !mt_rules_condition_valid(&r->condition) ||
        (r->trigger == SR_TRIG_VAR_CHANGED &&
         r->condition.kind != MT_RULE_COND_VAR)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Invalid rule type", i + 1);
      editor_cmd_push_diag(s, r->source_id, msg);
      continue;
    }
    if (r->source_id != 0 &&
        !editor_cmd_find_node_by_id(&s->app.scene, r->source_id)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken source object #%llu",
                   i + 1, (unsigned long long)r->source_id);
      editor_cmd_push_diag(s, 0, msg);
    }
    if (r->trigger == SR_TRIG_COLLIDE &&
        !editor_cmd_find_node_by_id(&s->app.scene, r->target_id)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken target object #%llu",
                   i + 1, (unsigned long long)r->target_id);
      editor_cmd_push_diag(s, r->source_id, msg);
    }
    if (r->effect == SR_ACT_PLAY_AUDIO) {
      Media *m = studio_find(s, r->payload);
      if (!m || !m->audio || m->broken) {
        SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken audio asset: %s",
                     i + 1, r->payload);
        editor_cmd_push_diag(s, r->source_id, msg);
      }
    }
    if (r->trigger == SR_TRIG_TIMER && r->interval_ms == 0) {
      SDL_snprintf(msg, sizeof(msg),
                   "Rule #%d · Zero-duration infinite loop rejected", i + 1);
      editor_cmd_push_diag(s, r->source_id, msg);
    }
    if (r->condition.kind == MT_RULE_COND_VAR) {
      StudioRuleDiag rdiag = {0};
      if (!studio_rule_validate(s, &s->app.scene, r, &rdiag) &&
          (rdiag.kind == STUDIO_RULE_DIAG_MISSING_VAR ||
           rdiag.kind == STUDIO_RULE_DIAG_VAR_TYPE_MISMATCH)) {
        SDL_snprintf(msg, sizeof(msg), "Rule #%d · %s", i + 1,
                     rdiag.summary[0] == '[' ? rdiag.summary + 4
                                             : rdiag.summary);
        editor_cmd_push_diag(s, r->source_id, msg);
      }
    }
    if (r->effect == SR_ACT_SWITCH_SCENE) {
      StudioRuleDiag rdiag = {0};
      if (!studio_rule_validate(s, &s->app.scene, r, &rdiag) &&
          rdiag.kind == STUDIO_RULE_DIAG_MISSING_SCENE) {
        SDL_snprintf(msg, sizeof(msg), "Rule #%d · %s", i + 1,
                     rdiag.summary[0] == '[' ? rdiag.summary + 4
                                             : rdiag.summary);
        editor_cmd_push_diag(s, r->source_id, msg);
      }
    }
    if (r->effect == SR_ACT_CALL_SCRIPT) {
      MtRuleScriptCall call = {0};
      if (mt_rules_parse_script_call(r->payload, &call) != MT_SUCCESS) {
        SDL_snprintf(msg, sizeof(msg), "Rule #%d · Invalid script call: %s",
                     i + 1, r->payload);
        editor_cmd_push_diag(s, r->source_id, msg);
      } else {
        char full[1200];
        if (s->has_project && s->project_dir[0])
          SDL_snprintf(full, sizeof full, "%s/%s", s->project_dir,
                       call.script_path);
        else
          SDL_strlcpy(full, call.script_path, sizeof full);
        if (!SDL_GetPathInfo(full, NULL)) {
          SDL_snprintf(msg, sizeof(msg), "Rule #%d · Missing script file: %s",
                       i + 1, call.script_path);
          editor_cmd_push_diag(s, r->source_id, msg);
        }
      }
    }
  }
}

static void diagnose_anim(Studio *s) {
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    const MtEditorNode *node =
        editor_cmd_find_node_by_id(&s->app.scene, clip->node_id);
    char msg[128];
    if (!node) {
      SDL_snprintf(msg, sizeof(msg), "Animation clip · Broken object #%llu",
                   (unsigned long long)clip->node_id);
      editor_cmd_push_diag(s, 0, msg);
      continue;
    }
    if (clip->count == 0) {
      SDL_snprintf(msg, sizeof(msg), "#%llu %s · Empty animation clip",
                   (unsigned long long)node->id, node->name);
      editor_cmd_push_diag(s, node->id, msg);
      continue;
    }
    for (size_t j = 0; j < clip->count; ++j) {
      const StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        Media *m = studio_find(s, src->data.png.path);
        if (!m) {
          SDL_snprintf(
              msg, sizeof(msg), "#%llu %s · Missing animation frame: %s",
              (unsigned long long)node->id, node->name, src->data.png.path);
          editor_cmd_push_diag(s, node->id, msg);
        } else if (m->broken || m->audio || !m->texture.id) {
          SDL_snprintf(
              msg, sizeof(msg), "#%llu %s · Broken animation frame: %s",
              (unsigned long long)node->id, node->name, src->data.png.path);
          editor_cmd_push_diag(s, node->id, msg);
        }
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const StudioAtlas *at =
            studio_atlas_find(s, src->data.atlas.atlas_path);
        if (!at) {
          SDL_snprintf(msg, sizeof(msg), "#%llu %s · Missing atlas: %s",
                       (unsigned long long)node->id, node->name,
                       src->data.atlas.atlas_path);
          editor_cmd_push_diag(s, node->id, msg);
        } else if (at->broken) {
          SDL_snprintf(msg, sizeof(msg), "#%llu %s · Broken atlas (%s): %s",
                       (unsigned long long)node->id, node->name, at->name,
                       at->error[0] ? at->error : "invalid format");
          editor_cmd_push_diag(s, node->id, msg);
        } else if (!studio_atlas_find_frame(s, src->data.atlas.atlas_path,
                                            src->data.atlas.frame_id)) {
          SDL_snprintf(msg, sizeof(msg),
                       "#%llu %s · Missing atlas frame: %s#%s",
                       (unsigned long long)node->id, node->name, at->name,
                       src->data.atlas.frame_id);
          editor_cmd_push_diag(s, node->id, msg);
        }
      }
    }
  }
  for (int i = 0; i < s->atlas_count; ++i) {
    if (!s->atlases[i].broken)
      continue;
    bool already = false;
    for (int d = 0; d < s->edit->diag_count; ++d) {
      if (SDL_strstr(s->edit->diags[d].message, s->atlases[i].name) != NULL) {
        already = true;
        break;
      }
    }
    if (!already) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Broken atlas (%s): %s",
                   s->atlases[i].name,
                   s->atlases[i].error[0] ? s->atlases[i].error : "invalid");
      editor_cmd_push_diag(s, 0, msg);
    }
  }
}

void editor_diagnose_scene(Studio *s) {
  s->edit->diag_count = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    char msg[128];
    if (n->asset[0] != '\0') {
      Media *m = studio_find(s, n->asset);
      if (!m) {
        SDL_snprintf(msg, sizeof(msg), "#%llu %s · Missing sprite: %s",
                     (unsigned long long)n->id, n->name, n->asset);
        editor_cmd_push_diag(s, n->id, msg);
      } else if (m->broken) {
        SDL_snprintf(msg, sizeof(msg), "#%llu %s · Broken asset: %s",
                     (unsigned long long)n->id, n->name, n->asset);
        editor_cmd_push_diag(s, n->id, msg);
      }
    }
    const MtTransform2 t = n->transform;
    if (!isfinite(t.translation.x) || !isfinite(t.translation.y) ||
        !isfinite(t.scale.x) || !isfinite(t.scale.y) || !isfinite(t.radians) ||
        fabsf(t.scale.x) < 0.05f || fabsf(t.scale.y) < 0.05f) {
      SDL_snprintf(msg, sizeof(msg), "#%llu %s · Invalid transform data",
                   (unsigned long long)n->id, n->name);
      editor_cmd_push_diag(s, n->id, msg);
    }
  }
  diagnose_rules(s);
  diagnose_anim(s);
  for (int u = 0; u < s->game_ui.count; ++u) {
    const StudioUiWidget *w = &s->game_ui.items[u];
    if (w->kind != STUDIO_UI_IMAGE || !w->text[0])
      continue;
    Media *m = studio_find(s, w->text);
    if (!m || m->broken || m->audio) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "UI widget #%u · Missing image: %s",
                   (unsigned)w->id, w->text);
      editor_cmd_push_diag(s, 0, msg);
    }
  }
  for (size_t bd = 0U; bd < s->game_ui.bindings.diag_count; ++bd) {
    const MtHudDiag *d = &s->game_ui.bindings.diags[bd];
    if (d->diag_kind != MT_HUD_DIAG_NONE && d->detail[0] != '\0')
      editor_cmd_push_diag(s, 0, d->detail);
  }
  if (s->edit->diag_count <= 0)
    s->edit->diag_selected = -1;
  else if (s->edit->diag_selected < 0 ||
           s->edit->diag_selected >= s->edit->diag_count)
    s->edit->diag_selected = 0;
}

static void expand_node_ancestors(Studio *s, uint64_t node_id) {
  uint64_t cur = node_id;
  for (size_t step = 0; step < s->app.scene.count; ++step) {
    const MtEditorNode *n = editor_cmd_find_node_by_id(&s->app.scene, cur);
    if (!n || n->parent_id == 0U)
      break;
    const uint64_t pid = n->parent_id;
    if (studio_tree_is_collapsed(s, pid))
      studio_tree_toggle_collapse(s, pid);
    cur = pid;
  }
}

void editor_focus_diagnostics(Studio *s) {
  if (!s)
    return;
  if (!s->app.playing)
    editor_diagnose_scene(s);
  else {
    /* Tanı paneli açılırken basılı kalan tuşlar oyunu sürüklemesin. */
    studio_input_map_release_gamepad(&s->input_map);
    for (int i = 0; i < s->input_map.count; ++i) {
      const StudioInputAction *action = &s->input_map.items[i];
      if (action->key_prim_down)
        studio_input_map_apply_key(&s->input_map, action->key_primary, false);
      if (action->key_sec_down)
        studio_input_map_apply_key(&s->input_map, action->key_secondary, false);
    }
  }
  s->picking_parent = false;
  s->show_log = true;
  s->filter = 3;
  s->hide_bottom = false;
  studio_apply_layout(s);
  s->edit->diag_focus = true;
  if (s->edit->diag_count > 0) {
    if (s->edit->diag_selected < 0 ||
        s->edit->diag_selected >= s->edit->diag_count)
      s->edit->diag_selected = 0;
    char msg[128];
    SDL_snprintf(msg, sizeof msg,
                 "Diagnostics focused (%d). Up/Down select, Enter jump & edit, "
                 "Esc return.",
                 s->edit->diag_count);
    studio_status(s, msg);
  } else {
    s->edit->diag_selected = -1;
    s->offset = 0;
    studio_status(s, "No diagnostics found. Press Esc to return to editing.");
  }
}

static void return_to_outliner(Studio *s) {
  s->edit->diag_focus = false;
  if (s->app.playing)
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (s->hide_left) {
    s->hide_left = false;
    studio_apply_layout(s);
  }
  s->reveal_tree_selection = true;
}

void editor_leave_diagnostics(Studio *s) {
  if (!s)
    return;
  return_to_outliner(s);
  studio_status(s, "Returned to editing from Diagnostics.");
}

void editor_step_diag_selection(Studio *s, int direction) {
  if (!s)
    return;
  if (s->edit->diag_count <= 0) {
    s->edit->diag_selected = -1;
    return;
  }
  int cur = s->edit->diag_selected;
  if (cur < 0 || cur >= s->edit->diag_count)
    cur = direction < 0 ? s->edit->diag_count - 1 : 0;
  else
    cur = (cur + (direction < 0 ? -1 : 1) + s->edit->diag_count) %
          s->edit->diag_count;
  s->edit->diag_selected = cur;
}

bool editor_jump_to_diag(Studio *s, int index) {
  if (!s)
    return false;
  const bool valid = index >= 0 && index < s->edit->diag_count;
  if (valid && s->edit->diags[index].script_line > 0U) {
    const DiagEntry d = s->edit->diags[index];
    s->edit->diag_focus = false;
    s->edit->diag_selected = index;
    studio_script_jump_to(
        s, d.script_file,
        (MtScriptLineCol){.line = d.script_line, .col = d.script_col});
    return true;
  }
  const uint64_t target_id = valid ? s->edit->diags[index].node_id : 0U;
  return_to_outliner(s);
  if (!valid) {
    studio_status(s, "Returned to editing (no diagnostic selected).");
    return false;
  }
  s->edit->diag_selected = index;
  if (target_id == 0U) {
    studio_status(s,
                  "Returned to editing from Diagnostics (scene-level issue).");
    return false;
  }
  for (size_t k = 0; k < s->app.scene.count; ++k) {
    if (s->app.scene.nodes[k].id == target_id) {
      expand_node_ancestors(s, target_id);
      if ((s->tree_filter[0] != '\0' || s->active_layer_filter >= 0) &&
          !studio_node_matches_query(s, &s->app.scene.nodes[k], s->tree_filter,
                                     s->active_layer_filter)) {
        s->tree_filter[0] = '\0';
        s->active_layer_filter = -1;
      }
      studio_sel_clear(s);
      s->app.selected = k;
      const MtVec2 pos = s->app.scene.nodes[k].transform.translation;
      if (isfinite(pos.x) && isfinite(pos.y))
        s->app.camera.position = pos;
      char note[128];
      SDL_snprintf(note, sizeof(note), "Jumped to object from Diagnostics: %s",
                   s->app.scene.nodes[k].name);
      studio_status(s, note);
      return true;
    }
  }
  studio_status(s, "Returned to editing (diagnostic target not found).");
  return false;
}

void editor_command(Studio *s, MtEditorCmd cmd) {
  studio_gizmo_cancel(s, false);
  if (cmd == MT_ECMD_DELETE_NODE) {
    editor_delete_selected_nodes(s);
    return;
  }
  if (cmd == MT_ECMD_UNDO || cmd == MT_ECMD_REDO) {
    if (s->app.playing) {
      studio_status(s, cmd == MT_ECMD_UNDO ? "Cannot undo while playing."
                                           : "Cannot redo while playing.");
      return;
    }
    if (cmd == MT_ECMD_UNDO && s->app.tool != MT_ETOOL_SELECT &&
        s->edit->tile_hist_cursor >= 2) {
      --s->edit->tile_hist_cursor;
      s->tiles = s->edit->tile_hist[s->edit->tile_hist_cursor - 1];
      studio_tiles_sync(s);
      if (s->nav_active || s->ai_bank.count > 0)
        studio_nav_recompute(s);
      studio_status(s, "Undid tile edit.");
      return;
    }
    if (cmd == MT_ECMD_REDO && s->app.tool != MT_ETOOL_SELECT &&
        s->edit->tile_hist_cursor < s->edit->tile_hist_count) {
      s->tiles = s->edit->tile_hist[s->edit->tile_hist_cursor++];
      studio_tiles_sync(s);
      if (s->nav_active || s->ai_bank.count > 0)
        studio_nav_recompute(s);
      studio_status(s, "Redid tile edit.");
      return;
    }
    const uint64_t prev_id = editor_selection(s) ? editor_selection(s)->id : 0U;
    const uint64_t before_scene_h = studio_scene_nodes_hash(&s->app.scene);
    bool applied = false;
    const MtResult res =
        cmd == MT_ECMD_UNDO
            ? mt_editor_history_undo(s->app.history, &s->app.scene, &applied)
            : mt_editor_history_redo(s->app.history, &s->app.scene, &applied);
    if (res != MT_SUCCESS) {
      studio_status(s, cmd == MT_ECMD_UNDO ? "Failed to undo action."
                                           : "Failed to redo action.");
      return;
    }
    const uint64_t after_scene_h = studio_scene_nodes_hash(&s->app.scene);
    bool sys_applied = false;
    if (!applied || before_scene_h == after_scene_h ||
        (cmd == MT_ECMD_UNDO
             ? studio_sys_hist_matches_undo(s, before_scene_h)
             : studio_sys_hist_matches_redo(s, after_scene_h))) {
      sys_applied = cmd == MT_ECMD_UNDO ? studio_sys_hist_undo(s)
                                        : studio_sys_hist_redo(s);
    }
    if (!applied && !sys_applied) {
      studio_status(s, cmd == MT_ECMD_UNDO ? "Nothing to undo."
                                           : "Nothing to redo.");
      return;
    }
    s->picking_parent = false;
    if (applied)
      editor_cmd_reconcile_selection(s, prev_id);
    if (s->show_log && s->filter == 3)
      editor_diagnose_scene(s);
    if (s->has_project)
      (void)studio_autosave_write(s);
    studio_status(s,
                  cmd == MT_ECMD_UNDO ? "Undid last action." : "Redid action.");
    return;
  }
  if (cmd == MT_ECMD_SAVE_SCENE) {
    editor_save_current(s);
    return;
  }
  if (cmd == MT_ECMD_LOAD_SCENE) {
    editor_request_guard(s, PENDING_LOAD, NULL, NULL);
    return;
  }
  if (cmd == MT_ECMD_ADD_NODE && s->app.playing) {
    studio_status(s, "Cannot add objects while playing.");
    return;
  }
  if (cmd == MT_ECMD_ADD_RULE) {
    (void)studio_rule_authoring_add(s, true);
    return;
  }
  if (cmd == MT_ECMD_TOGGLE_PLAY) {
    studio_audio_stop_all(s);
    s->pan = false;
    s->box_selecting = false;
    s->box_additive = false;
    s->drag_asset = -1;
    s->field = -1;
    s->picking_parent = false;
    s->tick_remainder_ns = 0;
    s->rule_trace_count = 0;
    s->rule_trace_total = 0;
    s->rule_trace_step = 0;
    if (!s->app.playing) {
      studio_backup_play_state(s);
      s->anim_playing = false;
      s->anim_preview_node_id = 0;
      s->rule_audio_fires = 0;
      s->rule_scene_switches = 0;
      s->switched_scene[0] = '\0';
      s->runtime_scene_switched = false;
      for (int k = 0; k < s->studio_rule_count; ++k) {
        s->studio_rules[k].elapsed_ns = 0;
        s->studio_rules[k].contact_latch = false;
        s->studio_rules[k].consumed = false;
      }
      editor_diagnose_scene(s);
    } else {
      if (s->replay.recording || s->replay.playing_back) {
        s->replay.last_state_hash = studio_runtime_state_hash(s);
        studio_replay_stop(&s->replay);
      }
      for (int k = 0; k < s->studio_rule_count; ++k)
        s->studio_rules[k].consumed = false;
      studio_anim_runtime_stop(s);
      studio_timeline_runtime_stop(s);
      studio_physics_runtime_stop(s);
      s->rule_vars.count = 0;
      s->rule_break_hit = 0;
      studio_restore_play_state(s);
      if (s->runtime_scene_switched) {
        s->studio_rule_count = s->edit->play_backup_rules.count;
        if (s->studio_rule_count > 0)
          SDL_memcpy(s->studio_rules, s->edit->play_backup_rules.items,
                     (size_t)s->studio_rule_count * sizeof(StudioRule));
        studio_map_swap(s, &s->edit->play_backup_map);
        studio_map_free(s->edit->play_backup_map);
        s->edit->play_backup_map = NULL;
        s->tiles = s->edit->play_backup_tiles;
        s->fx = s->edit->play_backup_fx;
        s->timeline = s->edit->play_backup_timeline;
        (void)studio_anim_bank_copy(&s->anim_bank,
                                    &s->edit->play_backup_anim_bank);
        (void)studio_physics_bank_copy(&s->physics_bank,
                                       &s->edit->play_backup_physics_bank);
        (void)studio_timeline_bank_copy(&s->timeline_bank,
                                        &s->edit->play_backup_timeline_bank);
        s->anim_events = s->edit->play_backup_anim_events;
        (void)studio_lighting_copy(&s->lighting,
                                   &s->edit->play_backup_lighting);
        s->ai_bank = s->edit->play_backup_ai_bank;
        studio_tiles_sync(s);
        s->runtime_scene_switched = false;
      }
    }
  }
  if (mt_editor_app_command(&s->app, cmd) != MT_SUCCESS) {
    studio_status(s, "Operation failed. Check scene file and permissions.");
    return;
  }
  switch (cmd) {
  case MT_ECMD_ADD_NODE:
    studio_status(s, "Object added.");
    break;
  case MT_ECMD_DELETE_NODE:
    studio_status(s, "Selected object deleted.");
    break;
  case MT_ECMD_UNDO:
    studio_status(s, "Undid last action.");
    break;
  case MT_ECMD_REDO:
    studio_status(s, "Redid action.");
    break;
  case MT_ECMD_TOGGLE_SNAP:
    studio_status(s, s->app.grid_snap ? "Grid snap enabled."
                                      : "Grid snap disabled.");
    break;
  case MT_ECMD_TOGGLE_PLAY:
    studio_status(s, s->app.playing ? "Preview started." : "Preview stopped.");
    break;
  case MT_ECMD_ADD_RULE:
    studio_status(s, "Score rule added.");
    break;
  case MT_ECMD_EXPORT_MANIFEST:
    studio_status(s, "Asset manifest exported.");
    break;
  case MT_ECMD_ZOOM_IN:
    studio_status(s, "Zoomed in.");
    break;
  case MT_ECMD_ZOOM_OUT:
    studio_status(s, "Zoomed out.");
    break;
  default:
    break;
  }
  if (cmd == MT_ECMD_TOGGLE_PLAY && s->app.playing) {
    s->tl_playing = false;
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
    studio_anim_runtime_start(s);
    studio_timeline_runtime_start(s);
    s->rule_vars.count = 0;
    s->rule_break_hit = 0;
    studio_physics_runtime_start(s);
    studio_input_map_reset_runtime(&s->input_map);
    if (s->camera2d.follow_node_id == 0)
      s->camera2d.pos = s->app.camera.position;
    studio_debug_set_paused(&s->live_debugger, false);
    studio_sync_hud_bindings(s);
  }
  if (cmd == MT_ECMD_TOGGLE_PLAY && s->app.playing && s->edit->diag_count > 0) {
    s->filter = 3;
    s->show_log = true;
    s->hide_bottom = false;
    s->offset = 0;
    s->edit->diag_selected = 0;
    s->edit->diag_focus = true;
    studio_apply_layout(s);
    char note[128];
    SDL_snprintf(note, sizeof(note),
                 "Diagnostics (%d) · Up/Down select · Enter jump · Esc return",
                 s->edit->diag_count);
    studio_status(s, note);
  } else if (cmd == MT_ECMD_TOGGLE_PLAY) {
    s->edit->diag_focus = false;
  }
  if (cmd == MT_ECMD_ADD_NODE) {
    studio_sel_clear(s);
    s->picking_parent = false;
    s->row = SDL_max(0, (int)s->app.scene.count - 1);
    if (s->has_project)
      (void)studio_autosave_write(s);
  }
}

MtVec2 editor_world(Studio *s) {
  MtRect r = s->layout.viewport;
  MtVec2 point = {0};
  mt_camera2_screen_to_world(
      s->app.camera, (uint32_t)r.width, (uint32_t)r.height,
      (MtVec2){s->mouse.x - r.x, s->mouse.y - r.y}, &point);
  return point;
}

float *editor_property(MtEditorNode *n, int i) {
  switch (i) {
  case 0:
    return &n->transform.translation.x;
  case 1:
    return &n->transform.translation.y;
  case 2:
    return &n->transform.scale.x;
  case 3:
    return &n->transform.scale.y;
  default:
    return &n->transform.radians;
  }
}

static bool parse_number(const char *text, float *out) {
  while (*text == ' ' || *text == '\t')
    ++text;
  if (!*text)
    return false;
  const char *p = text;
  if (*p == '+' || *p == '-')
    ++p;
  bool digits = false;
  while (*p >= '0' && *p <= '9') {
    digits = true;
    ++p;
  }
  if (*p == '.') {
    ++p;
    while (*p >= '0' && *p <= '9') {
      digits = true;
      ++p;
    }
  }
  if (!digits)
    return false;
  while (*p == ' ' || *p == '\t')
    ++p;
  if (*p != '\0')
    return false;
  char *end = NULL;
  double value = strtod(text, &end);
  if (end == text || !isfinite(value) || fabs(value) > 100000.0)
    return false;
  *out = (float)value;
  return true;
}

static bool parse_hot_i32(const char *text, int32_t *out) {
  while (*text == ' ' || *text == '\t')
    ++text;
  if (!*text)
    return false;
  errno = 0;
  char *end = NULL;
  const long long value = strtoll(text, &end, 10);
  if (end == text || errno == ERANGE)
    return false;
  while (*end == ' ' || *end == '\t')
    ++end;
  if (*end != '\0' || value < INT32_MIN || value > INT32_MAX)
    return false;
  *out = (int32_t)value;
  return true;
}

static bool parse_hot_u32(const char *text, uint32_t *out) {
  while (*text == ' ' || *text == '\t')
    ++text;
  if (!*text || *text == '-')
    return false;
  errno = 0;
  char *end = NULL;
  const unsigned long long value = strtoull(text, &end, 10);
  if (end == text || errno == ERANGE)
    return false;
  while (*end == ' ' || *end == '\t')
    ++end;
  if (*end != '\0' || value > UINT32_MAX)
    return false;
  *out = (uint32_t)value;
  return true;
}

static bool parse_hot_f32(const char *text, float *out) {
  while (*text == ' ' || *text == '\t')
    ++text;
  if (!*text)
    return false;
  errno = 0;
  char *end = NULL;
  const float value = strtof(text, &end);
  if (end == text || errno == ERANGE || !isfinite(value))
    return false;
  while (*end == ' ' || *end == '\t')
    ++end;
  if (*end != '\0')
    return false;
  *out = value;
  return true;
}

static bool hot_text_word(const char *text, const char *word) {
  while (*text == ' ' || *text == '\t')
    ++text;
  size_t len = 0;
  while (text[len] && text[len] != ' ' && text[len] != '\t')
    ++len;
  const char *tail = text + len;
  while (*tail == ' ' || *tail == '\t')
    ++tail;
  if (*tail)
    return false;
  const size_t wlen = SDL_strlen(word);
  return len == wlen && SDL_strncasecmp(text, word, len) == 0;
}

static bool parse_hot_bool(const char *text, bool *out) {
  if (hot_text_word(text, "true") || hot_text_word(text, "1") ||
      hot_text_word(text, "on") || hot_text_word(text, "yes")) {
    *out = true;
    return true;
  }
  if (hot_text_word(text, "false") || hot_text_word(text, "0") ||
      hot_text_word(text, "off") || hot_text_word(text, "no")) {
    *out = false;
    return true;
  }
  return false;
}

bool editor_hot_field_begin(Studio *s, size_t index) {
  const MtSdkStateSchema *schema =
      studio_hot_module_schema(&s->hot_module, &s->sdk2d_host);
  if (!schema || index >= schema->field_count) {
    studio_status(s, "Game field unavailable.");
    return false;
  }
  MtSdkFieldValue value = {0};
  if (!studio_hot_module_field_get(&s->hot_module, &s->sdk2d_host, index,
                                   &value)) {
    studio_status(s, "Game field unavailable.");
    return false;
  }
  switch (value.type) {
  case MT_SDK_FIELD_I32:
    SDL_snprintf(s->input, sizeof s->input, "%d", (int)value.as.i32);
    break;
  case MT_SDK_FIELD_U32:
    SDL_snprintf(s->input, sizeof s->input, "%u", (unsigned)value.as.u32);
    break;
  case MT_SDK_FIELD_F32:
    SDL_snprintf(s->input, sizeof s->input, "%.9g", (double)value.as.f32);
    break;
  case MT_SDK_FIELD_BOOL:
    SDL_strlcpy(s->input, value.as.b ? "true" : "false", sizeof s->input);
    break;
  default:
    studio_status(s, "Game field type is not editable.");
    return false;
  }
  s->picking_parent = false;
  s->hot_edit_generation = s->hot_module.reload_generation;
  s->edit_field = STUDIO_HOT_FIELD_BASE + (int)index;
  s->editing = SDL_StartTextInput(s->window);
  if (!s->editing) {
    s->edit_field = -1;
    studio_status(s, "Could not start keyboard editing.");
    return false;
  }
  studio_status(s, "Edit game field. Press Enter to confirm or Esc to cancel.");
  return true;
}

bool editor_hot_field_commit_text(Studio *s, size_t index) {
  if (s->hot_edit_generation != s->hot_module.reload_generation) {
    studio_status(s, "Module reloaded. Select the field again.");
    return false;
  }
  const MtSdkStateSchema *schema =
      studio_hot_module_schema(&s->hot_module, &s->sdk2d_host);
  if (!schema || index >= schema->field_count) {
    studio_status(s, "Game field unavailable. Previous value kept.");
    return false;
  }
  const MtSdkFieldDesc *f = &schema->fields[index];
  MtSdkFieldValue value = {.type = f->type};
  bool valid = false;
  switch (f->type) {
  case MT_SDK_FIELD_I32:
    valid = parse_hot_i32(s->input, &value.as.i32);
    break;
  case MT_SDK_FIELD_U32:
    valid = parse_hot_u32(s->input, &value.as.u32);
    break;
  case MT_SDK_FIELD_F32:
    valid = parse_hot_f32(s->input, &value.as.f32);
    break;
  case MT_SDK_FIELD_BOOL:
    valid = parse_hot_bool(s->input, &value.as.b);
    break;
  default:
    break;
  }
  if (!valid) {
    studio_status(s, "Invalid game field value. Previous value kept.");
    return false;
  }
  if (!studio_hot_module_field_set(&s->hot_module, &s->sdk2d_host, index,
                                   &value)) {
    studio_status(s, "Game field update rejected. Previous value kept.");
    return false;
  }
  studio_status(s, "Game field updated.");
  return true;
}

void editor_finish_edit(Studio *s, bool commit) {
  if (!s->editing)
    return;
  if (s->edit_field >= STUDIO_HOT_FIELD_BASE) {
    if (commit)
      (void)editor_hot_field_commit_text(
          s, (size_t)(s->edit_field - STUDIO_HOT_FIELD_BASE));
    SDL_StopTextInput(s->window);
    s->editing = false;
    s->edit_field = -1;
    return;
  }
  bool updated = false;
  MtEditorNode *n = editor_selection(s);
  if (commit && n && editor_node_locked(s, n->id)) {
    studio_status(s, "Object or layer locked. Previous value kept.");
  } else if (commit && n) {
    if (s->edit_field < 0) {
      if (s->input[0] && !SDL_strpbrk(s->input, "|\r\n")) {
        SDL_strlcpy(n->name, s->input, sizeof(n->name));
        editor_mark_prefab_override(s, n->id, PREFAB_OVR_NAME);
        editor_record(s);
        updated = true;
        studio_status(s, "Object name updated.");
      } else {
        studio_status(s, "Invalid name. Previous name kept.");
      }
    } else {
      float value = 0.0f;
      if (!parse_number(s->input, &value)) {
        studio_status(s, "Invalid number. Previous value kept.");
      } else if ((s->edit_field == 2 || s->edit_field == 3) && value < 0.1f) {
        studio_status(s, "Scale must be at least 0.10. Previous value kept.");
      } else {
        if (s->edit_field == 4)
          value *= 0.017453293f;
        *editor_property(n, s->edit_field) = value;
        if (s->edit_field == 0 || s->edit_field == 1)
          editor_mark_prefab_override(s, n->id, PREFAB_OVR_POS);
        else if (s->edit_field == 2 || s->edit_field == 3)
          editor_mark_prefab_override(s, n->id, PREFAB_OVR_SCALE);
        else if (s->edit_field == 4)
          editor_mark_prefab_override(s, n->id, PREFAB_OVR_ROT);
        editor_record(s);
        updated = true;
        studio_status(s, "Property updated.");
      }
    }
  }
  if (updated && s->show_log && s->filter == 3)
    editor_diagnose_scene(s);
  SDL_StopTextInput(s->window);
  s->editing = false;
  s->edit_field = -1;
}

bool studio_add_unified_rule(Studio *s, const MtRuleEntry *entry) {
  if (!s || !entry || s->studio_rule_count >= STUDIO_RULES_MAX)
    return false;
  if (mt_rules_validate_entry(entry) != MT_SUCCESS)
    return false;
  if (s->edit)
    editor_rule_hist_push(s);
  StudioRule rule = {0};
  studio_rule_from_entry(entry, &rule);
  s->studio_rules[s->studio_rule_count++] = rule;
  s->offset = s->studio_rule_count;
  if (s->edit)
    editor_record(s);
  return true;
}

void editor_add_contact_rule(Studio *s, StudioEffect effect) {
  const MtEditorNode *source = editor_selection(s);
  if (!source) {
    studio_status(s, "Select an object before adding a collide rule.");
    return;
  }
  if (s->studio_rule_count >= STUDIO_RULES_MAX) {
    studio_status(s, "Project rule limit reached.");
    return;
  }
  const MtEditorNode *target = NULL;
  for (size_t k = s->app.scene.count; k > 0; --k) {
    if (s->app.scene.nodes[k - 1].id != source->id) {
      target = &s->app.scene.nodes[k - 1];
      break;
    }
  }
  if (!target) {
    studio_status(s, "Add a second object to the scene as collide target.");
    return;
  }
  const char *audio_payload = NULL;
  MtRulePreset preset = MT_RULE_PRESET_COLLIDE_SCORE;
  if (effect == SR_ACT_PLAY_AUDIO) {
    for (int m = 0; m < s->count; ++m) {
      if (s->media[m].audio && !s->media[m].broken) {
        audio_payload = s->media[m].path;
        break;
      }
    }
    if (!audio_payload || !audio_payload[0]) {
      studio_status(s, "Add a WAV asset before creating a hit audio rule.");
      return;
    }
    preset = MT_RULE_PRESET_COLLIDE_AUDIO;
  } else if (effect == SR_ACT_ADD_SCORE) {
    preset = MT_RULE_PRESET_COLLIDE_SCORE;
  } else if (effect == SR_ACT_COLLECT) {
    preset = MT_RULE_PRESET_COLLIDE_COLLECT;
  } else if (effect == SR_ACT_SET_VAR) {
    preset = MT_RULE_PRESET_COLLIDE_SET_VAR;
  } else if (effect == SR_ACT_IF_VAR_SCENE) {
    preset = MT_RULE_PRESET_COLLIDE_IF_SCENE;
  } else if (effect == SR_ACT_FSM_TRIGGER) {
    preset = MT_RULE_PRESET_COLLIDE_FSM;
  } else if (effect == SR_ACT_CALL_SCRIPT) {
    preset = MT_RULE_PRESET_COLLIDE_SCRIPT;
  } else {
    studio_status(s, "Unsupported rule effect.");
    return;
  }
  MtRuleEntry entry = {0};
  if (mt_rules_build_preset(preset,
                            (MtRulePresetSpec){.source_id = source->id,
                                               .target_id = target->id,
                                               .payload = audio_payload},
                            &entry) != MT_SUCCESS ||
      !studio_add_unified_rule(s, &entry)) {
    studio_status(s, "Invalid rule configuration rejected.");
    return;
  }
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "%s · on collide with %s: %s", source->name,
               target->name,
               effect == SR_ACT_ADD_SCORE      ? "+10 score"
               : effect == SR_ACT_COLLECT      ? "collect target"
               : effect == SR_ACT_SET_VAR      ? "set var keys+=1"
               : effect == SR_ACT_IF_VAR_SCENE ? "if keys>=1 restart"
               : effect == SR_ACT_FSM_TRIGGER  ? "FSM trigger Move"
               : effect == SR_ACT_CALL_SCRIPT  ? "call script"
                                               : "play audio");
  studio_status(s, msg);
}

void editor_rule_hist_push(Studio *s) {
  if (s->edit->rule_hist_count >= 16) {
    for (int k = 0; k < 15; ++k)
      s->edit->rule_hist[k] = s->edit->rule_hist[k + 1];
    s->edit->rule_hist_count = 15;
  }
  RuleSnap *snap = &s->edit->rule_hist[s->edit->rule_hist_count++];
  snap->count = s->studio_rule_count;
  for (int k = 0; k < s->studio_rule_count; ++k)
    snap->items[k] = s->studio_rules[k];
}

void editor_rule_undo(Studio *s) {
  if (s->edit->rule_hist_count <= 0) {
    studio_status(s, "No rule changes to undo.");
    return;
  }
  const RuleSnap *snap = &s->edit->rule_hist[--s->edit->rule_hist_count];
  s->studio_rule_count = snap->count;
  for (int k = 0; k < snap->count; ++k)
    s->studio_rules[k] = snap->items[k];
  if (s->studio_rule_count <= 0) {
    s->edit->selected_rule = -1;
    s->edit->rule_editor_open = false;
  } else if (s->edit->selected_rule >= s->studio_rule_count) {
    s->edit->selected_rule = s->studio_rule_count - 1;
  }
  studio_sys_hist_push(s);
  studio_status(s, "Undid rule change.");
}

void editor_adjust_rule(Studio *s, int index, bool increase) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->trigger == SR_TRIG_INPUT && rule->effect == SR_ACT_MOVE) {
    const float next = rule->speed + (increase ? 1.0f : -1.0f);
    if (!isfinite(next) || next <= 0 || next == rule->speed) {
      studio_status(s, "Cannot adjust speed by 1 u/s in this direction.");
      return;
    }
    editor_rule_hist_push(s);
    rule->speed = next;
    editor_record(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "Move speed: %.1f u/s", (double)next);
    studio_status(s, msg);
  } else if (rule->trigger == SR_TRIG_TIMER &&
             rule->effect == SR_ACT_SWITCH_SCENE) {
    const uint32_t ms = rule->interval_ms;
    if (increase ? ms > UINT32_MAX - 100 : ms <= 100) {
      studio_status(s, "Cannot adjust interval by 100 ms in this direction.");
      return;
    }
    editor_rule_hist_push(s);
    rule->interval_ms = increase ? ms + 100 : ms - 100;
    editor_record(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "Scene switch interval: %u ms",
                 rule->interval_ms);
    studio_status(s, msg);
  }
}

void editor_cycle_rule_source(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->trigger == SR_TRIG_TIMER)
    return;
  const MtEditorScene *sc = &s->app.scene;
  size_t cur = sc->count;
  for (size_t k = 0; k < sc->count; ++k)
    if (sc->nodes[k].id == rule->source_id)
      cur = k;
  for (size_t step = 1; step <= sc->count; ++step) {
    const size_t cand =
        (cur == sc->count ? step - 1 : (cur + step) % sc->count);
    const MtEditorNode *n = &sc->nodes[cand];
    if (n->id != rule->source_id &&
        (rule->trigger != SR_TRIG_COLLIDE || n->id != rule->target_id)) {
      editor_rule_hist_push(s);
      rule->source_id = n->id;
      editor_record(s);
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Rule source: %s", n->name);
      studio_status(s, msg);
      return;
    }
  }
  studio_status(s, "No other source object available.");
}

void editor_cycle_rule_target(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->trigger != SR_TRIG_COLLIDE)
    return;
  const MtEditorScene *sc = &s->app.scene;
  size_t cur = sc->count;
  for (size_t k = 0; k < sc->count; ++k)
    if (sc->nodes[k].id == rule->target_id)
      cur = k;
  for (size_t step = 1; step <= sc->count; ++step) {
    const size_t cand =
        (cur == sc->count ? step - 1 : (cur + step) % sc->count);
    const MtEditorNode *n = &sc->nodes[cand];
    if (n->id != rule->source_id && n->id != rule->target_id) {
      editor_rule_hist_push(s);
      rule->target_id = n->id;
      editor_record(s);
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Rule target: %s", n->name);
      studio_status(s, msg);
      return;
    }
  }
  studio_status(s, "No other target object available.");
}

void editor_cycle_rule_audio(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->effect != SR_ACT_PLAY_AUDIO)
    return;
  int cur = -1;
  for (int k = 0; k < s->count; ++k)
    if (s->media[k].audio && !s->media[k].broken &&
        SDL_strcmp(s->media[k].path, rule->payload) == 0)
      cur = k;
  for (int step = 1; step <= s->count; ++step) {
    const int cand = cur < 0 ? step - 1 : (cur + step) % s->count;
    if (s->media[cand].audio && !s->media[cand].broken &&
        SDL_strcmp(s->media[cand].path, rule->payload) != 0) {
      editor_rule_hist_push(s);
      SDL_strlcpy(rule->payload, s->media[cand].path, sizeof(rule->payload));
      editor_record(s);
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Rule audio: %s", s->media[cand].name);
      studio_status(s, msg);
      return;
    }
  }
  studio_status(s, "No other WAV asset available.");
}

void editor_cycle_rule_scene(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->effect != SR_ACT_SWITCH_SCENE)
    return;
  if (!s->has_project || s->edit->project_scene_count < 1) {
    studio_status(s, "No other scene available.");
    return;
  }
  const char *next = "restart";
  if (SDL_strcmp(rule->payload, "restart") == 0)
    next = s->edit->scenes[0];
  else if (SDL_strncmp(rule->payload, "scenes/", 7) == 0) {
    for (int k = 0; k + 1 < s->edit->project_scene_count; k++)
      if (SDL_strcmp(rule->payload + 7, s->edit->scenes[k]) == 0) {
        next = s->edit->scenes[k + 1];
        break;
      }
  }
  editor_rule_hist_push(s);
  if (SDL_strcmp(next, "restart") == 0)
    SDL_strlcpy(rule->payload, next, sizeof rule->payload);
  else
    SDL_snprintf(rule->payload, sizeof rule->payload, "scenes/%s", next);
  editor_record(s);
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "Target scene: %s",
               SDL_strcmp(rule->payload, "restart") == 0 ? "Restart"
                                                         : rule->payload);
  studio_status(s, msg);
}

void editor_delete_rule(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  editor_rule_hist_push(s);
  for (int j = index; j + 1 < s->studio_rule_count; ++j)
    s->studio_rules[j] = s->studio_rules[j + 1];
  --s->studio_rule_count;
  if (s->edit) {
    if (s->studio_rule_count <= 0) {
      s->edit->selected_rule = -1;
      s->edit->rule_editor_open = false;
    } else if (s->edit->selected_rule >= s->studio_rule_count) {
      s->edit->selected_rule = s->studio_rule_count - 1;
    }
  }
  editor_record(s);
  studio_status(s, "Rule deleted.");
}

/**
 * @brief Bir nesnenin düğüm veya katman kilidiyle kilitli olup olmadığını
 * döndürür.
 * @param s Aktif stüdyo durumu.
 * @param id Denetlenecek nesne kimliği.
 * @return Nesne kilitliyse true, aksi halde false.
 */
bool editor_node_locked(const Studio *s, uint64_t id) {
  return studio_is_locked(s, id) || studio_node_layer_locked(s, id);
}

/**
 * @brief Verilen başlangıç konumunu ızgaraya hizalayıp (dx, dy) yönünde
 * grid_size adımı kaydırır ve hedef hücreyi hizalar.
 * @param origin Başlangıç dünya konumu.
 * @param dx X yönü adım çarpanı (-1, 0 veya +1).
 * @param dy Y yönü adım çarpanı (-1, 0 veya +1).
 * @param grid_size Pozitif ızgara adım boyutu.
 * @param out Hesaplanan hizalı hedef konum.
 * @return Hesaplama geçerliyse true, aksi halde false.
 */
bool editor_cmd_snap_step_pos(MtVec2 origin, float dx, float dy,
                              float grid_size, MtVec2 *out) {
  if (!out || !isfinite(origin.x) || !isfinite(origin.y) ||
      !isfinite(grid_size) || grid_size <= 0.0f)
    return false;
  MtVec2 base = origin;
  if (mt_editor_snap_grid(origin, grid_size, &base) != MT_SUCCESS)
    return false;
  MtVec2 target = {base.x + dx * grid_size, base.y + dy * grid_size};
  if (mt_editor_snap_grid(target, grid_size, &target) != MT_SUCCESS)
    return false;
  if (dx != 0.0f && fabsf(target.x - base.x) < grid_size * 0.5f)
    target.x = base.x + dx * grid_size;
  if (dy != 0.0f && fabsf(target.y - base.y) < grid_size * 0.5f)
    target.y = base.y + dy * grid_size;
  if (target.x == 0.0f)
    target.x = 0.0f;
  if (target.y == 0.0f)
    target.y = 0.0f;
  *out = target;
  return true;
}

void editor_duplicate_selected(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot duplicate objects while playing.");
    return;
  }
  if (s->app.selected >= s->app.scene.count) {
    studio_status(s, "Select an object to duplicate.");
    return;
  }
  const MtEditorNode *src = &s->app.scene.nodes[s->app.selected];
  uint64_t new_id = s->app.next_id ? s->app.next_id : 1;
  size_t i = 0;
  while (i < s->app.scene.count) {
    if (s->app.scene.nodes[i++].id == new_id) {
      new_id = new_id == UINT64_MAX ? 1 : new_id + 1;
      i = 0;
    }
  }
  MtEditorNode copy = *src;
  copy.id = new_id;
  if (s->app.grid_snap) {
    if (!editor_cmd_snap_step_pos(src->transform.translation, 1.0f, -1.0f,
                                  s->app.grid_size,
                                  &copy.transform.translation)) {
      studio_status(s, "Failed to snap duplicated object to grid.");
      return;
    }
  } else {
    copy.transform.translation.x += 0.35f;
    copy.transform.translation.y -= 0.25f;
  }
  char base[MT_SCENE_NODE_NAME_MAX];
  SDL_strlcpy(base, copy.name, sizeof(base));
  const size_t max_base = sizeof(copy.name) - 6;
  if (SDL_strlen(base) > max_base) {
    size_t cut = max_base;
    while (cut > 0 && ((unsigned char)base[cut] & 0xc0U) == 0x80U)
      --cut;
    base[cut] = '\0';
  }
  SDL_snprintf(copy.name, sizeof(copy.name), "%s Copy", base);
  const size_t prev_count = s->app.scene.count;
  if (mt_editor_scene_add(&s->app.scene, copy) != MT_SUCCESS) {
    studio_status(s, "Failed to duplicate object.");
    return;
  }
  if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS) {
    s->app.scene.count = prev_count;
    studio_status(s, "Failed to record duplicate in history.");
    return;
  }
  s->app.next_id = new_id == UINT64_MAX ? 1 : new_id + 1;
  studio_sel_clear(s);
  s->app.selected = s->app.scene.count - 1U;
  s->row = SDL_max(0, (int)s->app.scene.count - 1);
  s->picking_parent = false;
  if (s->has_project)
    (void)studio_autosave_write(s);
  studio_status(s, "Object duplicated.");
}

void editor_reorder_selected_cmd(Studio *s, StudioZOrderOp op) {
  studio_gizmo_cancel(s, false);
  if (s->app.playing) {
    studio_status(s, "Cannot reorder objects while playing.");
    return;
  }
  if (s->app.scene.count < 2) {
    studio_status(s, "Object is already at draw order limit.");
    return;
  }
  if (s->multi_sel_count <= 1) {
    const MtEditorNode *n = editor_selection(s);
    if (!n)
      return;
    if (editor_node_locked(s, n->id)) {
      studio_status(s, "Cannot reorder locked object.");
      return;
    }
  } else if (studio_selected_movable_count(s) == 0) {
    studio_status(s, "Cannot reorder locked object.");
    return;
  }
  if (!studio_can_reorder_selected(s, op)) {
    studio_status(s, "Object is already at draw order limit.");
    return;
  }
  const bool multi = s->multi_sel_count > 1;
  if (!studio_reorder_selected(s, op)) {
    studio_status(s, "Failed to reorder object.");
    return;
  }
  if (s->has_project)
    (void)studio_autosave_write(s);
  switch (op) {
  case STUDIO_ZORDER_BACK:
    studio_status(s, multi ? "Sent selected objects to back."
                           : "Sent object to back.");
    break;
  case STUDIO_ZORDER_BACKWARD:
    studio_status(s, multi ? "Moved selected objects backward."
                           : "Moved object backward.");
    break;
  case STUDIO_ZORDER_FORWARD:
    studio_status(s, multi ? "Moved selected objects forward."
                           : "Moved object forward.");
    break;
  case STUDIO_ZORDER_FRONT:
    studio_status(s, multi ? "Brought selected objects to front."
                           : "Brought object to front.");
    break;
  }
}

void editor_toggle_selected_visible(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot change visibility while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    bool any_visible = false;
    int affected = 0;
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      const MtEditorNode *n = &s->app.scene.nodes[i];
      if (studio_is_selected(s, n->id) && !editor_node_locked(s, n->id)) {
        if (n->visible)
          any_visible = true;
        ++affected;
      }
    }
    if (affected == 0)
      return;
    const bool next_vis = !any_visible;
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      MtEditorNode *n = &s->app.scene.nodes[i];
      if (studio_is_selected(s, n->id) && !editor_node_locked(s, n->id))
        n->visible = next_vis;
    }
    editor_record(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "%d objects %s.", affected,
                 next_vis ? "shown" : "hidden");
    studio_status(s, msg);
    return;
  }
  MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  n->visible = !n->visible;
  editor_mark_prefab_override(s, n->id, PREFAB_OVR_VISIBLE);
  editor_record(s);
  studio_status(s, n->visible ? "Object shown." : "Object hidden.");
}

void editor_rotate_selected_step(Studio *s, float deg) {
  if (s->app.playing) {
    studio_status(s, "Cannot rotate objects while playing.");
    return;
  }
  MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  if (editor_node_locked(s, n->id)) {
    studio_status(s, "Cannot rotate locked object.");
    return;
  }
  n->transform.radians += deg * (3.14159265f / 180.0f);
  editor_mark_prefab_override(s, n->id, PREFAB_OVR_ROT);
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Object rotated (%.0f°).",
               (double)(n->transform.radians * (180.0f / 3.14159265f)));
  studio_status(s, msg);
}

void editor_reset_selected_transform(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot reset transform while playing.");
    return;
  }
  MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  if (editor_node_locked(s, n->id)) {
    studio_status(s, "Cannot reset locked object.");
    return;
  }
  if (fabsf(n->transform.radians) < 1e-5f &&
      fabsf(n->transform.scale.x - 1.0f) < 1e-5f &&
      fabsf(n->transform.scale.y - 1.0f) < 1e-5f) {
    studio_status(s, "Rotation and scale are already default.");
    return;
  }
  n->transform.radians = 0.0f;
  n->transform.scale = (MtVec2){1.0f, 1.0f};
  editor_mark_prefab_override(s, n->id, PREFAB_OVR_SCALE);
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  studio_status(s, "Rotation and scale reset.");
}

static const char *asset_basename(const char *path) {
  if (!path)
    return "";
  const char *base = path;
  for (const char *p = path; *p; ++p) {
    if ((*p == '/' || *p == '\\') && p[1] != '\0')
      base = p + 1;
  }
  return base;
}

static const Media *pick_repair_media(const Studio *s, const char *broken_path,
                                      bool want_audio) {
  const char *base = asset_basename(broken_path);
  if (base[0]) {
    for (int i = s->builtin_count; i < s->count; ++i) {
      const Media *m = &s->media[i];
      if (!m->broken && m->audio == want_audio &&
          SDL_strcasecmp(asset_basename(m->path), base) == 0)
        return m;
    }
    for (int i = 0; i < s->builtin_count; ++i) {
      const Media *m = &s->media[i];
      if (!m->broken && m->audio == want_audio &&
          SDL_strcasecmp(asset_basename(m->path), base) == 0)
        return m;
    }
  }
  for (int i = s->builtin_count; i < s->count; ++i) {
    if (!s->media[i].broken && s->media[i].audio == want_audio)
      return &s->media[i];
  }
  for (int i = 0; i < s->builtin_count; ++i) {
    if (!s->media[i].broken && s->media[i].audio == want_audio)
      return &s->media[i];
  }
  return NULL;
}

void editor_rebind_selected_asset(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot rebind sprite while playing.");
    return;
  }
  MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  if (editor_node_locked(s, n->id)) {
    studio_status(s, "Unlock the object or layer before rebinding.");
    return;
  }
  const Media *current = studio_find(s, n->asset);
  if (current && !current->broken && !current->audio) {
    studio_status(s, "The selected sprite is already available.");
    return;
  }
  const Media *pick = pick_repair_media(s, n->asset, false);
  if (!pick) {
    studio_status(s, "No valid sprite available to rebind.");
    return;
  }
  SDL_strlcpy(n->asset, pick->path, sizeof(n->asset));
  editor_mark_prefab_override(s, n->id, PREFAB_OVR_ASSET);
  editor_record(s);
  if (s->show_log && s->filter == 3)
    editor_diagnose_scene(s);
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Sprite rebound: %s", pick->path);
  studio_status(s, msg);
}

int editor_repair_missing_assets(Studio *s) {
  if (!s)
    return 0;
  if (s->app.playing) {
    studio_status(s, "Cannot repair assets while playing.");
    return 0;
  }
  int repaired = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->asset[0])
      continue;
    Media *m = studio_find(s, n->asset);
    if (!m || m->broken || m->audio) {
      const Media *pick = pick_repair_media(s, n->asset, false);
      if (pick) {
        SDL_strlcpy(n->asset, pick->path, sizeof n->asset);
        editor_mark_prefab_override(s, n->id, PREFAB_OVR_ASSET);
        repaired++;
      }
    }
  }
  for (int c = 0; c < s->anim_bank.count; ++c) {
    StudioAnimClip *clip = &s->anim_bank.clips[c];
    for (size_t j = 0; j < clip->count; ++j) {
      StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind != STUDIO_ANIM_SRC_PNG_PATH || !src->data.png.path[0])
        continue;
      Media *m = studio_find(s, src->data.png.path);
      if (!m || m->broken || m->audio || !m->texture.id) {
        const Media *pick = pick_repair_media(s, src->data.png.path, false);
        if (pick) {
          SDL_strlcpy(src->data.png.path, pick->path,
                      sizeof src->data.png.path);
          repaired++;
        }
      }
    }
  }
  for (int r = 0; r < s->studio_rule_count; ++r) {
    StudioRule *rule = &s->studio_rules[r];
    if (rule->effect != SR_ACT_PLAY_AUDIO || !rule->payload[0])
      continue;
    Media *m = studio_find(s, rule->payload);
    if (!m || m->broken || !m->audio) {
      const Media *pick = pick_repair_media(s, rule->payload, true);
      if (pick) {
        SDL_strlcpy(rule->payload, pick->path, sizeof rule->payload);
        repaired++;
      }
    }
  }
  for (int q = 0; q < s->audio_mixer.cue_count; ++q) {
    StudioAudioCue *cue = &s->audio_mixer.cues[q];
    if (!cue->asset_path[0])
      continue;
    Media *m = studio_find(s, cue->asset_path);
    if (!m || m->broken || !m->audio) {
      const Media *pick = pick_repair_media(s, cue->asset_path, true);
      if (pick) {
        SDL_strlcpy(cue->asset_path, pick->path, sizeof cue->asset_path);
        repaired++;
      }
    }
  }
  for (int u = 0; u < s->game_ui.count; ++u) {
    StudioUiWidget *w = &s->game_ui.items[u];
    if (w->kind != STUDIO_UI_IMAGE || !w->text[0])
      continue;
    Media *m = studio_find(s, w->text);
    if (!m || m->broken || m->audio) {
      const Media *pick = pick_repair_media(s, w->text, false);
      if (pick) {
        SDL_strlcpy(w->text, pick->path, sizeof w->text);
        repaired++;
      }
    }
  }
  if (repaired > 0) {
    editor_record(s);
    editor_diagnose_scene(s);
    char msg[96];
    SDL_snprintf(msg, sizeof msg, "Repaired %d broken asset reference(s).",
                 repaired);
    studio_status(s, msg);
  } else {
    editor_diagnose_scene(s);
    studio_status(s, "No broken asset references to repair.");
  }
  return repaired;
}

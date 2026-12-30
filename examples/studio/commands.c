#include "editor_internal.h"
#include "outliner.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void push_diag(Studio *s, uint64_t node_id, const char *text) {
  if (s->edit->diag_count >= DIAG_MAX) {
    for (int i = 1; i < DIAG_MAX; ++i)
      s->edit->diags[i - 1] = s->edit->diags[i];
    s->edit->diag_count = DIAG_MAX - 1;
  }
  DiagEntry *e = &s->edit->diags[s->edit->diag_count++];
  e->node_id = node_id;
  SDL_strlcpy(e->message, text, sizeof(e->message));
}

static MtEditorNode *find_node_by_id(MtEditorScene *scene, uint64_t id) {
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

static void diagnose_rules(Studio *s) {
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    char msg[128];
    if (r->trigger < SR_TRIG_INPUT || r->trigger > SR_TRIG_TIMER ||
        r->effect < SR_ACT_MOVE || r->effect > SR_ACT_FSM_TRIGGER) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Invalid rule type", i + 1);
      push_diag(s, r->source_id, msg);
      continue;
    }
    if (r->source_id != 0 && !find_node_by_id(&s->app.scene, r->source_id)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken source object #%llu",
                   i + 1, (unsigned long long)r->source_id);
      push_diag(s, 0, msg);
    }
    if (r->trigger == SR_TRIG_COLLIDE &&
        !find_node_by_id(&s->app.scene, r->target_id)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken target object #%llu",
                   i + 1, (unsigned long long)r->target_id);
      push_diag(s, r->source_id, msg);
    }
    if (r->effect == SR_ACT_PLAY_AUDIO) {
      Media *m = studio_find(s, r->payload);
      if (!m || !m->audio || m->broken) {
        SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken audio asset: %s",
                     i + 1, r->payload);
        push_diag(s, r->source_id, msg);
      }
    }
    if (r->trigger == SR_TRIG_TIMER && r->interval_ms == 0) {
      SDL_snprintf(msg, sizeof(msg),
                   "Rule #%d · Zero-duration infinite loop rejected", i + 1);
      push_diag(s, r->source_id, msg);
    }
  }
}

static void diagnose_anim(Studio *s) {
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    const MtEditorNode *node = find_node_by_id(&s->app.scene, clip->node_id);
    char msg[128];
    if (!node) {
      SDL_snprintf(msg, sizeof(msg), "Animation clip · Broken object #%llu",
                   (unsigned long long)clip->node_id);
      push_diag(s, 0, msg);
      continue;
    }
    if (clip->count == 0) {
      SDL_snprintf(msg, sizeof(msg), "#%llu %s · Empty animation clip",
                   (unsigned long long)node->id, node->name);
      push_diag(s, node->id, msg);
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
          push_diag(s, node->id, msg);
        } else if (m->broken || m->audio || !m->texture.id) {
          SDL_snprintf(
              msg, sizeof(msg), "#%llu %s · Broken animation frame: %s",
              (unsigned long long)node->id, node->name, src->data.png.path);
          push_diag(s, node->id, msg);
        }
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const StudioAtlas *at =
            studio_atlas_find(s, src->data.atlas.atlas_path);
        if (!at) {
          SDL_snprintf(msg, sizeof(msg), "#%llu %s · Missing atlas: %s",
                       (unsigned long long)node->id, node->name,
                       src->data.atlas.atlas_path);
          push_diag(s, node->id, msg);
        } else if (at->broken) {
          SDL_snprintf(msg, sizeof(msg), "#%llu %s · Broken atlas (%s): %s",
                       (unsigned long long)node->id, node->name, at->name,
                       at->error[0] ? at->error : "invalid format");
          push_diag(s, node->id, msg);
        } else if (!studio_atlas_find_frame(s, src->data.atlas.atlas_path,
                                            src->data.atlas.frame_id)) {
          SDL_snprintf(msg, sizeof(msg),
                       "#%llu %s · Missing atlas frame: %s#%s",
                       (unsigned long long)node->id, node->name, at->name,
                       src->data.atlas.frame_id);
          push_diag(s, node->id, msg);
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
      push_diag(s, 0, msg);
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
        push_diag(s, n->id, msg);
      } else if (m->broken) {
        SDL_snprintf(msg, sizeof(msg), "#%llu %s · Broken asset: %s",
                     (unsigned long long)n->id, n->name, n->asset);
        push_diag(s, n->id, msg);
      }
    }
    const MtTransform2 t = n->transform;
    if (!isfinite(t.translation.x) || !isfinite(t.translation.y) ||
        !isfinite(t.scale.x) || !isfinite(t.scale.y) || !isfinite(t.radians) ||
        fabsf(t.scale.x) < 0.05f || fabsf(t.scale.y) < 0.05f) {
      SDL_snprintf(msg, sizeof(msg), "#%llu %s · Invalid transform data",
                   (unsigned long long)n->id, n->name);
      push_diag(s, n->id, msg);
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
      push_diag(s, 0, msg);
    }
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
    const MtEditorNode *n = find_node_by_id(&s->app.scene, cur);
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

static void reconcile_selection(Studio *s, uint64_t preferred_id);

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
      reconcile_selection(s, prev_id);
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
  if (cmd == MT_ECMD_ADD_RULE && s->app.playing) {
    studio_status(s, "Cannot add rules while playing.");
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
        s->replay.last_state_hash = studio_replay_runtime_hash(
            &s->app.preview.runtime, s->app.preview_score);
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
    studio_anim_runtime_start(s);
    studio_timeline_runtime_start(s);
    s->rule_vars.count = 0;
    s->rule_break_hit = 0;
    studio_physics_runtime_start(s);
    studio_input_map_reset_runtime(&s->input_map);
    if (s->camera2d.follow_node_id == 0)
      s->camera2d.pos = s->app.camera.position;
    studio_debug_set_paused(&s->live_debugger, false);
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

void editor_finish_edit(Studio *s, bool commit) {
  if (!s->editing)
    return;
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
  StudioRule rule = {.trigger = SR_TRIG_COLLIDE,
                     .effect = effect,
                     .source_id = source->id,
                     .target_id = target->id};
  if (effect == SR_ACT_PLAY_AUDIO) {
    for (int m = 0; m < s->count; ++m) {
      if (s->media[m].audio && !s->media[m].broken) {
        SDL_strlcpy(rule.payload, s->media[m].path, sizeof(rule.payload));
        break;
      }
    }
    if (!rule.payload[0]) {
      studio_status(s, "Add a WAV asset before creating a hit audio rule.");
      return;
    }
  } else if (effect == SR_ACT_SET_VAR) {
    SDL_strlcpy(rule.payload, "keys+=1", sizeof(rule.payload));
  } else if (effect == SR_ACT_IF_VAR_SCENE) {
    SDL_strlcpy(rule.payload, "keys>=1:restart", sizeof(rule.payload));
  } else if (effect == SR_ACT_FSM_TRIGGER) {
    SDL_strlcpy(rule.payload, "Move", sizeof(rule.payload));
  }
  s->studio_rules[s->studio_rule_count++] = rule;
  s->offset = s->studio_rule_count;
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "%s · on collide with %s: %s", source->name,
               target->name,
               effect == SR_ACT_ADD_SCORE      ? "+10 score"
               : effect == SR_ACT_COLLECT      ? "collect target"
               : effect == SR_ACT_SET_VAR      ? "set var keys+=1"
               : effect == SR_ACT_IF_VAR_SCENE ? "if keys>=1 restart"
               : effect == SR_ACT_FSM_TRIGGER  ? "FSM trigger Move"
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
static bool snap_step_pos(MtVec2 origin, float dx, float dy, float grid_size,
                          MtVec2 *out) {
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
    if (!snap_step_pos(src->transform.translation, 1.0f, -1.0f,
                       s->app.grid_size, &copy.transform.translation)) {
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

static void prune_multi_sel(Studio *s);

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

static void prune_multi_sel(Studio *s) {
  int dst = 0;
  for (int i = 0; i < s->multi_sel_count; ++i) {
    const uint64_t id = s->multi_sel[i];
    if (id == 0U)
      continue;
    bool dup = false;
    for (int k = 0; k < dst; ++k) {
      if (s->multi_sel[k] == id) {
        dup = true;
        break;
      }
    }
    if (dup)
      continue;
    bool found = false;
    for (size_t j = 0; j < s->app.scene.count; ++j) {
      if (s->app.scene.nodes[j].id == id && s->app.scene.nodes[j].visible &&
          !editor_node_locked(s, id)) {
        found = true;
        break;
      }
    }
    if (found)
      s->multi_sel[dst++] = id;
  }
  s->multi_sel_count = dst;
}

/**
 * @brief Sahne değişikliği (ör. Undo/Redo) sonrasında birincil ve çoklu seçimi
 * güncel nesne kimlikleriyle eşleştirir; silinmiş kimlikleri temizler.
 * @param s Aktif stüdyo durumu.
 * @param preferred_id Önceki birincil seçili nesne kimliği (yoksa 0).
 */
static void reconcile_selection(Studio *s, uint64_t preferred_id) {
  prune_multi_sel(s);
  size_t next_selected = SIZE_MAX;
  if (preferred_id != 0U) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (s->app.scene.nodes[i].id == preferred_id) {
        next_selected = i;
        break;
      }
    }
  }
  if (next_selected == SIZE_MAX && s->multi_sel_count > 0) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (s->app.scene.nodes[i].id == s->multi_sel[0]) {
        next_selected = i;
        break;
      }
    }
  }
  s->app.selected = next_selected;
  if (s->app.scene.count == 0)
    s->row = 0;
  if (s->anim_preview_node_id != 0U &&
      !find_node_by_id(&s->app.scene, s->anim_preview_node_id)) {
    s->anim_playing = false;
    s->anim_preview_node_id = 0U;
  }
}

bool editor_node_is_descendant_of(const MtEditorScene *sc, uint64_t node_id,
                                  uint64_t ancestor_id) {
  if (!sc || node_id == 0U || ancestor_id == 0U || node_id == ancestor_id)
    return false;
  uint64_t cur_id = node_id;
  for (size_t hops = 0; hops < sc->count; ++hops) {
    const MtEditorNode *cur = NULL;
    for (size_t i = 0; i < sc->count; ++i) {
      if (sc->nodes[i].id == cur_id) {
        cur = &sc->nodes[i];
        break;
      }
    }
    if (!cur || cur->parent_id == 0U)
      return false;
    if (cur->parent_id == ancestor_id)
      return true;
    cur_id = cur->parent_id;
  }
  return false;
}

bool editor_node_has_selected_ancestor(const Studio *s, uint64_t node_id) {
  const MtEditorScene *sc = &s->app.scene;
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *anc = &sc->nodes[i];
    if (!anc->visible || editor_node_locked(s, anc->id))
      continue;
    if (studio_is_selected(s, anc->id) &&
        editor_node_is_descendant_of(sc, node_id, anc->id))
      return true;
  }
  return false;
}

void editor_toggle_select_index(Studio *s, size_t idx) {
  if (idx >= s->app.scene.count)
    return;
  const MtEditorNode *target = &s->app.scene.nodes[idx];
  const bool was_in_multi = studio_is_selected(s, target->id);
  if (!was_in_multi) {
    if (!target->visible) {
      studio_status(s, "Cannot add hidden object to selection.");
      return;
    }
    if (editor_node_locked(s, target->id)) {
      studio_status(s, "Cannot add locked object to selection.");
      return;
    }
  }
  if (s->multi_sel_count == 0 && s->app.selected < s->app.scene.count) {
    if (s->app.selected == idx) {
      s->app.selected = SIZE_MAX;
      studio_sel_clear(s);
      studio_status(s, "Selection cleared.");
      return;
    }
    studio_sel_toggle(s, s->app.scene.nodes[s->app.selected].id);
  }
  studio_sel_toggle(s, target->id);
  if (studio_is_selected(s, target->id)) {
    s->app.selected = idx;
  } else if (s->multi_sel_count > 0) {
    s->app.selected = SIZE_MAX;
    for (size_t j = 0; j < s->app.scene.count; ++j) {
      if (s->app.scene.nodes[j].id == s->multi_sel[0]) {
        s->app.selected = j;
        break;
      }
    }
  } else {
    s->app.selected = SIZE_MAX;
    studio_status(s, "Selection cleared.");
    return;
  }
  if (s->multi_sel_count > 1) {
    char msg[64];
    SDL_snprintf(msg, sizeof(msg), "%d objects selected.", s->multi_sel_count);
    studio_status(s, msg);
  }
}

static bool tree_group_eligible(const Studio *s, const MtEditorNode *node) {
  return node->visible && studio_node_layer_visible(s, node->id) &&
         !editor_node_locked(s, node->id);
}

// direction == 0 aramadan sonra ilk eşleşmeyi seçer.
void editor_focus_tree(Studio *s, int direction, bool extend) {
  if (s->app.playing)
    return;
  const MtEditorScene *scene = &s->app.scene;
  const int count = studio_tree_rows(s, scene);
  if (count <= 0) {
    if (count < 0)
      studio_status(s, "Unable to build the scene tree.");
    else if (direction == 0)
      studio_status(s, "No matching objects.");
    return;
  }
  const TreeWorkspace *rows = s->tree_workspace;
  int current = -1;
  if (direction != 0) {
    for (int i = 0; i < count; ++i) {
      if ((size_t)rows[i].row.index == s->app.selected) {
        current = i;
        break;
      }
    }
  }
  int row = current;
  for (int i = 0; i < count; ++i) {
    if (direction < 0)
      row = row <= 0 ? count - 1 : row - 1;
    else
      row = row == count - 1 ? 0 : row + 1;
    const size_t next = (size_t)rows[row].row.index;
    const MtEditorNode *node = &scene->nodes[next];
    if (!extend) {
      studio_sel_clear(s);
      s->app.selected = next;
    } else {
      if (row == current || !tree_group_eligible(s, node))
        continue;
      if (current < 0 ||
          !tree_group_eligible(s, &scene->nodes[s->app.selected])) {
        studio_sel_clear(s);
        s->app.selected = next;
      } else if (studio_is_selected(s, node->id)) {
        s->app.selected = next;
      } else {
        if (!studio_reserve_ids(
                &s->multi_sel, &s->multi_sel_capacity,
                s->multi_sel_count ? (size_t)s->multi_sel_count + 1 : 2)) {
          studio_status(s, "Not enough memory to extend selection.");
          return;
        }
        editor_toggle_select_index(s, next);
      }
    }
    s->reveal_tree_selection = true;
    return;
  }
  studio_status(s, "No other unlocked visible objects.");
}

void editor_select_all_visible(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot select all objects while playing.");
    return;
  }
  const int count = studio_tree_rows(s, &s->app.scene);
  if (count < 0 || !studio_reserve_ids(&s->multi_sel, &s->multi_sel_capacity,
                                       (size_t)count)) {
    studio_status(s, "Unable to select the scene tree.");
    return;
  }
  studio_sel_clear(s);
  size_t first = SIZE_MAX;
  for (int row = 0; row < count; ++row) {
    const size_t i = (size_t)s->tree_workspace[row].row.index;
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!tree_group_eligible(s, n))
      continue;
    s->multi_sel[s->multi_sel_count++] = n->id;
    if (first == SIZE_MAX)
      first = i;
  }
  if (s->app.selected >= s->app.scene.count ||
      !studio_is_selected(s, s->app.scene.nodes[s->app.selected].id))
    s->app.selected = first;
  s->reveal_tree_selection = true;
  char msg[64];
  SDL_snprintf(msg, sizeof(msg), "%d objects selected.", s->multi_sel_count);
  studio_status(s, msg);
}

void editor_nudge_selected(Studio *s, float dx, float dy) {
  if (s->app.playing) {
    studio_status(s, "Cannot move objects while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    const MtEditorNode *anchor = editor_selection(s);
    if (!anchor || !anchor->visible || editor_node_locked(s, anchor->id) ||
        !studio_is_selected(s, anchor->id)) {
      anchor = NULL;
      for (size_t i = 0; i < s->app.scene.count; ++i) {
        const MtEditorNode *m = &s->app.scene.nodes[i];
        if (m->visible && !editor_node_locked(s, m->id) &&
            studio_is_selected(s, m->id)) {
          anchor = m;
          break;
        }
      }
    }
    if (!anchor)
      return;
    MtVec2 delta = {dx * 0.25f, dy * 0.25f};
    if (s->app.grid_snap) {
      MtVec2 target = {0};
      if (!snap_step_pos(anchor->transform.translation, dx, dy,
                         s->app.grid_size, &target))
        return;
      delta = mt_vec2_sub(target, anchor->transform.translation);
    }
    if (studio_move_selected(s, delta)) {
      if (s->has_project)
        (void)studio_autosave_write(s);
      studio_status(s, "Selected objects moved.");
    } else {
      studio_status(s, "Failed to move selected objects.");
    }
    return;
  }
  MtEditorNode *n = editor_selection(s);
  if (!n || !n->visible)
    return;
  if (editor_node_locked(s, n->id)) {
    studio_status(s, "Cannot move locked object.");
    return;
  }
  const MtVec2 prev = n->transform.translation;
  MtVec2 next_pos = {prev.x + dx * 0.25f, prev.y + dy * 0.25f};
  if (s->app.grid_snap) {
    if (!snap_step_pos(prev, dx, dy, s->app.grid_size, &next_pos))
      return;
  }
  const MtVec2 shift = mt_vec2_sub(next_pos, prev);
  if (fabsf(shift.x) <= 1e-5f && fabsf(shift.y) <= 1e-5f)
    return;
  MtEditorScene next_sc = {0};
  mt_editor_scene_init(&next_sc);
  const uint64_t root_id = n->id;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode node = s->app.scene.nodes[i];
    if (node.id == root_id) {
      node.transform.translation = next_pos;
    } else if (node.visible && !editor_node_locked(s, node.id) &&
               editor_node_is_descendant_of(&s->app.scene, node.id, root_id)) {
      node.transform.translation.x += shift.x;
      node.transform.translation.y += shift.y;
      if (fabsf(node.transform.translation.x) < 1e-7f)
        node.transform.translation.x = 0.0f;
      if (fabsf(node.transform.translation.y) < 1e-7f)
        node.transform.translation.y = 0.0f;
    }
    if (mt_editor_scene_add(&next_sc, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next_sc);
      studio_status(s, "Failed to record move in history.");
      return;
    }
  }
  if (mt_editor_history_push(s->app.history, &next_sc, 0U) != MT_SUCCESS) {
    mt_editor_scene_free(&next_sc);
    studio_status(s, "Failed to record move in history.");
    return;
  }
  for (size_t i = 0; i < next_sc.count && i < s->app.scene.count; ++i) {
    const MtVec2 a = s->app.scene.nodes[i].transform.translation;
    const MtVec2 b = next_sc.nodes[i].transform.translation;
    if (fabsf(a.x - b.x) > 1e-5f || fabsf(a.y - b.y) > 1e-5f)
      editor_mark_prefab_override(s, next_sc.nodes[i].id, PREFAB_OVR_POS);
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next_sc;
  if (s->has_project)
    (void)studio_autosave_write(s);
  studio_status(s, "Object moved.");
}

/**
 * @brief Verilen nesne kimliğinin etkin tekli veya çoklu silme hedefinde
 * olup olmadığını döndürür.
 * @param s Aktif stüdyo durumu.
 * @param id Denetlenecek nesne kimliği.
 * @return Nesne silme hedefindeyse true, aksi halde false.
 */
static bool node_targeted_for_delete(const Studio *s, uint64_t id) {
  if (id == 0U)
    return false;
  if (s->multi_sel_count > 1)
    return studio_is_selected(s, id);
  const MtEditorNode *sel = s->app.selected < s->app.scene.count
                                ? &s->app.scene.nodes[s->app.selected]
                                : NULL;
  if (sel)
    return sel->id == id;
  return s->multi_sel_count == 1 && studio_is_selected(s, id);
}

void editor_delete_selected_nodes(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot delete objects while playing.");
    return;
  }
  MtEditorScene *sc = &s->app.scene;
  int removed = 0;
  int locked_skipped = 0;
  for (size_t i = 0; i < sc->count; ++i) {
    const uint64_t id = sc->nodes[i].id;
    if (!node_targeted_for_delete(s, id))
      continue;
    if (editor_node_locked(s, id))
      ++locked_skipped;
    else
      ++removed;
  }
  if (removed == 0) {
    if (locked_skipped > 0)
      studio_status(s, "Cannot delete locked object.");
    return;
  }
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  for (size_t i = 0; i < sc->count; ++i) {
    MtEditorNode node = sc->nodes[i];
    if (node_targeted_for_delete(s, node.id) && !editor_node_locked(s, node.id))
      continue;
    if (node.parent_id != 0U && node_targeted_for_delete(s, node.parent_id) &&
        !editor_node_locked(s, node.parent_id))
      node.parent_id = 0U;
    if (mt_editor_scene_add(&next, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      studio_status(s, "Failed to delete object.");
      return;
    }
  }
  if (mt_editor_history_push(s->app.history, &next, 0U) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    studio_status(s, "Failed to record deletion in history.");
    return;
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  s->picking_parent = false;
  studio_sel_clear(s);
  s->app.selected = SIZE_MAX;
  if (s->app.scene.count == 0)
    s->row = 0;
  if (s->anim_preview_node_id != 0U &&
      !find_node_by_id(&s->app.scene, s->anim_preview_node_id)) {
    s->anim_playing = false;
    s->anim_preview_node_id = 0U;
  }
  if (s->has_project)
    (void)studio_autosave_write(s);
  if (removed == 1) {
    studio_status(s, "Selected object deleted.");
  } else {
    char msg[64];
    SDL_snprintf(msg, sizeof(msg), "%d objects deleted.", removed);
    studio_status(s, msg);
  }
}

void editor_toggle_node_lock(Studio *s, size_t idx) {
  if (s->app.playing) {
    studio_status(s, "Cannot change lock while playing.");
    return;
  }
  if (idx >= s->app.scene.count)
    return;
  const uint64_t id = s->app.scene.nodes[idx].id;
  const bool next = !studio_is_locked(s, id);
  studio_set_locked(s, id, next);
  if (studio_is_locked(s, id) != next)
    return;
  if (next) {
    prune_multi_sel(s);
    if (s->multi_sel_count > 0 && s->app.selected == idx) {
      for (size_t j = 0; j < s->app.scene.count; ++j) {
        if (s->app.scene.nodes[j].id == s->multi_sel[0]) {
          s->app.selected = j;
          break;
        }
      }
    }
  }
  studio_status(s, next ? "Object locked." : "Object unlocked.");
}

void editor_lock_selected_nodes(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot change lock while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    if (!studio_reserve_ids(&s->locked_ids, &s->locked_ids_capacity,
                            (size_t)s->locked_count +
                                (size_t)s->multi_sel_count)) {
      studio_status(s, "Not enough memory to lock objects.");
      return;
    }
    int count = 0;
    for (int i = 0; i < s->multi_sel_count; ++i) {
      studio_set_locked(s, s->multi_sel[i], true);
      ++count;
    }
    prune_multi_sel(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "%d objects locked.", count);
    studio_status(s, msg);
    return;
  }
  editor_toggle_node_lock(s, s->app.selected);
}

void editor_save_selected_prefab(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot save prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0]) {
    studio_status(s, "Open a project before saving prefabs.");
    return;
  }
  const MtEditorNode *n = editor_selection(s);
  if (!n) {
    studio_status(s, "Select an object to save as prefab.");
    return;
  }
  char pdir[1100];
  if (SDL_snprintf(pdir, sizeof(pdir), "%s/prefabs", s->project_dir) >=
      (int)sizeof(pdir))
    return;
  (void)SDL_CreateDirectory(pdir);
  char slug[48];
  size_t k = 0;
  for (size_t i = 0; n->name[i] && k + 1 < sizeof(slug); ++i) {
    const unsigned char c = (unsigned char)n->name[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
        c == '-')
      slug[k++] = (char)c;
    else if (c >= 'A' && c <= 'Z')
      slug[k++] = (char)(c + 32);
    else if (c == ' ')
      slug[k++] = '_';
  }
  if (k == 0) {
    SDL_strlcpy(slug, "prefab", sizeof(slug));
  } else {
    slug[k] = '\0';
  }
  char rel[MT_SCENE_ASSET_PATH_MAX];
  char full[1200];
  if (SDL_snprintf(rel, sizeof(rel), "prefabs/%s.mtprefab", slug) >=
          (int)sizeof(rel) ||
      SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir, rel) >=
          (int)sizeof(full))
    return;
  StudioPrefab pf = {.scale = n->transform.scale,
                     .radians = n->transform.radians,
                     .hidden = !n->visible};
  SDL_strlcpy(pf.name, n->name, sizeof(pf.name));
  SDL_strlcpy(pf.asset, n->asset, sizeof(pf.asset));
  const StudioCollider *col =
      studio_physics_bank_find_const(&s->physics_bank, n->id);
  if (col && col->shape != STUDIO_COLLIDER_NONE) {
    pf.has_physics = true;
    pf.physics = *col;
    pf.physics.node_id = 0U;
  }
  if (!studio_prefab_save(&pf, full)) {
    studio_status(s, "Failed to save prefab.");
    return;
  }
  SDL_strlcpy(s->edit->last_prefab_path, rel,
              sizeof(s->edit->last_prefab_path));
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Prefab saved: %s", rel);
  studio_status(s, msg);
}

void editor_place_last_prefab(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot place prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0] || !s->edit->last_prefab_path[0]) {
    studio_status(s, "Save an object as a Prefab first.");
    return;
  }
  uint64_t root_id = 0U;
  if (!studio_prefab_instantiate(s, s->edit->last_prefab_path,
                                 (MtVec2){0.5f, 0.0f}, &root_id)) {
    studio_status(s, "Failed to place prefab object.");
    return;
  }
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == root_id) {
      s->app.selected = i;
      break;
    }
  }
  studio_sel_clear(s);
  editor_record(s);
  const MtEditorNode *placed = editor_selection(s);
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "Prefab placed: %s",
               placed ? placed->name : s->edit->last_prefab_path);
  studio_status(s, msg);
}

void editor_apply_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot apply prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0])
    return;
  const MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  StudioPrefabRef *ref = studio_prefab_ref_find(s, n->id);
  if (!ref) {
    studio_status(s, "Selected object is not linked to a Prefab.");
    return;
  }
  char full[1200];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                   ref->prefab_path) >= (int)sizeof(full))
    return;
  StudioPrefab existing = {0};
  const bool had_existing = studio_prefab_load(&existing, full);
  StudioPrefab pf = {.scale = n->transform.scale,
                     .radians = n->transform.radians,
                     .hidden = !n->visible};
  SDL_strlcpy(pf.name, n->name, sizeof(pf.name));
  SDL_strlcpy(pf.asset, n->asset, sizeof(pf.asset));
  if (had_existing && existing.child_prefab[0])
    SDL_strlcpy(pf.child_prefab, existing.child_prefab,
                sizeof(pf.child_prefab));
  const StudioCollider *col =
      studio_physics_bank_find_const(&s->physics_bank, n->id);
  if (col && col->shape != STUDIO_COLLIDER_NONE) {
    pf.has_physics = true;
    pf.physics = *col;
    pf.physics.node_id = 0U;
  }
  if (!studio_prefab_save(&pf, full)) {
    studio_status(s, "Failed to update source prefab.");
    return;
  }
  ref->override_mask = 0;
  SDL_strlcpy(s->edit->last_prefab_path, ref->prefab_path,
              sizeof(s->edit->last_prefab_path));
  (void)studio_prefab_sync(s);
  editor_record(s);
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Prefab updated and synced: %s",
               ref->prefab_path);
  studio_status(s, msg);
}

void editor_sync_prefabs_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot sync prefabs while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0]) {
    studio_status(s, "Open a project before syncing prefabs.");
    return;
  }
  if (s->prefab_ref_count <= 0) {
    studio_status(s, "No linked prefab instances in scene.");
    return;
  }
  const uint64_t before = studio_edit_hash(s);
  const int errs = studio_prefab_sync(s);
  if (studio_edit_hash(s) != before)
    editor_record(s);
  if (errs > 0) {
    s->filter = 3;
    s->show_log = true;
    s->hide_bottom = false;
    s->offset = 0;
    studio_apply_layout(s);
    char msg[128];
    SDL_snprintf(msg, sizeof(msg),
                 "Prefab sync found %d error(s). Check Diagnostics.", errs);
    studio_status(s, msg);
  } else {
    studio_status(s, "Prefab changes synced to scene.");
  }
}

void editor_reset_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot reset prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0])
    return;
  MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  StudioPrefabRef *ref = NULL;
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == n->id) {
      ref = &s->prefab_refs[i];
      break;
    }
  }
  if (!ref) {
    studio_status(s, "Selected object is not linked to a Prefab.");
    return;
  }
  char full[1200];
  StudioPrefab pf = {0};
  if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                   ref->prefab_path) >= (int)sizeof(full) ||
      !studio_prefab_load(&pf, full)) {
    char msg[128];
    SDL_snprintf(msg, sizeof(msg), "Broken prefab: %s", ref->prefab_path);
    push_diag(s, n->id, msg);
    s->filter = 3;
    s->show_log = true;
    s->hide_bottom = false;
    s->offset = 0;
    studio_apply_layout(s);
    studio_status(s, "Failed to read source prefab; object kept.");
    return;
  }
  SDL_strlcpy(n->name, pf.name, sizeof(n->name));
  SDL_strlcpy(n->asset, pf.asset, sizeof(n->asset));
  n->transform.scale = pf.scale;
  n->transform.radians = pf.radians;
  n->visible = !pf.hidden;
  if (pf.has_physics && pf.physics.shape != STUDIO_COLLIDER_NONE) {
    StudioCollider *col = studio_physics_bank_get_or_add(
        &s->physics_bank, n->id, n->transform.scale);
    if (col) {
      *col = pf.physics;
      col->node_id = n->id;
    }
  } else {
    studio_physics_bank_remove(&s->physics_bank, n->id);
  }
  ref->override_mask = 0;
  editor_record(s);
  studio_status(s, "Object reset to source Prefab values.");
}

void editor_detach_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot detach prefab while playing.");
    return;
  }
  MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == n->id) {
      for (int j = i + 1; j < s->prefab_ref_count; ++j)
        s->prefab_refs[j - 1] = s->prefab_refs[j];
      --s->prefab_ref_count;
      studio_status(s, "Object detached from Prefab.");
      return;
    }
  }
  studio_status(s, "Selected object is not linked to a Prefab.");
}

void editor_step_grid_size(Studio *s, int dir) {
  static const float kGridSizes[4] = {0.25f, 0.5f, 1.0f, 2.0f};
  int best = 1;
  float best_diff = fabsf(s->app.grid_size - kGridSizes[1]);
  for (int i = 0; i < 4; ++i) {
    const float d = fabsf(s->app.grid_size - kGridSizes[i]);
    if (d < best_diff) {
      best_diff = d;
      best = i;
    }
  }
  const int next = best + dir < 0 ? 0 : (best + dir > 3 ? 3 : best + dir);
  s->app.grid_size = kGridSizes[next];
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Grid step: %.2f units.",
               (double)s->app.grid_size);
  studio_status(s, msg);
}

void editor_align_selected_cmd(Studio *s, int mode) {
  studio_gizmo_cancel(s, false);
  if (s->app.playing) {
    studio_status(s, "Cannot align objects while playing.");
    return;
  }
  if (studio_selected_movable_count(s) < 2) {
    studio_status(s, "Select at least 2 unlocked objects to align.");
    return;
  }
  if (studio_align_selected(s, mode)) {
    static const char *const kAlignMsgs[6] = {
        "Aligned selected objects left.",
        "Aligned selected objects top.",
        "Aligned selected objects right.",
        "Aligned selected objects bottom.",
        "Aligned selected objects horizontally.",
        "Aligned selected objects vertically."};
    if (s->has_project)
      (void)studio_autosave_write(s);
    if (mode >= 0 && mode < 6)
      studio_status(s, kAlignMsgs[mode]);
  } else {
    studio_status(s, "Objects are already aligned.");
  }
}

void editor_move_rule_up(Studio *s, int index) {
  if (index <= 0 || index >= s->studio_rule_count)
    return;
  editor_rule_hist_push(s);
  const StudioRule tmp = s->studio_rules[index - 1];
  s->studio_rules[index - 1] = s->studio_rules[index];
  s->studio_rules[index] = tmp;
  studio_status(s, "Moved rule up.");
}

void editor_move_rule_down(Studio *s, int index) {
  if (index < 0 || index + 1 >= s->studio_rule_count)
    return;
  editor_rule_hist_push(s);
  const StudioRule tmp = s->studio_rules[index + 1];
  s->studio_rules[index + 1] = s->studio_rules[index];
  s->studio_rules[index] = tmp;
  studio_status(s, "Moved rule down.");
}

void editor_init_cursors(Studio *s) {
  if (!s)
    return;
  s->cursor_default = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
  s->cursor_ew = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
  s->cursor_ns = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
  s->active_cursor = 0;
}

void editor_free_cursors(Studio *s) {
  if (!s)
    return;
  if (s->cursor_default) {
    (void)SDL_SetCursor(s->cursor_default);
    SDL_DestroyCursor(s->cursor_default);
    s->cursor_default = NULL;
  }
  if (s->cursor_ew) {
    SDL_DestroyCursor(s->cursor_ew);
    s->cursor_ew = NULL;
  }
  if (s->cursor_ns) {
    SDL_DestroyCursor(s->cursor_ns);
    s->cursor_ns = NULL;
  }
  s->active_cursor = 0;
}

void editor_update_cursor(Studio *s) {
  if (!s || !s->window)
    return;
  int split = s->drag_split;
  if (!split && s->shell_menu == 0 && s->edit->pending == PENDING_NONE &&
      !s->gizmo.active && !s->pan && s->drag_asset < 0 && s->field < 0 &&
      !s->box_selecting && !s->app.dragging) {
    split = studio_splitter_hit(s, s->mouse);
  }
  const int want = (split == 1 || split == 2) ? 1 : (split == 3 ? 2 : 0);
  if (want == s->active_cursor)
    return;
  SDL_Cursor *cur = want == 1   ? s->cursor_ew
                    : want == 2 ? s->cursor_ns
                                : s->cursor_default;
  if (cur) {
    (void)SDL_SetCursor(cur);
    s->active_cursor = want;
  }
}

bool editor_save_layout_cfg(Studio *s) {
  if (!s || !s->edit->layout_cfg_path[0])
    return true;
  if (studio_layout_save(s, s->edit->layout_cfg_path))
    return true;
  studio_status(s, "Failed to save layout. Previous layout file kept.");
  return false;
}

void editor_toggle_shell_panel(Studio *s, int which) {
  switch (which) {
  case 1:
    s->show_perf_hud = !s->show_perf_hud;
    studio_status(s, s->show_perf_hud ? "Performance HUD shown."
                                      : "Performance HUD hidden.");
    break;
  case 8:
    studio_layout_reset(s);
    s->show_log = false;
    s->edit->diag_focus = false;
    if (editor_save_layout_cfg(s))
      studio_status(s, "Layout reset to default.");
    editor_update_cursor(s);
    break;
  case 9:
    s->hide_left = !s->hide_left;
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, s->hide_left ? "Outliner hidden." : "Outliner shown.");
    editor_update_cursor(s);
    break;
  case 10:
    s->hide_right = !s->hide_right;
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s,
                    s->hide_right ? "Inspector hidden." : "Inspector shown.");
    editor_update_cursor(s);
    break;
  case 11:
    if (s->show_log && !s->hide_bottom) {
      s->show_log = false;
      s->edit->diag_focus = false;
      if (s->filter == 3)
        s->filter = 0;
      if (editor_save_layout_cfg(s))
        studio_status(s, "Switched bottom panel to Content Drawer.");
      break;
    }
    s->hide_bottom = !s->hide_bottom;
    s->edit->diag_focus = false;
    if (!s->hide_bottom) {
      s->show_log = false;
      if (s->filter == 3)
        s->filter = 0;
    }
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, s->hide_bottom ? "Content Drawer hidden."
                                      : "Content Drawer shown.");
    editor_update_cursor(s);
    break;
  case 12:
    s->swap_sides = !s->swap_sides;
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, s->swap_sides ? "Swapped Outliner and Inspector sides."
                                     : "Restored default panel sides.");
    editor_update_cursor(s);
    break;
  default:
    break;
  }
}

void editor_toggle_shell_log(Studio *s) {
  if (s->hide_bottom) {
    s->hide_bottom = false;
    s->show_log = true;
    studio_apply_layout(s);
  } else {
    s->show_log = !s->show_log;
    if (!s->show_log) {
      s->edit->diag_focus = false;
      if (s->filter == 3)
        s->filter = 0;
    }
  }
  if (editor_save_layout_cfg(s))
    studio_status(s, s->show_log ? "Console opened." : "Console closed.");
  editor_update_cursor(s);
}

void editor_set_studio_tool(Studio *s, MtEditorTool tool) {
  studio_gizmo_cancel(s, false);
  mt_editor_app_set_tool(&s->app, tool);
  static const char *const kToolMsgs[3] = {
      "Tool: Select / Move.", "Tool: Tile Brush.", "Tool: Collision Brush."};
  if ((int)tool >= 0 && (int)tool < 3)
    studio_status(s, kToolMsgs[(int)tool]);
}

void editor_set_gizmo_mode(Studio *s, StudioGizmoMode mode) {
  if (s->app.playing) {
    studio_status(s, "Cannot change gizmo mode while playing.");
    return;
  }
  studio_gizmo_cancel(s, false);
  s->gizmo_mode = mode;
  if (s->app.tool != MT_ETOOL_SELECT)
    mt_editor_app_set_tool(&s->app, MT_ETOOL_SELECT);
  static const char *const kModeMsgs[3] = {
      "Gizmo: Move (W).", "Gizmo: Rotate (E).", "Gizmo: Scale (R)."};
  if ((int)mode >= 0 && (int)mode < 3)
    studio_status(s, kModeMsgs[(int)mode]);
}

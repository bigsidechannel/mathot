#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t timeline_x_to_ms(const Studio *s, float mouse_x,
                                 uint32_t dur_ms) {
  const MtRect r = s->tl_ruler_rect;
  const float inner_w = fmaxf(1.0f, r.width - 8.0f);
  const float t = SDL_clamp((mouse_x - (r.x + 4.0f)) / inner_w, 0.0f, 1.0f);
  uint32_t ms = (uint32_t)lroundf(t * (float)dur_ms);
  const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
  if (!s->tl_snap_off && !shift)
    ms = ((ms + 25U) / 50U) * 50U;
  return ms > dur_ms ? dur_ms : ms;
}

static void timeline_apply_scrub(Studio *s) {
  if (!s || s->app.playing)
    return;
  MtEditorNode *sel = editor_selection(s);
  if (!sel)
    return;
  const StudioNodeTimeline *nt =
      studio_timeline_bank_find_const(&s->timeline_bank, sel->id);
  if (nt)
    studio_timeline_apply_node(nt, s->tl_playhead_ms, sel);
}

static bool can_edit_selection(Studio *s) {
  const MtEditorNode *node = editor_selection(s);
  if (!node || s->app.playing)
    return false;
  if (editor_node_locked(s, node->id)) {
    studio_status(s, "Unlock the object or layer before editing.");
    return false;
  }
  return true;
}

void editor_activate(Studio *s, Hit h) {
  MtEditorApp *a = &s->app;
  const int i = h.index;
  if (a->playing && h.action != COMMAND && h.action != GRID &&
      h.action != CENTER && h.action != BACKDROP && h.action != PREVIEW_PAUSE &&
      h.action != PREVIEW_STEP && h.action != FILTER &&
      h.action != BROWSER_PREV && h.action != BROWSER_NEXT &&
      h.action != DIAG_JUMP && h.action != PROMPT_SAVE &&
      h.action != PROMPT_DISCARD && h.action != PROMPT_CANCEL &&
      h.action != SHELL_MENU && h.action != SHELL_PANEL &&
      h.action != SHELL_LOG && h.action != SHELL_SPEED &&
      h.action != SHELL_GIZMO && h.action != SHELL_HELP &&
      h.action != TREE_TOGGLE && h.action != INSPECTOR_CARD &&
      h.action != INSPECTOR_SCROLL && h.action != INSPECTOR_ANIM_EDIT &&
      h.action != BOTTOM_TAB && h.action != CONSOLE_VIEW &&
      h.action != FOLDER_SELECT && h.action != FOLDER_TOGGLE &&
      h.action != FOLDER_SCROLL && h.action != ANIM_SCROLL &&
      h.action != ANIM_VIEW_MODE && h.action != FX_VIEW_MODE &&
      h.action != CAMERA_BOUNDS && h.action != PARTICLE_BURST_ALL &&
      h.action != SYS_AUDIO_MUTE && h.action != SYS_AUDIO_SELECT_BUS &&
      h.action != SYS_AUDIO_CUE_PRESET && h.action != SYS_AUDIO_TEST &&
      h.action != SYS_CAM_TOGGLE && h.action != SYS_DEBUG_TOGGLE &&
      h.action != SYS_OPEN_PANEL && h.action != RULE_TRACE_TOGGLE &&
      h.action != RULE_BREAKPOINT && h.action != LOG_JUMP &&
      h.action != SYS_REPLAY_REC && h.action != SYS_REPLAY_PLAY &&
      h.action != SYS_REPLAY_EXPORT)
    return;
  switch (h.action) {
  case COMMAND:
    editor_command(s, (MtEditorCmd)i);
    break;
  case TOOL:
    editor_set_studio_tool(s, (MtEditorTool)i);
    break;
  case CENTER:
    editor_frame_scene(s);
    break;
  case GRID:
    s->grid = !s->grid;
    studio_status(s, s->grid ? "Grid shown." : "Grid hidden.");
    break;
  case BACKDROP:
    s->sky = !s->sky;
    studio_status(s, s->sky ? "Backdrop shown." : "Backdrop hidden.");
    break;
  case FILTER:
    s->filter = i;
    s->offset = 0;
    s->anim_scroll = 0;
    if (i == 3) {
      editor_focus_diagnostics(s);
    } else {
      s->edit->diag_focus = false;
      if (s->hide_bottom || s->show_log) {
        s->hide_bottom = false;
        s->show_log = false;
        studio_apply_layout(s);
      }
    }
    break;
  case BROWSER_PREV: {
    const int step =
        (!s->show_log && s->filter < 3) ? SDL_max(1, s->drawer_grid_cols) : 1;
    s->offset = SDL_max(0, s->offset - step);
    break;
  }
  case BROWSER_NEXT: {
    const int step =
        (!s->show_log && s->filter < 3) ? SDL_max(1, s->drawer_grid_cols) : 1;
    s->offset += step;
    break;
  }
  case SELECT:
    if ((size_t)i < a->scene.count) {
      if (s->picking_parent && editor_selection(s)) {
        MtEditorNode *n = editor_selection(s);
        const MtReparentSpec spec = {.node_id = n->id,
                                     .new_parent_id = a->scene.nodes[i].id};
        s->picking_parent = false;
        if (mt_editor_scene_reparent(&a->scene, spec) == MT_SUCCESS) {
          editor_record(s);
          studio_status(s, "Parent updated.");
        } else {
          studio_status(s, "Parent rejected: cycle or invalid selection.");
        }
      } else if (SDL_GetModState() & SDL_KMOD_SHIFT) {
        editor_toggle_select_index(s, (size_t)i);
      } else {
        studio_sel_clear(s);
        a->selected = (size_t)i;
      }
    }
    break;
  case VISIBLE:
    if ((size_t)i < a->scene.count) {
      a->scene.nodes[i].visible = !a->scene.nodes[i].visible;
      editor_record(s);
    }
    break;
  case LOCK_NODE:
    editor_toggle_node_lock(s, (size_t)i);
    break;
  case PREFAB_SAVE:
    editor_save_selected_prefab(s);
    break;
  case PREFAB_PLACE:
    editor_place_last_prefab(s);
    break;
  case PREFAB_SYNC:
    editor_sync_prefabs_cmd(s);
    break;
  case PREFAB_APPLY:
    editor_apply_prefab_cmd(s);
    break;
  case PREFAB_RESET:
    editor_reset_prefab_cmd(s);
    break;
  case PREFAB_DETACH:
    editor_detach_prefab_cmd(s);
    break;
  case RENAME:
    if (can_edit_selection(s)) {
      s->picking_parent = false;
      SDL_strlcpy(s->input, editor_selection(s)->name, sizeof(s->input));
      s->edit_field = -1;
      s->editing = SDL_StartTextInput(s->window);
      studio_status(s, "Edit name. Press Enter to confirm or Esc to cancel.");
    }
    break;
  case PARENT_PICK:
    if (editor_selection(s)) {
      s->picking_parent = !s->picking_parent;
      studio_status(s, s->picking_parent
                           ? "Pick parent object in Outliner. Esc to cancel."
                           : "Parent selection cancelled.");
    }
    break;
  case PARENT_CLEAR:
    if (editor_selection(s) && editor_selection(s)->parent_id != 0) {
      s->picking_parent = false;
      const MtReparentSpec spec = {.node_id = editor_selection(s)->id,
                                   .new_parent_id = 0};
      if (mt_editor_scene_reparent(&a->scene, spec) == MT_SUCCESS) {
        editor_record(s);
        studio_status(s, "Parent set to Root.");
      }
    }
    break;
  case PROPERTY:
    if (can_edit_selection(s)) {
      s->picking_parent = false;
      s->field = i;
      s->dragged_field = false;
      s->start_x = s->mouse.x;
      s->start_value = *editor_property(editor_selection(s), i);
      studio_status(s, "Release to type or drag horizontally to scrub.");
    }
    break;
  case PROJECT_NEW:
    editor_request_guard(s, PENDING_NEW_PROJECT, NULL, NULL);
    break;
  case PROJECT_OPEN:
    editor_request_guard(s, PENDING_OPEN_PROJECT, NULL, NULL);
    break;
  case PROMPT_SAVE:
    if (s->edit->pending != PENDING_NONE) {
      if (editor_save_current(s)) {
        editor_execute_pending(s);
      } else {
        s->edit->pending = PENDING_NONE;
        s->edit->pending_path[0] = '\0';
        s->edit->pending_name[0] = '\0';
      }
    }
    break;
  case PROMPT_DISCARD:
    if (s->edit->pending != PENDING_NONE)
      editor_execute_pending(s);
    break;
  case PROMPT_CANCEL:
    s->edit->pending = PENDING_NONE;
    s->edit->pending_path[0] = '\0';
    s->edit->pending_name[0] = '\0';
    studio_status(s, "Action cancelled. Editing remains open.");
    break;
  case RECOVERY_APPLY:
    if (!a->playing && s->edit->has_recovery) {
      if (studio_autosave_apply(s)) {
        studio_sel_clear(s);
        s->editing = false;
        s->picking_parent = false;
        if (mt_editor_history_push(a->history, &a->scene, 0) != MT_SUCCESS)
          studio_status(
              s, "Autosave recovered but could not be added to history.");
        else
          studio_status(s, "Autosave recovered. Save scene to persist.");
      } else {
        s->edit->has_recovery = false;
        studio_status(s, "Autosave is corrupt or unreadable; scene kept.");
      }
    }
    break;
  case RECOVERY_DISCARD:
    if (!a->playing && s->edit->has_recovery) {
      studio_autosave_discard(s);
      studio_status(s, "Autosave discarded.");
    }
    break;
  case PREVIEW_PAUSE:
    if (a->playing) {
      if (a->preview.mode == MT_PREVIEW_PAUSED) {
        mt_editor_preview_resume(&a->preview);
        studio_status(s, "Preview resumed.");
      } else {
        mt_editor_preview_pause(&a->preview);
        studio_status(s, "Preview paused.");
      }
    }
    break;
  case PREVIEW_STEP:
    if (a->playing) {
      if (a->preview.mode == MT_PREVIEW_PLAYING)
        mt_editor_preview_pause(&a->preview);
      studio_debug_request_step(&s->live_debugger, 1);
      editor_preview_input(s, STUDIO_TICK_NS, false);
      studio_status(s, "Advanced preview by one fixed step.");
    }
    break;
  case DIAG_REPAIR_ALL:
    (void)editor_repair_missing_assets(s);
    break;
  case DIAG_JUMP:
    (void)editor_jump_to_diag(s, i);
    break;
  case LOG_JUMP:
    if (i >= 0 && i < s->log_count && s->log_node_ids[i] != 0U) {
      const uint64_t target_id = s->log_node_ids[i];
      if (a->playing)
        editor_command(s, MT_ECMD_TOGGLE_PLAY);
      for (size_t k = 0; k < a->scene.count; ++k) {
        if (a->scene.nodes[k].id == target_id) {
          studio_sel_clear(s);
          a->selected = k;
          s->row = (int)k;
          a->camera.position = a->scene.nodes[k].transform.translation;
          char note[128];
          SDL_snprintf(note, sizeof(note), "Jumped to object from Console: %s",
                       a->scene.nodes[k].name);
          studio_status(s, note);
          break;
        }
      }
    }
    break;
  case SYS_REPLAY_REC:
    if (s->replay.recording) {
      s->replay.last_state_hash =
          a->playing ? studio_replay_runtime_hash(&a->preview.runtime,
                                                  a->preview_score)
                     : studio_replay_runtime_hash(&a->scene, 0);
      studio_replay_stop(&s->replay);
      char msg[96];
      SDL_snprintf(msg, sizeof msg,
                   "Replay recording stopped (%zu events, hash=0x%llx).",
                   s->replay.log.count,
                   (unsigned long long)s->replay.last_state_hash);
      studio_status(s, msg);
    } else {
      studio_replay_start_record(&s->replay, 1ULL);
      if (!a->playing)
        editor_command(s, MT_ECMD_TOGGLE_PLAY);
      studio_status(s, "Recording MtReplayLog inputs.");
    }
    break;
  case SYS_REPLAY_PLAY:
    if (s->replay.log.count == 0) {
      studio_status(s, "No replay recorded yet. Click Rec first.");
    } else {
      if (a->playing)
        editor_command(s, MT_ECMD_TOGGLE_PLAY);
      editor_command(s, MT_ECMD_TOGGLE_PLAY);
      studio_replay_start_playback(&s->replay);
      studio_status(s, "Replaying MtReplayLog deterministically.");
    }
    break;
  case LAYER_ADD:
    if (!a->playing && studio_reserve_layers(s, (size_t)s->layer_count + 1U)) {
      const int idx = s->layer_count++;
      s->layers[idx] = (StudioLayer){
          .order = idx, .visible = true, .locked = false, .prev_visible = true};
      SDL_snprintf(s->layers[idx].name, sizeof s->layers[idx].name, "Layer %d",
                   idx + 1);
      editor_record(s);
      char msg[64];
      SDL_snprintf(msg, sizeof msg, "Added %s.", s->layers[idx].name);
      studio_status(s, msg);
    }
    break;
  case LAYER_FILTER:
    if (s->layer_count > 0) {
      s->active_layer_filter++;
      if (s->active_layer_filter >= s->layer_count)
        s->active_layer_filter = -1;
      char msg[64];
      if (s->active_layer_filter >= 0)
        SDL_snprintf(msg, sizeof msg, "Outliner layer filter: %s.",
                     s->layers[s->active_layer_filter].name);
      else
        SDL_strlcpy(msg, "Outliner layer filter: All.", sizeof msg);
      studio_status(s, msg);
    }
    break;
  case LAYER_LOCK:
    if (!a->playing && s->layer_count > 0) {
      const int li = s->active_layer_filter >= 0 ? s->active_layer_filter : 0;
      s->layers[li].locked = !s->layers[li].locked;
      editor_record(s);
      char msg[64];
      SDL_snprintf(msg, sizeof msg, "Layer %s %s.", s->layers[li].name,
                   s->layers[li].locked ? "locked" : "unlocked");
      studio_status(s, msg);
    }
    break;
  case LAYER_VIS:
    if (s->layer_count > 0) {
      const int li = s->active_layer_filter >= 0 ? s->active_layer_filter : 0;
      if (s->solo_active)
        s->solo_active = false;
      s->layers[li].visible = !s->layers[li].visible;
      if (!a->playing)
        editor_record(s);
      char msg[64];
      SDL_snprintf(msg, sizeof msg, "Layer %s %s.", s->layers[li].name,
                   s->layers[li].visible ? "shown" : "hidden");
      studio_status(s, msg);
    }
    break;
  case LAYER_SOLO:
    if (s->layer_count > 0) {
      const int li = s->active_layer_filter >= 0 ? s->active_layer_filter : 0;
      const bool turn_off = s->solo_active;
      studio_layer_solo(s, turn_off ? -1 : li);
      char msg[64];
      if (turn_off)
        SDL_strlcpy(msg, "Layer solo disabled.", sizeof msg);
      else
        SDL_snprintf(msg, sizeof msg, "Solo layer: %s.", s->layers[li].name);
      studio_status(s, msg);
    }
    break;
  case NODE_LAYER_CYCLE:
    if (!a->playing && s->layer_count > 0 && a->selected < a->scene.count) {
      const MtEditorNode *n = &a->scene.nodes[a->selected];
      const StudioNodeMeta *m = studio_node_meta_find_const(s, n->id);
      const int cur_li = m ? m->layer_index : -1;
      char tag_copy[32] = "";
      if (m)
        SDL_strlcpy(tag_copy, m->tag, sizeof tag_copy);
      const int next_li = (cur_li + 1) % s->layer_count;
      if (studio_node_meta_set(s, n->id, next_li, tag_copy)) {
        editor_record(s);
        char msg[96];
        SDL_snprintf(msg, sizeof msg, "Assigned %s to layer %s.", n->name,
                     s->layers[next_li].name);
        studio_status(s, msg);
      }
    }
    break;
  case NODE_TAG_CYCLE:
    if (!a->playing && a->selected < a->scene.count) {
      static const char *const kTags[5] = {"", "player", "enemy", "pickup",
                                           "bg"};
      const MtEditorNode *n = &a->scene.nodes[a->selected];
      const StudioNodeMeta *m = studio_node_meta_find_const(s, n->id);
      const int cur_li = m ? m->layer_index : 0;
      int ti = 0;
      if (m && m->tag[0]) {
        for (int k = 1; k < 5; ++k) {
          if (SDL_strcasecmp(m->tag, kTags[k]) == 0) {
            ti = k;
            break;
          }
        }
      }
      const char *next_tag = kTags[(ti + 1) % 5];
      if (studio_node_meta_set(s, n->id, cur_li, next_tag)) {
        editor_record(s);
        char msg[96];
        SDL_snprintf(msg, sizeof msg, "Tagged %s as '%s'.", n->name,
                     next_tag[0] ? next_tag : "(none)");
        studio_status(s, msg);
      }
    }
    break;
  case SYS_REPLAY_EXPORT:
    if (s->replay.log.count == 0) {
      studio_status(s, "No replay recorded to export.");
    } else {
      char rpath[1150], tpath[1150];
      const char *base_dir =
          (s->has_project && s->project_dir[0]) ? s->project_dir : ".";
      if (SDL_snprintf(rpath, sizeof rpath, "%s/last.mtrply", base_dir) <
              (int)sizeof rpath &&
          SDL_snprintf(tpath, sizeof tpath, "%s/last.mttest", base_dir) <
              (int)sizeof tpath &&
          studio_replay_save_file(&s->replay, rpath) &&
          studio_replay_export_regression(&s->replay, rpath, s->scene_path,
                                          s->replay.last_state_hash,
                                          a->preview_score, tpath)) {
        studio_status(s, "Exported last.mtrply and last.mttest regression.");
      } else {
        studio_status(s, "Failed to export replay regression test.");
      }
    }
    break;
  case ANIM_ADD: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (clip->count > 0 &&
          clip->sources[clip->count - 1].kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const int ai = studio_active_atlas_index(s);
        const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
        if (ai >= 0 && fi >= 0 &&
            studio_anim_clip_add_atlas(clip, s->atlases[ai].path,
                                       s->atlases[ai].frames[fi].id,
                                       UINT64_C(100000000))) {
          s->anim_selected = (int)clip->count - 1;
          s->anim_playing = false;
          studio_status(s, "Atlas animation frame added to object clip.");
          break;
        }
      }
      const int pi = studio_active_png_index(s);
      const char *png = pi >= 0 ? s->media[pi].path : sel->asset;
      if (studio_anim_clip_add_png(clip, png, UINT64_C(100000000))) {
        s->anim_selected = (int)clip->count - 1;
        s->anim_playing = false;
        studio_status(s, "Animation frame added to object clip.");
      } else {
        studio_status(s, "Failed to add animation frame.");
      }
      break;
    }
    const MtAnimFrame f = {.frame_index = (uint32_t)s->timeline.count,
                           .duration_ns = UINT64_C(100000000)};
    if (mt_editor_timeline_add(&s->timeline, f) == MT_SUCCESS) {
      s->anim_selected = (int)s->timeline.count - 1;
      studio_status(s, "Animation frame added.");
    }
    break;
  }
  case ANIM_ADD_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before adding a PNG frame.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0) {
      studio_status(s, "No valid PNG asset available to bind.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    if (studio_anim_clip_add_png(clip, s->media[pi].path,
                                 UINT64_C(100000000))) {
      s->anim_selected = (int)clip->count - 1;
      s->anim_playing = false;
      char msg[160];
      SDL_snprintf(msg, sizeof(msg), "Added PNG frame to object: %s",
                   s->media[pi].name);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to add PNG frame to clip.");
    }
    break;
  }
  case ANIM_BIND_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before binding a PNG.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0) {
      studio_status(s, "No valid PNG asset available to bind.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    bool bound = false;
    if (clip->count == 0) {
      bound = studio_anim_clip_add_png(clip, s->media[pi].path,
                                       UINT64_C(100000000));
      if (bound)
        s->anim_selected = 0;
    } else {
      const size_t idx =
          (size_t)SDL_clamp(s->anim_selected, 0, (int)clip->count - 1);
      bound = studio_anim_clip_set_png(clip, idx, s->media[pi].path);
    }
    if (bound) {
      s->anim_playing = false;
      char msg[160];
      SDL_snprintf(msg, sizeof(msg), "Bound PNG to frame: %s",
                   s->media[pi].name);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to bind PNG to frame.");
    }
    break;
  }
  case ANIM_NEXT_PNG: {
    if (s->count <= 0)
      break;
    const int cur = studio_active_png_index(s);
    for (int step = 1; step <= s->count; ++step) {
      const int cand = (cur < 0 ? step - 1 : (cur + step) % s->count);
      if (!s->media[cand].audio && !s->media[cand].broken) {
        s->selected_asset = cand;
        char msg[160];
        SDL_snprintf(msg, sizeof(msg), "Selected PNG: %s (%s)",
                     s->media[cand].name, s->media[cand].path);
        studio_status(s, msg);
        break;
      }
    }
    break;
  }
  case ANIM_ADD_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before adding an atlas frame.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0) {
      studio_status(s, "No valid mathot-atlas-v1 frame in project.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[fi];
    if (studio_anim_clip_add_atlas(clip, at->path, af->id,
                                   UINT64_C(100000000))) {
      s->anim_selected = (int)clip->count - 1;
      s->anim_playing = false;
      char msg[192];
      SDL_snprintf(msg, sizeof(msg),
                   "Added atlas frame to object: %s#%s (%dx%d)", at->name,
                   af->id, af->w, af->h);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to add atlas frame to clip.");
    }
    break;
  }
  case ANIM_BIND_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before binding an atlas.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0) {
      studio_status(s, "No valid mathot-atlas-v1 frame in project.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[fi];
    bool bound = false;
    if (clip->count == 0) {
      bound = studio_anim_clip_add_atlas(clip, at->path, af->id,
                                         UINT64_C(100000000));
      if (bound)
        s->anim_selected = 0;
    } else {
      const size_t idx =
          (size_t)SDL_clamp(s->anim_selected, 0, (int)clip->count - 1);
      bound = studio_anim_clip_set_atlas(clip, idx, at->path, af->id);
    }
    if (bound) {
      s->anim_playing = false;
      char msg[192];
      SDL_snprintf(msg, sizeof(msg), "Bound atlas frame: %s#%s (%dx%d)",
                   at->name, af->id, af->w, af->h);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to bind atlas frame.");
    }
    break;
  }
  case ANIM_NEXT_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    if (s->atlas_count <= 0) {
      studio_status(s, "No atlases loaded in project.");
      break;
    }
    const int cur = studio_active_atlas_index(s);
    bool switched = false;
    for (int step = 1; step <= s->atlas_count; ++step) {
      const int cand = (cur < 0 ? step - 1 : (cur + step) % s->atlas_count);
      if (!s->atlases[cand].broken && s->atlases[cand].frame_count > 0) {
        s->selected_atlas = cand;
        s->selected_atlas_frame = 0;
        char msg[192];
        SDL_snprintf(msg, sizeof(msg), "Selected atlas: %s (%d frames, #%s)",
                     s->atlases[cand].name, s->atlases[cand].frame_count,
                     s->atlases[cand].frames[0].id);
        studio_status(s, msg);
        switched = true;
        break;
      }
    }
    if (!switched)
      studio_status(s, "No valid atlas found.");
    break;
  }
  case ANIM_NEXT_ATLAS_FRAME: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    if (ai < 0) {
      studio_status(s, "No valid atlas selected.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const int cur = studio_active_atlas_frame_index(s, ai);
    const int next = cur < 0 ? 0 : (cur + 1) % at->frame_count;
    s->selected_atlas = ai;
    s->selected_atlas_frame = next;
    const StudioAtlasFrame *af = &at->frames[next];
    char msg[192];
    SDL_snprintf(msg, sizeof(msg), "Selected atlas frame: %s#%s (%d,%d %dx%d)",
                 at->name, af->id, af->x, af->y, af->w, af->h);
    studio_status(s, msg);
    break;
  }
  case ANIM_RELOAD_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot reload atlases while playing.");
      break;
    }
    studio_atlases_reload(s);
    editor_diagnose_scene(s);
    int missing_refs = 0;
    for (int c = 0; c < s->anim_bank.count; ++c) {
      const StudioAnimClip *clip = &s->anim_bank.clips[c];
      for (size_t j = 0; j < clip->count; ++j) {
        if (clip->sources[j].kind == STUDIO_ANIM_SRC_ATLAS_ID &&
            !studio_atlas_find_frame(s, clip->sources[j].data.atlas.atlas_path,
                                     clip->sources[j].data.atlas.frame_id))
          ++missing_refs;
      }
    }
    int broken_cnt = 0;
    for (int k = 0; k < s->atlas_count; ++k)
      if (s->atlases[k].broken)
        ++broken_cnt;
    char msg[192];
    if (missing_refs > 0 || broken_cnt > 0) {
      SDL_snprintf(
          msg, sizeof(msg),
          "Atlases reloaded: %d broken, %d missing frames (Diagnostics).",
          broken_cnt, missing_refs);
    } else {
      SDL_snprintf(msg, sizeof(msg), "Atlases reloaded (%d loaded).",
                   s->atlas_count);
    }
    studio_status(s, msg);
    break;
  }
  case ANIM_SLICE_TOGGLE:
    if (!s->app.playing)
      s->anim_slicer_open = !s->anim_slicer_open;
    break;
  case ANIM_SLICE_CW:
    if (!s->app.playing)
      s->atlas_slice_w = SDL_clamp(s->atlas_slice_w + (i < 0 ? -4 : 4), 4, 512);
    break;
  case ANIM_SLICE_CH:
    if (!s->app.playing)
      s->atlas_slice_h = SDL_clamp(s->atlas_slice_h + (i < 0 ? -4 : 4), 4, 512);
    break;
  case ANIM_SLICE_MARGIN:
    if (!s->app.playing)
      s->atlas_slice_margin =
          SDL_clamp(s->atlas_slice_margin + (i < 0 ? -1 : 1), 0, 64);
    break;
  case ANIM_SLICE_SPACING:
    if (!s->app.playing)
      s->atlas_slice_spacing =
          SDL_clamp(s->atlas_slice_spacing + (i < 0 ? -1 : 1), 0, 64);
    break;
  case ANIM_SLICE_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot slice atlas while playing.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0 || !s->media[pi].path[0]) {
      studio_status(s, "Select a project PNG asset before slicing.");
      break;
    }
    char err[128] = {0};
    if (studio_atlas_slice_png(s, s->media[pi].path, s->atlas_slice_w,
                               s->atlas_slice_h, s->atlas_slice_margin,
                               s->atlas_slice_spacing, err, sizeof(err))) {
      editor_diagnose_scene(s);
      studio_status(s, "Atlas sliced atomically (frame IDs preserved).");
    } else {
      char msg[192];
      SDL_snprintf(msg, sizeof(msg), "Atlas slice failed: %s",
                   err[0] ? err : "invalid settings");
      studio_status(s, msg);
    }
    break;
  }
  case ANIM_DELETE: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count &&
          studio_anim_clip_delete(clip, (size_t)s->anim_selected)) {
        s->anim_playing = false;
        if (clip->count == 0)
          s->anim_selected = 0;
        else if ((size_t)s->anim_selected >= clip->count)
          s->anim_selected = (int)clip->count - 1;
        studio_status(s, "Animation frame deleted.");
      }
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count) {
      for (size_t k = (size_t)s->anim_selected; k + 1 < s->timeline.count; ++k)
        s->timeline.frames[k] = s->timeline.frames[k + 1];
      --s->timeline.count;
      s->anim_playing = false;
      if (s->timeline.count == 0)
        s->anim_selected = 0;
      else if ((size_t)s->anim_selected >= s->timeline.count)
        s->anim_selected = (int)s->timeline.count - 1;
      studio_status(s, "Animation frame deleted.");
    }
    break;
  }
  case ANIM_SELECT: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    const size_t nframes = clip ? clip->count : s->timeline.count;
    if (i >= 0 && (size_t)i < nframes)
      s->anim_selected = i;
    break;
  }
  case ANIM_MOVE_LEFT: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected > 0 && (size_t)s->anim_selected < clip->count &&
          studio_anim_clip_move(clip, (size_t)s->anim_selected, -1))
        --s->anim_selected;
      break;
    }
    if (s->anim_selected > 0 && (size_t)s->anim_selected < s->timeline.count) {
      const MtAnimFrame tmp = s->timeline.frames[s->anim_selected - 1];
      s->timeline.frames[s->anim_selected - 1] =
          s->timeline.frames[s->anim_selected];
      s->timeline.frames[s->anim_selected] = tmp;
      --s->anim_selected;
    }
    break;
  }
  case ANIM_MOVE_RIGHT: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 &&
          (size_t)(s->anim_selected + 1) < clip->count &&
          studio_anim_clip_move(clip, (size_t)s->anim_selected, 1))
        ++s->anim_selected;
      break;
    }
    if (s->anim_selected >= 0 &&
        (size_t)(s->anim_selected + 1) < s->timeline.count) {
      const MtAnimFrame tmp = s->timeline.frames[s->anim_selected + 1];
      s->timeline.frames[s->anim_selected + 1] =
          s->timeline.frames[s->anim_selected];
      s->timeline.frames[s->anim_selected] = tmp;
      ++s->anim_selected;
    }
    break;
  }
  case ANIM_DEC_MS: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count) {
        uint64_t *d = &clip->frames[s->anim_selected].duration_ns;
        if (*d > UINT64_C(50000000))
          *d -= UINT64_C(50000000);
      }
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count) {
      uint64_t *d = &s->timeline.frames[s->anim_selected].duration_ns;
      if (*d > UINT64_C(50000000))
        *d -= UINT64_C(50000000);
    }
    break;
  }
  case ANIM_INC_MS: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count)
        clip->frames[s->anim_selected].duration_ns += UINT64_C(50000000);
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count)
      s->timeline.frames[s->anim_selected].duration_ns += UINT64_C(50000000);
    break;
  }
  case ANIM_MODE: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      clip->mode = clip->mode == MT_ANIM_LOOP ? MT_ANIM_ONCE : MT_ANIM_LOOP;
      s->anim_playing = false;
      break;
    }
    s->timeline.mode =
        s->timeline.mode == MT_ANIM_LOOP ? MT_ANIM_ONCE : MT_ANIM_LOOP;
    s->anim_playing = false;
    break;
  }
  case ANIM_PLAY: {
    if (s->anim_playing) {
      s->anim_playing = false;
      s->anim_preview_node_id = 0;
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (clip->count == 0) {
        studio_status(s, "Empty clip has no frames to play.");
        break;
      }
      const MtAnimClip mc = {.frames = clip->frames,
                             .frame_count = clip->count,
                             .mode = clip->mode};
      if (mt_anim_init(mc, &s->anim_state) == MT_SUCCESS) {
        s->anim_playing = true;
        s->anim_preview_node_id = clip->node_id;
      }
      break;
    }
    if (s->timeline.count > 0) {
      MtAnimClip mc = {0};
      if (mt_editor_timeline_clip(&s->timeline, &mc) == MT_SUCCESS &&
          mt_anim_init(mc, &s->anim_state) == MT_SUCCESS) {
        s->anim_playing = true;
        s->anim_preview_node_id = 0;
      }
    }
    break;
  }
  case TILE_LAYER:
    s->tile_layer = s->tile_layer ? 0 : 1;
    studio_status(s,
                  s->tile_layer ? "Tile layer: Front." : "Tile layer: Back.");
    break;
  case TILE_ERASE:
    s->tile_erase = !s->tile_erase;
    studio_status(s,
                  s->tile_erase ? "Tile tool: Eraser." : "Tile tool: Brush.");
    break;
  case TILE_MODE:
    if (i >= STUDIO_TILE_MODE_BRUSH && i <= STUDIO_TILE_MODE_PICK) {
      s->tile_mode = i;
      s->tile_erase = false;
      static const char *const kModeMsg[4] = {
          "Tile mode: Brush.", "Tile mode: Flood Fill.",
          "Tile mode: Rectangle.", "Tile mode: Eyedropper."};
      studio_status(s, kModeMsg[i]);
    }
    break;
  case TILE_PALETTE:
    if (i >= 1 && i <= STUDIO_TILE_PALETTE_COUNT) {
      s->tile_brush = (uint8_t)i;
      s->tile_erase = false;
      char msg[96];
      SDL_snprintf(msg, sizeof msg, "Tile selected: %s (%d).",
                   studio_tile_palette_name((uint8_t)i), i);
      studio_status(s, msg);
    }
    break;
  case TILE_CLEAR:
    (void)editor_tile_clear_layer(s);
    break;
  case TILE_AUTO_COLLISION:
    (void)editor_tile_auto_collision(s);
    break;
  case TILE_ATLAS_TOGGLE:
    s->tile_use_atlas = !s->tile_use_atlas;
    studio_status(s, s->tile_use_atlas
                         ? "Tilemap atlas textures enabled."
                         : "Tilemap flat auto-tile colors active.");
    break;
  case FX_LIFE_DEC:
    s->fx.particle_life_ms = SDL_max(s->fx.particle_life_ms - 100, 100u);
    break;
  case FX_LIFE_INC:
    s->fx.particle_life_ms = SDL_min(s->fx.particle_life_ms + 100, 5000u);
    break;
  case FX_VOL_DEC:
    s->fx.audio_volume =
        fmaxf(0.0f, roundf((s->fx.audio_volume - 0.1f) * 10.0f) / 10.0f);
    break;
  case FX_VOL_INC:
    s->fx.audio_volume =
        fminf(1.0f, roundf((s->fx.audio_volume + 0.1f) * 10.0f) / 10.0f);
    break;
  case FX_HUD_H:
    s->fx.hud_h = (MtAlign)((s->fx.hud_h + 1) % 3);
    break;
  case FX_HUD_V:
    s->fx.hud_v = (MtAlign)((s->fx.hud_v + 1) % 3);
    break;
  case FX_BURST:
    if (s->particles) {
      const uint64_t life =
          (uint64_t)s->fx.particle_life_ms * UINT64_C(1000000);
      const MtEmitter2 em = {.origin = {0, 0},
                             .velocity_min = {-1, 1},
                             .velocity_max = {1, 2},
                             .acceleration = {0, -2},
                             .lifetime_min_ns = life,
                             .lifetime_max_ns = life,
                             .size = 0.2f};
      mt_particles2_burst(s->particles, em, 8, NULL);
    }
    break;
  case FX_RESET:
    s->fx = studio_default_effects;
    studio_status(s, "Effects reset to defaults.");
    break;
  case RULE_DECREASE:
  case RULE_INCREASE:
    editor_adjust_rule(s, i, h.action == RULE_INCREASE);
    break;
  case RULE_NEXT_SOURCE:
    editor_cycle_rule_source(s, i);
    break;
  case RULE_NEXT_TARGET:
    editor_cycle_rule_target(s, i);
    break;
  case RULE_NEXT_AUDIO:
    editor_cycle_rule_audio(s, i);
    break;
  case RULE_NEXT_SCENE:
    editor_cycle_rule_scene(s, i);
    break;
  case RULE_DELETE:
    editor_delete_rule(s, i);
    break;
  case RULE_MOVE_UP:
    editor_move_rule_up(s, i);
    break;
  case RULE_MOVE_DOWN:
    editor_move_rule_down(s, i);
    break;
  case RULE_UNDO:
    editor_rule_undo(s);
    break;
  case RULE_TRACE_TOGGLE:
    s->rule_trace_enabled = !s->rule_trace_enabled;
    studio_status(s, s->rule_trace_enabled ? "Rule Trace enabled."
                                           : "Rule Trace disabled.");
    break;
  case RULE_ADD_MOVE:
    if (!editor_selection(s))
      studio_status(s, "Select an object before adding a move rule.");
    else if (s->studio_rule_count >= STUDIO_RULES_MAX)
      studio_status(s, "Project rule limit reached.");
    else {
      s->studio_rules[s->studio_rule_count++] =
          (StudioRule){.trigger = SR_TRIG_INPUT,
                       .effect = SR_ACT_MOVE,
                       .source_id = editor_selection(s)->id,
                       .speed = 3.0f};
      s->offset = s->studio_rule_count;
      studio_status(s, "Input move rule added.");
    }
    break;
  case RULE_ADD_COLLIDE_AUDIO:
    editor_add_contact_rule(s, SR_ACT_PLAY_AUDIO);
    break;
  case RULE_ADD_COLLIDE_SCORE:
    editor_add_contact_rule(s, SR_ACT_ADD_SCORE);
    break;
  case RULE_ADD_COLLIDE_COLLECT:
    editor_add_contact_rule(s, SR_ACT_COLLECT);
    break;
  case RULE_ADD_VAR:
    editor_add_contact_rule(s, SR_ACT_SET_VAR);
    break;
  case RULE_ADD_IF_SCENE:
    editor_add_contact_rule(s, SR_ACT_IF_VAR_SCENE);
    break;
  case RULE_ADD_FSM:
    editor_add_contact_rule(s, SR_ACT_FSM_TRIGGER);
    break;
  case RULE_BREAKPOINT:
    if (i >= 0 && i < s->studio_rule_count) {
      s->studio_rules[i].breakpoint = !s->studio_rules[i].breakpoint;
      studio_status(s, s->studio_rules[i].breakpoint
                           ? "Rule breakpoint armed."
                           : "Rule breakpoint cleared.");
    }
    break;
  case RULE_ADD_TIMER_SCENE:
    if (s->studio_rule_count >= STUDIO_RULES_MAX)
      studio_status(s, "Project rule limit reached.");
    else {
      StudioRule r = {.trigger = SR_TRIG_TIMER,
                      .effect = SR_ACT_SWITCH_SCENE,
                      .source_id =
                          editor_selection(s) ? editor_selection(s)->id : 0,
                      .interval_ms = 200};
      SDL_strlcpy(r.payload, "restart", sizeof(r.payload));
      s->studio_rules[s->studio_rule_count++] = r;
      s->offset = s->studio_rule_count;
      studio_status(s, "Timer scene switch rule added.");
    }
    break;
  case RULE_CLEAR:
    if (s->studio_rule_count > 0)
      editor_rule_hist_push(s);
    s->studio_rule_count = 0;
    studio_status(s, "Rules cleared.");
    break;
  case EXPORT_GAME:
    (void)studio_export_game(s, s->edit->export_out_dir);
    break;
  case TREE_SEARCH:
    editor_finish_edit(s, true);
    s->searching_assets = false;
    s->searching_tree = true;
    (void)SDL_StartTextInput(s->window);
    studio_status(s, "Search Outliner. Press Esc to clear or Enter to select.");
    break;
  case TREE_SEARCH_CLEAR:
    s->tree_filter[0] = '\0';
    s->searching_tree = false;
    if (!s->editing && !s->searching_assets)
      (void)SDL_StopTextInput(s->window);
    s->row = 0;
    studio_status(s, "Outliner filter cleared.");
    break;
  case ASSET_SEARCH:
    editor_finish_edit(s, true);
    s->searching_tree = false;
    s->searching_assets = true;
    (void)SDL_StartTextInput(s->window);
    studio_status(s, "Search assets. Press Esc to clear or Enter to confirm.");
    break;
  case ASSET_SEARCH_CLEAR:
    s->asset_filter[0] = '\0';
    s->searching_assets = false;
    if (!s->editing && !s->searching_tree)
      (void)SDL_StopTextInput(s->window);
    s->offset = 0;
    studio_status(s, "Asset filter cleared.");
    break;
  case SCENE_NEW:
    editor_request_guard(s, PENDING_NEW_SCENE, NULL, NULL);
    break;
  case SCENE_NEXT:
    editor_request_guard(s, PENDING_SWITCH_SCENE, NULL, NULL);
    break;
  case SCENE_DUPLICATE:
    editor_request_guard(s, PENDING_DUPLICATE_SCENE, NULL, NULL);
    break;
  case SCENE_SET_START:
    (void)editor_set_start_scene(s, NULL);
    break;
  case SCENE_DELETE:
    editor_request_guard(s, PENDING_DELETE_SCENE, NULL, NULL);
    break;
  case DUPLICATE_NODE:
    editor_duplicate_selected(s);
    break;
  case REBIND_ASSET:
    editor_rebind_selected_asset(s);
    break;
  case ASSET:
    if (s->media[i].broken)
      studio_status(s, "Failed to decode asset file.");
    else if (s->media[i].audio)
      studio_status(s, studio_listen(s, &s->media[i])
                           ? "Playing WAV preview."
                           : "Failed to open audio device or WAV file.");
    else {
      s->selected_asset = i;
      s->drag_asset = i;
    }
    break;
  case SHELL_MENU:
    if (i <= 0 || i > 5 || s->shell_menu == i)
      s->shell_menu = 0;
    else
      s->shell_menu = i;
    break;
  case SHELL_PANEL:
    editor_toggle_shell_panel(s, i);
    break;
  case SHELL_LOG:
    editor_toggle_shell_log(s);
    break;
  case SHELL_SPEED: {
    s->pan_speed = (s->pan_speed + 1) % 3;
    static const char *const kPanMsgs[3] = {"Camera speed: 1x (normal).",
                                            "Camera speed: 2x (fast).",
                                            "Camera speed: 0.5x (slow)."};
    studio_status(s, kPanMsgs[s->pan_speed]);
    break;
  }
  case SHELL_GIZMO:
    s->hide_gizmo = !s->hide_gizmo;
    if (s->hide_gizmo)
      studio_gizmo_cancel(s, false);
    studio_status(s, s->hide_gizmo ? "Selection gizmo hidden."
                                   : "Selection gizmo shown.");
    break;
  case GIZMO_MODE:
    if (i >= 0 && i <= 2)
      editor_set_gizmo_mode(s, (StudioGizmoMode)i);
    break;
  case CAMERA_BOUNDS:
    s->show_camera_bounds = !s->show_camera_bounds;
    studio_status(s, s->show_camera_bounds ? "Camera bounds shown (960x600)."
                                           : "Camera bounds hidden.");
    break;
  case ROTATE_STEP:
    editor_rotate_selected_step(s, i == 0 ? 15.0f : -15.0f);
    break;
  case ALIGN_NODES:
    editor_align_selected_cmd(s, i);
    break;
  case ZORDER_NODE:
  case ZORDER_OUTLINER:
    if (i >= STUDIO_ZORDER_BACK && i <= STUDIO_ZORDER_FRONT)
      editor_reorder_selected_cmd(s, (StudioZOrderOp)i);
    break;
  case SHELL_HELP:
    if (i == 1) {
      studio_status(s, "Shortcuts: W/E/R Gizmo, Ctrl+E Export, Ctrl+R/Shift+R "
                       "Rotate, Space Play, S Save, Z/Y Undo/Redo.");
    } else {
      char ver[128];
      SDL_snprintf(ver, sizeof(ver), "mathot 2D Editor · v%s · Obsidian Dark",
                   mt_version());
      studio_status(s, ver);
    }
    break;
  case TREE_TOGGLE:
    if ((size_t)i < a->scene.count) {
      const uint64_t id = a->scene.nodes[i].id;
      studio_tree_toggle_collapse(s, id);
      studio_status(s, studio_tree_is_collapsed(s, id)
                           ? "Hierarchy branch collapsed."
                           : "Hierarchy branch expanded.");
    }
    break;
  case INSPECTOR_CARD:
    if (i >= 0 && i < 5) {
      s->inspector_collapsed[i] = !s->inspector_collapsed[i];
      static const char *const kCards[5] = {"Transform", "Sprite", "Animation",
                                            "Rules", "Physics"};
      char msg[64];
      SDL_snprintf(msg, sizeof(msg), "%s card %s.", kCards[i],
                   s->inspector_collapsed[i] ? "collapsed" : "expanded");
      studio_status(s, msg);
    }
    break;
  case PHYSICS_SHAPE:
    if (!a->playing && editor_selection(s)) {
      MtEditorNode *sel = editor_selection(s);
      if (i == STUDIO_COLLIDER_NONE) {
        if (studio_physics_bank_remove(&s->physics_bank, sel->id)) {
          editor_mark_prefab_override(s, sel->id, PREFAB_OVR_PHYSICS);
          editor_record(s);
          studio_status(s, "Collider removed.");
        }
      } else if (i == STUDIO_COLLIDER_BOX || i == STUDIO_COLLIDER_CIRCLE ||
                 i == STUDIO_COLLIDER_POLYGON) {
        StudioCollider *c = studio_physics_bank_get_or_add(
            &s->physics_bank, sel->id, sel->transform.scale);
        if (c) {
          c->shape = (StudioColliderShape)i;
          if (i == STUDIO_COLLIDER_POLYGON)
            studio_physics_collider_init_polygon(c);
          s->show_colliders = true;
          editor_mark_prefab_override(s, sel->id, PREFAB_OVR_PHYSICS);
          editor_record(s);
          studio_status(s, i == STUDIO_COLLIDER_BOX ? "Box collider enabled."
                           : i == STUDIO_COLLIDER_CIRCLE
                               ? "Circle collider enabled."
                               : "Polygon collider enabled.");
        }
      }
    }
    break;
  case PHYSICS_BODY:
    if (!a->playing && editor_selection(s) && i >= STUDIO_BODY_STATIC &&
        i <= STUDIO_BODY_KINEMATIC) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        c->body_type = (StudioBodyType)i;
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        studio_status(s, i == STUDIO_BODY_STATIC    ? "Body set to Static."
                         : i == STUDIO_BODY_DYNAMIC ? "Body set to Dynamic."
                                                    : "Body set to Kinematic.");
      }
    }
    break;
  case PHYSICS_TRIGGER:
    if (!a->playing && editor_selection(s)) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        c->is_trigger = !c->is_trigger;
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        studio_status(s, c->is_trigger ? "Collider set to Trigger."
                                       : "Collider set to Solid.");
      }
    }
    break;
  case PHYSICS_LAYER:
    if (!a->playing && editor_selection(s)) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        int cur = 0;
        for (int bit = 0; bit < 4; ++bit) {
          if (c->layer & (1U << bit)) {
            cur = bit;
            break;
          }
        }
        const int next = (cur + 1) % 4;
        c->layer = 1U << next;
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        char msg[48];
        SDL_snprintf(msg, sizeof(msg), "Collision layer set to %d.", next + 1);
        studio_status(s, msg);
      }
    }
    break;
  case PHYSICS_MASK:
    if (!a->playing && editor_selection(s)) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        if ((c->mask & 0xFU) == 0xFU)
          c->mask = 1U;
        else if (c->mask == 1U)
          c->mask = 2U;
        else if (c->mask == 2U)
          c->mask = 4U;
        else if (c->mask == 4U)
          c->mask = 8U;
        else
          c->mask = 0xFFFFU;
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        studio_status(s, (c->mask & 0xFU) == 0xFU
                             ? "Collision mask set to All."
                             : "Collision mask filtered to single layer.");
      }
    }
    break;
  case PHYSICS_PROP:
    if (!a->playing && editor_selection(s) && i >= 0 && i <= 5) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        s->picking_parent = false;
        s->field = 10 + i;
        s->dragged_field = false;
        s->start_x = s->mouse.x;
        if (i == 0)
          s->start_value =
              c->shape == STUDIO_COLLIDER_CIRCLE ? c->radius : c->size.x;
        else if (i == 1)
          s->start_value = c->size.y;
        else if (i == 2)
          s->start_value = c->offset.x;
        else if (i == 3)
          s->start_value = c->offset.y;
        else if (i == 4)
          s->start_value = c->gravity_scale;
        else
          s->start_value = c->restitution;
        studio_status(s, "Drag horizontally to adjust physics value.");
      }
    }
    break;
  case PHYSICS_OVERLAY:
    s->show_colliders = !s->show_colliders;
    studio_status(s, s->show_colliders ? "Collider overlay shown."
                                       : "Collider overlay hidden.");
    break;
  case PHYSICS_CHAR_MODE:
    if (!a->playing && editor_selection(s) && i >= STUDIO_CHAR_NONE &&
        i <= STUDIO_CHAR_TOPDOWN) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        c->char_mode = (StudioCharMode)i;
        if (i == STUDIO_CHAR_PLATFORMER) {
          c->body_type = STUDIO_BODY_DYNAMIC;
          c->gravity_scale = 1.0f;
          c->friction = 0.2f;
          c->move_speed = 5.5f;
          c->ccd = true;
        } else if (i == STUDIO_CHAR_TOPDOWN) {
          c->body_type = STUDIO_BODY_DYNAMIC;
          c->gravity_scale = 0.0f;
          c->friction = 0.6f;
          c->move_speed = 5.5f;
          c->ccd = true;
        }
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        studio_status(s, i == STUDIO_CHAR_PLATFORMER
                             ? "Platformer controller preset applied (CCD on)."
                         : i == STUDIO_CHAR_TOPDOWN
                             ? "Top-down controller preset applied (CCD on)."
                             : "Character controller disabled.");
      }
    }
    break;
  case PHYSICS_CCD:
    if (!a->playing && editor_selection(s)) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        c->ccd = !c->ccd;
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        studio_status(s, c->ccd ? "Swept sub-step CCD enabled."
                                : "Swept sub-step CCD disabled.");
      }
    }
    break;
  case PHYSICS_FRIC_DEC:
  case PHYSICS_FRIC_INC:
    if (!a->playing && editor_selection(s)) {
      StudioCollider *c =
          studio_physics_bank_find(&s->physics_bank, editor_selection(s)->id);
      if (c) {
        const float delta = (h.action == PHYSICS_FRIC_INC) ? 0.1f : -0.1f;
        c->friction = SDL_clamp(c->friction + delta, 0.0f, 1.0f);
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
        editor_record(s);
        char msg[48];
        SDL_snprintf(msg, sizeof(msg), "Friction set to %.2f.",
                     (double)c->friction);
        studio_status(s, msg);
      }
    }
    break;
  case ANIM_VIEW_MODE:
    s->anim_view_mode = (i == 1) ? 1 : 0;
    if (s->anim_view_mode == 0)
      s->tl_playing = false;
    studio_status(s, s->anim_view_mode == 1 ? "Switched to Keyframe Timeline."
                                            : "Switched to Sprite Frames.");
    break;
  case TL_PLAY:
    if (!a->playing) {
      s->tl_playing = !s->tl_playing;
      if (s->tl_playing) {
        s->anim_playing = false;
        s->tl_preview_rem_ns = 0;
      }
      studio_status(s, s->tl_playing ? "Timeline preview playing."
                                     : "Timeline preview stopped.");
    }
    break;
  case TL_REWIND:
    if (!a->playing) {
      s->tl_playing = false;
      s->tl_playhead_ms = 0;
      timeline_apply_scrub(s);
      studio_status(s, "Playhead jumped to 0.00s.");
    }
    break;
  case TL_ADD_KEY:
    if (!a->playing && editor_selection(s)) {
      MtEditorNode *sel = editor_selection(s);
      StudioNodeTimeline *nt =
          studio_timeline_bank_get_or_add(&s->timeline_bank, sel->id);
      if (nt) {
        const StudioTrackProp prop = (StudioTrackProp)SDL_clamp(
            s->tl_selected_prop, 0, (int)STUDIO_PROP_COUNT - 1);
        const float val = studio_timeline_read_node_prop(sel, prop);
        const StudioEaseKind ease =
            prop == STUDIO_PROP_VISIBLE ? STUDIO_EASE_STEP : STUDIO_EASE_LINEAR;
        const int idx = studio_timeline_track_set_key(
            &nt->tracks[prop], s->tl_playhead_ms, val, ease);
        if (idx >= 0) {
          s->tl_selected_key = idx;
          editor_record(s);
          studio_status(s, "Keyframe added.");
        }
      }
    }
    break;
  case TL_KEY_ALL:
    if (!a->playing && editor_selection(s)) {
      MtEditorNode *sel = editor_selection(s);
      StudioNodeTimeline *nt =
          studio_timeline_bank_get_or_add(&s->timeline_bank, sel->id);
      if (nt) {
        for (int p = 0; p < STUDIO_PROP_VISIBLE; ++p) {
          const StudioTrackProp prop = (StudioTrackProp)p;
          const float val = studio_timeline_read_node_prop(sel, prop);
          const int idx = studio_timeline_track_set_key(
              &nt->tracks[prop], s->tl_playhead_ms, val, STUDIO_EASE_LINEAR);
          if (p == s->tl_selected_prop && idx >= 0)
            s->tl_selected_key = idx;
        }
        editor_record(s);
        studio_status(s, "Recorded all transform keyframes.");
      }
    }
    break;
  case TL_DEL_KEY:
    if (!a->playing && editor_selection(s)) {
      StudioNodeTimeline *nt =
          studio_timeline_bank_find(&s->timeline_bank, editor_selection(s)->id);
      if (nt && s->tl_selected_prop >= 0 &&
          s->tl_selected_prop < STUDIO_PROP_COUNT &&
          studio_timeline_track_remove_key(&nt->tracks[s->tl_selected_prop],
                                           s->tl_selected_key)) {
        s->tl_selected_key = -1;
        editor_record(s);
        studio_status(s, "Keyframe deleted.");
      }
    }
    break;
  case TL_EASE:
    if (!a->playing && editor_selection(s)) {
      StudioNodeTimeline *nt =
          studio_timeline_bank_find(&s->timeline_bank, editor_selection(s)->id);
      if (nt && s->tl_selected_prop >= 0 &&
          s->tl_selected_prop < STUDIO_PROP_COUNT && s->tl_selected_key >= 0 &&
          s->tl_selected_key < nt->tracks[s->tl_selected_prop].count) {
        StudioKeyframe *kf =
            &nt->tracks[s->tl_selected_prop].keys[s->tl_selected_key];
        kf->ease = (StudioEaseKind)(((int)kf->ease + 1) % STUDIO_EASE_COUNT);
        editor_record(s);
        studio_status(s, "Keyframe easing updated.");
      }
    }
    break;
  case TL_LOOP:
    if (!a->playing && editor_selection(s)) {
      StudioNodeTimeline *nt = studio_timeline_bank_get_or_add(
          &s->timeline_bank, editor_selection(s)->id);
      if (nt) {
        nt->loop = !nt->loop;
        editor_record(s);
        studio_status(s, nt->loop ? "Timeline loop enabled."
                                  : "Timeline set to play once.");
      }
    }
    break;
  case TL_DUR_DEC:
  case TL_DUR_INC:
    if (!a->playing && editor_selection(s)) {
      StudioNodeTimeline *nt = studio_timeline_bank_get_or_add(
          &s->timeline_bank, editor_selection(s)->id);
      if (nt) {
        if (h.action == TL_DUR_DEC)
          nt->duration_ms =
              nt->duration_ms > 1000U ? nt->duration_ms - 500U : 500U;
        else
          nt->duration_ms = nt->duration_ms + 500U <= 30000U
                                ? nt->duration_ms + 500U
                                : 30000U;
        if (s->tl_playhead_ms > nt->duration_ms)
          s->tl_playhead_ms = nt->duration_ms;
        editor_record(s);
        studio_status(s, "Timeline duration updated.");
      }
    }
    break;
  case TL_SNAP:
    s->tl_snap_off = !s->tl_snap_off;
    studio_status(s, !s->tl_snap_off ? "Timeline 50ms snap enabled."
                                     : "Timeline snap disabled.");
    break;
  case TL_ADD_EVENT:
    if (!a->playing) {
      int hit_idx = -1;
      for (int e = 0; e < s->anim_events.count; ++e) {
        const uint32_t dt_ms =
            s->anim_events.items[e].time_ms > s->tl_playhead_ms
                ? s->anim_events.items[e].time_ms - s->tl_playhead_ms
                : s->tl_playhead_ms - s->anim_events.items[e].time_ms;
        if (dt_ms <= 20U) {
          hit_idx = e;
          break;
        }
      }
      if (hit_idx >= 0) {
        if (hit_idx + 1 < s->anim_events.count) {
          SDL_memmove(&s->anim_events.items[hit_idx],
                      &s->anim_events.items[hit_idx + 1],
                      (size_t)(s->anim_events.count - hit_idx - 1) *
                          sizeof(s->anim_events.items[0]));
        }
        s->anim_events.count--;
        editor_record(s);
        studio_status(s, "Removed timeline event marker.");
      } else {
        static const char *const kEvtNames[3] = {"Step", "Jump", "Hit"};
        const char *ename = kEvtNames[s->anim_events.count % 3];
        if (studio_anim_events_add(&s->anim_events, s->tl_playhead_ms, ename,
                                   "auto")) {
          editor_record(s);
          char msg[64];
          SDL_snprintf(msg, sizeof(msg), "Added event '%s' at %ums.", ename,
                       (unsigned)s->tl_playhead_ms);
          studio_status(s, msg);
        } else {
          studio_status(s, "Timeline event marker limit reached.");
        }
      }
    }
    break;
  case TL_SELECT_TRACK:
    if (i >= 0 && i < STUDIO_PROP_COUNT) {
      s->tl_selected_prop = i;
      s->tl_selected_key = -1;
    }
    break;
  case TL_RULER:
    if (!a->playing) {
      const MtEditorNode *sel = editor_selection(s);
      const StudioNodeTimeline *nt =
          sel ? studio_timeline_bank_find_const(&s->timeline_bank, sel->id)
              : NULL;
      const uint32_t dur_ms = nt ? SDL_max(100U, nt->duration_ms) : 2000U;
      s->tl_playing = false;
      s->tl_scrubbing = true;
      s->tl_playhead_ms = timeline_x_to_ms(s, s->mouse.x, dur_ms);
      timeline_apply_scrub(s);
    }
    break;
  case TL_KEY_HIT:
    if (!a->playing && editor_selection(s)) {
      const int prop = i >> 12;
      const int kidx = i & 0xFFF;
      StudioNodeTimeline *nt =
          studio_timeline_bank_find(&s->timeline_bank, editor_selection(s)->id);
      if (nt && prop >= 0 && prop < STUDIO_PROP_COUNT && kidx >= 0 &&
          kidx < nt->tracks[prop].count) {
        s->tl_playing = false;
        s->tl_selected_prop = prop;
        s->tl_selected_key = kidx;
        s->tl_playhead_ms = nt->tracks[prop].keys[kidx].time_ms;
        s->tl_dragging_key = true;
        s->tl_drag_key_orig_ms = s->tl_playhead_ms;
        timeline_apply_scrub(s);
      }
    }
    break;
  case FX_VIEW_MODE:
    s->fx_subtab = (i >= 0 && i <= 3) ? i : 0;
    studio_status(s, s->fx_subtab == 1   ? "Switched to Lighting & Shaders."
                     : s->fx_subtab == 2 ? "Switched to 2D Particles."
                     : s->fx_subtab == 3 ? "Switched to 2D Engine Systems."
                                         : "Switched to Effects.");
    break;
  case LIGHT_TOGGLE:
    if (!a->playing) {
      s->lighting.enabled = !s->lighting.enabled;
      editor_record(s);
      studio_status(s, s->lighting.enabled ? "2D lighting enabled."
                                           : "2D lighting disabled.");
    }
    break;
  case LIGHT_SHADOWS:
    if (!a->playing) {
      s->lighting.shadows_enabled = !s->lighting.shadows_enabled;
      editor_record(s);
      studio_status(s, s->lighting.shadows_enabled ? "2D shadows enabled."
                                                   : "2D shadows disabled.");
    }
    break;
  case LIGHT_AMBIENT_DEC:
  case LIGHT_AMBIENT_INC:
    if (!a->playing) {
      const float delta = (h.action == LIGHT_AMBIENT_INC) ? 0.05f : -0.05f;
      s->lighting.ambient = SDL_clamp(s->lighting.ambient + delta, 0.05f, 1.0f);
      editor_record(s);
      studio_status(s, "Ambient light updated.");
    }
    break;
  case SHADER_PRESET:
    if (!a->playing) {
      s->lighting.shader_preset =
          (StudioShaderPreset)(((int)s->lighting.shader_preset + 1) %
                               STUDIO_SHADER_COUNT);
      editor_record(s);
      studio_status(s, "Shader preset cycled.");
    }
    break;
  case SHADER_GPU_FX:
    if (!a->playing) {
      s->lighting.gpu_post_fx = !s->lighting.gpu_post_fx;
      editor_record(s);
      studio_status(s, s->lighting.gpu_post_fx ? "Vulkan GPU shader FX enabled."
                                               : "Vulkan GPU shader FX off.");
    }
    break;
  case LIGHT_ADD_POINT:
  case LIGHT_ADD_DIR:
    if (!a->playing) {
      const MtEditorNode *sel = editor_selection(s);
      const MtVec2 pos = sel ? sel->transform.translation : a->camera.position;
      StudioLight nl = {
          .node_id = 0,
          .kind = h.action == LIGHT_ADD_DIR ? STUDIO_LIGHT_DIRECTIONAL
                                            : STUDIO_LIGHT_POINT,
          .position = pos,
          .radius = 6.0f,
          .intensity = 1.2f,
          .color_hex = h.action == LIGHT_ADD_DIR ? 0xFFF2D6U : 0xFFD28AU,
          .cast_shadows = true,
          .enabled = true};
      const int idx = studio_lighting_add(&s->lighting, nl);
      if (idx >= 0) {
        s->selected_light = idx;
        s->lighting.enabled = true;
        editor_record(s);
        studio_status(s, h.action == LIGHT_ADD_DIR ? "Directional light added."
                                                   : "Point light added.");
      }
    }
    break;
  case LIGHT_BIND_NODE:
    if (!a->playing && s->selected_light >= 0 &&
        s->selected_light < s->lighting.count && editor_selection(s)) {
      StudioLight *l = &s->lighting.lights[s->selected_light];
      const MtEditorNode *sel = editor_selection(s);
      if (l->node_id == sel->id) {
        l->position = studio_light_world_pos(l, &a->scene);
        l->node_id = 0;
        studio_status(s, "Light unbound from object.");
      } else {
        l->node_id = sel->id;
        l->position = (MtVec2){0.0f, 0.0f};
        studio_status(s, "Light bound to selected object.");
      }
      editor_record(s);
    }
    break;
  case LIGHT_COLOR:
    if (!a->playing && s->selected_light >= 0 &&
        s->selected_light < s->lighting.count) {
      static const uint32_t kLightColors[6] = {0xFFD28AU, 0x7CC4FFU, 0xFF7B47U,
                                               0x6BFFB8U, 0xE6A8FFU, 0xFFFFFFU};
      StudioLight *l = &s->lighting.lights[s->selected_light];
      int cur = 0;
      for (int c = 0; c < 6; ++c)
        if (kLightColors[c] == l->color_hex)
          cur = c;
      l->color_hex = kLightColors[(cur + 1) % 6];
      editor_record(s);
      studio_status(s, "Light color updated.");
    }
    break;
  case LIGHT_RAD_DEC:
  case LIGHT_RAD_INC:
    if (!a->playing && s->selected_light >= 0 &&
        s->selected_light < s->lighting.count) {
      StudioLight *l = &s->lighting.lights[s->selected_light];
      const float d = (h.action == LIGHT_RAD_INC) ? 1.0f : -1.0f;
      l->radius = SDL_clamp(l->radius + d, 0.5f, 30.0f);
      editor_record(s);
      studio_status(s, "Light radius updated.");
    }
    break;
  case LIGHT_INT_DEC:
  case LIGHT_INT_INC:
    if (!a->playing && s->selected_light >= 0 &&
        s->selected_light < s->lighting.count) {
      StudioLight *l = &s->lighting.lights[s->selected_light];
      const float d = (h.action == LIGHT_INT_INC) ? 0.2f : -0.2f;
      l->intensity = SDL_clamp(l->intensity + d, 0.1f, 3.0f);
      editor_record(s);
      studio_status(s, "Light intensity updated.");
    }
    break;
  case LIGHT_CAST:
    if (!a->playing && s->selected_light >= 0 &&
        s->selected_light < s->lighting.count) {
      StudioLight *l = &s->lighting.lights[s->selected_light];
      l->cast_shadows = !l->cast_shadows;
      editor_record(s);
      studio_status(s, l->cast_shadows ? "Light casts shadows."
                                       : "Light shadows disabled.");
    }
    break;
  case LIGHT_DEL:
    if (!a->playing &&
        studio_lighting_remove(&s->lighting, s->selected_light)) {
      if (s->selected_light >= s->lighting.count)
        s->selected_light = s->lighting.count - 1;
      editor_record(s);
      studio_status(s, "Light deleted.");
    }
    break;
  case LIGHT_SELECT:
    if (i >= 0 && i < s->lighting.count)
      s->selected_light = i;
    break;
  case PARTICLE_ADD_PRESET:
    if (!a->playing && i >= 0 && i < STUDIO_PARTICLE_PRESET_COUNT) {
      StudioParticleEmitter em =
          studio_particle_preset((StudioParticlePreset)i);
      if (a->selected < a->scene.count) {
        em.node_id = (uint32_t)a->scene.nodes[a->selected].id;
        em.pos = a->scene.nodes[a->selected].transform.translation;
      } else {
        em.pos = a->camera.position;
      }
      const int idx = studio_particles_add_emitter(&s->particle_bank, em);
      if (idx >= 0) {
        studio_particles_burst(&s->particle_bank, idx, 16);
        editor_record(s);
        studio_status(s, "2D particle emitter added.");
      }
    }
    break;
  case PARTICLE_BURST_ALL:
    for (int p = 0; p < s->particle_bank.emitter_count; ++p)
      studio_particles_burst(&s->particle_bank, p, 24);
    studio_status(s, "Triggered particle burst.");
    break;
  case PARTICLE_CLEAR:
    if (!a->playing) {
      studio_particles_clear(&s->particle_bank);
      s->selected_emitter = 0;
      editor_record(s);
      studio_status(s, "Cleared 2D particle emitters.");
    }
    break;
  case PARTICLE_SELECT:
    if (i >= 0 && i < s->particle_bank.emitter_count)
      s->selected_emitter = i;
    break;
  case PARTICLE_ATTACH:
    if (!a->playing && s->particle_bank.emitter_count > 0) {
      const int ei =
          SDL_clamp(s->selected_emitter, 0, s->particle_bank.emitter_count - 1);
      if (a->selected < a->scene.count) {
        s->particle_bank.emitters[ei].node_id =
            (uint32_t)a->scene.nodes[a->selected].id;
        s->particle_bank.emitters[ei].pos =
            a->scene.nodes[a->selected].transform.translation;
        editor_record(s);
        studio_status(s, "Emitter attached to selected object.");
      } else {
        s->particle_bank.emitters[ei].node_id = 0;
        editor_record(s);
        studio_status(s, "Emitter detached from object.");
      }
    }
    break;
  case PARTICLE_TOGGLE_LOOP:
    if (!a->playing && s->particle_bank.emitter_count > 0) {
      const int ei =
          SDL_clamp(s->selected_emitter, 0, s->particle_bank.emitter_count - 1);
      s->particle_bank.emitters[ei].looping =
          !s->particle_bank.emitters[ei].looping;
      editor_record(s);
      studio_status(s, s->particle_bank.emitters[ei].looping
                           ? "Emitter looping enabled."
                           : "Emitter set to one-shot.");
    }
    break;
  case PARTICLE_PREVIEW_TOGGLE:
    s->particle_edit_preview = !s->particle_edit_preview;
    studio_status(s, s->particle_edit_preview ? "Particle live preview enabled."
                                              : "Particle live preview off.");
    break;
  case PARTICLE_PARAM:
    if (!a->playing && s->particle_bank.emitter_count > 0 && i >= 0 && i < 10) {
      const int ei =
          SDL_clamp(s->selected_emitter, 0, s->particle_bank.emitter_count - 1);
      StudioParticleEmitter *em = &s->particle_bank.emitters[ei];
      switch (i) {
      case 0:
        em->rate = SDL_clamp(em->rate - 5.0f, 1.0f, 200.0f);
        break;
      case 1:
        em->rate = SDL_clamp(em->rate + 5.0f, 1.0f, 200.0f);
        break;
      case 2:
        em->lifetime = SDL_clamp(em->lifetime - 0.15f, 0.1f, 8.0f);
        break;
      case 3:
        em->lifetime = SDL_clamp(em->lifetime + 0.15f, 0.1f, 8.0f);
        break;
      case 4:
        em->speed_min = SDL_clamp(em->speed_min - 0.5f, 0.0f, 20.0f);
        em->speed_max =
            SDL_clamp(em->speed_max - 0.5f, em->speed_min + 0.1f, 25.0f);
        break;
      case 5:
        em->speed_min = SDL_clamp(em->speed_min + 0.5f, 0.0f, 20.0f);
        em->speed_max =
            SDL_clamp(em->speed_max + 0.5f, em->speed_min + 0.1f, 25.0f);
        break;
      case 6:
        em->gravity.y = SDL_clamp(em->gravity.y - 1.0f, -20.0f, 20.0f);
        break;
      case 7:
        em->gravity.y = SDL_clamp(em->gravity.y + 1.0f, -20.0f, 20.0f);
        break;
      case 8:
        em->size_start = SDL_clamp(em->size_start - 0.05f, 0.05f, 2.0f);
        break;
      case 9:
        em->size_start = SDL_clamp(em->size_start + 0.05f, 0.05f, 2.0f);
        break;
      default:
        break;
      }
      editor_record(s);
      studio_status(s, "Updated particle emitter parameter.");
    }
    break;
  case PARTICLE_REMOVE:
    if (!a->playing && s->particle_bank.emitter_count > 0) {
      const int ei =
          SDL_clamp(s->selected_emitter, 0, s->particle_bank.emitter_count - 1);
      for (int k = ei + 1; k < s->particle_bank.emitter_count; ++k)
        s->particle_bank.emitters[k - 1] = s->particle_bank.emitters[k];
      s->particle_bank.emitter_count--;
      if (s->selected_emitter >= s->particle_bank.emitter_count)
        s->selected_emitter = SDL_max(0, s->particle_bank.emitter_count - 1);
      editor_record(s);
      studio_status(s, "Removed particle emitter.");
    }
    break;
  case SYS_UI_ADD:
    if (!a->playing) {
      if (i == 0) {
        StudioUiWidget bar = {.kind = STUDIO_UI_PROGRESS,
                              .anchor = STUDIO_ANCHOR_TOP_LEFT,
                              .x = 16.0f,
                              .y = 52.0f,
                              .w = 168.0f,
                              .h = 22.0f,
                              .value = 80.0f,
                              .max_value = 100.0f,
                              .bg_hex = 0x1A202CU,
                              .fg_hex = 0x3BD68CU,
                              .visible = true};
        SDL_strlcpy(bar.name, "hp_bar", sizeof(bar.name));
        SDL_strlcpy(bar.text, "HP 80/100", sizeof(bar.text));
        (void)studio_game_ui_add(&s->game_ui, bar);
        editor_record(s);
        studio_status(s, "Added HUD progress bar.");
      } else if (i == 1) {
        StudioUiWidget btn = {.kind = STUDIO_UI_BUTTON,
                              .anchor = STUDIO_ANCHOR_BOTTOM_CENTER,
                              .x = 0.0f,
                              .y = -24.0f,
                              .w = 132.0f,
                              .h = 30.0f,
                              .bg_hex = 0x1E2634U,
                              .fg_hex = 0xF0F4FCU,
                              .visible = true,
                              .focusable = true};
        SDL_strlcpy(btn.name, "action_btn", sizeof(btn.name));
        SDL_strlcpy(btn.text, "@menu.play", sizeof(btn.text));
        SDL_strlcpy(btn.action, "continue", sizeof(btn.action));
        (void)studio_game_ui_add(&s->game_ui, btn);
        editor_record(s);
        studio_status(s, "Added focusable HUD button.");
      } else if (i == 2) {
        studio_game_ui_clear(&s->game_ui);
        s->selected_ui_widget = 0;
        editor_record(s);
        studio_status(s, "Cleared in-game HUD widgets.");
      } else if (i == 3) {
        StudioUiWidget lbl = {.kind = STUDIO_UI_LABEL,
                              .anchor = STUDIO_ANCHOR_TOP_RIGHT,
                              .x = -16.0f,
                              .y = 16.0f,
                              .w = 132.0f,
                              .h = 24.0f,
                              .bg_hex = 0x1A202CU,
                              .fg_hex = 0xF0F4FCU,
                              .visible = true};
        SDL_strlcpy(lbl.name, "score_lbl", sizeof(lbl.name));
        SDL_strlcpy(lbl.text, "@menu.score", sizeof(lbl.text));
        SDL_strlcpy(lbl.action, "bind:score", sizeof(lbl.action));
        (void)studio_game_ui_add(&s->game_ui, lbl);
        editor_record(s);
        studio_status(s, "Added score-bound HUD label.");
      }
    }
    break;
  case SYS_AUDIO_MUTE:
    if (i >= 0 && i < STUDIO_BUS_COUNT) {
      s->audio_mixer.buses[i].muted = !s->audio_mixer.buses[i].muted;
      studio_status(s, s->audio_mixer.buses[i].muted ? "Audio bus muted."
                                                     : "Audio bus unmuted.");
    }
    break;
  case SYS_CAM_TOGGLE:
    if (i == 0 && !a->playing) {
      if (s->camera2d.follow_node_id != 0) {
        s->camera2d.follow_node_id = 0;
        studio_status(s, "2D camera follow disabled.");
      } else if (a->selected < a->scene.count) {
        s->camera2d.follow_node_id = (uint32_t)a->scene.nodes[a->selected].id;
        studio_status(s, "2D camera bound to selected object.");
      } else {
        studio_status(s, "Select an object to bind 2D camera follow.");
      }
      editor_record(s);
    } else if (i == 1 && !a->playing) {
      s->camera2d.pixel_perfect = !s->camera2d.pixel_perfect;
      editor_record(s);
      studio_status(s, s->camera2d.pixel_perfect
                           ? "Pixel-perfect 2D camera enabled."
                           : "Pixel-perfect 2D camera disabled.");
    } else if (i == 2 && !a->playing) {
      s->camera2d.use_bounds = !s->camera2d.use_bounds;
      if (s->camera2d.use_bounds && s->camera2d.min_x == s->camera2d.max_x) {
        s->camera2d.min_x = -12.0f;
        s->camera2d.max_x = 12.0f;
        s->camera2d.min_y = -8.0f;
        s->camera2d.max_y = 8.0f;
      }
      editor_record(s);
      studio_status(s, s->camera2d.use_bounds ? "2D camera bounds enabled."
                                              : "2D camera bounds disabled.");
    } else if (i == 3) {
      studio_camera2d_add_trauma(&s->camera2d, 0.7f);
      studio_status(s, "Triggered 2D camera screen shake.");
    } else if (i == 4 && !a->playing) {
      const int idx = s->camera2d.parallax_count;
      const float sx = SDL_clamp(0.25f * (float)(idx + 1), 0.10f, 0.95f);
      StudioParallaxLayer pl = {.scroll_x = sx,
                                .scroll_y = sx * 0.4f,
                                .repeat_x = true,
                                .z_order = -10 + idx};
      if (s->selected_asset >= 0 && s->selected_asset < s->count &&
          !s->media[s->selected_asset].audio &&
          !s->media[s->selected_asset].broken)
        SDL_strlcpy(pl.asset_path, s->media[s->selected_asset].path,
                    sizeof(pl.asset_path));
      SDL_snprintf(pl.name, sizeof(pl.name), "Layer %d", idx + 1);
      if (studio_camera2d_add_parallax(&s->camera2d, pl) >= 0) {
        editor_record(s);
        studio_status(s, "Added 2D parallax layer.");
      }
    }
    break;
  case SYS_FSM_ACTION:
    if (!a->playing && i == 0) {
      const uint32_t nid = a->selected < a->scene.count
                               ? (uint32_t)a->scene.nodes[a->selected].id
                               : 1U;
      if (studio_fsm_get_or_add(&s->fsm_bank, nid, "idle") >= 0) {
        (void)studio_fsm_add_transition(&s->fsm_bank, nid, "idle", "collide",
                                        "hit");
        (void)studio_fsm_add_transition(&s->fsm_bank, nid, "hit", "recover",
                                        "idle");
        editor_record(s);
        studio_status(s, "Added Idle/Hit FSM to selected object.");
      }
    }
    break;
  case SYS_DEBUG_TOGGLE:
    if (i == 0) {
      s->live_debugger.show_nav_grid = !s->live_debugger.show_nav_grid;
      studio_status(s, s->live_debugger.show_nav_grid
                           ? "Navigation grid overlay shown."
                           : "Navigation grid overlay hidden.");
    } else if (i == 1) {
      s->live_debugger.show_camera_bounds =
          !s->live_debugger.show_camera_bounds;
      studio_status(s, s->live_debugger.show_camera_bounds
                           ? "2D camera bounds overlay shown."
                           : "2D camera bounds overlay hidden.");
    }
    break;
  case SYS_OPEN_PANEL:
    s->filter = 5;
    s->fx_subtab = 3;
    s->shell_menu = 0;
    if (s->hide_bottom || s->show_log) {
      s->hide_bottom = false;
      s->show_log = false;
      studio_apply_layout(s);
    }
    studio_status(s, "Opened 2D Engine Systems panel.");
    break;
  case SYS_PAGE:
    s->sys_page = SDL_clamp(i, 0, 6);
    s->rebind_action_idx = -1;
    break;
  case SYS_INPUT_REBIND:
    if (!a->playing && i >= 0 && i < s->input_map.count) {
      s->rebind_action_idx = (s->rebind_action_idx == i) ? -1 : i;
      studio_status(s, s->rebind_action_idx >= 0
                           ? "Press any key to rebind (ESC cancels)."
                           : "Key rebind cancelled.");
    }
    break;
  case SYS_INPUT_DEADZONE:
    if (!a->playing && s->input_map.count > 0) {
      const float cur = s->input_map.items[0].deadzone;
      const float next_dz = cur < 0.20f ? 0.25f : (cur < 0.30f ? 0.35f : 0.15f);
      for (int k = 0; k < s->input_map.count; ++k)
        s->input_map.items[k].deadzone = next_dz;
      editor_record(s);
      studio_status(s, "Updated input deadzone.");
    }
    break;
  case SYS_INPUT_RESET:
    if (!a->playing) {
      studio_input_map_defaults(&s->input_map);
      s->rebind_action_idx = -1;
      editor_record(s);
      studio_status(s, "Reset input actions to defaults.");
    }
    break;
  case SYS_INPUT_ADD:
    if (!a->playing) {
      char aname[24];
      if (studio_input_map_find(&s->input_map, "Dash") < 0)
        SDL_strlcpy(aname, "Dash", sizeof aname);
      else
        SDL_snprintf(aname, sizeof aname, "Act%d", s->input_map.count + 1);
      if (studio_input_map_add(&s->input_map, aname, SDL_SCANCODE_LSHIFT, 0U,
                               MT_PAD_EAST, STUDIO_GPAXIS_NONE, 0.25f) >= 0) {
        editor_record(s);
        studio_status(s, "Added custom input action.");
      } else {
        studio_status(s, "Input action limit reached.");
      }
    }
    break;
  case SYS_UI_LOCALE:
    if (!a->playing) {
      const bool to_tr = SDL_strcmp(s->game_ui.i18n.active_locale, "tr") != 0;
      (void)studio_game_ui_set_locale(&s->game_ui, to_tr ? "tr" : "en");
      editor_record(s);
      studio_status(s,
                    to_tr ? "HUD locale set to TR." : "HUD locale set to EN.");
    }
    break;
  case SYS_UI_TEXT_SCALE:
    if (!a->playing) {
      const float ts = s->game_ui.text_scale;
      s->game_ui.text_scale = ts < 1.1f ? 1.25f : (ts < 1.35f ? 1.5f : 1.0f);
      editor_record(s);
      char msg[48];
      SDL_snprintf(msg, sizeof msg, "HUD text scale: %.2gx.",
                   (double)s->game_ui.text_scale);
      studio_status(s, msg);
    }
    break;
  case SYS_UI_ASPECT:
    s->hud_preview_aspect = (s->hud_preview_aspect + 1) % 4;
    break;
  case SYS_UI_PREVIEW:
    s->hud_edit_preview = !s->hud_edit_preview;
    studio_status(s, s->hud_edit_preview ? "HUD edit preview enabled."
                                         : "HUD edit preview hidden.");
    break;
  case SYS_UI_SELECT:
    if (s->game_ui.count > 0)
      s->selected_ui_widget = (s->selected_ui_widget + 1) % s->game_ui.count;
    break;
  case SYS_UI_ANCHOR:
    if (!a->playing && s->game_ui.count > 0) {
      const int wi = SDL_clamp(s->selected_ui_widget, 0, s->game_ui.count - 1);
      StudioUiWidget *w = &s->game_ui.items[wi];
      w->anchor = (StudioUiAnchor)(((int)w->anchor + 1) % STUDIO_ANCHOR_COUNT);
      editor_record(s);
      char msg[64];
      SDL_snprintf(msg, sizeof msg, "HUD anchor: %s",
                   studio_ui_anchor_name(w->anchor));
      studio_status(s, msg);
    }
    break;
  case SYS_UI_BIND_SCORE:
    if (!a->playing && s->game_ui.count > 0) {
      const int wi = SDL_clamp(s->selected_ui_widget, 0, s->game_ui.count - 1);
      StudioUiWidget *w = &s->game_ui.items[wi];
      if (SDL_strcmp(w->action, "bind:score") == 0)
        w->action[0] = '\0';
      else
        SDL_strlcpy(w->action, "bind:score", sizeof w->action);
      editor_record(s);
      studio_status(s, w->action[0] ? "HUD widget bound to score."
                                    : "HUD score binding cleared.");
    }
    break;
  case SYS_AUDIO_VOL:
    if (i >= 0 && i < STUDIO_BUS_COUNT) {
      float v = s->audio_mixer.buses[i].volume + 0.25f;
      if (v > 1.05f)
        v = 0.0f;
      s->audio_mixer.buses[i].volume = SDL_clamp(v, 0.0f, 1.0f);
      editor_record(s);
      studio_status(s, "Adjusted audio bus volume.");
    }
    break;
  case SYS_AUDIO_SOLO:
    if (i >= 0 && i < STUDIO_BUS_COUNT) {
      s->audio_mixer.buses[i].solo = !s->audio_mixer.buses[i].solo;
      editor_record(s);
      studio_status(s, s->audio_mixer.buses[i].solo ? "Audio bus solo enabled."
                                                    : "Audio bus solo off.");
    }
    break;
  case SYS_AUDIO_FADE:
    if (i >= 0 && i < STUDIO_BUS_COUNT) {
      const float target = s->audio_mixer.buses[i].volume > 0.3f ? 0.1f : 0.8f;
      studio_audio_mixer_fade_bus(&s->audio_mixer, (StudioAudioBusId)i, target,
                                  1.2f);
      studio_status(s, "Started audio bus fade.");
    }
    break;
  case SYS_AUDIO_SELECT_BUS:
    if (i >= 0 && i < STUDIO_BUS_COUNT)
      s->selected_audio_bus = i;
    break;
  case SYS_AUDIO_VOL_STEP:
    if (!a->playing) {
      const int sb = SDL_clamp(s->selected_audio_bus, 0, STUDIO_BUS_COUNT - 1);
      s->audio_mixer.buses[sb].volume = SDL_clamp(
          s->audio_mixer.buses[sb].volume + (i < 0 ? -0.1f : 0.1f), 0.0f, 1.0f);
      s->audio_mixer.buses[sb].fade_target = s->audio_mixer.buses[sb].volume;
      s->audio_mixer.buses[sb].fade_rate = 0.0f;
      editor_record(s);
      studio_status(s, "Adjusted selected audio bus volume.");
    }
    break;
  case SYS_AUDIO_DUCK:
    if (!a->playing) {
      s->audio_mixer.duck_music = !s->audio_mixer.duck_music;
      editor_record(s);
      studio_status(s, s->audio_mixer.duck_music
                           ? "Music auto-ducking enabled."
                           : "Music auto-ducking disabled.");
    }
    break;
  case SYS_AUDIO_CUE_PRESET:
    s->selected_audio_cue_preset = (s->selected_audio_cue_preset + 1) % 5;
    break;
  case SYS_AUDIO_CUE_LOOP:
    if (!a->playing) {
      static const char *const kCueNames[5] = {"Jump", "Hit", "Music", "Click",
                                               "Step"};
      const int cp = SDL_clamp(s->selected_audio_cue_preset, 0, 4);
      const int ci =
          studio_audio_mixer_find_cue(&s->audio_mixer, kCueNames[cp]);
      if (ci >= 0) {
        s->audio_mixer.cues[ci].loop = !s->audio_mixer.cues[ci].loop;
        editor_record(s);
        studio_status(s, s->audio_mixer.cues[ci].loop ? "Audio cue loop on."
                                                      : "Audio cue loop off.");
      }
    }
    break;
  case SYS_AUDIO_BIND_CUE:
    if (!a->playing) {
      static const char *const kCueNames[5] = {"Jump", "Hit", "Music", "Click",
                                               "Step"};
      const int cp = SDL_clamp(s->selected_audio_cue_preset, 0, 4);
      const char *wav = NULL;
      if (s->selected_asset >= 0 && s->selected_asset < s->count &&
          s->media[s->selected_asset].audio) {
        wav = s->media[s->selected_asset].path;
      } else {
        for (int k = 0; k < s->count; ++k) {
          if (s->media[k].audio && !s->media[k].broken) {
            wav = s->media[k].path;
            break;
          }
        }
      }
      if (wav) {
        const bool is_music = (cp == 2);
        const bool is_ui = (cp == 3);
        StudioAudioCue cue = {.bus = is_music ? STUDIO_BUS_MUSIC
                                     : is_ui  ? STUDIO_BUS_UI
                                              : STUDIO_BUS_SFX,
                              .volume = 0.9f,
                              .pitch = 1.0f,
                              .spatial_radius =
                                  (is_music || is_ui) ? 0.0f : 12.0f,
                              .loop = is_music};
        SDL_strlcpy(cue.event_name, kCueNames[cp], sizeof cue.event_name);
        SDL_strlcpy(cue.asset_path, wav, sizeof cue.asset_path);
        (void)studio_audio_mixer_set_cue(&s->audio_mixer, cue);
        editor_record(s);
        char msg[64];
        SDL_snprintf(msg, sizeof msg, "Bound audio cue '%s'.", kCueNames[cp]);
        studio_status(s, msg);
      } else {
        studio_status(s, "Import a WAV asset first to bind a cue.");
      }
    }
    break;
  case SYS_AUDIO_TEST: {
    static const char *const kCueNames[5] = {"Jump", "Hit", "Music", "Click",
                                             "Step"};
    const int cp = SDL_clamp(s->selected_audio_cue_preset, 0, 4);
    const bool spatial = (cp != 2 && cp != 3);
    const MtVec2 pos = {s->app.camera.position.x + (spatial ? 2.5f : 0.0f),
                        s->app.camera.position.y};
    if (studio_play_spatial_cue(s, kCueNames[cp], pos, spatial))
      studio_status(s, "Played 2D audio cue.");
    else
      studio_status(s, "No audio cue or WAV asset available.");
    break;
  }
  case SYS_CAM_DAMPING:
    if (!a->playing) {
      s->camera2d.damping = s->camera2d.damping < 5.0f    ? 8.0f
                            : s->camera2d.damping < 12.0f ? 16.0f
                                                          : 3.0f;
      editor_record(s);
      studio_status(s, "Updated 2D camera damping.");
    }
    break;
  case SYS_CAM_DEADZONE:
    if (!a->playing) {
      const float dz = SDL_clamp(
          s->camera2d.deadzone.x + (i < 0 ? -0.25f : 0.25f), 0.0f, 5.0f);
      s->camera2d.deadzone = (MtVec2){dz, dz};
      editor_record(s);
      studio_status(s, "Updated 2D camera deadzone.");
    }
    break;
  case SYS_CAM_CLEAR_PARALLAX:
    if (!a->playing) {
      s->camera2d.parallax_count = 0;
      editor_record(s);
      studio_status(s, "Cleared 2D parallax layers.");
    }
    break;
  case SYS_PHYS_MAT:
    if (!a->playing) {
      s->phys_material =
          (StudioPhysMaterialKind)(((int)s->phys_material + 1) % 4);
      editor_record(s);
      static const char *const kMatNames[4] = {"Default", "Ice", "Bouncy",
                                               "Sticky"};
      char msg[64];
      SDL_snprintf(msg, sizeof msg, "Physics material: %s",
                   kMatNames[(int)s->phys_material]);
      studio_status(s, msg);
    }
    break;
  case SYS_NAV_TOGGLE:
    s->nav_active = !s->nav_active;
    if (s->nav_active) {
      const MtEditorScene *sc = a->playing ? &a->preview.runtime : &a->scene;
      if (sc->count >= 2) {
        s->nav_agent_id = sc->nodes[sc->count - 1].id;
        s->nav_target_id = sc->nodes[0].id;
      } else if (sc->count == 1) {
        s->nav_agent_id = sc->nodes[0].id;
        s->nav_target_id = sc->nodes[0].id;
      }
      s->live_debugger.show_nav_grid = true;
      s->nav_step_counter = 0;
      studio_nav_recompute(s);
      studio_status(s, "A* navigation agent enabled.");
    } else {
      studio_status(s, "A* navigation agent paused.");
    }
    break;
  case SYS_SKEL_ADD:
    if (!a->playing) {
      studio_skeleton2d_init(&s->skeleton);
      const int root = studio_skeleton2d_add_bone(
          &s->skeleton, "Spine", -1, (MtVec2){0.0f, 0.0f}, 1.57f, 0.7f);
      const int arm = studio_skeleton2d_add_bone(
          &s->skeleton, "Arm", root, (MtVec2){0.7f, 0.0f}, -0.6f, 0.6f);
      (void)studio_skeleton2d_add_bone(&s->skeleton, "Hand", arm,
                                       (MtVec2){0.6f, 0.0f}, -0.4f, 0.35f);
      if (a->scene.count > 0) {
        const MtEditorNode *n = a->selected < a->scene.count
                                    ? &a->scene.nodes[a->selected]
                                    : &a->scene.nodes[0];
        studio_skeleton2d_solve_fk(&s->skeleton, n->transform.translation,
                                   n->transform.radians);
      }
      s->live_debugger.show_skeleton = true;
      studio_status(s, "Added 3-bone 2D FK skeleton rig.");
    }
    break;
  case SYS_SAVE_SLOT:
    (void)studio_quick_save_game(s);
    break;
  case SYS_LOAD_SLOT:
    (void)studio_quick_load_game(s);
    break;
  case SYS_C23_INIT:
    (void)studio_c23_init_project_script(s);
    break;
  case SYS_C23_BUILD:
    (void)studio_c23_build_and_reload_project(s);
    break;
  case SYS_C23_UNLOAD:
    studio_hot_module_unload(&s->hot_module);
    studio_status(s, "Unloaded C23 hot-reload module.");
    break;
  case SYS_AI_ADD:
    if (!a->playing && a->scene.count > 0) {
      const size_t si = a->selected < a->scene.count ? a->selected : 0U;
      const MtEditorNode *n = &a->scene.nodes[si];
      uint64_t target_id = 0U;
      for (size_t ni = 0; ni < a->scene.count; ++ni) {
        if (a->scene.nodes[ni].id != n->id) {
          target_id = a->scene.nodes[ni].id;
          break;
        }
      }
      const MtVec2 p = n->transform.translation;
      const StudioAiAgent ag = {.node_id = n->id,
                                .target_id = target_id,
                                .mode = STUDIO_AI_CHASE,
                                .speed = 2.4f,
                                .aggro_radius = 0.0f,
                                .patrol_a = p,
                                .patrol_b = {p.x + 3.0f, p.y},
                                .patrol_to_b = true};
      if (studio_ai_bank_set(&s->ai_bank, ag) >= 0) {
        s->live_debugger.show_nav_grid = true;
        editor_record(s);
        studio_status(s, "Attached AI Chase agent to selected object.");
      } else {
        studio_status(s, "AI agent bank is full.");
      }
    }
    break;
  case SYS_AI_MODE:
    if (!a->playing && s->ai_bank.count > 0) {
      int idx = -1;
      if (a->selected < a->scene.count)
        idx = studio_ai_bank_find(&s->ai_bank, a->scene.nodes[a->selected].id);
      if (idx < 0)
        idx = 0;
      StudioAiAgent *ag = &s->ai_bank.items[idx];
      ag->mode = (StudioAiMode)(((int)ag->mode + 1) % 3);
      ag->path_len = 0;
      ag->replan_tick = 0U;
      editor_record(s);
      static const char *const kModeNames[3] = {"Chase", "Patrol", "Flee"};
      char msg[80];
      SDL_snprintf(msg, sizeof msg, "AI agent mode: %s.",
                   kModeNames[(int)ag->mode]);
      studio_status(s, msg);
    }
    break;
  case SYS_VM_INIT:
    if (!s->has_project || !s->project_dir[0]) {
      studio_status(s, "Open or create a project before creating scene.mtvm.");
    } else {
      char vm_path[1150];
      if (studio_vm_write_starter(s->project_dir, vm_path, sizeof vm_path) &&
          studio_vm_load_file(&s->script_vm, vm_path)) {
        studio_status(s, "Created and loaded scripts/scene.mtvm.");
      } else {
        studio_status(s, s->script_vm.last_error[0]
                             ? s->script_vm.last_error
                             : "Failed to initialize scripts/scene.mtvm.");
      }
    }
    break;
  case SYS_VM_RUN: {
    if (!s->script_vm.loaded && s->has_project && s->project_dir[0]) {
      char vm_path[1150];
      if (SDL_snprintf(vm_path, sizeof vm_path, "%s/scripts/scene.mtvm",
                       s->project_dir) < (int)sizeof vm_path)
        (void)studio_vm_load_file(&s->script_vm, vm_path);
    }
    int64_t iv[8] = {0};
    iv[0] = a->preview_score;
    const MtEditorScene *sc = a->playing ? &a->preview.runtime : &a->scene;
    if (sc->count > 0) {
      const size_t ni = a->selected < sc->count ? a->selected : 0U;
      iv[1] =
          (int64_t)llroundf(sc->nodes[ni].transform.translation.x * 1000.0f);
      iv[2] =
          (int64_t)llroundf(sc->nodes[ni].transform.translation.y * 1000.0f);
    }
    iv[3] = (int64_t)s->hot_poll_counter;
    for (int vi = 0; vi < s->rule_vars.count; ++vi) {
      if (SDL_strcmp(s->rule_vars.items[vi].name, "keys") == 0) {
        iv[6] = s->rule_vars.items[vi].value;
        break;
      }
    }
    if (studio_vm_exec(&s->script_vm, iv, 256) == MT_SUCCESS) {
      char msg[96];
      SDL_snprintf(msg, sizeof msg, "VM OK: top=%lld v7=%lld (%zu steps).",
                   (long long)s->script_vm.last_result.top,
                   (long long)s->script_vm.last_result.vars[7],
                   s->script_vm.last_result.steps_executed);
      studio_status(s, msg);
    } else {
      studio_status(s, s->script_vm.last_error[0] ? s->script_vm.last_error
                                                  : "VM program not loaded.");
    }
    break;
  }
  case SYS_HOT_WATCH:
    s->hot_watch_enabled = !s->hot_watch_enabled;
    if (s->hot_watch_enabled && s->has_project && s->project_dir[0]) {
      char c23_src[1150];
      if (SDL_snprintf(c23_src, sizeof c23_src, "%s/scripts/game_module.c",
                       s->project_dir) < (int)sizeof c23_src) {
        bool dummy = false;
        (void)mt_hotreload_check(c23_src, &s->c23_src_stamp, &dummy);
      }
    }
    studio_status(s, s->hot_watch_enabled ? "Live hot-reload watch enabled."
                                          : "Live hot-reload watch disabled.");
    break;
  case SYS_DBG_PAUSE:
    studio_debug_set_paused(&s->live_debugger, !s->live_debugger.paused);
    studio_status(s, s->live_debugger.paused ? "Live debugger paused."
                                             : "Live debugger resumed.");
    break;
  case SYS_DBG_STEP:
    studio_debug_request_step(&s->live_debugger, i > 0 ? i : 1);
    if (a->playing) {
      if (a->preview.mode == MT_PREVIEW_PLAYING)
        mt_editor_preview_pause(&a->preview);
      for (int st = 0; st < (i > 0 ? i : 1); ++st)
        (void)editor_preview_input(s, STUDIO_TICK_NS, false);
    }
    studio_status(s, "Stepped debugger frames.");
    break;
  case SYS_DBG_LAYER:
    if (i == 0) {
      s->live_debugger.show_colliders = !s->live_debugger.show_colliders;
      studio_status(s, s->live_debugger.show_colliders
                           ? "Colliders overlay shown."
                           : "Colliders overlay hidden.");
    } else if (i == 1) {
      s->live_debugger.show_lights = !s->live_debugger.show_lights;
      studio_status(s, s->live_debugger.show_lights ? "Lights overlay shown."
                                                    : "Lights overlay hidden.");
    } else if (i == 2) {
      s->live_debugger.show_skeleton = !s->live_debugger.show_skeleton;
      studio_status(s, s->live_debugger.show_skeleton
                           ? "2D skeleton overlay shown."
                           : "2D skeleton overlay hidden.");
    }
    break;
  case INSPECTOR_SCROLL:
    s->inspector_scroll = SDL_clamp(s->inspector_scroll + (float)i * 48.0f,
                                    0.0f, s->inspector_max_scroll);
    break;
  case INSPECTOR_ANIM_EDIT:
    s->filter = 4;
    s->offset = 0;
    s->anim_scroll = 0;
    if (s->hide_bottom || s->show_log) {
      s->hide_bottom = false;
      s->show_log = false;
      studio_apply_layout(s);
    }
    studio_status(s, "Opened Animations in Content Drawer.");
    break;
  case BOTTOM_TAB:
    s->edit->diag_focus = false;
    if (!s->hide_bottom && i == (int)s->show_log) {
      s->hide_bottom = true;
      s->show_log = false;
      studio_apply_layout(s);
      if (editor_save_layout_cfg(s))
        studio_status(s, "Bottom panel collapsed.");
      editor_update_cursor(s);
      break;
    }
    if (i == 0) {
      s->show_log = false;
      if (s->filter == 3)
        s->filter = 0;
      if (s->hide_bottom) {
        s->hide_bottom = false;
        studio_apply_layout(s);
      }
      if (editor_save_layout_cfg(s))
        studio_status(s, "Switched to Content Drawer.");
    } else if (i == 1) {
      s->show_log = true;
      if (s->hide_bottom) {
        s->hide_bottom = false;
        studio_apply_layout(s);
      }
      if (editor_save_layout_cfg(s))
        studio_status(s, "Switched to Console.");
    }
    break;
  case CONSOLE_VIEW:
    s->edit->diag_focus = false;
    s->show_log = true;
    if (s->filter == 3)
      s->filter = 0;
    s->offset = 0;
    if (s->hide_bottom) {
      s->hide_bottom = false;
      studio_apply_layout(s);
    }
    if (editor_save_layout_cfg(s))
      studio_status(s, "Showing Console Output.");
    break;
  case FOLDER_SELECT:
    if (i < 0) {
      s->asset_folder[0] = '\0';
      studio_status(s, "Showing assets from all folders.");
    } else if (i < s->edit->folder_count) {
      if (SDL_strcmp(s->asset_folder, s->edit->folders[i].path) == 0) {
        s->asset_folder[0] = '\0';
        studio_status(s, "Showing assets from all folders.");
      } else {
        SDL_strlcpy(s->asset_folder, s->edit->folders[i].path,
                    sizeof(s->asset_folder));
        char msg[192];
        SDL_snprintf(msg, sizeof(msg), "Folder selected: %s", s->asset_folder);
        studio_status(s, msg);
      }
    }
    if (s->filter >= 3)
      s->filter = 0;
    s->show_log = false;
    s->offset = 0;
    break;
  case FOLDER_TOGGLE:
    if (i >= 0 && i < s->edit->folder_count) {
      s->edit->folders[i].collapsed = !s->edit->folders[i].collapsed;
      studio_status(s, s->edit->folders[i].collapsed ? "Folder collapsed."
                                                     : "Folder expanded.");
    }
    break;
  case FOLDER_SCROLL:
    s->edit->folder_scroll = SDL_max(0, s->edit->folder_scroll + i);
    break;
  case ANIM_SCROLL:
    s->anim_scroll = SDL_max(0, s->anim_scroll + i);
    break;
  }
}

/** Etkin stüdyo viewport sınırlarına göre tuvalde nesne seçer. */
static void viewport_pick(Studio *s, MtVec2 pointer) {
  MtEditorApp *app = &s->app;
  if (app->playing || !studio_inside(s->layout.viewport, pointer))
    return;
  const MtRect v = s->layout.viewport;
  const MtEditorPickQuery q = {
      .camera = app->camera,
      .width = (uint32_t)v.width,
      .height = (uint32_t)v.height,
      .screen = {pointer.x - v.x, pointer.y - v.y},
      .half_size = 0.5f,
  };
  uint64_t picked_id = 0U;
  if (mt_editor_scene_pick(&app->scene, q, &picked_id) == MT_SUCCESS &&
      picked_id != 0U) {
    for (size_t i = 0; i < app->scene.count; ++i) {
      if (app->scene.nodes[i].id == picked_id) {
        app->selected = i;
        app->dragging = true;
        studio_status(s, "Object selected in viewport.");
        return;
      }
    }
  }
  app->selected = SIZE_MAX;
  app->dragging = false;
}

void editor_press(Studio *s) {
  s->edit->diag_focus = false;
  if (s->shell_menu != 0) {
    editor_finish_edit(s, true);
    if (s->searching_tree || s->searching_assets) {
      s->searching_tree = false;
      s->searching_assets = false;
      (void)SDL_StopTextInput(s->window);
    }
    for (int i = s->hit_count - 1; i >= 0; --i) {
      if (studio_inside(s->edit->hits[i].area, s->mouse)) {
        const Hit h = s->edit->hits[i];
        if (h.action != SHELL_MENU)
          s->shell_menu = 0;
        editor_activate(s, h);
        editor_update_cursor(s);
        return;
      }
    }
    s->shell_menu = 0;
    editor_update_cursor(s);
    return;
  }
  /* Ayırıcı sürüklemesi seçim, odak, metin düzenleme, gizmo ve sahneyi
   * değiştirmeden öncelikli olarak yakalanır. */
  if (s->edit->pending == PENDING_NONE) {
    const int split = studio_splitter_hit(s, s->mouse);
    if (split != 0) {
      if (!s->layout_custom) {
        MtEditorLayout def_l = {0};
        (void)mt_editor_app_layout(s->app.width, s->app.height, &def_l);
        const float def_bh =
            def_l.statusbar.y - (def_l.viewport.y + def_l.viewport.height);
        s->panel_left_w =
            s->hide_left ? def_l.hierarchy.width : s->layout.hierarchy.width;
        s->panel_right_w =
            s->hide_right ? def_l.inspector.width : s->layout.inspector.width;
        s->panel_bottom_h =
            s->hide_bottom
                ? def_bh
                : (s->layout.statusbar.y -
                   (s->layout.viewport.y + s->layout.viewport.height));
        s->layout_custom = true;
      }
      s->drag_split = split;
      s->gizmo.hover = STUDIO_GIZMO_HANDLE_NONE;
      editor_update_cursor(s);
      return;
    }
  }
  editor_finish_edit(s, true);
  if (s->searching_tree || s->searching_assets) {
    s->searching_tree = false;
    s->searching_assets = false;
    (void)SDL_StopTextInput(s->window);
  }
  for (int i = s->hit_count - 1; i >= 0; --i)
    if (studio_inside(s->edit->hits[i].area, s->mouse)) {
      editor_activate(s, s->edit->hits[i]);
      return;
    }
  if (s->edit->pending != PENDING_NONE)
    return;
  s->picking_parent = false;
  if (s->app.playing && studio_inside(s->layout.viewport, s->mouse) &&
      s->game_ui.count > 0) {
    studio_game_ui_solve_layout(&s->game_ui, s->layout.viewport.width,
                                s->layout.viewport.height);
    const uint32_t hud_hit =
        studio_game_ui_hit_test(&s->game_ui, s->layout.viewport, s->mouse);
    if (hud_hit != 0U) {
      s->game_ui.focused_id = hud_hit;
      (void)studio_execute_ui_action(
          s, studio_game_ui_activate_focused(&s->game_ui));
      return;
    }
  }
  if (!studio_inside(s->layout.viewport, s->mouse))
    return;
  if (s->app.tool != MT_ETOOL_SELECT && !s->app.playing) {
    const MtVec2 wp = editor_world(s);
    if (s->app.tool == MT_ETOOL_TILE_PAINT &&
        s->tile_mode == STUDIO_TILE_MODE_PICK) {
      (void)editor_tile_pick_cell(s, wp);
      return;
    }
    if (s->edit->tile_hist_count == 0)
      editor_tile_record(s);
    if (s->app.tool == MT_ETOOL_TILE_PAINT &&
        s->tile_mode == STUDIO_TILE_MODE_FILL) {
      if (editor_tile_flood_fill(s, wp))
        editor_tile_record(s);
      return;
    }
    if (s->app.tool == MT_ETOOL_TILE_PAINT &&
        s->tile_mode == STUDIO_TILE_MODE_RECT) {
      s->tile_rect_active = true;
      s->tile_rect_start = wp;
      s->tile_rect_end = wp;
      s->app.dragging = true;
      return;
    }
    s->app.dragging = true;
    if (editor_tile_paint_cell(s, wp))
      s->gesture = 2;
    return;
  }
  if ((SDL_GetModState() & SDL_KMOD_SHIFT) && !s->app.playing) {
    const size_t prev = s->app.selected;
    viewport_pick(s, s->mouse);
    s->app.dragging = false;
    if (s->app.selected < s->app.scene.count) {
      const size_t picked = s->app.selected;
      s->app.selected = prev;
      editor_toggle_select_index(s, picked);
    } else {
      s->app.selected = prev;
      s->box_selecting = true;
      s->box_additive = true;
      s->box_start = s->mouse;
    }
    return;
  }
  if ((SDL_GetModState() & SDL_KMOD_ALT) && !s->app.playing) {
    const uint64_t picked_id = studio_pick_overlap_next(s, editor_world(s));
    s->app.dragging = false;
    studio_sel_clear(s);
    if (picked_id != 0) {
      for (size_t k = 0; k < s->app.scene.count; ++k) {
        if (s->app.scene.nodes[k].id == picked_id) {
          s->app.selected = k;
          if (!editor_node_locked(s, picked_id))
            studio_sel_toggle(s, picked_id);
          char msg[128];
          SDL_snprintf(msg, sizeof(msg), "Overlap object selected: %s",
                       s->app.scene.nodes[k].name);
          studio_status(s, msg);
          break;
        }
      }
    } else {
      s->app.selected = SIZE_MAX;
    }
    return;
  }
  if (!s->app.playing) {
    const int ch = studio_collider_hit_handle(s, &s->app.scene, s->mouse);
    if (ch > 0 && editor_selection(s)) {
      const StudioCollider *c = studio_physics_bank_find_const(
          &s->physics_bank, editor_selection(s)->id);
      MtVec2 origin_w = {0};
      if (c && studio_gizmo_screen_to_world(s, s->mouse, &origin_w)) {
        s->collider_drag_handle = ch;
        s->collider_drag_origin = origin_w;
        s->collider_drag_start = *c;
        return;
      }
    }
  }
  if (!s->app.playing && !s->hide_gizmo) {
    const StudioGizmoHandle gh = studio_gizmo_hit(s, s->mouse);
    if (gh != STUDIO_GIZMO_HANDLE_NONE) {
      (void)studio_gizmo_begin(s, gh, s->mouse);
      return;
    }
  }
  if (s->multi_sel_count > 1 && !s->app.playing) {
    viewport_pick(s, s->mouse);
    if (s->hide_gizmo)
      s->app.dragging = false;
    if (editor_selection(s) && studio_is_selected(s, editor_selection(s)->id)) {
      s->grab = mt_vec2_sub(editor_selection(s)->transform.translation,
                            editor_world(s));
      s->drag_start_hash = studio_edit_hash(s);
      return;
    }
    studio_sel_clear(s);
    if (!editor_selection(s)) {
      s->box_selecting = true;
      s->box_additive = false;
      s->box_start = s->mouse;
      s->app.dragging = false;
      return;
    }
    s->grab = mt_vec2_sub(editor_selection(s)->transform.translation,
                          editor_world(s));
    s->drag_start_hash = studio_edit_hash(s);
    return;
  }
  studio_sel_clear(s);
  viewport_pick(s, s->mouse);
  if (s->hide_gizmo)
    s->app.dragging = false;
  if (editor_selection(s)) {
    s->grab = mt_vec2_sub(editor_selection(s)->transform.translation,
                          editor_world(s));
    s->drag_start_hash = studio_edit_hash(s);
  } else if (!s->app.playing) {
    s->box_selecting = true;
    s->box_additive = false;
    s->box_start = s->mouse;
    s->app.dragging = false;
  }
}

void editor_move(Studio *s, MtVec2 delta) {
  if (s->drag_split != 0) {
    const float w = (float)s->app.width;
    float min_v = 0.0f, max_v = 0.0f;
    studio_layout_drag_bounds(s, s->drag_split, &min_v, &max_v);
    if (s->drag_split == 1) {
      const float raw_lw = s->swap_sides ? (w - s->mouse.x) : s->mouse.x;
      s->panel_left_w = fminf(fmaxf(raw_lw, min_v), max_v);
    } else if (s->drag_split == 2) {
      const float raw_rw = s->swap_sides ? s->mouse.x : (w - s->mouse.x);
      s->panel_right_w = fminf(fmaxf(raw_rw, min_v), max_v);
    } else if (s->drag_split == 3) {
      const float raw_bh = s->layout.statusbar.y - s->mouse.y;
      s->panel_bottom_h = fminf(fmaxf(raw_bh, min_v), max_v);
    }
    studio_apply_layout(s);
    editor_update_cursor(s);
    return;
  }
  MtEditorNode *n = editor_selection(s);
  MtEditorApp *a = &s->app;
  if (s->pan) {
    const float mult = s->pan_speed == 1   ? 2.0f
                       : s->pan_speed == 2 ? 0.5f
                                           : 1.0f;
    mt_editor_app_pan(a, (MtVec2){delta.x * mult, delta.y * mult});
    return;
  }
  if (a->playing) {
    if (studio_inside(s->layout.viewport, s->mouse) && s->game_ui.count > 0) {
      studio_game_ui_solve_layout(&s->game_ui, s->layout.viewport.width,
                                  s->layout.viewport.height);
      const uint32_t hud_hit =
          studio_game_ui_hit_test(&s->game_ui, s->layout.viewport, s->mouse);
      if (hud_hit != 0U)
        s->game_ui.focused_id = hud_hit;
    }
    return;
  }
  if (s->tl_scrubbing) {
    const MtEditorNode *sel = editor_selection(s);
    const StudioNodeTimeline *nt =
        sel ? studio_timeline_bank_find_const(&s->timeline_bank, sel->id)
            : NULL;
    const uint32_t dur_ms = nt ? SDL_max(100U, nt->duration_ms) : 2000U;
    s->tl_playhead_ms = timeline_x_to_ms(s, s->mouse.x, dur_ms);
    timeline_apply_scrub(s);
    return;
  }
  if (s->tl_dragging_key && n) {
    StudioNodeTimeline *nt =
        studio_timeline_bank_find(&s->timeline_bank, n->id);
    if (nt && s->tl_selected_prop >= 0 &&
        s->tl_selected_prop < STUDIO_PROP_COUNT && s->tl_selected_key >= 0 &&
        s->tl_selected_key < nt->tracks[s->tl_selected_prop].count) {
      const uint32_t dur_ms = SDL_max(100U, nt->duration_ms);
      const uint32_t next_ms = timeline_x_to_ms(s, s->mouse.x, dur_ms);
      const int moved = studio_timeline_track_move_key(
          &nt->tracks[s->tl_selected_prop], s->tl_selected_key, next_ms);
      if (moved >= 0) {
        s->tl_selected_key = moved;
        s->tl_playhead_ms = next_ms;
        timeline_apply_scrub(s);
      }
    }
    return;
  }
  if (s->collider_drag_handle > 0) {
    const bool snap =
        a->grid_snap || ((SDL_GetModState() & SDL_KMOD_CTRL) != 0);
    studio_collider_drag_update(s, &a->scene, s->mouse, snap);
    return;
  }
  if (s->gizmo.active) {
    studio_gizmo_update(s, s->mouse);
    return;
  }
  if (s->field >= 10 && s->field <= 15 && n) {
    StudioCollider *c = studio_physics_bank_find(&s->physics_bank, n->id);
    if (!c)
      return;
    if (!s->dragged_field && fabsf(s->mouse.x - s->start_x) >= 3.0f)
      s->dragged_field = true;
    if (!s->dragged_field)
      return;
    float speed = (s->field == 15) ? 0.005f : 0.02f;
    if (SDL_GetModState() & SDL_KMOD_SHIFT)
      speed *= 0.1f;
    const float nv = s->start_value + (s->mouse.x - s->start_x) * speed;
    if (s->field == 10) {
      if (c->shape == STUDIO_COLLIDER_CIRCLE)
        c->radius = fmaxf(0.1f, nv);
      else
        c->size.x = fmaxf(0.1f, nv);
    } else if (s->field == 11) {
      c->size.y = fmaxf(0.1f, nv);
    } else if (s->field == 12) {
      c->offset.x = nv;
    } else if (s->field == 13) {
      c->offset.y = nv;
    } else if (s->field == 14) {
      c->gravity_scale = SDL_clamp(nv, -10.0f, 10.0f);
    } else if (s->field == 15) {
      c->restitution = SDL_clamp(nv, 0.0f, 1.0f);
    }
    return;
  }
  if (s->field >= 0 && n) {
    if (!s->dragged_field && fabsf(s->mouse.x - s->start_x) >= 3.0f)
      s->dragged_field = true;
    if (!s->dragged_field)
      return;
    float speed = s->field == 4 ? .017453293f : .025f;
    if (SDL_GetModState() & SDL_KMOD_SHIFT)
      speed *= .1f;
    float value = s->start_value + (s->mouse.x - s->start_x) * speed;
    if (s->field == 0 || s->field == 1)
      editor_mark_prefab_override(s, n->id, PREFAB_OVR_POS);
    else if (s->field == 2 || s->field == 3) {
      value = fmaxf(.1f, value);
      editor_mark_prefab_override(s, n->id, PREFAB_OVR_SCALE);
    } else if (s->field == 4) {
      editor_mark_prefab_override(s, n->id, PREFAB_OVR_ROT);
    }
    *editor_property(n, s->field) = value;
    s->gesture = 1;
  } else if (a->dragging && studio_inside(s->layout.viewport, s->mouse)) {
    if (a->tool != MT_ETOOL_SELECT) {
      if (s->tile_rect_active) {
        s->tile_rect_end = editor_world(s);
      } else if (editor_tile_paint_cell(s, editor_world(s))) {
        s->gesture = 2;
      }
    } else if (!s->hide_gizmo && n && !editor_node_locked(s, n->id)) {
      MtVec2 raw_pos = mt_vec2_add(editor_world(s), s->grab);
      MtVec2 raw_shift = mt_vec2_sub(raw_pos, n->transform.translation);
      if (hypotf(raw_shift.x, raw_shift.y) <= 1e-5f)
        return;
      MtVec2 pos = raw_pos;
      if (a->grid_snap)
        mt_editor_snap_grid(pos, a->grid_size, &pos);
      const MtVec2 shift = mt_vec2_sub(pos, n->transform.translation);
      if (hypotf(shift.x, shift.y) <= 1e-5f)
        return;
      if (s->multi_sel_count > 1 && studio_is_selected(s, n->id)) {
        for (size_t k = 0; k < a->scene.count; ++k) {
          MtEditorNode *m = &a->scene.nodes[k];
          if (!m->visible || editor_node_locked(s, m->id))
            continue;
          if (!studio_is_selected(s, m->id) &&
              !editor_node_has_selected_ancestor(s, m->id))
            continue;
          m->transform.translation =
              mt_vec2_add(m->transform.translation, shift);
          editor_mark_prefab_override(s, m->id, PREFAB_OVR_POS);
        }
      } else {
        const uint64_t root_id = n->id;
        n->transform.translation = pos;
        editor_mark_prefab_override(s, n->id, PREFAB_OVR_POS);
        for (size_t k = 0; k < a->scene.count; ++k) {
          MtEditorNode *m = &a->scene.nodes[k];
          if (m->id == root_id || !m->visible || editor_node_locked(s, m->id))
            continue;
          if (!editor_node_is_descendant_of(&a->scene, m->id, root_id))
            continue;
          m->transform.translation =
              mt_vec2_add(m->transform.translation, shift);
          editor_mark_prefab_override(s, m->id, PREFAB_OVR_POS);
        }
      }
      s->gesture = 1;
    }
  } else {
    studio_gizmo_update_hover(s);
  }
  editor_update_cursor(s);
}

void editor_release(Studio *s) {
  if (s->tl_scrubbing) {
    s->tl_scrubbing = false;
    return;
  }
  if (s->tl_dragging_key) {
    s->tl_dragging_key = false;
    editor_record(s);
    studio_status(s, "Keyframe retimed.");
    return;
  }
  if (s->collider_drag_handle > 0) {
    s->collider_drag_handle = 0;
    MtEditorNode *sel = editor_selection(s);
    const StudioCollider *cur =
        sel ? studio_physics_bank_find_const(&s->physics_bank, sel->id) : NULL;
    if (cur && !studio_collider_equal(cur, &s->collider_drag_start)) {
      editor_mark_prefab_override(s, sel->id, PREFAB_OVR_PHYSICS);
      editor_record(s);
      studio_status(s, "Collider updated.");
    }
    return;
  }
  if (s->field >= 10 && s->field <= 15) {
    const bool dragged = s->dragged_field;
    s->field = -1;
    s->dragged_field = false;
    if (dragged) {
      if (editor_selection(s))
        editor_mark_prefab_override(s, editor_selection(s)->id,
                                    PREFAB_OVR_PHYSICS);
      editor_record(s);
      studio_status(s, "Physics property updated.");
    }
    return;
  }
  if (s->gizmo.active) {
    (void)studio_gizmo_end(s);
    studio_gizmo_update_hover(s);
    return;
  }
  if (s->box_selecting) {
    const bool additive = s->box_additive;
    s->box_selecting = false;
    s->box_additive = false;
    const MtRect vp = s->layout.viewport;
    const float sx0 = fminf(fmaxf(s->box_start.x, vp.x), vp.x + vp.width);
    const float sy0 = fminf(fmaxf(s->box_start.y, vp.y), vp.y + vp.height);
    const float sx1 = fminf(fmaxf(s->mouse.x, vp.x), vp.x + vp.width);
    const float sy1 = fminf(fmaxf(s->mouse.y, vp.y), vp.y + vp.height);
    if (fabsf(sx1 - sx0) >= 4.0f || fabsf(sy1 - sy0) >= 4.0f) {
      if (additive && s->multi_sel_count == 0 &&
          s->app.selected < s->app.scene.count) {
        studio_sel_toggle(s, s->app.scene.nodes[s->app.selected].id);
      }
      const MtRect box = {sx0, sy0, sx1 - sx0, sy1 - sy0};
      const int cnt = studio_sel_box(s, box, additive);
      if (cnt < 0)
        return;
      if (cnt > 0) {
        if (s->app.selected >= s->app.scene.count ||
            !studio_is_selected(s, s->app.scene.nodes[s->app.selected].id)) {
          s->app.selected = SIZE_MAX;
          for (size_t j = 0; j < s->app.scene.count; ++j) {
            if (s->app.scene.nodes[j].id == s->multi_sel[0]) {
              s->app.selected = j;
              break;
            }
          }
        }
        char msg[64];
        if (cnt == 1)
          SDL_strlcpy(msg, "1 object box-selected.", sizeof(msg));
        else
          SDL_snprintf(msg, sizeof(msg), "%d objects box-selected.", cnt);
        studio_status(s, msg);
      } else if (!additive) {
        s->app.selected = SIZE_MAX;
      }
    }
    return;
  }
  if (s->drag_split != 0) {
    s->drag_split = 0;
    editor_update_cursor(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, "Panel size updated.");
    return;
  }
  MtEditorApp *a = &s->app;
  if (s->field >= 0 && !s->dragged_field && !a->playing &&
      editor_selection(s)) {
    const int f = s->field;
    float v = *editor_property(editor_selection(s), f);
    if (f == 4)
      v *= 57.29578f;
    SDL_snprintf(s->input, sizeof(s->input), "%.2f", (double)v);
    s->edit_field = f;
    s->editing = SDL_StartTextInput(s->window);
    s->field = -1;
    s->gesture = 0;
    studio_status(s, "Type value. Press Enter to confirm or Esc to cancel.");
    return;
  }
  if (s->tile_rect_active) {
    s->tile_rect_active = false;
    if (editor_tile_fill_rect(s, s->tile_rect_start, s->tile_rect_end))
      editor_tile_record(s);
  } else if (s->gesture == 2)
    editor_tile_record(s);
  else if (s->gesture &&
           (s->field >= 0 || studio_edit_hash(s) != s->drag_start_hash))
    editor_record(s);
  s->gesture = 0;
  s->field = -1;
  s->dragged_field = false;
  a->dragging = false;
  if (s->drag_asset < 0)
    return;
  Media *m = &s->media[s->drag_asset];
  s->drag_asset = -1;
  if (a->playing)
    return;
  if (studio_inside(s->layout.viewport, s->mouse)) {
    MtEditorNode n = {
        .id = a->next_id,
        .visible = true,
        .transform = {.translation = editor_world(s), .scale = {m->aspect, 1}}};
    if (a->grid_snap)
      mt_editor_snap_grid(n.transform.translation, a->grid_size,
                          &n.transform.translation);
    SDL_strlcpy(n.name, m->name, sizeof(n.name));
    SDL_strlcpy(n.asset, m->path, sizeof(n.asset));
    for (size_t j = 0; j < a->scene.count;) {
      if (a->scene.nodes[j++].id == n.id) {
        n.id = n.id == UINT64_MAX ? 1 : n.id + 1;
        j = 0;
      }
    }
    if (mt_editor_scene_add(&a->scene, n) != MT_SUCCESS) {
      studio_status(s, "Failed to add object.");
      return;
    }
    a->next_id = n.id == UINT64_MAX ? 1 : n.id + 1;
    studio_sel_clear(s);
    a->selected = a->scene.count - 1;
    s->row = (int)a->selected;
    editor_record(s);
    studio_status(s, "Object added to scene.");
  } else if (editor_selection(s) &&
             studio_inside(s->layout.inspector, s->mouse)) {
    MtEditorNode *n = editor_selection(s);
    SDL_strlcpy(n->asset, m->path, sizeof(n->asset));
    editor_mark_prefab_override(s, n->id, PREFAB_OVR_ASSET);
    editor_record(s);
    studio_status(s, "Selected object sprite updated.");
  } else {
    char msg[160];
    SDL_snprintf(
        msg, sizeof(msg),
        "PNG selected: %s. Drag to viewport or click + PNG in Animation.",
        m->name);
    studio_status(s, msg);
  }
}

static bool diagnostics_have_focus(const Studio *s) {
  return s->edit->diag_focus && s->show_log && s->filter == 3 &&
         !s->hide_bottom;
}

static void begin_keyboard_edit(Studio *s, int field) {
  if (!can_edit_selection(s))
    return;
  if (s->hide_right) {
    s->hide_right = false;
    studio_apply_layout(s);
  }
  s->inspector_scroll = 0.0f;
  if (field >= 0)
    s->inspector_collapsed[0] = false;
  s->picking_parent = false;
  s->input[0] = '\0';
  s->editing = SDL_StartTextInput(s->window);
  s->edit_field = s->editing ? field : -1;
  if (!s->editing)
    studio_status(s, "Could not start keyboard editing.");
}

bool editor_key(Studio *s, SDL_Keycode code, SDL_Keymod mod) {
  const SDL_Keymod mods = mod | SDL_GetModState();
  if (s->edit->pending != PENDING_NONE) {
    if (code == SDLK_ESCAPE) {
      s->edit->pending = PENDING_NONE;
      s->edit->pending_path[0] = '\0';
      s->edit->pending_name[0] = '\0';
      studio_status(s, "Action cancelled. Editing remains open.");
    }
    return true;
  }
  if (s->searching_tree) {
    if (code == SDLK_ESCAPE) {
      s->tree_filter[0] = '\0';
      s->searching_tree = false;
      (void)SDL_StopTextInput(s->window);
      s->row = 0;
      s->reveal_tree_selection = true;
    } else if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
      s->searching_tree = false;
      (void)SDL_StopTextInput(s->window);
      editor_focus_tree(s, 0, false);
    } else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->tree_filter);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->tree_filter[n] & 0xc0) == 0x80);
        s->tree_filter[n] = '\0';
        s->row = 0;
      }
    }
    return true;
  }
  if (s->searching_assets) {
    if (code == SDLK_ESCAPE) {
      s->asset_filter[0] = '\0';
      s->searching_assets = false;
      (void)SDL_StopTextInput(s->window);
      s->offset = 0;
    } else if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
      s->searching_assets = false;
      (void)SDL_StopTextInput(s->window);
    } else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->asset_filter);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->asset_filter[n] & 0xc0) == 0x80);
        s->asset_filter[n] = '\0';
        s->offset = 0;
      }
    }
    return true;
  }
  if (s->editing) {
    if (code == SDLK_RETURN || code == SDLK_KP_ENTER || code == SDLK_ESCAPE) {
      editor_finish_edit(s, code != SDLK_ESCAPE);
    } else if (code == SDLK_TAB) {
      const int cur_f = s->edit_field;
      const bool has_input = s->input[0] != '\0';
      editor_finish_edit(s, has_input);
      const int next_f = (mods & SDL_KMOD_SHIFT)
                             ? (cur_f <= -1 ? 4 : cur_f - 1)
                             : (cur_f >= 4 ? -1 : cur_f + 1);
      begin_keyboard_edit(s, next_f);
    } else if (code == SDLK_DELETE) {
      s->input[0] = 0;
    } else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->input);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->input[n] & 0xc0) == 0x80);
        s->input[n] = 0;
      }
    }
    return true;
  }
  if (s->picking_parent && code == SDLK_ESCAPE) {
    s->picking_parent = false;
    studio_status(s, "Parent selection cancelled.");
    return true;
  }
  if (s->shell_menu != 0 && code == SDLK_ESCAPE) {
    s->shell_menu = 0;
    return true;
  }
  if (s->collider_drag_handle > 0) {
    if (code == SDLK_ESCAPE) {
      MtEditorNode *sel = editor_selection(s);
      StudioCollider *c =
          sel ? studio_physics_bank_find(&s->physics_bank, sel->id) : NULL;
      if (c && c->node_id == s->collider_drag_start.node_id)
        *c = s->collider_drag_start;
      s->collider_drag_handle = 0;
      studio_status(s, "Collider edit cancelled.");
    }
    return true;
  }
  if (s->gizmo.active) {
    if (code == SDLK_ESCAPE)
      studio_gizmo_cancel(s, true);
    return true;
  }
  if (s->box_selecting) {
    if (code == SDLK_ESCAPE) {
      s->box_selecting = false;
      s->box_additive = false;
      studio_status(s, "Selection cancelled.");
    }
    return true;
  }
  if (s->field >= 0 || s->app.dragging || s->drag_asset >= 0)
    return true;
  if (diagnostics_have_focus(s)) {
    if (code == SDLK_F2 || code == SDLK_F3) {
      studio_status(s, "Press Enter to jump to the object before editing.");
      return true;
    }
    if (code == SDLK_ESCAPE) {
      editor_leave_diagnostics(s);
      return true;
    }
    if (code == SDLK_DOWN &&
        !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT))) {
      editor_step_diag_selection(s, 1);
      return true;
    }
    if (code == SDLK_UP &&
        !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT))) {
      editor_step_diag_selection(s, -1);
      return true;
    }
    if (code == SDLK_TAB) {
      editor_step_diag_selection(s, (mods & SDL_KMOD_SHIFT) ? -1 : 1);
      return true;
    }
    if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
      (void)editor_jump_to_diag(s, s->edit->diag_selected);
      return true;
    }
  }
  switch (code) {
  case SDLK_ESCAPE:
    editor_request_guard(s, PENDING_QUIT, NULL, NULL);
    return !s->quit_now;
  case SDLK_N:
    editor_command(s, MT_ECMD_ADD_NODE);
    break;
  case SDLK_A:
    if (mods & SDL_KMOD_CTRL)
      editor_select_all_visible(s);
    break;
  case SDLK_D:
    if (mods & SDL_KMOD_CTRL)
      editor_duplicate_selected(s);
    break;
  case SDLK_H:
    if (mods & SDL_KMOD_ALT)
      editor_align_selected_cmd(s, 4);
    else
      editor_toggle_selected_visible(s);
    break;
  case SDLK_W:
    if (!(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT)))
      editor_set_gizmo_mode(s, STUDIO_GIZMO_MOVE);
    break;
  case SDLK_R:
    if ((mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT))
      editor_reset_prefab_cmd(s);
    else if (mods & SDL_KMOD_ALT)
      editor_align_selected_cmd(s, 2);
    else if (mods & SDL_KMOD_SHIFT)
      editor_rotate_selected_step(s, -15.0f);
    else if (mods & SDL_KMOD_CTRL)
      editor_rotate_selected_step(s, 15.0f);
    else
      editor_set_gizmo_mode(s, STUDIO_GIZMO_SCALE);
    break;
  case SDLK_V:
    if (mods & SDL_KMOD_ALT)
      editor_align_selected_cmd(s, 5);
    break;
  case SDLK_0:
    editor_reset_selected_transform(s);
    break;
  case SDLK_DELETE:
    editor_delete_selected_nodes(s);
    break;
  case SDLK_Z:
    editor_command(s, MT_ECMD_UNDO);
    break;
  case SDLK_Y:
    editor_command(s, MT_ECMD_REDO);
    break;
  case SDLK_SPACE:
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    break;
  case SDLK_P:
    if (mods & SDL_KMOD_CTRL) {
      if (mods & SDL_KMOD_SHIFT)
        editor_place_last_prefab(s);
      else
        editor_save_selected_prefab(s);
    } else if (s->app.playing) {
      editor_activate(s, (Hit){.action = PREVIEW_PAUSE});
    }
    break;
  case SDLK_U:
    if ((mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT))
      editor_sync_prefabs_cmd(s);
    break;
  case SDLK_PERIOD:
    if (s->app.playing)
      editor_activate(s, (Hit){.action = PREVIEW_STEP});
    break;
  case SDLK_G:
    editor_command(s, MT_ECMD_TOGGLE_SNAP);
    break;
  case SDLK_LEFTBRACKET:
    editor_step_grid_size(s, -1);
    break;
  case SDLK_RIGHTBRACKET:
    editor_step_grid_size(s, 1);
    break;
  case SDLK_S:
    editor_command(s, MT_ECMD_SAVE_SCENE);
    break;
  case SDLK_L:
    if (mods & SDL_KMOD_CTRL)
      editor_lock_selected_nodes(s);
    else if (mods & SDL_KMOD_ALT)
      editor_align_selected_cmd(s, 0);
    else
      editor_command(s, MT_ECMD_LOAD_SCENE);
    break;
  case SDLK_T:
    if (mods & SDL_KMOD_ALT)
      editor_align_selected_cmd(s, 1);
    break;
  case SDLK_E:
    if (mods & SDL_KMOD_CTRL)
      editor_command(s, MT_ECMD_EXPORT_MANIFEST);
    else if (!(mods & (SDL_KMOD_ALT | SDL_KMOD_SHIFT)))
      editor_set_gizmo_mode(s, STUDIO_GIZMO_ROTATE);
    break;
  case SDLK_B:
    if (mods & SDL_KMOD_ALT)
      editor_align_selected_cmd(s, 3);
    else
      editor_command(s, MT_ECMD_ADD_RULE);
    break;
  case SDLK_F:
    if (mods & SDL_KMOD_CTRL) {
      s->searching_tree = true;
      (void)SDL_StartTextInput(s->window);
      studio_status(s,
                    "Search Outliner. Press Esc to clear or Enter to select.");
    } else if (mods & SDL_KMOD_SHIFT) {
      editor_frame_selection(s);
    } else {
      editor_frame_scene(s);
    }
    break;
  case SDLK_LEFT:
    if (mods & SDL_KMOD_SHIFT)
      editor_nudge_selected(s, -1.0f, 0.0f);
    break;
  case SDLK_RIGHT:
    if (mods & SDL_KMOD_SHIFT)
      editor_nudge_selected(s, 1.0f, 0.0f);
    break;
  case SDLK_DOWN:
    if (mods & SDL_KMOD_ALT) {
      editor_reorder_selected_cmd(s, STUDIO_ZORDER_FORWARD);
      break;
    }
    if (mods & SDL_KMOD_SHIFT) {
      editor_nudge_selected(s, 0.0f, -1.0f);
      break;
    }
    if (s->app.playing && studio_game_ui_has_focusable(&s->game_ui) &&
        !(mods & SDL_KMOD_CTRL)) {
      (void)studio_game_ui_focus_step(&s->game_ui, 1);
      break;
    }
    editor_focus_tree(s, 1, (mods & SDL_KMOD_CTRL) != 0);
    break;
  case SDLK_TAB:
    if (s->app.playing && studio_game_ui_has_focusable(&s->game_ui)) {
      (void)studio_game_ui_focus_step(&s->game_ui,
                                      (mods & SDL_KMOD_SHIFT) ? -1 : 1);
      break;
    }
    editor_focus_tree(s, (mods & SDL_KMOD_SHIFT) ? -1 : 1, false);
    break;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    if (s->app.playing && s->game_ui.count > 0 && s->game_ui.focused_id != 0U) {
      (void)studio_execute_ui_action(
          s, studio_game_ui_activate_focused(&s->game_ui));
    }
    break;
  case SDLK_UP:
    if (mods & SDL_KMOD_ALT) {
      editor_reorder_selected_cmd(s, STUDIO_ZORDER_BACKWARD);
      break;
    }
    if (mods & SDL_KMOD_SHIFT) {
      editor_nudge_selected(s, 0.0f, 1.0f);
      break;
    }
    if (s->app.playing && studio_game_ui_has_focusable(&s->game_ui) &&
        !(mods & SDL_KMOD_CTRL)) {
      (void)studio_game_ui_focus_step(&s->game_ui, -1);
      break;
    }
    editor_focus_tree(s, -1, (mods & SDL_KMOD_CTRL) != 0);
    break;
  case SDLK_F1:
    editor_toggle_shell_panel(s, 1);
    break;
  case SDLK_F2:
    begin_keyboard_edit(s, -1);
    break;
  case SDLK_F3:
    if (mods & SDL_KMOD_SHIFT)
      editor_rebind_selected_asset(s);
    else
      begin_keyboard_edit(s, 0);
    break;
  case SDLK_F4:
    editor_activate(s, (Hit){.action = RULE_TRACE_TOGGLE});
    break;
  case SDLK_F5:
    (void)studio_quick_save_game(s);
    break;
  case SDLK_F6:
    (void)studio_quick_load_game(s);
    break;
  case SDLK_F7:
    if (mods & SDL_KMOD_SHIFT)
      editor_focus_diagnostics(s);
    else
      editor_toggle_shell_log(s);
    break;
  case SDLK_F8:
    editor_toggle_shell_panel(s, 8);
    break;
  case SDLK_F9:
    editor_toggle_shell_panel(s, 9);
    break;
  case SDLK_F10:
    editor_toggle_shell_panel(s, 10);
    break;
  case SDLK_F11:
    editor_toggle_shell_panel(s, 11);
    break;
  case SDLK_F12:
    editor_toggle_shell_panel(s, 12);
    break;
  case SDLK_1:
  case SDLK_2:
  case SDLK_3:
    editor_set_studio_tool(s, (MtEditorTool)(code - SDLK_1));
    break;
  case PENDING_NEW_SCENE:
    (void)editor_create_project_scene(s);
    break;
  case PENDING_SWITCH_SCENE:
    (void)editor_switch_next_scene(s);
    break;
  default:
    break;
  }
  return true;
}

bool editor_event(Studio *s, SDL_Event ev) {
  float ratio = SDL_GetWindowPixelDensity(s->window);
  switch (ev.type) {
  case SDL_EVENT_QUIT:
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    editor_request_guard(s, PENDING_QUIT, NULL, NULL);
    return !s->quit_now;
  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    if (ev.window.data1 >= 960 && ev.window.data2 >= 660) {
      s->drag_split = 0;
      s->app.width = (uint32_t)ev.window.data1;
      s->app.height = (uint32_t)ev.window.data2;
      studio_apply_layout(s);
      if (s->app.camera.zoom == s->home_zoom && !s->app.camera.position.x &&
          !s->app.camera.position.y)
        editor_frame_scene(s);
      s->hit_count = 0;
      editor_update_cursor(s);
    }
    break;
  case SDL_EVENT_WINDOW_MINIMIZED:
    s->drag_split = 0;
    editor_update_cursor(s);
    break;
  case SDL_EVENT_WINDOW_RESTORED: {
    int pw = 0, ph = 0;
    if (s->window && SDL_GetWindowSizeInPixels(s->window, &pw, &ph) &&
        pw >= 960 && ph >= 660) {
      s->drag_split = 0;
      s->app.width = (uint32_t)pw;
      s->app.height = (uint32_t)ph;
      studio_apply_layout(s);
      if (s->app.camera.zoom == s->home_zoom && !s->app.camera.position.x &&
          !s->app.camera.position.y)
        editor_frame_scene(s);
      s->hit_count = 0;
      editor_update_cursor(s);
    }
    break;
  }
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
    s->mouse = (MtVec2){ev.button.x * ratio, ev.button.y * ratio};
    if (ev.button.button == SDL_BUTTON_LEFT) {
      s->mouse_down = (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
      if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        editor_press(s);
      else
        editor_release(s);
    }
    if (ev.button.button == SDL_BUTTON_RIGHT) {
      if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s->gizmo.active) {
        studio_gizmo_cancel(s, true);
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s->box_selecting) {
        s->box_selecting = false;
        s->box_additive = false;
        studio_status(s, "Selection cancelled.");
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s->shell_menu != 0) {
        s->shell_menu = 0;
      } else {
        s->pan = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 studio_inside(s->layout.viewport, s->mouse);
      }
    }
    break;
  case SDL_EVENT_MOUSE_MOTION:
    s->mouse = (MtVec2){ev.motion.x * ratio, ev.motion.y * ratio};
    editor_move(s, (MtVec2){ev.motion.xrel * ratio, ev.motion.yrel * ratio});
    break;
  case SDL_EVENT_MOUSE_WHEEL:
    if (studio_inside(s->layout.viewport, s->mouse)) {
      const MtVec2 anchor = editor_world(s);
      editor_command(s, ev.wheel.y > 0 ? MT_ECMD_ZOOM_IN : MT_ECMD_ZOOM_OUT);
      s->app.camera.position = mt_vec2_add(
          s->app.camera.position, mt_vec2_sub(anchor, editor_world(s)));
    } else if (studio_inside(s->layout.hierarchy, s->mouse))
      s->row += ev.wheel.y < 0 ? 1 : -1;
    else if (studio_inside(s->layout.inspector, s->mouse))
      s->inspector_scroll =
          SDL_clamp(s->inspector_scroll + (ev.wheel.y < 0 ? 36.0f : -36.0f),
                    0.0f, s->inspector_max_scroll);
    else if (!s->hide_bottom &&
             s->mouse.y >= s->layout.viewport.y + s->layout.viewport.height &&
             s->mouse.y < s->layout.statusbar.y) {
      const float bw =
          s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
      const float nav_w = studio_drawer_nav_width(bw);
      const int dir = ev.wheel.y < 0 ? 1 : -1;
      if (diagnostics_have_focus(s)) {
        editor_step_diag_selection(s, dir);
      } else if (!s->show_log && s->mouse.x < nav_w) {
        s->edit->folder_scroll = SDL_max(0, s->edit->folder_scroll + dir);
      } else if (!s->show_log && s->filter == 4) {
        s->anim_scroll = SDL_max(0, s->anim_scroll + dir);
      } else if (!s->show_log && s->filter < 3) {
        const int step = SDL_max(1, s->drawer_grid_cols);
        s->offset = SDL_max(0, s->offset + dir * step);
      } else {
        s->offset = SDL_max(0, s->offset + dir);
      }
    }
    break;
  case SDL_EVENT_KEY_DOWN:
    if (s->rebind_action_idx >= 0 && !s->app.playing &&
        ev.key.scancode != SDL_SCANCODE_UNKNOWN) {
      if (ev.key.key == SDLK_ESCAPE) {
        s->rebind_action_idx = -1;
        studio_status(s, "Key rebind cancelled.");
      } else if (studio_input_map_rebind_key(
                     &s->input_map, s->rebind_action_idx,
                     (uint32_t)ev.key.scancode, false)) {
        s->rebind_action_idx = -1;
        editor_record(s);
        studio_status(s, "Input action key rebound.");
      }
      break;
    }
    if (s->app.playing && !diagnostics_have_focus(s))
      studio_input_map_apply_key(&s->input_map, (uint32_t)ev.key.scancode,
                                 true);
    if (!ev.key.repeat || s->editing)
      return editor_key(s, ev.key.key, ev.key.mod);
    break;
  case SDL_EVENT_KEY_UP:
    if (s->app.playing)
      studio_input_map_apply_key(&s->input_map, (uint32_t)ev.key.scancode,
                                 false);
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
  case SDL_EVENT_GAMEPAD_BUTTON_UP:
    s->input_map.gamepad_connected = true;
    if (s->app.playing)
      studio_input_map_apply_gamepad_button(
          &s->input_map, (int)ev.gbutton.button,
          ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
    break;
  case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    s->input_map.gamepad_connected = true;
    if (s->app.playing)
      studio_input_map_apply_gamepad_axis(&s->input_map, (int)ev.gaxis.axis,
                                          (float)ev.gaxis.value / 32767.0f);
    break;
  case SDL_EVENT_TEXT_INPUT:
    if (s->searching_tree &&
        SDL_strlen(s->tree_filter) + SDL_strlen(ev.text.text) <
            sizeof(s->tree_filter)) {
      SDL_strlcat(s->tree_filter, ev.text.text, sizeof(s->tree_filter));
      s->row = 0;
    } else if (s->searching_assets &&
               SDL_strlen(s->asset_filter) + SDL_strlen(ev.text.text) <
                   sizeof(s->asset_filter)) {
      SDL_strlcat(s->asset_filter, ev.text.text, sizeof(s->asset_filter));
      s->offset = 0;
    } else if (s->editing && SDL_strlen(s->input) + SDL_strlen(ev.text.text) <
                                 sizeof(s->input))
      SDL_strlcat(s->input, ev.text.text, sizeof(s->input));
    break;
  case SDL_EVENT_DROP_FILE:
    if (ev.drop.data) {
      SDL_PathInfo info;
      if (editor_ends_with_mtproj(ev.drop.data) ||
          (SDL_GetPathInfo(ev.drop.data, &info) &&
           info.type == SDL_PATHTYPE_DIRECTORY))
        editor_request_guard(s, PENDING_OPEN_PROJECT, ev.drop.data, NULL);
      else
        studio_import(s, ev.drop.data);
    }
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    s->pan = false;
    s->box_selecting = false;
    s->box_additive = false;
    s->shell_menu = 0;
    s->drag_asset = -1;
    s->drag_split = 0;
    s->picking_parent = false;
    studio_gizmo_cancel(s, false);
    editor_release(s);
    editor_finish_edit(s, false);
    editor_update_cursor(s);
    break;
  default:
    if (editor_dialog_event_type() && ev.type == editor_dialog_event_type() &&
        ev.user.data1) {
      char *chosen = (char *)ev.user.data1;
      if (ev.user.code == 1)
        studio_new_project(s, chosen, NULL);
      else if (ev.user.code == 2)
        studio_open_project(s, chosen);
      SDL_free(chosen);
    }
    break;
  }
  return true;
}

bool editor_preview_input(Studio *s, uint64_t elapsed_ns, bool test_right) {
  int kb_count = 0;
  const bool *keys =
      diagnostics_have_focus(s) ? NULL : SDL_GetKeyboardState(&kb_count);
  int dx = 0;
  int dy = 0;
  if (s->input_map.count > 0) {
    const MtVec2 ax = studio_input_map_axis2d_kb(
        &s->input_map, keys, kb_count,
        (StudioInputAxisSpec){"MoveLeft", "MoveRight", "MoveDown", "MoveUp"});
    dx = fabsf(ax.x) > 0.15f ? (ax.x > 0.0f ? 1 : -1) : 0;
    dy = fabsf(ax.y) > 0.15f ? (ax.y > 0.0f ? 1 : -1) : 0;
  } else if (keys) {
    const int right =
        SDL_SCANCODE_RIGHT < kb_count ? (int)keys[SDL_SCANCODE_RIGHT] : 0;
    const int left =
        SDL_SCANCODE_LEFT < kb_count ? (int)keys[SDL_SCANCODE_LEFT] : 0;
    const int up = SDL_SCANCODE_UP < kb_count ? (int)keys[SDL_SCANCODE_UP] : 0;
    const int down =
        SDL_SCANCODE_DOWN < kb_count ? (int)keys[SDL_SCANCODE_DOWN] : 0;
    dx = right - left;
    dy = up - down;
  }
  if (s->replay.playing_back) {
    int rdx = 0, rdy = 0;
    if (!studio_replay_step_axis(&s->replay, STUDIO_TICK_NS, &rdx, &rdy))
      return true;
    return studio_project_step(s, STUDIO_TICK_NS, rdx, rdy);
  }
  if (s->replay.recording) {
    const int rdx = test_right ? 1 : dx;
    const int rdy = test_right ? 0 : dy;
    (void)studio_replay_record_axis(&s->replay, STUDIO_TICK_NS, rdx, rdy);
    return studio_project_step(s, STUDIO_TICK_NS, rdx, rdy);
  }
  if (s->app.preview.mode == MT_PREVIEW_PAUSED)
    return studio_project_step(s, STUDIO_TICK_NS, dx, dy);
  return studio_project_advance(s, elapsed_ns, test_right ? 1 : dx,
                                test_right ? 0 : dy);
}

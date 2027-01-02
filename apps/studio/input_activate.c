#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool editor_activate_anim(Studio *s, Hit h);
bool editor_activate_systems(Studio *s, Hit h);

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
      h.action != INSPECTOR_OPEN_RULES && h.action != BOTTOM_TAB &&
      h.action != CONSOLE_VIEW && h.action != FOLDER_SELECT &&
      h.action != FOLDER_TOGGLE && h.action != FOLDER_SCROLL &&
      h.action != ANIM_SCROLL && h.action != ANIM_VIEW_MODE &&
      h.action != FX_VIEW_MODE && h.action != CAMERA_BOUNDS &&
      h.action != PARTICLE_BURST_ALL && h.action != SYS_AUDIO_MUTE &&
      h.action != SYS_AUDIO_SELECT_BUS && h.action != SYS_AUDIO_CUE_PRESET &&
      h.action != SYS_AUDIO_TEST && h.action != SYS_CAM_TOGGLE &&
      h.action != SYS_DEBUG_TOGGLE && h.action != SYS_OPEN_PANEL &&
      h.action != RULE_TRACE_TOGGLE && h.action != RULE_BREAKPOINT &&
      h.action != LOG_JUMP && h.action != SYS_REPLAY_REC &&
      h.action != SYS_REPLAY_PLAY && h.action != SYS_REPLAY_EXPORT &&
      h.action != HUB_OPEN && h.action != HUB_CLOSE &&
      h.action != HUB_LOAD_SAMPLE && h.action != HUB_TAB &&
      h.action != HUB_CAT_FILTER && h.action != HUB_SELECT_TEMPLATE &&
      h.action != HUB_CREATE_TEMPLATE && h.action != HUB_OPEN_RECENT &&
      h.action != HUB_REMOVE_RECENT && h.action != HUB_COPY_SHOWCASE &&
      h.action != HUB_PAGE && h.action != SCRIPT_OPEN &&
      h.action != SCRIPT_CLOSE && h.action != SCRIPT_SAVE &&
      h.action != SCRIPT_RUN && h.action != SCRIPT_DEBUG &&
      h.action != SCRIPT_DEBUG_STOP && h.action != SCRIPT_STEP_OVER &&
      h.action != SCRIPT_STEP_INTO && h.action != SCRIPT_STEP_OUT &&
      h.action != SCRIPT_BP_TOGGLE && h.action != SCRIPT_UNDO &&
      h.action != SCRIPT_REDO && h.action != SCRIPT_FIND_TOGGLE &&
      h.action != SCRIPT_FIND_NEXT && h.action != SCRIPT_REPLACE_ONE &&
      h.action != SCRIPT_REPLACE_ALL && h.action != SCRIPT_LINE_CLICK &&
      h.action != SCRIPT_STACK_SELECT && h.action != PALETTE_OPEN &&
      h.action != PALETTE_CLOSE && h.action != PALETTE_SELECT &&
      h.action != HOT_FIELD)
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
    if (i >= 0 && i <= 2)
      s->edit->asset_type_filter = i;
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
      } else if (SDL_GetModState() & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL)) {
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
    if (editor_can_edit_selection(s)) {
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
    if (editor_can_edit_selection(s)) {
      s->picking_parent = false;
      s->field = i;
      s->dragged_field = false;
      s->start_x = s->mouse.x;
      s->start_value = *editor_property(editor_selection(s), i);
      studio_status(s, "Release to type or drag horizontally to scrub.");
    }
    break;
  case HOT_FIELD: {
    const MtSdkStateSchema *schema =
        studio_hot_module_schema(&s->hot_module, &s->sdk2d_host);
    if (!schema || i < 0 || (size_t)i >= schema->field_count)
      break;
    const MtSdkFieldDesc *f = &schema->fields[i];
    if (f->type == MT_SDK_FIELD_BOOL) {
      MtSdkFieldValue value = {0};
      if (studio_hot_module_field_get(&s->hot_module, &s->sdk2d_host, (size_t)i,
                                      &value)) {
        value.as.b = !value.as.b;
        if (studio_hot_module_field_set(&s->hot_module, &s->sdk2d_host,
                                        (size_t)i, &value)) {
          char msg[128];
          SDL_snprintf(msg, sizeof msg, "Game field %s = %s.", f->name,
                       value.as.b ? "true" : "false");
          studio_status(s, msg);
        } else {
          studio_status(s, "Game field update rejected. Previous value kept.");
        }
      }
    } else {
      (void)editor_hot_field_begin(s, (size_t)i);
    }
    break;
  }
  case PROJECT_NEW:
    editor_request_guard(s, PENDING_NEW_PROJECT, NULL, NULL);
    break;
  case PROJECT_OPEN:
    editor_request_guard(s, PENDING_OPEN_PROJECT, NULL, NULL);
    break;
  case PROJECT_CLOSE:
    editor_request_guard(s, PENDING_CLOSE_PROJECT, NULL, NULL);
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
    if (i >= 0 && i < s->log_count && s->log_script_lines[i] != 0U) {
      studio_script_jump_to(s, s->log_script_files[i],
                            (MtScriptLineCol){.line = s->log_script_lines[i],
                                              .col = s->log_script_cols[i]});
    } else if (i >= 0 && i < s->log_count && s->log_node_ids[i] != 0U) {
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
      s->replay.last_state_hash = studio_runtime_state_hash(s);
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
  default:
    if (!studio_palette_activate(s, h) && !studio_script_activate(s, h) &&
        !studio_hub_activate(s, h) && !editor_activate_anim(s, h))
      (void)editor_activate_systems(s, h);
    break;
  }
}

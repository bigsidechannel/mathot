#include "drawer_layout.h"
#include "editor_internal.h"
#include "rule_authoring.h"
#include "vars_hud_panel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool editor_activate_anim(Studio *s, Hit h);
bool editor_activate_systems(Studio *s, Hit h);

bool editor_activate_systems(Studio *s, Hit h) {
  MtEditorApp *a = &s->app;
  (void)a;
  const int i = h.index;
  (void)i;
  switch (h.action) {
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
    if (s->game_ui.count > 0 &&
        SDL_strcmp(s->game_ui.items[0].name, "ScoreHud") == 0) {
      s->game_ui.items[0].anchor =
          (StudioUiAnchor)((int)s->fx.hud_v * 3 + (int)s->fx.hud_h);
      s->game_ui.items[0].x = s->fx.hud_h == MT_ALIGN_START ? 12.0f
                              : s->fx.hud_h == MT_ALIGN_END ? -12.0f
                                                            : 0.0f;
    }
    break;
  case FX_HUD_V:
    s->fx.hud_v = (MtAlign)((s->fx.hud_v + 1) % 3);
    if (s->game_ui.count > 0 &&
        SDL_strcmp(s->game_ui.items[0].name, "ScoreHud") == 0) {
      s->game_ui.items[0].anchor =
          (StudioUiAnchor)((int)s->fx.hud_v * 3 + (int)s->fx.hud_h);
      s->game_ui.items[0].y = s->fx.hud_v == MT_ALIGN_START ? 12.0f
                              : s->fx.hud_v == MT_ALIGN_END ? -12.0f
                                                            : 0.0f;
    }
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
    if (s->game_ui.count > 0 &&
        SDL_strcmp(s->game_ui.items[0].name, "ScoreHud") == 0) {
      s->game_ui.items[0].anchor = STUDIO_ANCHOR_TOP_LEFT;
      s->game_ui.items[0].x = 12.0f;
      s->game_ui.items[0].y = 12.0f;
    }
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
      MtRuleEntry entry = {0};
      if (mt_rules_build_preset(
              MT_RULE_PRESET_INPUT_MOVE,
              (MtRulePresetSpec){.source_id = editor_selection(s)->id,
                                 .speed = 3.0f},
              &entry) == MT_SUCCESS &&
          studio_add_unified_rule(s, &entry))
        studio_status(s, "Input move rule added.");
      else
        studio_status(s, "Invalid move rule rejected.");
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
  case RULE_ADD_SCRIPT:
    editor_add_contact_rule(s, SR_ACT_CALL_SCRIPT);
    break;
  case RULE_TO_SCRIPT: {
    MtRuleEntry entries[STUDIO_RULES_MAX];
    for (int k = 0; k < s->studio_rule_count; ++k)
      studio_rule_to_entry(&s->studio_rules[k], &entries[k]);
    char *code = (char *)calloc(32768U, 1U);
    if (!code) {
      studio_status(s, "[!] Failed to convert visual rules to Script 2.0.");
      break;
    }
    size_t code_len = 0U;
    const MtResult res = mt_rules_export_script2(
        entries, (size_t)s->studio_rule_count, &s->app.scene,
        (MtRuleTextOut){.buf = code, .cap = 32768U, .out_len = &code_len});
    if (res != MT_SUCCESS) {
      free(code);
      studio_status(s, "[!] Failed to convert visual rules to Script 2.0.");
      break;
    }
    studio_script_open(s);
    if (!s->edit) {
      free(code);
      studio_status(s, "[!] Failed to convert visual rules to Script 2.0.");
      break;
    }
    (void)mt_script_doc_set_text(&s->edit->script_doc, code, code_len);
    if (s->has_project && s->project_dir[0])
      SDL_snprintf(s->edit->script_doc.path, sizeof s->edit->script_doc.path,
                   "%s/scripts/rules_generated.mt2", s->project_dir);
    else
      SDL_strlcpy(s->edit->script_doc.path, "scripts/rules_generated.mt2",
                  sizeof s->edit->script_doc.path);
    s->edit->script_sess.compiled_rev = UINT64_MAX;
    MtVm2HostBinding hosts[MT_RULES_BRIDGE_HOST_COUNT];
    (void)mt_rules_bridge_host_specs(hosts, MT_RULES_BRIDGE_HOST_COUNT);
    const MtVm2Context ctx = {.hosts = hosts,
                              .host_count = MT_RULES_BRIDGE_HOST_COUNT,
                              .user_data = NULL};
    (void)mt_script_session_compile_if_dirty(&s->edit->script_sess,
                                             &s->edit->script_doc, &ctx, NULL);
    free(code);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg),
                 "Converted %d visual rules to Mathot Script 2.0.",
                 s->studio_rule_count);
    studio_status(s, msg);
    break;
  }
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
      MtRuleEntry entry = {0};
      if (mt_rules_build_preset(
              MT_RULE_PRESET_TIMER_SCENE,
              (MtRulePresetSpec){.source_id = editor_selection(s)
                                                  ? editor_selection(s)->id
                                                  : 0U,
                                 .interval_ms = 200U,
                                 .payload = "restart"},
              &entry) == MT_SUCCESS &&
          studio_add_unified_rule(s, &entry))
        studio_status(s, "Timer scene switch rule added.");
      else
        studio_status(s, "Invalid timer rule rejected.");
    }
    break;
  case RULE_CLEAR:
    if (s->studio_rule_count > 0) {
      editor_rule_hist_push(s);
      s->studio_rule_count = 0;
      if (s->edit) {
        s->edit->selected_rule = -1;
        s->edit->rule_editor_open = false;
      }
      editor_record(s);
    }
    studio_status(s, "Rules cleared.");
    break;
  case RULE_ADD_UNIFIED:
    (void)studio_rule_authoring_add(s, true);
    break;
  case RULE_SELECT:
    (void)studio_rule_authoring_select(s, i, true);
    break;
  case RULE_EDITOR_CLOSE:
    if (s->edit)
      s->edit->rule_editor_open = false;
    break;
  case RULE_EDIT_TRIGGER:
    (void)studio_rule_cycle_trigger(s, i);
    break;
  case RULE_EDIT_COND_MODE:
    (void)studio_rule_toggle_cond_mode(s, i);
    break;
  case RULE_EDIT_COND_VAR:
    (void)studio_rule_cycle_cond_var(s, i);
    break;
  case RULE_EDIT_COND_OP:
    (void)studio_rule_cycle_cond_op(s, i);
    break;
  case RULE_EDIT_COND_VAL:
    (void)studio_rule_step_cond_value(s, i);
    break;
  case RULE_EDIT_EFFECT:
    (void)studio_rule_cycle_effect(s, i);
    break;
  case RULE_EDIT_PAYLOAD:
    (void)studio_rule_cycle_payload(s, i);
    break;
  case RULE_FIX_TARGET:
    (void)studio_rule_fix_target(s, i);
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
    s->active_layer_filter = -1;
    s->searching_tree = false;
    if (!s->editing && !s->searching_assets)
      (void)SDL_StopTextInput(s->window);
    s->row = 0;
    s->reveal_tree_selection = true;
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
    if (i >= 0 && i < 6) {
      s->inspector_collapsed[i] = !s->inspector_collapsed[i];
      static const char *const kCards[6] = {
          "Transform", "Sprite", "Animation", "Rules", "Physics", "Game State"};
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
      editor_timeline_apply_scrub(s);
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
      s->tl_playhead_ms = editor_timeline_x_to_ms(s, s->mouse.x, dur_ms);
      editor_timeline_apply_scrub(s);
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
        editor_timeline_apply_scrub(s);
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
        const uint32_t lbl_id = studio_game_ui_add(&s->game_ui, lbl);
        if (lbl_id != 0U) {
          (void)mt_hud_bank_upgrade_legacy(
              &s->game_ui.bindings,
              (MtHudLegacySpec){.widget_id = lbl_id,
                                .widget_kind = MT_HUD_LEGACY_LABEL,
                                .action = "bind:score",
                                .fallback_label = "@menu.score"},
              &s->var_store);
        }
        studio_sync_hud_bindings(s);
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
    s->sys_page = SDL_clamp(i, 0, 7);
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
      if (SDL_strcmp(w->action, "bind:score") == 0) {
        w->action[0] = '\0';
        (void)mt_hud_bank_remove_widget(&s->game_ui.bindings, w->id);
      } else {
        SDL_strlcpy(w->action, "bind:score", sizeof w->action);
        (void)mt_hud_bank_upgrade_legacy(
            &s->game_ui.bindings,
            (MtHudLegacySpec){.widget_id = w->id,
                              .widget_kind = w->kind == STUDIO_UI_PROGRESS
                                                 ? MT_HUD_LEGACY_BAR
                                                 : MT_HUD_LEGACY_LABEL,
                              .action = "bind:score",
                              .fallback_label = w->text,
                              .bar_range = {.min_value = w->min_value,
                                            .max_value = w->max_value}},
            &s->var_store);
      }
      studio_sync_hud_bindings(s);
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
      StudioC23Paths paths;
      if (studio_c23_project_paths(s->project_dir, &paths)) {
        bool dummy = false;
        (void)mt_hotreload_check(paths.script, &s->c23_src_stamp, &dummy);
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
    if (studio_drawer_tab_select(s, STUDIO_BOTTOM_TAB_ANIMATION))
      studio_status(s, "Opened Animation tab.");
    break;
  case INSPECTOR_OPEN_RULES:
    if (studio_drawer_tab_select(s, STUDIO_BOTTOM_TAB_RULES))
      studio_status(s, "Opened Rules tab.");
    break;
  case BOTTOM_TAB: {
    if (!studio_drawer_tab_activate(s, i))
      break;
    if (editor_save_layout_cfg(s)) {
      if (s->hide_bottom) {
        studio_status(s, "Bottom panel collapsed.");
      } else {
        static const char *const kTabMsgs[STUDIO_BOTTOM_TAB_COUNT] = {
            "Switched to Assets.", "Switched to Console.", "Switched to Rules.",
            "Switched to Animation.", "Switched to Systems."};
        studio_status(s, kTabMsgs[i]);
      }
    }
    editor_update_cursor(s);
    break;
  }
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
  default:
    if (studio_vars_hud_activate(s, h))
      return true;
    return false;
  }
  return true;
}

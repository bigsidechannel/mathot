#include "drawer_layout.h"
#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t editor_timeline_x_to_ms(const Studio *s, float mouse_x,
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

void editor_timeline_apply_scrub(Studio *s) {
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

bool editor_can_edit_selection(Studio *s) {
  const MtEditorNode *node = editor_selection(s);
  if (!node || s->app.playing)
    return false;
  if (editor_node_locked(s, node->id)) {
    studio_status(s, "Unlock the object or layer before editing.");
    return false;
  }
  return true;
}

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
  s->edit->focus_slot = 0;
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
        if (h.disabled) {
          studio_status(s, studio_tooltip_for_hit(s, h));
          editor_update_cursor(s);
          return;
        }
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
  if (s->palette_open && s->edit->pending == PENDING_NONE) {
    for (int i = s->hit_count - 1; i >= 0; --i) {
      if (studio_inside(s->edit->hits[i].area, s->mouse)) {
        editor_activate(s, s->edit->hits[i]);
        return;
      }
    }
    studio_palette_close(s);
    return;
  }
  if (s->hub_open && s->edit->pending == PENDING_NONE) {
    for (int i = s->hit_count - 1; i >= 0; --i) {
      if (studio_inside(s->edit->hits[i].area, s->mouse)) {
        editor_activate(s, s->edit->hits[i]);
        return;
      }
    }
    return;
  }
  if (s->edit->pending == PENDING_NONE) {
    const int split = studio_splitter_hit(s, s->mouse);
    if (split != 0) {
      if (!s->layout_custom) {
        const StudioMetrics *m = studio_metrics_current(s);
        s->panel_left_w =
            s->hide_left ? m->outliner_default_w : s->layout.hierarchy.width;
        s->panel_right_w =
            s->hide_right ? m->inspector_default_w : s->layout.inspector.width;
        s->panel_bottom_h =
            s->hide_bottom
                ? m->bottom_default_h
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
      const Hit h = s->edit->hits[i];
      if (h.disabled) {
        studio_status(s, studio_tooltip_for_hit(s, h));
        return;
      }
      editor_activate(s, h);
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
    s->tl_playhead_ms = editor_timeline_x_to_ms(s, s->mouse.x, dur_ms);
    editor_timeline_apply_scrub(s);
    return;
  }
  if (s->tl_dragging_key && n) {
    StudioNodeTimeline *nt =
        studio_timeline_bank_find(&s->timeline_bank, n->id);
    if (nt && s->tl_selected_prop >= 0 &&
        s->tl_selected_prop < STUDIO_PROP_COUNT && s->tl_selected_key >= 0 &&
        s->tl_selected_key < nt->tracks[s->tl_selected_prop].count) {
      const uint32_t dur_ms = SDL_max(100U, nt->duration_ms);
      const uint32_t next_ms = editor_timeline_x_to_ms(s, s->mouse.x, dur_ms);
      const int moved = studio_timeline_track_move_key(
          &nt->tracks[s->tl_selected_prop], s->tl_selected_key, next_ms);
      if (moved >= 0) {
        s->tl_selected_key = moved;
        s->tl_playhead_ms = next_ms;
        editor_timeline_apply_scrub(s);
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
  if (field >= STUDIO_HOT_FIELD_BASE) {
    if (s->hide_right) {
      s->hide_right = false;
      studio_apply_layout(s);
    }
    s->inspector_collapsed[5] = false;
    (void)editor_hot_field_begin(s, (size_t)(field - STUDIO_HOT_FIELD_BASE));
    return;
  }
  if (!editor_can_edit_selection(s))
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

const Hit *editor_focused_hit(const Studio *s) {
  const StudioEditData *ed = s->edit;
  if (ed->focus_slot <= 0 || ed->focus_slot > s->hit_count)
    return nullptr;
  const Hit *h = &ed->hits[ed->focus_slot - 1];
  if (ed->pending != PENDING_NONE && h->action != PROMPT_SAVE &&
      h->action != PROMPT_DISCARD && h->action != PROMPT_CANCEL)
    return nullptr;
  if (h->action != ed->focus_action || h->index != ed->focus_index)
    return nullptr;
  return h;
}

/* Traverse the current visible controls. A modal replaces the hit list.
 * Disabled buttons stay readable, but never dispatch their action. */
static bool control_key(Studio *s, SDL_KeyboardEvent key) {
  const SDL_Keycode code = key.key;
  StudioEditData *ed = s->edit;
  const Hit *current = editor_focused_hit(s);
  if (code == SDLK_TAB) {
    const int dir = (key.mod & SDL_KMOD_SHIFT) ? -1 : 1;
    int pos = current ? ed->focus_slot - 1 : (dir > 0 ? -1 : 0);
    if (!current && !s->hub_open && !s->shell_menu &&
        ed->pending == PENDING_NONE) {
      for (int i = 0; i < s->hit_count; ++i)
        if (ed->hits[i].action == SHELL_MENU) {
          pos = i - (dir > 0 ? 1 : 0);
          break;
        }
    }
    for (int n = 0; n < s->hit_count; ++n) {
      pos = (pos + dir + s->hit_count) % s->hit_count;
      const Hit *h = &ed->hits[pos];
      if (h->action == TL_RULER)
        continue;
      ed->focus_slot = pos + 1;
      ed->focus_action = h->action;
      ed->focus_index = h->index;
      return true;
    }
    return true;
  }
  if (code == SDLK_ESCAPE) {
    ed->focus_slot = 0;
    return !s->shell_menu && ed->pending == PENDING_NONE && !s->hub_open;
  }
  if (!current || (code != SDLK_RETURN && code != SDLK_KP_ENTER)) {
    ed->focus_slot = 0;
    return false;
  }
  const Hit h = *current;
  if (h.disabled) {
    studio_status(s, studio_tooltip_for_hit(s, h));
    return true;
  }
  ed->focus_slot = 0;
  if (h.action != SHELL_MENU)
    s->shell_menu = 0;
  if (h.action == PROPERTY) {
    begin_keyboard_edit(s, h.index);
  } else {
    editor_activate(s, h);
    if (h.action == ASSET && s->drag_asset >= 0) {
      const MtVec2 saved = s->mouse;
      const MtRect v = s->layout.viewport;
      s->mouse = (MtVec2){v.x + v.width * 0.5f, v.y + v.height * 0.5f};
      editor_release(s);
      s->mouse = saved;
    } else if (h.action == PHYSICS_PROP && s->field >= 0) {
      editor_release(s);
    }
  }
  return true;
}

bool editor_key(Studio *s, SDL_Keycode code, SDL_Keymod mod) {
  const SDL_Keymod mods = mod | SDL_GetModState();
  if (code == SDLK_LSHIFT || code == SDLK_RSHIFT || code == SDLK_LCTRL ||
      code == SDLK_RCTRL)
    return true;
  const bool modal =
      s->edit->pending != PENDING_NONE || s->hub_open || s->shell_menu;
  const bool tab_controls =
      code == SDLK_TAB && (modal || (mods & SDL_KMOD_CTRL) ||
                           (!s->app.playing && !s->app.scene.count));
  if ((s->edit->focus_slot || tab_controls) &&
      (modal || (!s->editing && !s->searching_tree && !s->searching_assets &&
                 !s->script_open && !s->palette_open &&
                 !diagnostics_have_focus(s) && !s->gizmo.active &&
                 !s->box_selecting && !s->app.dragging && s->drag_asset < 0 &&
                 s->field < 0 && !s->drag_split && !s->mouse_down)) &&
      control_key(s, (SDL_KeyboardEvent){.key = code, .mod = mods}))
    return !s->quit_now;
  if (s->edit->pending != PENDING_NONE) {
    if (code == SDLK_ESCAPE) {
      s->edit->pending = PENDING_NONE;
      s->edit->pending_path[0] = '\0';
      s->edit->pending_name[0] = '\0';
      studio_status(s, "Action cancelled. Editing remains open.");
    }
    return true;
  }
  if (s->hub_open)
    return studio_hub_key(s, code, mods);
  if (code == SDLK_K && (mods & SDL_KMOD_CTRL) &&
      !(mods & (SDL_KMOD_ALT | SDL_KMOD_SHIFT))) {
    studio_palette_toggle(s);
    return true;
  }
  if (s->palette_open)
    return studio_palette_key(s, code, mods);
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
      if (cur_f >= STUDIO_HOT_FIELD_BASE) {
        const MtSdkStateSchema *schema =
            studio_hot_module_schema(&s->hot_module, &s->sdk2d_host);
        const int count = schema ? (int)schema->field_count : 0;
        if (count > 0) {
          int next = cur_f - STUDIO_HOT_FIELD_BASE +
                     ((mods & SDL_KMOD_SHIFT) ? -1 : 1);
          next %= count;
          if (next < 0)
            next += count;
          begin_keyboard_edit(s, STUDIO_HOT_FIELD_BASE + next);
        }
      } else {
        const int next_f = (mods & SDL_KMOD_SHIFT)
                               ? (cur_f <= -1 ? 4 : cur_f - 1)
                               : (cur_f >= 4 ? -1 : cur_f + 1);
        begin_keyboard_edit(s, next_f);
      }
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
  if (studio_hub_key(s, code, mods))
    return true;
  if (code == SDLK_S && (mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT)) {
    studio_script_toggle(s);
    return true;
  }
  if (s->script_open && !diagnostics_have_focus(s)) {
    if (studio_script_key(s, code, mods))
      return true;
  }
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
    if ((mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT))
      editor_command(s, MT_ECMD_REDO);
    else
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
    if ((mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT)) {
      if (studio_drawer_tab_select(s, STUDIO_BOTTOM_TAB_ASSETS)) {
        editor_finish_edit(s, true);
        s->searching_tree = false;
        s->searching_assets = true;
        (void)SDL_StartTextInput(s->window);
        studio_status(s,
                      "Search assets. Press Esc to clear or Enter to confirm.");
      }
    } else if (mods & SDL_KMOD_CTRL) {
      if (s->hide_left) {
        s->hide_left = false;
        studio_apply_layout(s);
      }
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
    if (mods & SDL_KMOD_SHIFT) {
      editor_nudge_selected(s, -1.0f, 0.0f);
    } else if (!s->app.playing && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) &&
               s->app.selected < s->app.scene.count) {
      const MtEditorNode *sel = &s->app.scene.nodes[s->app.selected];
      bool has_child = false;
      for (size_t k = 0; k < s->app.scene.count; ++k) {
        if (s->app.scene.nodes[k].parent_id == sel->id) {
          has_child = true;
          break;
        }
      }
      if (has_child && !studio_tree_is_collapsed(s, sel->id)) {
        studio_tree_toggle_collapse(s, sel->id);
      } else if (sel->parent_id != 0U) {
        for (size_t k = 0; k < s->app.scene.count; ++k) {
          if (s->app.scene.nodes[k].id == sel->parent_id) {
            studio_sel_clear(s);
            s->app.selected = k;
            s->reveal_tree_selection = true;
            break;
          }
        }
      }
    }
    break;
  case SDLK_RIGHT:
    if (mods & SDL_KMOD_SHIFT) {
      editor_nudge_selected(s, 1.0f, 0.0f);
    } else if (!s->app.playing && !(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) &&
               s->app.selected < s->app.scene.count) {
      const MtEditorNode *sel = &s->app.scene.nodes[s->app.selected];
      if (studio_tree_is_collapsed(s, sel->id))
        studio_tree_toggle_collapse(s, sel->id);
    }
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
  case SDLK_4:
  case SDLK_5:
    if (mods & SDL_KMOD_ALT) {
      static const StudioBottomTab kAltTabs[5] = {
          STUDIO_BOTTOM_TAB_ASSETS, STUDIO_BOTTOM_TAB_RULES,
          STUDIO_BOTTOM_TAB_ANIMATION, STUDIO_BOTTOM_TAB_SYSTEMS,
          STUDIO_BOTTOM_TAB_CONSOLE};
      static const char *const kAltMsgs[5] = {
          "Switched to Assets.", "Switched to Rules.", "Switched to Animation.",
          "Switched to Systems.", "Switched to Console."};
      const int idx = (int)(code - SDLK_1);
      if (studio_drawer_tab_select(s, kAltTabs[idx])) {
        (void)editor_save_layout_cfg(s);
        studio_status(s, kAltMsgs[idx]);
      }
    } else if (code >= SDLK_1 && code <= SDLK_3) {
      editor_set_studio_tool(s, (MtEditorTool)(code - SDLK_1));
    }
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
  if (studio_gamepad_event(s, &ev,
                           s->app.playing && !diagnostics_have_focus(s) &&
                               !s->replay.playing_back))
    return true;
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
        s->pan = !s->hub_open && ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 studio_inside(s->layout.viewport, s->mouse);
      }
    }
    break;
  case SDL_EVENT_MOUSE_MOTION:
    s->mouse = (MtVec2){ev.motion.x * ratio, ev.motion.y * ratio};
    if (!s->hub_open)
      editor_move(s, (MtVec2){ev.motion.xrel * ratio, ev.motion.yrel * ratio});
    break;
  case SDL_EVENT_MOUSE_WHEEL:
    if (s->palette_open) {
      studio_palette_wheel(s, ev.wheel.y < 0 ? 1 : -1);
      break;
    }
    if (s->hub_open) {
      studio_hub_wheel(s, ev.wheel.y < 0 ? 1 : -1);
      break;
    }
    if (s->script_open && studio_inside(s->layout.viewport, s->mouse)) {
      studio_script_wheel(s, ev.wheel.y < 0 ? 1 : -1);
      break;
    }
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
      const StudioBottomTab btab = studio_bottom_active_tab(s);
      const float nav_w = studio_drawer_nav_width(bw);
      const int dir = ev.wheel.y < 0 ? 1 : -1;
      if (diagnostics_have_focus(s)) {
        editor_step_diag_selection(s, dir);
      } else if (btab == STUDIO_BOTTOM_TAB_ASSETS && s->mouse.x < nav_w) {
        s->edit->folder_scroll = SDL_max(0, s->edit->folder_scroll + dir);
      } else if (btab == STUDIO_BOTTOM_TAB_ANIMATION) {
        s->anim_scroll = SDL_max(0, s->anim_scroll + dir);
      } else if (btab == STUDIO_BOTTOM_TAB_ASSETS) {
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
    if (!ev.key.repeat || s->editing || s->palette_open || s->script_open)
      return editor_key(s, ev.key.key, ev.key.mod);
    break;
  case SDL_EVENT_KEY_UP:
    if (s->app.playing)
      studio_input_map_apply_key(&s->input_map, (uint32_t)ev.key.scancode,
                                 false);
    break;
  case SDL_EVENT_TEXT_INPUT:
    if (s->palette_open) {
      studio_palette_text_input(s, ev.text.text);
    } else if (s->searching_tree &&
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
                                 sizeof(s->input)) {
      SDL_strlcat(s->input, ev.text.text, sizeof(s->input));
    } else if (s->script_open && !s->hub_open && !diagnostics_have_focus(s)) {
      studio_script_text_input(s, ev.text.text);
    }
    break;
  case SDL_EVENT_DROP_FILE:
    if (ev.drop.data) {
      SDL_PathInfo info;
      if (editor_ends_with_mtproj(ev.drop.data) ||
          (SDL_GetPathInfo(ev.drop.data, &info) &&
           info.type == SDL_PATHTYPE_DIRECTORY))
        editor_request_guard(s, PENDING_OPEN_PROJECT, ev.drop.data, NULL);
      else if (mt_map_path_supported(ev.drop.data))
        (void)editor_map_import(s, ev.drop.data);
      else
        studio_import(s, ev.drop.data);
    }
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    s->edit->focus_slot = 0;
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
      else if (ev.user.code == 3)
        (void)editor_map_import(s, chosen);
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

#include "vars_hud_panel.h"
#include "editor_internal.h"
#include "panels.h"
#include "widgets.h"
#include <math.h>

typedef struct {
  float left;
  float right;
  float x;
  float y;
  float row_h;
  float gap_x;
  float gap_y;
} VhFlowRow;

static float vh_btn_w(Studio *s, const char *label, float min_w) {
  if (!s || !label)
    return min_w;
  return fmaxf(min_w, ceilf(studio_ui_text_width(s, 1, label)) + 16.0f);
}

static MtRect vh_flow_next(VhFlowRow *f, float bw) {
  const float max_w = fmaxf(20.0f, f->right - f->left);
  const float clamped_w = fminf(bw, max_w);
  if (f->x > f->left + 0.5f && f->x + clamped_w > f->right + 0.5f) {
    f->x = f->left;
    f->y += f->row_h + f->gap_y;
  }
  const MtRect r = studio_ui_area(f->x, f->y, clamped_w, f->row_h);
  f->x += clamped_w + f->gap_x;
  return r;
}

static const char *var_type_short(MtVarType t) {
  switch (t) {
  case MT_VAR_BOOL:
    return "Bool";
  case MT_VAR_INT64:
    return "Int";
  case MT_VAR_FLOAT:
    return "Float";
  case MT_VAR_STRING:
    return "Str";
  default:
    return "?";
  }
}

static const char *var_scope_short(MtVarScope sc) {
  switch (sc) {
  case MT_VAR_SCOPE_PROJECT:
    return "Proj";
  case MT_VAR_SCOPE_SCENE:
    return "Scene";
  case MT_VAR_SCOPE_NODE:
    return "Node";
  default:
    return "?";
  }
}

static void format_var_value(const MtVarValue *val, char *out, size_t cap) {
  if (!val || !out || cap == 0U)
    return;
  switch (val->type) {
  case MT_VAR_BOOL:
    SDL_strlcpy(out, val->as_bool ? "true" : "false", cap);
    break;
  case MT_VAR_INT64:
    SDL_snprintf(out, cap, "%lld", (long long)val->as_int64);
    break;
  case MT_VAR_FLOAT:
    SDL_snprintf(out, cap, "%.2f", (double)val->as_float);
    break;
  case MT_VAR_STRING:
    SDL_snprintf(out, cap, "\"%.24s\"", val->as_string);
    break;
  default:
    SDL_strlcpy(out, "?", cap);
    break;
  }
}

static MtVarValue default_value_for_type(MtVarType t) {
  switch (t) {
  case MT_VAR_BOOL:
    return mt_var_value_bool(true);
  case MT_VAR_INT64:
    return mt_var_value_int64(10);
  case MT_VAR_FLOAT:
    return mt_var_value_float(1.0f);
  case MT_VAR_STRING: {
    MtVarValue v = {0};
    (void)mt_var_value_string("ready", &v);
    return v;
  }
  default:
    return mt_var_value_int64(0);
  }
}

static bool pick_unique_var_name(const MtVarStore *store, MtVarScopeKey key,
                                 MtVarType type, char *out, size_t cap) {
  static const char *const kPrefix[4] = {"flag", "counter", "rate", "label"};
  const char *base = (uint32_t)type < 4U ? kPrefix[type] : "var";
  for (int n = 1; n <= 999; ++n) {
    SDL_snprintf(out, cap, "%s_%d", base, n);
    if (!mt_var_find(store, key, out))
      return true;
  }
  return false;
}

static bool var_compatible_for_kind(const MtVarEntry *ve, MtHudBindKind kind) {
  if (!ve)
    return false;
  if (kind == MT_HUD_BIND_TEXT)
    return true;
  if (kind == MT_HUD_BIND_BAR)
    return ve->type == MT_VAR_INT64 || ve->type == MT_VAR_FLOAT;
  if (kind == MT_HUD_BIND_VISIBLE)
    return true;
  return false;
}

static const MtVarEntry *find_compatible_var(const MtVarStore *vars,
                                             MtHudBindKind kind,
                                             bool require_bool) {
  if (!vars)
    return NULL;
  for (size_t i = 0U; i < vars->count; ++i) {
    const MtVarEntry *ve = mt_var_at(vars, i);
    if (!ve)
      continue;
    if (require_bool) {
      if (ve->type == MT_VAR_BOOL)
        return ve;
      continue;
    }
    if (var_compatible_for_kind(ve, kind))
      return ve;
  }
  return NULL;
}

bool studio_vars_panel_add(Studio *s, uint64_t *out_id) {
  if (!s || !s->edit || s->app.playing)
    return false;
  const MtVarType type = (MtVarType)SDL_clamp(s->edit->var_draft_type, 0, 3);
  const MtVarScope scope =
      (MtVarScope)SDL_clamp(s->edit->var_draft_scope, 0, 2);
  uint64_t owner = 0U;
  if (scope == MT_VAR_SCOPE_NODE) {
    const MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before creating a Node variable.");
      return false;
    }
    owner = sel->id;
  }
  if (s->var_store.next_id == 0U)
    mt_var_store_init(&s->var_store);
  char name[MT_VAR_NAME_MAX] = "";
  const MtVarScopeKey key = {.scope = scope, .owner_node_id = owner};
  if (!pick_unique_var_name(&s->var_store, key, type, name, sizeof(name))) {
    studio_status(s, "Variable store capacity reached.");
    return false;
  }
  const MtVarSpec spec = {.owner_node_id = owner,
                          .name = name,
                          .initial_value = default_value_for_type(type),
                          .scope = scope,
                          .type = type,
                          .persistent = s->edit->var_draft_persist};
  uint64_t new_id = 0U;
  const MtResult res = mt_var_define(&s->var_store, &spec, &new_id);
  if (res != MT_SUCCESS) {
    studio_status(s, res == MT_ERROR_OUT_OF_MEMORY
                         ? "Variable store full (max 64)."
                         : "Invalid variable specification.");
    return false;
  }
  s->edit->selected_var_idx = (int)s->var_store.count - 1;
  studio_sync_hud_bindings(s);
  editor_record(s);
  if (out_id)
    *out_id = new_id;
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Added %s variable '%s' (%s).",
               var_type_short(type), name, var_scope_short(scope));
  studio_status(s, msg);
  return true;
}

static bool vars_step_value(Studio *s, int delta) {
  if (!s || !s->edit || s->app.playing || s->var_store.count == 0U)
    return false;
  const size_t idx = (size_t)SDL_clamp(s->edit->selected_var_idx, 0,
                                       (int)s->var_store.count - 1);
  const MtVarEntry *ve = mt_var_at(&s->var_store, idx);
  if (!ve)
    return false;
  MtVarValue next = ve->current_value;
  switch (ve->type) {
  case MT_VAR_BOOL:
    next = mt_var_value_bool(!ve->current_value.as_bool);
    break;
  case MT_VAR_INT64:
    next = mt_var_value_int64(ve->current_value.as_int64 + (int64_t)delta * 10);
    break;
  case MT_VAR_FLOAT:
    next = mt_var_value_float(
        roundf((ve->current_value.as_float + (float)delta * 0.5f) * 100.0f) /
        100.0f);
    break;
  case MT_VAR_STRING: {
    static const char *const kStrs[4] = {"ready", "go", "win", "hero"};
    int cur = 0;
    for (int k = 0; k < 4; ++k) {
      if (SDL_strcmp(kStrs[k], ve->current_value.as_string) == 0) {
        cur = k;
        break;
      }
    }
    const int pick = (cur + (delta >= 0 ? 1 : 3)) % 4;
    if (mt_var_value_string(kStrs[pick], &next) != MT_SUCCESS)
      return false;
    break;
  }
  default:
    return false;
  }
  if (mt_var_set_initial(&s->var_store, ve->id, next) != MT_SUCCESS ||
      mt_var_set(&s->var_store, ve->id, next) != MT_SUCCESS)
    return false;
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Updated variable value.");
  return true;
}

static bool vars_toggle_persist(Studio *s) {
  if (!s || !s->edit || s->app.playing || s->var_store.count == 0U)
    return false;
  const size_t idx = (size_t)SDL_clamp(s->edit->selected_var_idx, 0,
                                       (int)s->var_store.count - 1);
  const MtVarEntry *ve = mt_var_at(&s->var_store, idx);
  if (!ve)
    return false;
  const bool next = !ve->persistent;
  if (mt_var_set_persistent(&s->var_store, ve->id, next) != MT_SUCCESS)
    return false;
  editor_record(s);
  studio_status(s, next ? "Variable marked persistent (saved)."
                        : "Variable marked session-only.");
  return true;
}

static bool vars_cycle_scope(Studio *s) {
  if (!s || !s->edit || s->app.playing || s->var_store.count == 0U)
    return false;
  const size_t idx = (size_t)SDL_clamp(s->edit->selected_var_idx, 0,
                                       (int)s->var_store.count - 1);
  if (idx >= s->var_store.count)
    return false;
  MtVarEntry *ve = &s->var_store.entries[idx];
  const MtEditorNode *sel = editor_selection(s);
  MtVarScope next_scope = (MtVarScope)(((uint32_t)ve->scope + 1U) % 3U);
  uint64_t next_owner = 0U;
  if (next_scope == MT_VAR_SCOPE_NODE) {
    if (!sel) {
      next_scope = MT_VAR_SCOPE_PROJECT;
    } else {
      next_owner = sel->id;
    }
  }
  const MtVarScopeKey target_key = {.scope = next_scope,
                                    .owner_node_id = next_owner};
  if (target_key.scope == ve->scope &&
      target_key.owner_node_id == ve->owner_node_id)
    return false;
  if (mt_var_find(&s->var_store, target_key, ve->name) != NULL) {
    studio_status(s,
                  "A variable with this name already exists in target scope.");
    return false;
  }
  ve->scope = next_scope;
  ve->owner_node_id = next_owner;
  studio_sync_hud_bindings(s);
  editor_record(s);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Variable '%s' scope: %s.", ve->name,
               var_scope_short(next_scope));
  studio_status(s, msg);
  return true;
}

static bool vars_rename_selected(Studio *s) {
  if (!s || !s->edit || s->app.playing || s->var_store.count == 0U)
    return false;
  const size_t idx = (size_t)SDL_clamp(s->edit->selected_var_idx, 0,
                                       (int)s->var_store.count - 1);
  const MtVarEntry *ve = mt_var_at(&s->var_store, idx);
  if (!ve)
    return false;
  const MtVarScopeKey key = {.scope = ve->scope,
                             .owner_node_id = ve->owner_node_id};
  char next_name[MT_VAR_NAME_MAX] = "";
  for (int k = 1; k <= 99; ++k) {
    SDL_snprintf(next_name, sizeof(next_name), "%.40s_r%d", ve->name, k);
    if (mt_var_name_valid(next_name) &&
        !mt_var_find(&s->var_store, key, next_name))
      break;
    next_name[0] = '\0';
  }
  if (!next_name[0])
    return false;
  if (mt_var_rename(&s->var_store, ve->id, next_name) != MT_SUCCESS)
    return false;
  studio_sync_hud_bindings(s);
  editor_record(s);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Renamed variable to '%s' (ID preserved).",
               next_name);
  studio_status(s, msg);
  return true;
}

static bool vars_delete_selected(Studio *s) {
  if (!s || !s->edit || s->app.playing || s->var_store.count == 0U)
    return false;
  const size_t idx = (size_t)SDL_clamp(s->edit->selected_var_idx, 0,
                                       (int)s->var_store.count - 1);
  const MtVarEntry *ve = mt_var_at(&s->var_store, idx);
  if (!ve)
    return false;
  const uint64_t rm_id = ve->id;
  if (mt_var_remove(&s->var_store, rm_id) != MT_SUCCESS)
    return false;
  if (s->score_var_id == rm_id)
    s->score_var_id = 0U;
  if (s->var_store.count == 0U)
    s->edit->selected_var_idx = 0;
  else if (s->edit->selected_var_idx >= (int)s->var_store.count)
    s->edit->selected_var_idx = (int)s->var_store.count - 1;
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Deleted variable.");
  return true;
}

static StudioUiWidget *selected_hud_widget(Studio *s) {
  if (!s || s->game_ui.count <= 0)
    return NULL;
  const int wi = SDL_clamp(s->selected_ui_widget, 0, s->game_ui.count - 1);
  s->selected_ui_widget = wi;
  return &s->game_ui.items[wi];
}

static bool hud_bind_cycle_var(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return false;
  StudioUiWidget *w = selected_hud_widget(s);
  if (!w) {
    studio_status(s, "Add a HUD widget before binding a variable.");
    return false;
  }
  if (s->var_store.count == 0U) {
    studio_status(s, "No variables defined. Create one in Systems -> Vars.");
    return false;
  }
  const MtHudBindKind kind =
      (MtHudBindKind)SDL_clamp(s->edit->hud_bind_kind, 0, 2);
  const MtHudBinding *existing =
      mt_hud_bank_find(&s->game_ui.bindings, w->id, kind);
  size_t cur = s->var_store.count;
  if (existing) {
    for (size_t i = 0U; i < s->var_store.count; ++i) {
      const MtVarEntry *ve = mt_var_at(&s->var_store, i);
      if (ve && ve->id == existing->var_id) {
        cur = i;
        break;
      }
    }
  }
  /* Pick next compatible variable (or fall back to next variable to allow
   * explicit inspection of type mismatch if none match). */
  const MtVarEntry *pick = NULL;
  for (size_t step = 1U; step <= s->var_store.count; ++step) {
    const size_t idx = cur >= s->var_store.count
                           ? (step - 1U)
                           : (cur + step) % s->var_store.count;
    const MtVarEntry *ve = mt_var_at(&s->var_store, idx);
    if (ve && var_compatible_for_kind(ve, kind)) {
      pick = ve;
      break;
    }
  }
  if (!pick)
    pick = mt_var_at(&s->var_store, cur >= s->var_store.count
                                        ? 0U
                                        : (cur + 1U) % s->var_store.count);
  if (!pick)
    return false;

  MtHudBinding b = existing ? *existing : (MtHudBinding){0};
  b.widget_id = w->id;
  b.kind = kind;
  b.var_id = pick->id;
  b.owner_node_id = pick->owner_node_id;
  SDL_strlcpy(b.var_name, pick->name, sizeof(b.var_name));
  if (kind == MT_HUD_BIND_TEXT) {
    if (!existing || b.format[0] == '\0')
      SDL_snprintf(b.format, sizeof(b.format), "%s: {value}", pick->name);
  } else if (kind == MT_HUD_BIND_BAR) {
    if (!existing || !mt_hud_bar_range_valid(b.bar_range)) {
      b.bar_range = (MtHudBarRange){
          .min_value = 0.0f,
          .max_value = w->max_value > 0.0f ? w->max_value : 100.0f};
    }
  } else if (kind == MT_HUD_BIND_VISIBLE) {
    if (pick->type == MT_VAR_BOOL) {
      b.vis_mode = MT_HUD_VIS_BOOL;
      b.invert_bool = false;
    } else {
      b.vis_mode = MT_HUD_VIS_COMPARE;
      b.cmp_op = MT_RULE_CMP_GT;
      b.cmp_type = pick->type;
      b.cmp_int = 0;
      b.cmp_float = 0.0f;
      if (pick->type == MT_VAR_STRING) {
        b.cmp_op = MT_RULE_CMP_NE;
        b.cmp_string[0] = '\0';
      }
    }
  }

  if (mt_hud_bank_set(&s->game_ui.bindings, &b) != MT_SUCCESS) {
    studio_status(s, "Failed to save HUD binding (capacity or invalid spec).");
    return false;
  }
  if (kind == MT_HUD_BIND_TEXT && SDL_strncmp(w->action, "bind:", 5) == 0)
    w->action[0] = '\0';
  s->game_ui.format_version = 2U;
  studio_sync_hud_bindings(s);
  editor_record(s);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Bound %s (%s) to '%s'.", w->name,
               mt_hud_bind_kind_name(kind), pick->name);
  studio_status(s, msg);
  return true;
}

static bool hud_bind_cycle_format(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return false;
  StudioUiWidget *w = selected_hud_widget(s);
  if (!w)
    return false;
  const MtHudBinding *existing =
      mt_hud_bank_find(&s->game_ui.bindings, w->id, MT_HUD_BIND_TEXT);
  if (!existing)
    return hud_bind_cycle_var(s);
  static const char *const kFmts[4] = {"Score: {value}", "HP: {value}",
                                       "{value}", "Status: {value}"};
  int next = 0;
  for (int k = 0; k < 4; ++k) {
    if (SDL_strcmp(kFmts[k], existing->format) == 0) {
      next = (k + 1) % 4;
      break;
    }
  }
  MtHudBinding updated = *existing;
  SDL_strlcpy(updated.format, kFmts[next], sizeof(updated.format));
  if (mt_hud_bank_set(&s->game_ui.bindings, &updated) != MT_SUCCESS)
    return false;
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Updated HUD text format template.");
  return true;
}

static bool hud_bind_cycle_range(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return false;
  StudioUiWidget *w = selected_hud_widget(s);
  if (!w)
    return false;
  const MtHudBinding *existing =
      mt_hud_bank_find(&s->game_ui.bindings, w->id, MT_HUD_BIND_BAR);
  if (!existing)
    return hud_bind_cycle_var(s);
  static const float kMaxs[4] = {100.0f, 50.0f, 10.0f, 1000.0f};
  int next = 0;
  for (int k = 0; k < 4; ++k) {
    if (fabsf(kMaxs[k] - existing->bar_range.max_value) < 0.5f) {
      next = (k + 1) % 4;
      break;
    }
  }
  MtHudBinding updated = *existing;
  updated.bar_range =
      (MtHudBarRange){.min_value = 0.0f, .max_value = kMaxs[next]};
  if (mt_hud_bank_set(&s->game_ui.bindings, &updated) != MT_SUCCESS)
    return false;
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Updated HUD bar range.");
  return true;
}

static bool hud_bind_cycle_vis_mode(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return false;
  StudioUiWidget *w = selected_hud_widget(s);
  if (!w)
    return false;
  const MtHudBinding *existing =
      mt_hud_bank_find(&s->game_ui.bindings, w->id, MT_HUD_BIND_VISIBLE);
  if (!existing)
    return hud_bind_cycle_var(s);
  MtHudBinding updated = *existing;
  const MtVarEntry *ve =
      updated.var_id != 0U ? mt_var_get(&s->var_store, updated.var_id) : NULL;
  if (updated.vis_mode == MT_HUD_VIS_BOOL) {
    if (!updated.invert_bool) {
      updated.invert_bool = true;
    } else if (ve && (ve->type == MT_VAR_INT64 || ve->type == MT_VAR_FLOAT)) {
      updated.vis_mode = MT_HUD_VIS_COMPARE;
      updated.cmp_type = ve->type;
      updated.cmp_op = MT_RULE_CMP_GT;
      updated.cmp_int = 0;
      updated.cmp_float = 0.0f;
    } else {
      updated.invert_bool = false;
    }
  } else {
    if (updated.cmp_op == MT_RULE_CMP_GT) {
      updated.cmp_op = MT_RULE_CMP_GE;
      updated.cmp_int = 1;
      updated.cmp_float = 1.0f;
    } else if (ve && ve->type == MT_VAR_BOOL) {
      updated.vis_mode = MT_HUD_VIS_BOOL;
      updated.invert_bool = false;
    } else {
      updated.cmp_op = MT_RULE_CMP_GT;
      updated.cmp_int = 0;
      updated.cmp_float = 0.0f;
    }
  }
  if (mt_hud_bank_set(&s->game_ui.bindings, &updated) != MT_SUCCESS)
    return false;
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Updated HUD visibility mode.");
  return true;
}

static bool hud_bind_remove_current(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return false;
  StudioUiWidget *w = selected_hud_widget(s);
  if (!w)
    return false;
  const MtHudBindKind kind =
      (MtHudBindKind)SDL_clamp(s->edit->hud_bind_kind, 0, 2);
  if (mt_hud_bank_remove(&s->game_ui.bindings, w->id, kind) != MT_SUCCESS)
    return false;
  if (kind == MT_HUD_BIND_TEXT && SDL_strncmp(w->action, "bind:", 5) == 0)
    w->action[0] = '\0';
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Removed HUD binding.");
  return true;
}

bool studio_hud_panel_repair(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return false;
  MtHudBindBank *bank = &s->game_ui.bindings;
  bool repaired = false;
  for (size_t i = 0U; i < bank->count; ++i) {
    MtHudBinding b = bank->items[i];
    MtHudEvalOut ev = {0};
    MtHudDiag diag = {0};
    if (mt_hud_eval_binding(&b, &s->var_store, NULL, &ev, &diag) ==
        MT_SUCCESS) {
      continue;
    }
    if (diag.diag_kind == MT_HUD_DIAG_INVALID_RANGE &&
        b.kind == MT_HUD_BIND_BAR) {
      b.bar_range = (MtHudBarRange){.min_value = 0.0f, .max_value = 100.0f};
      (void)mt_hud_bank_set(bank, &b);
      repaired = true;
      break;
    }
    const bool need_bool =
        b.kind == MT_HUD_BIND_VISIBLE && b.vis_mode == MT_HUD_VIS_BOOL;
    const MtVarEntry *compat =
        find_compatible_var(&s->var_store, b.kind, need_bool);
    if (!compat && b.kind == MT_HUD_BIND_VISIBLE)
      compat = find_compatible_var(&s->var_store, b.kind, false);
    if (compat) {
      b.var_id = compat->id;
      b.owner_node_id = compat->owner_node_id;
      SDL_strlcpy(b.var_name, compat->name, sizeof(b.var_name));
      if (b.kind == MT_HUD_BIND_VISIBLE && compat->type != MT_VAR_BOOL) {
        b.vis_mode = MT_HUD_VIS_COMPARE;
        b.cmp_type = compat->type;
        b.cmp_op =
            compat->type == MT_VAR_STRING ? MT_RULE_CMP_NE : MT_RULE_CMP_GT;
        b.cmp_int = 0;
        b.cmp_float = 0.0f;
        b.cmp_string[0] = '\0';
      } else if (b.kind == MT_HUD_BIND_VISIBLE && compat->type == MT_VAR_BOOL) {
        b.vis_mode = MT_HUD_VIS_BOOL;
      }
      if (mt_hud_bank_set(bank, &b) == MT_SUCCESS) {
        repaired = true;
        break;
      }
    } else {
      /* No compatible variable exists in store: remove broken binding cleanly.
       */
      if (mt_hud_bank_remove(bank, b.widget_id, b.kind) == MT_SUCCESS) {
        const int wi = studio_game_ui_find(&s->game_ui, b.widget_id);
        if (wi >= 0 &&
            SDL_strncmp(s->game_ui.items[wi].action, "bind:", 5) == 0)
          s->game_ui.items[wi].action[0] = '\0';
        repaired = true;
        break;
      }
    }
  }
  if (!repaired)
    return false;
  studio_sync_hud_bindings(s);
  editor_record(s);
  studio_status(s, "Repaired broken HUD binding.");
  return true;
}

void studio_diagnose_hud_bindings(Studio *s) {
  if (!s || !s->edit)
    return;
  const MtHudBindBank *bank = &s->game_ui.bindings;
  for (size_t i = 0U; i < bank->count; ++i) {
    MtHudEvalOut ev = {0};
    MtHudDiag diag = {0};
    if (mt_hud_eval_binding(&bank->items[i], &s->var_store, NULL, &ev, &diag) !=
        MT_SUCCESS) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "HUD #%u (%s) · %s",
                   (unsigned)diag.widget_id, mt_hud_bind_kind_name(diag.kind),
                   diag.detail[0] ? diag.detail
                                  : mt_hud_diag_name(diag.diag_kind));
      editor_cmd_push_diag(s, 0U, msg);
    }
  }
}

void studio_vars_panel_draw(Studio *s, float rx, float ry, float rw, float rh) {
  if (!s || !s->edit)
    return;
  const StudioTheme *th = studio_theme_current();
  const bool editable = !s->app.playing;
  const size_t count = s->var_store.count;
  if (count == 0U)
    s->edit->selected_var_idx = 0;
  else
    s->edit->selected_var_idx =
        SDL_clamp(s->edit->selected_var_idx, 0, (int)count - 1);

  const MtVarType dt = (MtVarType)SDL_clamp(s->edit->var_draft_type, 0, 3);
  const MtVarScope ds = (MtVarScope)SDL_clamp(s->edit->var_draft_scope, 0, 2);
  char type_lbl[24], scope_lbl[24];
  SDL_snprintf(type_lbl, sizeof(type_lbl), "Type:%s", var_type_short(dt));
  SDL_snprintf(scope_lbl, sizeof(scope_lbl), "Scp:%s", var_scope_short(ds));

  VhFlowRow flow = {.left = rx + 8.0f,
                    .right = rx + rw - 8.0f,
                    .x = rx + 8.0f,
                    .y = ry + 4.0f,
                    .row_h = 21.0f,
                    .gap_x = 4.0f,
                    .gap_y = 3.0f};
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, type_lbl, 68.0f)),
                      VAR_DRAFT_TYPE, 0, -1, type_lbl, false, !editable,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, scope_lbl, 70.0f)),
                      VAR_DRAFT_SCOPE, 0, -1, scope_lbl, false, !editable,
                      BTN_DEFAULT);
  const char *save_lbl = s->edit->var_draft_persist ? "Save:Y" : "Save:N";
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, save_lbl, 58.0f)),
                      VAR_DRAFT_PERSIST, 0, -1, save_lbl,
                      s->edit->var_draft_persist, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, "+ Var", 48.0f)),
                      VAR_ADD, 0, -1, "+ Var", false,
                      !editable || count >= MT_VAR_STORE_MAX, BTN_PLAY);

  const bool has_sel = count > 0U;
  const MtVarEntry *sel =
      has_sel ? mt_var_at(&s->var_store, (size_t)s->edit->selected_var_idx)
              : NULL;
  studio_ui_ui_button(s, vh_flow_next(&flow, 26.0f), VAR_VAL_DEC, 0, -1, "-",
                      false, !editable || !has_sel, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, 26.0f), VAR_VAL_INC, 0, -1, "+",
                      false, !editable || !has_sel, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, "Persist", 56.0f)),
                      VAR_TOGGLE_PERSIST, 0, -1, "Persist",
                      sel && sel->persistent, !editable || !has_sel,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, "Scope>", 56.0f)),
                      VAR_CHANGE_SCOPE, 0, -1, "Scope>", false,
                      !editable || !has_sel, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, "Rename", 56.0f)),
                      VAR_RENAME, 0, -1, "Rename", false, !editable || !has_sel,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&flow, vh_btn_w(s, "Del", 38.0f)),
                      VAR_DELETE, 0, -1, "Del", false, !editable || !has_sel,
                      BTN_DEFAULT);

  const float list_top = flow.y + flow.row_h + 5.0f;
  const float list_h = fmaxf(20.0f, (ry + rh) - list_top - 4.0f);
  const float row_h = 20.0f;
  const float row_step = 22.0f;
  const int visible = SDL_max(1, (int)(list_h / row_step));
  const int max_scroll = SDL_max(0, (int)count - visible);
  s->edit->var_scroll = SDL_clamp(s->edit->var_scroll, 0, max_scroll);

  if (max_scroll > 0 && flow.right - flow.x >= 46.0f) {
    studio_ui_ui_button(
        s, studio_ui_area(flow.right - 42.0f, flow.y, 19.0f, 21.0f), VAR_SCROLL,
        -1, ARROW_UP, NULL, false, s->edit->var_scroll <= 0, BTN_DEFAULT);
    studio_ui_ui_button(
        s, studio_ui_area(flow.right - 20.0f, flow.y, 19.0f, 21.0f), VAR_SCROLL,
        1, ARROW_DOWN, NULL, false, s->edit->var_scroll >= max_scroll,
        BTN_DEFAULT);
  }

  s->edit->vars_panel_drawn = true;
  if (count == 0U) {
    studio_ui_label(s, rx + 10.0f, list_top + 12.0f, 0, th->text_muted,
                    "No variables defined. Pick Type/Scope and click + Var.",
                    fmaxf(80.0f, rw - 20.0f));
    return;
  }

  for (int r = 0; r < visible && r + s->edit->var_scroll < (int)count; ++r) {
    const int idx = r + s->edit->var_scroll;
    const MtVarEntry *ve = mt_var_at(&s->var_store, (size_t)idx);
    if (!ve)
      continue;
    const float y = list_top + (float)r * row_step;
    const MtRect rr = studio_ui_area(rx + 8.0f, y, rw - 16.0f, row_h);
    const bool is_sel = idx == s->edit->selected_var_idx;
    const bool hov = studio_ui_hot(s, rr, VAR_SELECT, idx);
    studio_ui_rounded_framed(s, rr, th->radius_control,
                             is_sel ? th->focus_tint
                             : hov  ? th->hover
                                    : th->surface,
                             is_sel ? th->focus : th->border);
    if (is_sel)
      studio_ui_left_accent_bar(s, rr, th->focus);

    char val_s[40] = "", meta_s[160] = "";
    format_var_value(&ve->current_value, val_s, sizeof(val_s));
    if (ve->scope == MT_VAR_SCOPE_NODE) {
      SDL_snprintf(meta_s, sizeof(meta_s), "#%llu  %s  [%s] [Node#%llu]%s",
                   (unsigned long long)ve->id, ve->name,
                   var_type_short(ve->type),
                   (unsigned long long)ve->owner_node_id,
                   ve->persistent ? " [Saved]" : "");
    } else {
      SDL_snprintf(meta_s, sizeof(meta_s), "#%llu  %s  [%s] [%s]%s",
                   (unsigned long long)ve->id, ve->name,
                   var_type_short(ve->type), var_scope_short(ve->scope),
                   ve->persistent ? " [Saved]" : "");
    }
    const float val_w = fminf(120.0f, fmaxf(56.0f, rr.width * 0.28f));
    const float meta_w = fmaxf(40.0f, rr.width - val_w - 18.0f);
    studio_ui_label(s, rr.x + 8.0f, y + row_h * 0.5f, is_sel ? 1 : 0,
                    is_sel ? th->text_primary : th->text_secondary, meta_s,
                    meta_w);
    studio_ui_label_right_ui(s, rr.x + rr.width - 8.0f, y + row_h * 0.5f, 1,
                             th->text_primary, val_s, val_w);
  }
}

void studio_hud_panel_draw(Studio *s, float rx, float ry, float rw, float rh) {
  if (!s || !s->edit)
    return;
  const StudioTheme *th = studio_theme_current();
  const bool editable = !s->app.playing;

  /* Row 1: Widget authoring & preview toolbar (preserves all SYS_UI_*
   * controls).
   */
  VhFlowRow r1 = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = 21.0f,
                  .gap_x = 4.0f,
                  .gap_y = 3.0f};
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "Preview", 58.0f)),
                      SYS_UI_PREVIEW, 0, -1, "Preview", s->hud_edit_preview,
                      false, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "+ Bar", 50.0f)),
                      SYS_UI_ADD, 0, -1, "+ Bar", false, !editable,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "+ Btn", 50.0f)),
                      SYS_UI_ADD, 1, -1, "+ Btn", false, !editable,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "+ Lbl", 50.0f)),
                      SYS_UI_ADD, 3, -1, "+ Lbl", false, !editable,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "Next", 44.0f)),
                      SYS_UI_SELECT, 0, -1, "Next", false,
                      s->game_ui.count <= 0, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "Anchor", 56.0f)),
                      SYS_UI_ANCHOR, 0, -1, "Anchor", false,
                      !editable || s->game_ui.count <= 0, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "Bind Score", 72.0f)),
                      SYS_UI_BIND_SCORE, 0, -1, "Bind Score", false,
                      !editable || s->game_ui.count <= 0, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, "Clear", 48.0f)),
                      SYS_UI_ADD, 2, -1, "Clear", false,
                      !editable || s->game_ui.count <= 0, BTN_DEFAULT);
  const bool is_tr = SDL_strcmp(s->game_ui.i18n.active_locale, "tr") == 0;
  const char *loc_lbl = is_tr ? "TR" : "EN";
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, loc_lbl, 34.0f)),
                      SYS_UI_LOCALE, 0, -1, loc_lbl, is_tr, !editable,
                      BTN_DEFAULT);
  char ts_lbl[12];
  SDL_snprintf(
      ts_lbl, sizeof ts_lbl, "%.2gx",
      (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale : 1.0f));
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, ts_lbl, 42.0f)),
                      SYS_UI_TEXT_SCALE, 0, -1, ts_lbl,
                      s->game_ui.text_scale > 1.05f, !editable, BTN_DEFAULT);
  static const char *const kAspects[4] = {"Auto", "16:9", "4:3", "9:16"};
  const int asp = SDL_clamp(s->hud_preview_aspect, 0, 3);
  studio_ui_ui_button(s, vh_flow_next(&r1, vh_btn_w(s, kAspects[asp], 44.0f)),
                      SYS_UI_ASPECT, 0, -1, kAspects[asp], asp != 0, false,
                      BTN_DEFAULT);

  /* Evaluate bank diagnostics cleanly without mutating saved state. */
  int broken_count = 0;
  MtHudDiag first_diag = {0};
  const MtHudBindBank *bank = &s->game_ui.bindings;
  for (size_t i = 0U; i < bank->count; ++i) {
    MtHudEvalOut ev = {0};
    MtHudDiag dg = {0};
    if (mt_hud_eval_binding(&bank->items[i], &s->var_store, NULL, &ev, &dg) !=
        MT_SUCCESS) {
      if (broken_count == 0)
        first_diag = dg;
      ++broken_count;
    }
  }
  s->edit->hud_broken_diag_count = broken_count;
  if (broken_count > 0)
    s->non_color_error_drawn = true;

  /* Row 2: UI v2 Binding Authoring controls for the selected widget. */
  const StudioUiWidget *sel_w =
      s->game_ui.count > 0
          ? &s->game_ui.items[SDL_clamp(s->selected_ui_widget, 0,
                                        s->game_ui.count - 1)]
          : NULL;
  const MtHudBindKind bkind =
      (MtHudBindKind)SDL_clamp(s->edit->hud_bind_kind, 0, 2);
  const MtHudBinding *cur_b =
      sel_w ? mt_hud_bank_find(bank, sel_w->id, bkind) : NULL;

  static const char *const kKindLbls[3] = {"Bind:Text", "Bind:Bar", "Bind:Vis"};
  char var_lbl[32] = "Var:(none)";
  if (cur_b) {
    const MtVarEntry *ve =
        cur_b->var_id != 0U ? mt_var_get(&s->var_store, cur_b->var_id) : NULL;
    if (ve)
      SDL_snprintf(var_lbl, sizeof(var_lbl), "Var:%.12s", ve->name);
    else
      SDL_snprintf(var_lbl, sizeof(var_lbl), "[!] %.10s",
                   cur_b->var_name[0] ? cur_b->var_name : "missing");
  }

  VhFlowRow r2 = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = r1.y + r1.row_h + 4.0f,
                  .row_h = 21.0f,
                  .gap_x = 4.0f,
                  .gap_y = 3.0f};
  studio_ui_ui_button(
      s, vh_flow_next(&r2, vh_btn_w(s, kKindLbls[bkind], 68.0f)), HUD_BIND_KIND,
      0, -1, kKindLbls[bkind], cur_b != NULL, !editable || !sel_w, BTN_DEFAULT);
  studio_ui_ui_button(s, vh_flow_next(&r2, vh_btn_w(s, var_lbl, 86.0f)),
                      HUD_BIND_VAR, 0, -1, var_lbl, cur_b != NULL,
                      !editable || !sel_w, BTN_DEFAULT);
  if (bkind == MT_HUD_BIND_TEXT) {
    studio_ui_ui_button(s, vh_flow_next(&r2, vh_btn_w(s, "Template", 68.0f)),
                        HUD_BIND_FORMAT, 0, -1, "Template", false,
                        !editable || !sel_w, BTN_DEFAULT);
  } else if (bkind == MT_HUD_BIND_BAR) {
    char rng_lbl[24] = "Rng:0..100";
    if (cur_b)
      SDL_snprintf(rng_lbl, sizeof(rng_lbl), "0..%.0f",
                   (double)cur_b->bar_range.max_value);
    studio_ui_ui_button(s, vh_flow_next(&r2, vh_btn_w(s, rng_lbl, 68.0f)),
                        HUD_BIND_RANGE, 0, -1, rng_lbl, false,
                        !editable || !sel_w, BTN_DEFAULT);
  } else {
    const char *vmode =
        !cur_b ? "Vis:Mode"
        : cur_b->vis_mode == MT_HUD_VIS_BOOL
            ? (cur_b->invert_bool ? "Vis:!Bool" : "Vis:Bool")
            : (cur_b->cmp_op == MT_RULE_CMP_GE ? "Vis:>=1" : "Vis:>0");
    studio_ui_ui_button(s, vh_flow_next(&r2, vh_btn_w(s, vmode, 68.0f)),
                        HUD_BIND_VIS_MODE, 0, -1, vmode, false,
                        !editable || !sel_w, BTN_DEFAULT);
  }
  studio_ui_ui_button(s, vh_flow_next(&r2, vh_btn_w(s, "Unbind", 54.0f)),
                      HUD_BIND_REMOVE, 0, -1, "Unbind", false,
                      !editable || !cur_b, BTN_DEFAULT);
  if (broken_count > 0) {
    studio_ui_ui_button(s, vh_flow_next(&r2, vh_btn_w(s, "Fix Bind", 66.0f)),
                        HUD_BIND_REPAIR, 0, -1, "Fix Bind", false, !editable,
                        BTN_PLAY);
  }

  /* Row 3: Live Evaluated Preview & Broken-Binding Diagnostic card. */
  const float card_y = r2.y + r2.row_h + 5.0f;
  const float card_h = fmaxf(24.0f, fminf(46.0f, (ry + rh) - card_y - 4.0f));
  const MtRect card = studio_ui_area(rx + 8.0f, card_y, rw - 16.0f, card_h);
  const bool has_err = broken_count > 0;
  studio_ui_rounded_framed(s, card, th->radius_control,
                           has_err ? th->stop_tint : th->surface,
                           has_err ? th->stop : th->border);
  studio_ui_left_accent_bar(s, card, has_err ? th->stop : th->focus);

  /* Compute live preview text for the selected widget's bindings. */
  bool has_bar_preview = false;
  float bar_ratio = 0.0f;
  char preview_line[128] = "";
  if (has_err) {
    SDL_snprintf(preview_line, sizeof(preview_line),
                 "[!] Broken HUD bind (%d): #%u %s · %s", broken_count,
                 (unsigned)first_diag.widget_id,
                 mt_hud_bind_kind_name(first_diag.kind),
                 first_diag.detail[0] ? first_diag.detail
                                      : mt_hud_diag_name(first_diag.diag_kind));
  } else if (sel_w) {
    const MtHudBinding *tb =
        mt_hud_bank_find(bank, sel_w->id, MT_HUD_BIND_TEXT);
    const MtHudBinding *bb = mt_hud_bank_find(bank, sel_w->id, MT_HUD_BIND_BAR);
    const MtHudBinding *vb =
        mt_hud_bank_find(bank, sel_w->id, MT_HUD_BIND_VISIBLE);
    char tpart[48] = "", bpart[32] = "", vpart[24] = "";
    if (tb) {
      MtHudEvalOut ev = {0};
      if (mt_hud_eval_binding(tb, &s->var_store, NULL, &ev, NULL) == MT_SUCCESS)
        SDL_snprintf(tpart, sizeof(tpart), "Text:\"%s\" ", ev.text);
    }
    if (bb) {
      MtHudEvalOut ev = {0};
      if (mt_hud_eval_binding(bb, &s->var_store, NULL, &ev, NULL) ==
          MT_SUCCESS) {
        has_bar_preview = true;
        bar_ratio = SDL_clamp(ev.bar_ratio, 0.0f, 1.0f);
        SDL_snprintf(bpart, sizeof(bpart), "Bar:%d%% ",
                     (int)lroundf(bar_ratio * 100.0f));
      }
    }
    if (vb) {
      MtHudEvalOut ev = {0};
      if (mt_hud_eval_binding(vb, &s->var_store, NULL, &ev, NULL) == MT_SUCCESS)
        SDL_snprintf(vpart, sizeof(vpart), "Vis:%s",
                     ev.visible ? "Shown" : "Hidden");
    }
    if (tpart[0] || bpart[0] || vpart[0]) {
      SDL_snprintf(preview_line, sizeof(preview_line), "Live (%s): %s%s%s",
                   sel_w->name, tpart, bpart, vpart);
    } else {
      SDL_snprintf(preview_line, sizeof(preview_line),
                   "Sel:%s (%s) · %zu %s · Pick Bind & Var to link live.",
                   sel_w->name, studio_ui_anchor_name(sel_w->anchor),
                   bank->count, bank->count == 1U ? "binding" : "bindings");
    }
  } else {
    SDL_snprintf(preview_line, sizeof(preview_line),
                 "No HUD widgets. Click + Bar, + Btn, or + Lbl, then bind to "
                 "Vars (%zu).",
                 s->var_store.count);
  }
  SDL_strlcpy(s->edit->hud_live_preview_text, preview_line,
              sizeof(s->edit->hud_live_preview_text));

  const float line1_y =
      card_h >= 36.0f ? (card.y + 11.0f) : (card.y + card_h * 0.5f);
  studio_ui_label(s, card.x + 10.0f, line1_y, has_err ? 1 : 0,
                  has_err ? th->stop : th->text_primary, preview_line,
                  fmaxf(60.0f, card.width - 18.0f));

  if (card_h >= 36.0f) {
    const float line2_y = card.y + card_h - 11.0f;
    float x_cur = card.x + 10.0f;
    if (has_bar_preview && card.width >= 180.0f) {
      const MtRect bar_bg = studio_ui_area(x_cur, line2_y - 5.0f, 96.0f, 10.0f);
      studio_ui_rounded_framed(s, bar_bg, 2.0f, th->background, th->border);
      const float fill_w = floorf((bar_bg.width - 2.0f) * bar_ratio);
      if (fill_w >= 1.0f)
        studio_ui_box(
            s, studio_ui_area(bar_bg.x + 1.0f, bar_bg.y + 1.0f, fill_w, 8.0f),
            th->play);
      x_cur += 104.0f;
    }
    char meta[128];
    SDL_snprintf(
        meta, sizeof(meta),
        "Widgets:%d  Bindings:%zu  Vars:%zu  Lang:%s  Scale:%.2gx",
        s->game_ui.count, bank->count, s->var_store.count, is_tr ? "TR" : "EN",
        (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale : 1.0f));
    studio_ui_label(s, x_cur, line2_y, 0, th->text_secondary, meta,
                    fmaxf(40.0f, (card.x + card.width) - x_cur - 8.0f));
  }
  s->edit->hud_panel_drawn = true;
}

bool studio_vars_hud_activate(Studio *s, Hit h) {
  if (!s || !s->edit)
    return false;
  switch (h.action) {
  case VAR_DRAFT_TYPE:
    s->edit->var_draft_type = (s->edit->var_draft_type + 1) % 4;
    return true;
  case VAR_DRAFT_SCOPE:
    s->edit->var_draft_scope = (s->edit->var_draft_scope + 1) % 3;
    return true;
  case VAR_DRAFT_PERSIST:
    s->edit->var_draft_persist = !s->edit->var_draft_persist;
    return true;
  case VAR_ADD:
    (void)studio_vars_panel_add(s, NULL);
    return true;
  case VAR_SELECT:
    if (h.index >= 0 && (size_t)h.index < s->var_store.count)
      s->edit->selected_var_idx = h.index;
    return true;
  case VAR_SCROLL:
    s->edit->var_scroll =
        SDL_max(0, s->edit->var_scroll + (h.index < 0 ? -1 : 1));
    return true;
  case VAR_VAL_DEC:
    (void)vars_step_value(s, -1);
    return true;
  case VAR_VAL_INC:
    (void)vars_step_value(s, 1);
    return true;
  case VAR_TOGGLE_PERSIST:
    (void)vars_toggle_persist(s);
    return true;
  case VAR_CHANGE_SCOPE:
    (void)vars_cycle_scope(s);
    return true;
  case VAR_RENAME:
    (void)vars_rename_selected(s);
    return true;
  case VAR_DELETE:
    (void)vars_delete_selected(s);
    return true;
  case HUD_BIND_KIND:
    s->edit->hud_bind_kind = (s->edit->hud_bind_kind + 1) % 3;
    return true;
  case HUD_BIND_VAR:
    (void)hud_bind_cycle_var(s);
    return true;
  case HUD_BIND_FORMAT:
    (void)hud_bind_cycle_format(s);
    return true;
  case HUD_BIND_RANGE:
    (void)hud_bind_cycle_range(s);
    return true;
  case HUD_BIND_VIS_MODE:
    (void)hud_bind_cycle_vis_mode(s);
    return true;
  case HUD_BIND_REMOVE:
    (void)hud_bind_remove_current(s);
    return true;
  case HUD_BIND_REPAIR:
    (void)studio_hud_panel_repair(s);
    return true;
  default:
    return false;
  }
}

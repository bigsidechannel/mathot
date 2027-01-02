#include "rule_authoring.h"
#include "drawer_layout.h"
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
} RuleFlowRow;

static MtRect rule_flow_next(RuleFlowRow *f, float bw) {
  const float max_w = fmaxf(24.0f, f->right - f->left);
  const float clamped_w = fminf(bw, max_w);
  if (f->x > f->left + 0.5f && f->x + clamped_w > f->right + 0.5f) {
    f->x = f->left;
    f->y += f->row_h + f->gap_y;
  }
  const MtRect r = studio_ui_area(f->x, f->y, clamped_w, f->row_h);
  f->x += clamped_w + f->gap_x;
  return r;
}

static const MtEditorNode *find_scene_node(const MtEditorScene *scene,
                                           uint64_t id) {
  if (!scene || id == 0U)
    return NULL;
  for (size_t i = 0U; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

static const MtVarEntry *resolve_cond_var(const MtVarStore *vars,
                                          const MtRuleCondition *cond,
                                          uint64_t source_id) {
  if (!vars || !cond || cond->kind != MT_RULE_COND_VAR)
    return NULL;
  if (cond->var_id != 0U)
    return mt_var_get(vars, cond->var_id);
  if (cond->var_name[0] == '\0')
    return NULL;
  const MtVarEntry *ve = NULL;
  if (source_id != 0U)
    ve = mt_var_find(
        vars,
        (MtVarScopeKey){.scope = MT_VAR_SCOPE_NODE, .owner_node_id = source_id},
        cond->var_name);
  if (!ve)
    ve = mt_var_find(
        vars, (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
        cond->var_name);
  if (!ve)
    ve = mt_var_find(
        vars,
        (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
        cond->var_name);
  return ve;
}

static bool any_rule_writes_var_name(const Studio *s, const char *name) {
  if (!s || !name || !name[0])
    return false;
  const size_t nlen = SDL_strlen(name);
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    if (r->effect != SR_ACT_SET_VAR)
      continue;
    if (SDL_strncmp(r->payload, name, nlen) == 0) {
      const char ch = r->payload[nlen];
      if (ch == '=' || ch == '+' || ch == '-')
        return true;
    }
  }
  return false;
}

static bool scene_payload_exists(const Studio *s, const char *payload) {
  if (!payload || !payload[0])
    return false;
  if (SDL_strcmp(payload, "restart") == 0)
    return true;
  if (!s || !s->has_project || !s->edit || s->edit->project_scene_count <= 0)
    return true;
  const char *name =
      SDL_strncmp(payload, "scenes/", 7) == 0 ? payload + 7 : payload;
  for (int i = 0; i < s->edit->project_scene_count; ++i) {
    if (SDL_strcmp(s->edit->scenes[i], name) == 0)
      return true;
  }
  return false;
}

static void init_cond_from_var(MtRuleCondition *cond, const MtVarEntry *ve) {
  if (!cond)
    return;
  SDL_memset(cond, 0, sizeof(*cond));
  cond->kind = MT_RULE_COND_VAR;
  if (!ve) {
    cond->var_id = 0U;
    cond->op = MT_RULE_CMP_GE;
    cond->value_type = MT_VAR_INT64;
    cond->int_value = 10;
    SDL_strlcpy(cond->var_name, "score", sizeof(cond->var_name));
    return;
  }
  cond->var_id = ve->id;
  cond->value_type = ve->type;
  SDL_strlcpy(cond->var_name, ve->name, sizeof(cond->var_name));
  switch (ve->type) {
  case MT_VAR_BOOL:
    cond->op = MT_RULE_CMP_EQ;
    cond->int_value = 1;
    break;
  case MT_VAR_INT64:
    cond->op = MT_RULE_CMP_GE;
    cond->int_value =
        ve->initial_value.as_int64 > 0 ? ve->initial_value.as_int64 : 1;
    break;
  case MT_VAR_FLOAT:
    cond->op = MT_RULE_CMP_GE;
    cond->float_value =
        isfinite(ve->initial_value.as_float) && ve->initial_value.as_float > 0.f
            ? ve->initial_value.as_float
            : 1.0f;
    break;
  case MT_VAR_STRING:
    cond->op = MT_RULE_CMP_EQ;
    SDL_strlcpy(cond->string_value,
                ve->initial_value.as_string[0] ? ve->initial_value.as_string
                                               : "ready",
                sizeof(cond->string_value));
    break;
  default:
    cond->op = MT_RULE_CMP_EQ;
    cond->value_type = MT_VAR_INT64;
    cond->int_value = 0;
    break;
  }
}

static bool has_valid_audio_asset(const Studio *s, char *out_path, size_t cap) {
  if (!s)
    return false;
  for (int m = 0; m < s->count; ++m) {
    if (s->media[m].audio && !s->media[m].broken) {
      if (out_path && cap > 0U)
        SDL_strlcpy(out_path, s->media[m].path, cap);
      return true;
    }
  }
  return false;
}

static void format_set_var_payload(const MtVarEntry *ve, char *out,
                                   size_t cap) {
  if (!out || cap == 0U)
    return;
  if (!ve) {
    SDL_strlcpy(out, "score+=10", cap);
    return;
  }
  if (ve->type == MT_VAR_BOOL)
    SDL_snprintf(out, cap, "%s=1", ve->name);
  else if (ve->type == MT_VAR_FLOAT)
    SDL_snprintf(out, cap, "%s+=1", ve->name);
  else if (ve->type == MT_VAR_STRING)
    SDL_snprintf(out, cap, "%s=1", ve->name);
  else
    SDL_snprintf(out, cap, "%s+=1", ve->name);
}

bool studio_rule_validate(const Studio *s, const MtEditorScene *scene,
                          const StudioRule *rule, StudioRuleDiag *out) {
  StudioRuleDiag d = {.kind = STUDIO_RULE_DIAG_OK, .ok = true};
  if (!rule) {
    d.kind = STUDIO_RULE_DIAG_INVALID_TYPE;
    d.ok = false;
    SDL_strlcpy(d.summary, "[!] Invalid rule", sizeof(d.summary));
    if (out)
      *out = d;
    return false;
  }

  if (rule->trigger < SR_TRIG_INPUT || rule->trigger > SR_TRIG_VAR_CHANGED ||
      rule->effect < SR_ACT_MOVE || rule->effect > SR_ACT_CALL_SCRIPT) {
    d.kind = STUDIO_RULE_DIAG_INVALID_TYPE;
    d.ok = false;
    d.repairable = true;
    SDL_strlcpy(d.summary, "[!] Invalid rule type", sizeof(d.summary));
    if (out)
      *out = d;
    return false;
  }

  if (!mt_rules_condition_valid(&rule->condition) ||
      (rule->trigger == SR_TRIG_VAR_CHANGED &&
       rule->condition.kind != MT_RULE_COND_VAR)) {
    d.kind = STUDIO_RULE_DIAG_INVALID_COND;
    d.ok = false;
    d.repairable = true;
    SDL_strlcpy(d.summary, "[!] Invalid condition", sizeof(d.summary));
    if (out)
      *out = d;
    return false;
  }

  const bool needs_src =
      rule->trigger == SR_TRIG_INPUT || rule->trigger == SR_TRIG_COLLIDE;
  if ((needs_src && !find_scene_node(scene, rule->source_id)) ||
      (rule->source_id != 0U && !find_scene_node(scene, rule->source_id))) {
    d.kind = STUDIO_RULE_DIAG_MISSING_SOURCE;
    d.ok = false;
    d.repairable = scene && scene->count > 0U;
    SDL_snprintf(d.summary, sizeof(d.summary), "[!] Missing source #%llu",
                 (unsigned long long)rule->source_id);
    if (out)
      *out = d;
    return false;
  }

  if (rule->trigger == SR_TRIG_COLLIDE) {
    const MtEditorNode *tgt = find_scene_node(scene, rule->target_id);
    if (!tgt || rule->target_id == rule->source_id) {
      d.kind = STUDIO_RULE_DIAG_MISSING_TARGET;
      d.ok = false;
      d.repairable = scene && scene->count >= 2U;
      if (rule->target_id == rule->source_id && tgt)
        SDL_strlcpy(d.summary, "[!] Target equals source", sizeof(d.summary));
      else
        SDL_snprintf(d.summary, sizeof(d.summary), "[!] Missing target #%llu",
                     (unsigned long long)rule->target_id);
      if (out)
        *out = d;
      return false;
    }
  }

  if (rule->trigger == SR_TRIG_TIMER && rule->interval_ms == 0U) {
    d.kind = STUDIO_RULE_DIAG_ZERO_TIMER;
    d.ok = false;
    d.repairable = true;
    SDL_strlcpy(d.summary, "[!] Zero timer loop", sizeof(d.summary));
    if (out)
      *out = d;
    return false;
  }

  if (rule->condition.kind == MT_RULE_COND_VAR && s) {
    const MtVarEntry *ve =
        resolve_cond_var(&s->var_store, &rule->condition, rule->source_id);
    if (!ve) {
      const bool legacy_written =
          rule->condition.var_id == 0U &&
          any_rule_writes_var_name(s, rule->condition.var_name);
      if (!legacy_written) {
        d.kind = STUDIO_RULE_DIAG_MISSING_VAR;
        d.ok = false;
        d.repairable = true;
        if (rule->condition.var_name[0] != '\0')
          SDL_snprintf(d.summary, sizeof(d.summary), "[!] Missing var: %s",
                       rule->condition.var_name);
        else
          SDL_snprintf(d.summary, sizeof(d.summary), "[!] Missing var #%llu",
                       (unsigned long long)rule->condition.var_id);
        if (out)
          *out = d;
        return false;
      }
    } else if (ve->type != rule->condition.value_type) {
      d.kind = STUDIO_RULE_DIAG_VAR_TYPE_MISMATCH;
      d.ok = false;
      d.repairable = true;
      SDL_snprintf(d.summary, sizeof(d.summary), "[!] Var type mismatch: %s",
                   ve->name);
      if (out)
        *out = d;
      return false;
    }
  }

  if (rule->effect == SR_ACT_PLAY_AUDIO && s) {
    Media *wav = studio_find((Studio *)s, rule->payload);
    if (!wav || !wav->audio || wav->broken) {
      d.kind = STUDIO_RULE_DIAG_MISSING_AUDIO;
      d.ok = false;
      d.repairable = has_valid_audio_asset(s, NULL, 0U);
      SDL_snprintf(d.summary, sizeof(d.summary), "[!] Missing audio: %s",
                   rule->payload[0] ? rule->payload : "(none)");
      if (out)
        *out = d;
      return false;
    }
  }

  if (rule->effect == SR_ACT_SWITCH_SCENE && s &&
      !scene_payload_exists(s, rule->payload)) {
    d.kind = STUDIO_RULE_DIAG_MISSING_SCENE;
    d.ok = false;
    d.repairable = true;
    SDL_snprintf(d.summary, sizeof(d.summary), "[!] Missing scene: %s",
                 rule->payload[0] ? rule->payload : "(none)");
    if (out)
      *out = d;
    return false;
  }

  if (rule->effect == SR_ACT_CALL_SCRIPT) {
    MtRuleScriptCall call = {0};
    if (mt_rules_parse_script_call(rule->payload, &call) != MT_SUCCESS) {
      d.kind = STUDIO_RULE_DIAG_BAD_SCRIPT;
      d.ok = false;
      d.repairable = true;
      SDL_strlcpy(d.summary, "[!] Invalid script call", sizeof(d.summary));
      if (out)
        *out = d;
      return false;
    }
  }

  if (out)
    *out = d;
  return true;
}

bool studio_rule_authoring_add(Studio *s, bool open_drawer) {
  if (!s || !s->edit)
    return false;
  if (s->app.playing) {
    studio_status(s, "Cannot add rules while playing.");
    return false;
  }
  if (s->studio_rule_count >= STUDIO_RULES_MAX) {
    studio_status(s, "Project rule limit reached.");
    return false;
  }
  const MtEditorNode *sel = editor_selection(s);
  const uint64_t source_id =
      sel ? sel->id : (s->app.scene.count > 0U ? s->app.scene.nodes[0].id : 1U);
  MtRuleEntry entry = {0};
  if (mt_rules_build_preset(
          MT_RULE_PRESET_TIMER_SCORE,
          (MtRulePresetSpec){.source_id = source_id, .interval_ms = 250U},
          &entry) != MT_SUCCESS ||
      !studio_add_unified_rule(s, &entry)) {
    studio_status(s, "Project rule limit reached.");
    return false;
  }
  s->edit->selected_rule = s->studio_rule_count - 1;
  s->edit->rule_editor_open = true;
  if (open_drawer)
    (void)studio_drawer_tab_select(s, STUDIO_BOTTOM_TAB_RULES);
  studio_status(
      s, "Rule added. Edit Event, Condition, and Action in the Rules panel.");
  return true;
}

bool studio_rule_authoring_select(Studio *s, int index, bool open_drawer) {
  if (!s || !s->edit || index < 0 || index >= s->studio_rule_count)
    return false;
  s->edit->selected_rule = index;
  if (!s->app.playing)
    s->edit->rule_editor_open = true;
  if (open_drawer)
    (void)studio_drawer_tab_select(s, STUDIO_BOTTOM_TAB_RULES);
  return true;
}

static uint64_t pick_fallback_node(const MtEditorScene *sc, uint64_t avoid_id) {
  if (!sc)
    return 0U;
  for (size_t i = 0U; i < sc->count; ++i)
    if (sc->nodes[i].id != avoid_id)
      return sc->nodes[i].id;
  return 0U;
}

bool studio_rule_cycle_trigger(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  editor_rule_hist_push(s);
  const int next =
      (r->trigger >= SR_TRIG_INPUT && r->trigger <= SR_TRIG_VAR_CHANGED)
          ? (r->trigger + 1) % 4
          : SR_TRIG_INPUT;
  r->trigger = next;
  if (next == SR_TRIG_INPUT) {
    if (r->source_id == 0U)
      r->source_id = editor_selection(s)
                         ? editor_selection(s)->id
                         : pick_fallback_node(&s->app.scene, 0U);
    r->target_id = 0U;
    if (r->effect == SR_ACT_MOVE && r->speed <= 0.0f)
      r->speed = 3.0f;
  } else if (next == SR_TRIG_COLLIDE) {
    if (r->source_id == 0U)
      r->source_id = editor_selection(s)
                         ? editor_selection(s)->id
                         : pick_fallback_node(&s->app.scene, 0U);
    if (r->target_id == 0U || r->target_id == r->source_id)
      r->target_id = pick_fallback_node(&s->app.scene, r->source_id);
    if (r->effect == SR_ACT_MOVE)
      r->effect = SR_ACT_ADD_SCORE;
  } else if (next == SR_TRIG_TIMER) {
    if (r->interval_ms == 0U)
      r->interval_ms = 250U;
    if (r->effect == SR_ACT_MOVE)
      r->effect = SR_ACT_ADD_SCORE;
  } else if (next == SR_TRIG_VAR_CHANGED) {
    if (r->condition.kind != MT_RULE_COND_VAR)
      init_cond_from_var(&r->condition, s->var_store.count > 0U
                                            ? mt_var_at(&s->var_store, 0U)
                                            : NULL);
    if (r->effect == SR_ACT_MOVE)
      r->effect = SR_ACT_ADD_SCORE;
  }
  editor_record(s);
  static const char *const kTrigNames[4] = {"Input", "Collide", "Timer",
                                            "Var Changed"};
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Rule #%d event: %s.", index + 1,
               kTrigNames[next]);
  studio_status(s, msg);
  return true;
}

bool studio_rule_toggle_cond_mode(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  if (r->trigger == SR_TRIG_VAR_CHANGED &&
      r->condition.kind == MT_RULE_COND_VAR) {
    studio_status(s, "Var Changed trigger requires a variable condition.");
    return false;
  }
  editor_rule_hist_push(s);
  if (r->condition.kind == MT_RULE_COND_NONE) {
    init_cond_from_var(&r->condition, s->var_store.count > 0U
                                          ? mt_var_at(&s->var_store, 0U)
                                          : NULL);
  } else {
    SDL_memset(&r->condition, 0, sizeof(r->condition));
    r->condition.kind = MT_RULE_COND_NONE;
  }
  editor_record(s);
  studio_status(s, r->condition.kind == MT_RULE_COND_VAR
                       ? "Rule condition enabled (Variable)."
                       : "Rule condition set to Always.");
  return true;
}

bool studio_rule_cycle_cond_var(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  if (s->var_store.count == 0U) {
    studio_status(s, "No variables defined. Add one in Systems -> Vars.");
    return false;
  }
  editor_rule_hist_push(s);
  size_t cur = s->var_store.count;
  for (size_t k = 0U; k < s->var_store.count; ++k) {
    const MtVarEntry *ve = mt_var_at(&s->var_store, k);
    if (!ve)
      continue;
    if ((r->condition.var_id != 0U && ve->id == r->condition.var_id) ||
        (r->condition.var_id == 0U &&
         SDL_strcmp(ve->name, r->condition.var_name) == 0)) {
      cur = k;
      break;
    }
  }
  const size_t next =
      (cur >= s->var_store.count) ? 0U : (cur + 1U) % s->var_store.count;
  const MtVarEntry *pick = mt_var_at(&s->var_store, next);
  init_cond_from_var(&r->condition, pick);
  editor_record(s);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Condition variable: %s.",
               pick ? pick->name : "none");
  studio_status(s, msg);
  return true;
}

bool studio_rule_cycle_cond_op(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  if (r->condition.kind != MT_RULE_COND_VAR)
    return false;
  editor_rule_hist_push(s);
  if (r->condition.value_type == MT_VAR_BOOL ||
      r->condition.value_type == MT_VAR_STRING) {
    r->condition.op =
        (r->condition.op == MT_RULE_CMP_EQ) ? MT_RULE_CMP_NE : MT_RULE_CMP_EQ;
  } else {
    r->condition.op = (MtRuleCompareOp)(((uint32_t)r->condition.op + 1U) % 6U);
  }
  editor_record(s);
  studio_status(s, "Condition operator updated.");
  return true;
}

bool studio_rule_step_cond_value(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  if (r->condition.kind != MT_RULE_COND_VAR)
    return false;
  editor_rule_hist_push(s);
  switch (r->condition.value_type) {
  case MT_VAR_BOOL:
    r->condition.int_value = r->condition.int_value ? 0 : 1;
    break;
  case MT_VAR_INT64: {
    static const int64_t kSteps[7] = {0, 1, 5, 10, 20, 50, 100};
    int next = 0;
    for (int k = 0; k < 7; ++k) {
      if (kSteps[k] == r->condition.int_value) {
        next = (k + 1) % 7;
        break;
      }
      if (kSteps[k] > r->condition.int_value) {
        next = k;
        break;
      }
    }
    r->condition.int_value = kSteps[next];
    break;
  }
  case MT_VAR_FLOAT: {
    static const float kFSteps[5] = {0.0f, 1.0f, 2.5f, 5.0f, 10.0f};
    int next = 0;
    for (int k = 0; k < 5; ++k) {
      if (fabsf(kFSteps[k] - r->condition.float_value) < 0.01f) {
        next = (k + 1) % 5;
        break;
      }
    }
    r->condition.float_value = kFSteps[next];
    break;
  }
  case MT_VAR_STRING: {
    static const char *const kSSteps[3] = {"ready", "go", "win"};
    int next = 0;
    for (int k = 0; k < 3; ++k) {
      if (SDL_strcmp(kSSteps[k], r->condition.string_value) == 0) {
        next = (k + 1) % 3;
        break;
      }
    }
    SDL_strlcpy(r->condition.string_value, kSSteps[next],
                sizeof(r->condition.string_value));
    break;
  }
  default:
    break;
  }
  editor_record(s);
  studio_status(s, "Condition value updated.");
  return true;
}

bool studio_rule_cycle_effect(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  static const int kEffects[8] = {SR_ACT_MOVE,         SR_ACT_PLAY_AUDIO,
                                  SR_ACT_SWITCH_SCENE, SR_ACT_ADD_SCORE,
                                  SR_ACT_COLLECT,      SR_ACT_SET_VAR,
                                  SR_ACT_FSM_TRIGGER,  SR_ACT_CALL_SCRIPT};
  int cur = -1;
  for (int k = 0; k < 8; ++k)
    if (kEffects[k] == r->effect)
      cur = k;
  int next = (cur + 1) % 8;
  /* Move action requires Input trigger; skip Move for non-Input triggers. */
  if (kEffects[next] == SR_ACT_MOVE && r->trigger != SR_TRIG_INPUT)
    next = (next + 1) % 8;
  /* Collect requires Collide trigger; skip Collect for non-Collide triggers. */
  if (kEffects[next] == SR_ACT_COLLECT && r->trigger != SR_TRIG_COLLIDE)
    next = (next + 1) % 8;

  editor_rule_hist_push(s);
  r->effect = kEffects[next];
  r->payload[0] = '\0';
  if (r->effect == SR_ACT_MOVE) {
    if (r->speed <= 0.0f)
      r->speed = 3.0f;
  } else if (r->effect == SR_ACT_PLAY_AUDIO) {
    if (!has_valid_audio_asset(s, r->payload, sizeof(r->payload)))
      SDL_strlcpy(r->payload, "assets/hit.wav", sizeof(r->payload));
  } else if (r->effect == SR_ACT_SWITCH_SCENE) {
    SDL_strlcpy(r->payload, "restart", sizeof(r->payload));
  } else if (r->effect == SR_ACT_SET_VAR) {
    format_set_var_payload(
        s->var_store.count > 0U ? mt_var_at(&s->var_store, 0U) : NULL,
        r->payload, sizeof(r->payload));
  } else if (r->effect == SR_ACT_FSM_TRIGGER) {
    SDL_strlcpy(r->payload, "Move", sizeof(r->payload));
  } else if (r->effect == SR_ACT_CALL_SCRIPT) {
    SDL_strlcpy(r->payload, "scripts/rules.mt2#on_hit($source_id)",
                sizeof(r->payload));
  }
  editor_record(s);
  static const char *const kActNames[9] = {"Move",      "Audio",   "Scene",
                                           "+10 Score", "Collect", "Set Var",
                                           "If Scene",  "FSM",     "Script"};
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Rule #%d action: %s.", index + 1,
               kActNames[r->effect]);
  studio_status(s, msg);
  return true;
}

bool studio_rule_cycle_payload(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  if (r->effect == SR_ACT_PLAY_AUDIO) {
    editor_cycle_rule_audio(s, index);
    return true;
  }
  if (r->effect == SR_ACT_SWITCH_SCENE) {
    editor_cycle_rule_scene(s, index);
    return true;
  }
  if (r->effect == SR_ACT_MOVE) {
    editor_rule_hist_push(s);
    r->speed = (r->speed >= 10.0f || r->speed <= 0.0f) ? 1.0f : r->speed + 1.0f;
    editor_record(s);
    studio_status(s, "Move speed updated.");
    return true;
  }
  if (r->effect == SR_ACT_SET_VAR) {
    editor_rule_hist_push(s);
    if (s->var_store.count > 0U) {
      size_t cur = s->var_store.count;
      for (size_t k = 0U; k < s->var_store.count; ++k) {
        const MtVarEntry *ve = mt_var_at(&s->var_store, k);
        if (!ve)
          continue;
        const size_t nlen = SDL_strlen(ve->name);
        if (SDL_strncmp(r->payload, ve->name, nlen) == 0 &&
            (r->payload[nlen] == '=' || r->payload[nlen] == '+' ||
             r->payload[nlen] == '-')) {
          cur = k;
          break;
        }
      }
      const size_t next =
          (cur >= s->var_store.count) ? 0U : (cur + 1U) % s->var_store.count;
      format_set_var_payload(mt_var_at(&s->var_store, next), r->payload,
                             sizeof(r->payload));
    } else {
      if (SDL_strcmp(r->payload, "score+=10") == 0)
        SDL_strlcpy(r->payload, "keys+=1", sizeof(r->payload));
      else
        SDL_strlcpy(r->payload, "score+=10", sizeof(r->payload));
    }
    editor_record(s);
    studio_status(s, "Set Var action updated.");
    return true;
  }
  if (r->effect == SR_ACT_FSM_TRIGGER) {
    static const char *const kFsmEvents[4] = {"Move", "Hit", "Collect", "Win"};
    int next = 0;
    for (int k = 0; k < 4; ++k) {
      if (SDL_strcmp(kFsmEvents[k], r->payload) == 0) {
        next = (k + 1) % 4;
        break;
      }
    }
    editor_rule_hist_push(s);
    SDL_strlcpy(r->payload, kFsmEvents[next], sizeof(r->payload));
    editor_record(s);
    studio_status(s, "FSM event updated.");
    return true;
  }
  if (r->effect == SR_ACT_CALL_SCRIPT) {
    editor_rule_hist_push(s);
    if (SDL_strstr(r->payload, "on_hit"))
      SDL_strlcpy(r->payload, "scripts/rules.mt2#on_step($dx,$dy)",
                  sizeof(r->payload));
    else
      SDL_strlcpy(r->payload, "scripts/rules.mt2#on_hit($source_id)",
                  sizeof(r->payload));
    editor_record(s);
    studio_status(s, "Script call updated.");
    return true;
  }
  if (r->trigger == SR_TRIG_TIMER) {
    editor_rule_hist_push(s);
    r->interval_ms = (r->interval_ms >= 2000U || r->interval_ms == 0U)
                         ? 250U
                         : r->interval_ms + 250U;
    editor_record(s);
    studio_status(s, "Timer interval updated.");
    return true;
  }
  return false;
}

bool studio_rule_fix_target(Studio *s, int index) {
  if (!s || s->app.playing || index < 0 || index >= s->studio_rule_count)
    return false;
  StudioRule *r = &s->studio_rules[index];
  StudioRuleDiag diag = {0};
  if (studio_rule_validate(s, &s->app.scene, r, &diag) || !diag.repairable)
    return false;

  editor_rule_hist_push(s);
  bool fixed = false;
  switch (diag.kind) {
  case STUDIO_RULE_DIAG_INVALID_TYPE:
    r->trigger = SR_TRIG_TIMER;
    r->effect = SR_ACT_ADD_SCORE;
    r->interval_ms = 250U;
    r->payload[0] = '\0';
    fixed = true;
    break;
  case STUDIO_RULE_DIAG_MISSING_SOURCE:
    if (s->app.scene.count > 0U) {
      const uint64_t avoid = r->trigger == SR_TRIG_COLLIDE ? r->target_id : 0U;
      const uint64_t nid = pick_fallback_node(&s->app.scene, avoid);
      if (nid != 0U) {
        r->source_id = nid;
        fixed = true;
      }
    }
    break;
  case STUDIO_RULE_DIAG_MISSING_TARGET:
    if (s->app.scene.count >= 2U) {
      const uint64_t nid = pick_fallback_node(&s->app.scene, r->source_id);
      if (nid != 0U) {
        r->target_id = nid;
        fixed = true;
      }
    }
    break;
  case STUDIO_RULE_DIAG_INVALID_COND:
  case STUDIO_RULE_DIAG_MISSING_VAR:
  case STUDIO_RULE_DIAG_VAR_TYPE_MISMATCH:
    if (s->var_store.count > 0U) {
      const MtVarEntry *ve =
          r->condition.var_id != 0U
              ? mt_var_get(&s->var_store, r->condition.var_id)
              : NULL;
      if (!ve)
        ve = mt_var_at(&s->var_store, 0U);
      init_cond_from_var(&r->condition, ve);
      fixed = true;
    } else if (r->trigger != SR_TRIG_VAR_CHANGED) {
      SDL_memset(&r->condition, 0, sizeof(r->condition));
      r->condition.kind = MT_RULE_COND_NONE;
      fixed = true;
    }
    break;
  case STUDIO_RULE_DIAG_MISSING_AUDIO:
    fixed = has_valid_audio_asset(s, r->payload, sizeof(r->payload));
    break;
  case STUDIO_RULE_DIAG_MISSING_SCENE:
    SDL_strlcpy(r->payload, "restart", sizeof(r->payload));
    fixed = true;
    break;
  case STUDIO_RULE_DIAG_ZERO_TIMER:
    r->interval_ms = 250U;
    fixed = true;
    break;
  case STUDIO_RULE_DIAG_BAD_SCRIPT:
    SDL_strlcpy(r->payload, "scripts/rules.mt2#on_hit($source_id)",
                sizeof(r->payload));
    fixed = true;
    break;
  case STUDIO_RULE_DIAG_OK:
  default:
    break;
  }

  if (!fixed) {
    if (s->edit && s->edit->rule_hist_count > 0)
      --s->edit->rule_hist_count;
    return false;
  }
  editor_record(s);
  studio_status(s, "Repaired invalid rule target.");
  return true;
}

static const char *cond_op_symbol(MtRuleCompareOp op) {
  static const char *const kOps[6] = {"==", "!=", "<", "<=", ">", ">="};
  return (uint32_t)op < 6U ? kOps[op] : "==";
}

static void format_cond_val(const MtRuleCondition *c, char *out, size_t cap) {
  if (!c || !out || cap == 0U)
    return;
  switch (c->value_type) {
  case MT_VAR_BOOL:
    SDL_strlcpy(out, c->int_value ? "true" : "false", cap);
    break;
  case MT_VAR_FLOAT:
    SDL_snprintf(out, cap, "%.1f", (double)c->float_value);
    break;
  case MT_VAR_STRING:
    SDL_snprintf(out, cap, "\"%.12s\"", c->string_value);
    break;
  case MT_VAR_INT64:
  default:
    SDL_snprintf(out, cap, "%lld", (long long)c->int_value);
    break;
  }
}

void studio_rule_draw_editor_bar(Studio *s, float rx, float ry, float rw,
                                 float *out_bottom_y) {
  if (out_bottom_y)
    *out_bottom_y = ry;
  if (!s || !s->edit)
    return;
  s->edit->rule_editor_drawn = false;
  if (s->app.playing || !s->edit->rule_editor_open ||
      s->studio_rule_count <= 0) {
    return;
  }
  if (s->edit->selected_rule < 0 ||
      s->edit->selected_rule >= s->studio_rule_count) {
    s->edit->selected_rule = s->studio_rule_count - 1;
  }
  const int idx = s->edit->selected_rule;
  const StudioRule *r = &s->studio_rules[idx];
  const StudioTheme *th = studio_theme_current();

  StudioRuleDiag diag = {0};
  const bool valid = studio_rule_validate(s, &s->app.scene, r, &diag);
  if (!valid)
    s->non_color_error_drawn = true;

  static const char *const kTrigs[4] = {"Input", "Collide", "Timer", "Var"};
  static const char *const kActs[9] = {"Move",    "Audio",   "Scene",
                                       "+Score",  "Collect", "SetVar",
                                       "IfScene", "FSM",     "Script"};
  const char *trig_s = (r->trigger >= 0 && r->trigger <= SR_TRIG_VAR_CHANGED)
                           ? kTrigs[r->trigger]
                           : "Invalid";
  const char *act_s = (r->effect >= 0 && r->effect <= SR_ACT_CALL_SCRIPT)
                          ? kActs[r->effect]
                          : "Invalid";

  /* Pre-compute layout height with a dry pass so the framed strip fits cleanly.
   */
  const float bar_x = rx + 8.0f;
  const float bar_w = fmaxf(120.0f, rw - 16.0f);
  const float inner_pad = 4.0f;
  RuleFlowRow flow = {.left = bar_x + 8.0f,
                      .right = bar_x + bar_w - 6.0f,
                      .x = bar_x + 8.0f,
                      .y = ry + inner_pad,
                      .row_h = 20.0f,
                      .gap_x = 4.0f,
                      .gap_y = 3.0f};

  char hdr_lbl[24], ev_lbl[24], act_lbl[24];
  SDL_snprintf(hdr_lbl, sizeof(hdr_lbl), "#%d", idx + 1);
  SDL_snprintf(ev_lbl, sizeof(ev_lbl), "Ev:%s", trig_s);
  SDL_snprintf(act_lbl, sizeof(act_lbl), "Act:%s", act_s);

  const float ev_w =
      fmaxf(62.0f, ceilf(studio_ui_text_width(s, 1, ev_lbl)) + 14.0f);
  const char *cond_mode_lbl =
      r->condition.kind == MT_RULE_COND_VAR ? "If:Var" : "If:Always";
  const float cm_w =
      fmaxf(56.0f, ceilf(studio_ui_text_width(s, 1, cond_mode_lbl)) + 14.0f);
  const float act_w =
      fmaxf(66.0f, ceilf(studio_ui_text_width(s, 1, act_lbl)) + 14.0f);

  char cv_lbl[36] = "", op_lbl[12] = "", val_lbl[28] = "";
  float cv_w = 0.0f, op_w = 0.0f, val_w = 0.0f;
  if (r->condition.kind == MT_RULE_COND_VAR) {
    SDL_snprintf(cv_lbl, sizeof(cv_lbl), "%.14s",
                 r->condition.var_name[0] ? r->condition.var_name : "(var)");
    SDL_snprintf(op_lbl, sizeof(op_lbl), "%s", cond_op_symbol(r->condition.op));
    format_cond_val(&r->condition, val_lbl, sizeof(val_lbl));
    cv_w = fmaxf(52.0f, ceilf(studio_ui_text_width(s, 1, cv_lbl)) + 14.0f);
    op_w = fmaxf(28.0f, ceilf(studio_ui_text_width(s, 1, op_lbl)) + 12.0f);
    val_w = fmaxf(38.0f, ceilf(studio_ui_text_width(s, 1, val_lbl)) + 14.0f);
  }

  char param_lbl[36] = "";
  bool has_param = false;
  if (r->effect == SR_ACT_MOVE) {
    SDL_snprintf(param_lbl, sizeof(param_lbl), "Spd:%.0f", (double)r->speed);
    has_param = true;
  } else if (r->effect == SR_ACT_SET_VAR || r->effect == SR_ACT_PLAY_AUDIO ||
             r->effect == SR_ACT_SWITCH_SCENE ||
             r->effect == SR_ACT_FSM_TRIGGER ||
             r->effect == SR_ACT_CALL_SCRIPT) {
    SDL_snprintf(param_lbl, sizeof(param_lbl), "Arg:%.12s",
                 r->payload[0] ? r->payload : "-");
    has_param = true;
  } else if (r->trigger == SR_TRIG_TIMER) {
    SDL_snprintf(param_lbl, sizeof(param_lbl), "%ums",
                 (unsigned)r->interval_ms);
    has_param = true;
  }
  const float param_w =
      has_param
          ? fmaxf(58.0f, ceilf(studio_ui_text_width(s, 1, param_lbl)) + 14.0f)
          : 0.0f;

  /* Dry-run row calculation to size the framing box accurately. */
  RuleFlowRow dry = flow;
  (void)rule_flow_next(&dry, 24.0f); /* #N label */
  (void)rule_flow_next(&dry, ev_w);
  (void)rule_flow_next(&dry, cm_w);
  if (r->condition.kind == MT_RULE_COND_VAR) {
    (void)rule_flow_next(&dry, cv_w);
    (void)rule_flow_next(&dry, op_w);
    (void)rule_flow_next(&dry, val_w);
  }
  (void)rule_flow_next(&dry, act_w);
  if (has_param)
    (void)rule_flow_next(&dry, param_w);
  if (!valid && diag.repairable)
    (void)rule_flow_next(&dry, 40.0f);
  (void)rule_flow_next(&dry, 44.0f); /* Done */
  float bar_h = (dry.y + dry.row_h + inner_pad) - ry;
  if (!valid)
    bar_h += 16.0f;

  const MtRect bar_r = studio_ui_area(bar_x, ry, bar_w, bar_h);
  studio_ui_rounded_framed(s, bar_r, th->radius_control,
                           valid ? th->surface : th->stop_tint,
                           valid ? th->focus : th->stop);
  studio_ui_left_accent_bar(s, bar_r, valid ? th->focus : th->stop);

  const MtRect num_r = rule_flow_next(&flow, 24.0f);
  studio_ui_label_ui(s, num_r.x + 2.0f, num_r.y + num_r.height * 0.5f, 1,
                     valid ? th->focus : th->stop, hdr_lbl, num_r.width - 2.0f);
  studio_ui_ui_button(s, rule_flow_next(&flow, ev_w), RULE_EDIT_TRIGGER, idx,
                      -1, ev_lbl, false, false, BTN_DEFAULT);
  studio_ui_ui_button(s, rule_flow_next(&flow, cm_w), RULE_EDIT_COND_MODE, idx,
                      -1, cond_mode_lbl, r->condition.kind == MT_RULE_COND_VAR,
                      false, BTN_DEFAULT);
  if (r->condition.kind == MT_RULE_COND_VAR) {
    studio_ui_ui_button(s, rule_flow_next(&flow, cv_w), RULE_EDIT_COND_VAR, idx,
                        -1, cv_lbl, false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, rule_flow_next(&flow, op_w), RULE_EDIT_COND_OP, idx,
                        -1, op_lbl, false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, rule_flow_next(&flow, val_w), RULE_EDIT_COND_VAL,
                        idx, -1, val_lbl, false, false, BTN_DEFAULT);
  }
  studio_ui_ui_button(s, rule_flow_next(&flow, act_w), RULE_EDIT_EFFECT, idx,
                      -1, act_lbl, false, false, BTN_DEFAULT);
  if (has_param)
    studio_ui_ui_button(s, rule_flow_next(&flow, param_w), RULE_EDIT_PAYLOAD,
                        idx, -1, param_lbl, false, false, BTN_DEFAULT);
  if (!valid && diag.repairable)
    studio_ui_ui_button(s, rule_flow_next(&flow, 40.0f), RULE_FIX_TARGET, idx,
                        -1, "Fix", false, false, BTN_PLAY);
  studio_ui_ui_button(s, rule_flow_next(&flow, 44.0f), RULE_EDITOR_CLOSE, 0, -1,
                      "Done", false, false, BTN_DEFAULT);

  if (!valid) {
    const float err_y = flow.y + flow.row_h + 8.0f;
    studio_ui_label(s, bar_x + 10.0f, err_y, 1, th->stop, diag.summary,
                    fmaxf(40.0f, bar_w - 20.0f));
  }

  s->edit->rule_editor_drawn = true;
  if (out_bottom_y)
    *out_bottom_y = ry + bar_h + 4.0f;
}

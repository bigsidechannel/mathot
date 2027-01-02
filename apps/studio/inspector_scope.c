#include "inspector_scope.h"
#include <stddef.h>

static bool scene_has_node(const MtEditorScene *scene, uint64_t id) {
  if (!scene || id == 0U)
    return false;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return true;
  return false;
}

static const char *scene_node_name(const MtEditorScene *scene, uint64_t id) {
  if (!scene || id == 0U)
    return "Scene";
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return scene->nodes[i].name;
  return "Missing";
}

bool studio_inspector_rule_matches_node(const StudioRule *rule,
                                        uint64_t node_id) {
  if (!rule || node_id == 0U)
    return false;
  if (rule->source_id == node_id)
    return true;
  if (rule->trigger == SR_TRIG_COLLIDE && rule->target_id == node_id)
    return true;
  return false;
}

bool studio_inspector_rule_is_scene_wide(const StudioRule *rule) {
  if (!rule)
    return false;
  if (rule->source_id != 0U)
    return false;
  if (rule->trigger == SR_TRIG_COLLIDE && rule->target_id != 0U)
    return false;
  return true;
}

static bool entry_matches_node(const MtRuleEntry *entry, uint64_t node_id) {
  if (!entry || node_id == 0U)
    return false;
  if (entry->source_id == node_id)
    return true;
  if (entry->trigger == MT_RULE_TRIG_COLLIDE && entry->target_id == node_id)
    return true;
  return false;
}

static bool entry_is_scene_wide(const MtRuleEntry *entry) {
  if (!entry)
    return false;
  if (entry->source_id != 0U)
    return false;
  if (entry->trigger == MT_RULE_TRIG_COLLIDE && entry->target_id != 0U)
    return false;
  return true;
}

static int count_valid_multi_sel(const Studio *s, const MtEditorScene *scene,
                                 uint64_t primary_id) {
  int count = 1; /* primary_id is already verified in scene. */
  if (!s->multi_sel || s->multi_sel_count <= 0)
    return count;
  for (int i = 0; i < s->multi_sel_count; ++i) {
    const uint64_t id = s->multi_sel[i];
    if (id == 0U || id == primary_id || !scene_has_node(scene, id))
      continue;
    bool dup = false;
    for (int j = 0; j < i; ++j) {
      if (s->multi_sel[j] == id) {
        dup = true;
        break;
      }
    }
    if (!dup)
      ++count;
  }
  return count;
}

bool studio_inspector_resolve_scope(const Studio *s, const MtEditorScene *scene,
                                    StudioInspectorScopeSummary *out) {
  if (!s || !scene || !out)
    return false;

  StudioInspectorScopeSummary res = {0};
  res.scene_node_count = scene->count;
  res.asset_count =
      s->has_project ? SDL_max(0, s->count - s->builtin_count) : s->count;
  res.var_count = s->var_store.count;
  res.collider_count = SDL_max(0, s->physics_bank.count);
  res.timeline_count = SDL_max(0, s->timeline_bank.count);

  if (s->app.selected < scene->count) {
    res.primary_node_id = scene->nodes[s->app.selected].id;
    res.selected_count = count_valid_multi_sel(s, scene, res.primary_node_id);
    res.mode = res.selected_count >= 2 ? STUDIO_INSPECTOR_SCOPE_MULTI
                                       : STUDIO_INSPECTOR_SCOPE_SINGLE;
  } else {
    res.mode = STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE;
    res.selected_count = 0;
    res.primary_node_id = 0U;
  }

  const int rule_count = SDL_clamp(s->studio_rule_count, 0, STUDIO_RULES_MAX);
  const int legacy_count =
      (int)SDL_min(s->app.rule_count, (size_t)MT_EDITOR_MAX_RULES);
  res.rules.total_project_rules = rule_count + legacy_count;

  for (int i = 0; i < rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    const bool scene_wide = studio_inspector_rule_is_scene_wide(r);
    if (scene_wide)
      ++res.rules.scene_wide_count;
    const bool match =
        res.mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE
            ? scene_wide
            : studio_inspector_rule_matches_node(r, res.primary_node_id);
    if (match && res.rules.count < STUDIO_RULES_MAX)
      res.rules.indices[res.rules.count++] = i;
  }

  for (int i = 0; i < legacy_count; ++i) {
    const MtRuleEntry *e = &s->app.rule_entries[i];
    const bool scene_wide = entry_is_scene_wide(e);
    if (scene_wide)
      ++res.rules.scene_wide_count;
    if (res.mode != STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE &&
        entry_matches_node(e, res.primary_node_id))
      ++res.rules.legacy_bound_count;
  }

  res.rules.bound_rule_count =
      res.mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE
          ? res.rules.scene_wide_count
          : (res.rules.count + res.rules.legacy_bound_count);

  *out = res;
  return true;
}

void studio_inspector_format_rule_summary(const StudioRule *rule,
                                          const MtEditorScene *scene,
                                          uint64_t selected_id, char *out,
                                          size_t cap) {
  if (!out || cap == 0U)
    return;
  if (!rule) {
    out[0] = '\0';
    return;
  }

  static const char *const kActs[9] = {"Move",      "Audio",   "Scene",
                                       "+10 Score", "Collect", "Set Var",
                                       "If Scene",  "FSM",     "Script"};
  const bool valid_trig =
      rule->trigger >= SR_TRIG_INPUT && rule->trigger <= SR_TRIG_VAR_CHANGED;
  const bool valid_act =
      rule->effect >= SR_ACT_MOVE && rule->effect <= SR_ACT_CALL_SCRIPT;
  const char *act = valid_act ? kActs[rule->effect] : "Invalid";

  const bool bad_src =
      (rule->trigger == SR_TRIG_INPUT || rule->trigger == SR_TRIG_COLLIDE) &&
      !scene_has_node(scene, rule->source_id);
  const bool bad_dst = rule->trigger == SR_TRIG_COLLIDE &&
                       !scene_has_node(scene, rule->target_id);
  const bool bad_cond = !mt_rules_condition_valid(&rule->condition) ||
                        (rule->trigger == SR_TRIG_VAR_CHANGED &&
                         rule->condition.kind != MT_RULE_COND_VAR);
  const char *prefix =
      (!valid_trig || !valid_act || bad_src || bad_dst || bad_cond) ? "[!] "
                                                                    : "";

  if (rule->trigger == SR_TRIG_INPUT) {
    SDL_snprintf(out, cap, "%sInput -> %s", prefix, act);
  } else if (rule->trigger == SR_TRIG_COLLIDE) {
    const uint64_t peer = (selected_id != 0U && rule->source_id == selected_id)
                              ? rule->target_id
                              : rule->source_id;
    SDL_snprintf(out, cap, "%sHit %s -> %s", prefix,
                 scene_node_name(scene, peer), act);
  } else if (rule->trigger == SR_TRIG_TIMER) {
    SDL_snprintf(out, cap, "%sTimer %ums -> %s", prefix,
                 (unsigned)rule->interval_ms, act);
  } else if (rule->trigger == SR_TRIG_VAR_CHANGED) {
    SDL_snprintf(out, cap, "%sVar -> %s", prefix, act);
  } else {
    SDL_snprintf(out, cap, "%sInvalid rule", prefix);
  }
}

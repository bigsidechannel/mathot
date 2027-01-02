#ifndef MATHOT_STUDIO_INSPECTOR_SCOPE_H
#define MATHOT_STUDIO_INSPECTOR_SCOPE_H

#include "studio.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Active Inspector target scope derived from scene selection. */
typedef enum {
  /** No scene object is selected; Inspector shows Project / Scene scope. */
  STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE = 0,
  /** Exactly one scene object is selected. */
  STUDIO_INSPECTOR_SCOPE_SINGLE = 1,
  /** Multiple scene objects are selected; primary node drives component view.
   */
  STUDIO_INSPECTOR_SCOPE_MULTI = 2
} StudioInspectorScopeMode;

/** @brief Maximum bound rule summary rows rendered inline in Inspector. */
enum { STUDIO_INSPECTOR_RULE_ROWS_MAX = 4 };

/** @brief Filtered rules summary for the active Inspector scope. */
typedef struct {
  int indices[STUDIO_RULES_MAX]; /**< Matching indices in Studio.studio_rules.
                                  */
  int count;                     /**< Count of matching StudioRule entries. */
  int legacy_bound_count;  /**< Matching entries in MtEditorApp.rule_entries. */
  int bound_rule_count;    /**< Total rules bound to the active scope. */
  int scene_wide_count;    /**< Rules not attached to any specific node ID. */
  int total_project_rules; /**< Total rules across the entire project/scene. */
} StudioInspectorRuleFilter;

/** @brief Resolved Inspector scope, counts, and filtered rule indices. */
typedef struct {
  StudioInspectorScopeMode mode; /**< Active scope mode. */
  int selected_count;            /**< Number of valid selected scene objects. */
  uint64_t primary_node_id;      /**< Primary selected node ID, or 0 if none. */
  size_t scene_node_count;       /**< Total objects in the active scene. */
  int asset_count;               /**< Loaded project or workspace asset count.
                                  */
  size_t var_count;              /**< Active MtVarStore variable count. */
  int collider_count;            /**< Active physics colliders in scene. */
  int timeline_count;            /**< Active keyframe timelines in scene. */
  StudioInspectorRuleFilter rules; /**< Scoped rule filtering result. */
} StudioInspectorScopeSummary;

/**
 * @brief Returns true when a StudioRule is attached to the given node ID.
 *
 * A rule matches a node when `source_id == node_id` or (for collision rules)
 * `target_id == node_id`. Scene-wide rules (`node_id == 0`) never match a node.
 *
 * @param rule Rule record to inspect.
 * @param node_id Non-zero scene node identifier.
 * @return True if the rule belongs to the node.
 */
[[nodiscard]] bool studio_inspector_rule_matches_node(const StudioRule *rule,
                                                      uint64_t node_id);

/**
 * @brief Returns true when a StudioRule is scene-wide (no bound node IDs).
 *
 * @param rule Rule record to inspect.
 * @return True if the rule has no source or collision target node ID.
 */
[[nodiscard]] bool studio_inspector_rule_is_scene_wide(const StudioRule *rule);

/**
 * @brief Resolves the current Inspector scope and object-scoped rules.
 *
 * Allocation-free and safe with empty scenes, cleared selections, stale
 * multi-selection IDs, and invalid arguments. Leaves `*out` untouched on
 * failure.
 *
 * @param s Active Studio state.
 * @param scene Active scene (edit or runtime preview).
 * @param out Output scope summary.
 * @return True on success, false if any pointer argument is NULL.
 */
[[nodiscard]] bool
studio_inspector_resolve_scope(const Studio *s, const MtEditorScene *scene,
                               StudioInspectorScopeSummary *out);

/**
 * @brief Formats a concise human-readable summary of a rule for Inspector rows.
 *
 * @param rule Rule record to describe.
 * @param scene Active scene used to resolve node names.
 * @param selected_id Currently selected node ID (0 for scene scope).
 * @param out Destination text buffer.
 * @param cap Destination capacity in bytes.
 */
void studio_inspector_format_rule_summary(const StudioRule *rule,
                                          const MtEditorScene *scene,
                                          uint64_t selected_id, char *out,
                                          size_t cap);

#endif

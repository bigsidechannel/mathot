#ifndef MATHOT_STUDIO_RULE_AUTHORING_H
#define MATHOT_STUDIO_RULE_AUTHORING_H

#include "studio.h"
#include <stdbool.h>

/** @brief Diagnostic classification for a visual rule in Studio. */
typedef enum {
  STUDIO_RULE_DIAG_OK = 0,             /**< Rule is valid and resolved. */
  STUDIO_RULE_DIAG_INVALID_TYPE = 1,   /**< Trigger or effect out of range. */
  STUDIO_RULE_DIAG_MISSING_SOURCE = 2, /**< Source node missing in scene. */
  STUDIO_RULE_DIAG_MISSING_TARGET = 3, /**< Collide target missing/self. */
  STUDIO_RULE_DIAG_INVALID_COND = 4,   /**< Malformed condition structure. */
  STUDIO_RULE_DIAG_MISSING_VAR = 5,    /**< Referenced variable not found. */
  STUDIO_RULE_DIAG_VAR_TYPE_MISMATCH = 6, /**< Condition type != var type. */
  STUDIO_RULE_DIAG_MISSING_AUDIO = 7,     /**< Audio asset missing or broken. */
  STUDIO_RULE_DIAG_MISSING_SCENE = 8,     /**< Target scene missing. */
  STUDIO_RULE_DIAG_ZERO_TIMER = 9,        /**< Timer interval is 0 ms. */
  STUDIO_RULE_DIAG_BAD_SCRIPT = 10        /**< Invalid script call payload. */
} StudioRuleDiagKind;

/** @brief Validation result for one visual StudioRule. */
typedef struct {
  StudioRuleDiagKind kind; /**< Primary error kind (OK if valid). */
  bool ok;                 /**< True when no error was detected. */
  bool repairable;         /**< True when one-click repair can fix it. */
  char summary[128];       /**< Non-color textual badge ("[!] ...") or "". */
} StudioRuleDiag;

/**
 * @brief Validates a StudioRule against the active scene, assets, and vars.
 *
 * Allocation-free and safe with malformed rules or empty scenes. Never mutates
 * the rule or Studio state. Leaves `*out` untouched when `out == NULL`.
 *
 * @param s Active Studio state.
 * @param scene Active scene (edit or runtime preview).
 * @param rule Rule to validate.
 * @param out Destination diagnostic struct.
 * @return True if the rule is completely valid, false on any error.
 */
[[nodiscard]] bool studio_rule_validate(const Studio *s,
                                        const MtEditorScene *scene,
                                        const StudioRule *rule,
                                        StudioRuleDiag *out);

/**
 * @brief Single unified Add Rule flow shared by Inspector and Rules tab.
 *
 * Appends a canonical v3 rule bound to the active selection (or first scene
 * object), records Undo/Redo history, selects the new rule, opens the inline
 * Event/Condition/Action editor, and optionally reveals the Rules tab.
 *
 * @param s Active Studio state.
 * @param open_drawer True to switch the bottom drawer to the Rules tab.
 * @return True if a rule was added, false if playing or limit reached.
 */
[[nodiscard]] bool studio_rule_authoring_add(Studio *s, bool open_drawer);

/**
 * @brief Selects a rule for direct Event/Condition/Action editing.
 *
 * @param s Active Studio state.
 * @param index Rule index in `s->studio_rules`.
 * @param open_drawer True to open the Rules tab if hidden or on another tab.
 * @return True if the index was valid and selected.
 */
[[nodiscard]] bool studio_rule_authoring_select(Studio *s, int index,
                                                bool open_drawer);

/**
 * @brief Cycles the event trigger of a rule (Input/Collide/Timer/Var).
 *
 * Keeps dependent fields valid and pushes Undo/Redo history.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_cycle_trigger(Studio *s, int index);

/**
 * @brief Toggles the rule condition between Always and Variable comparison.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_toggle_cond_mode(Studio *s, int index);

/**
 * @brief Cycles the condition variable across entries in `s->var_store`.
 *
 * Pins stable `var_id`, `var_name`, and `value_type` cleanly.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_cycle_cond_var(Studio *s, int index);

/**
 * @brief Cycles the condition comparison operator (`==`, `!=`, `<`, etc.).
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_cycle_cond_op(Studio *s, int index);

/**
 * @brief Steps or toggles the condition literal operand value.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_step_cond_value(Studio *s, int index);

/**
 * @brief Cycles the rule action/effect (Move/Audio/Scene/Score/Collect/etc.).
 *
 * Sanitizes payload to a valid canonical default for the new effect and pushes
 * Undo/Redo history.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_cycle_effect(Studio *s, int index);

/**
 * @brief Cycles the effect-specific payload or parameter for a rule.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if modified.
 */
[[nodiscard]] bool studio_rule_cycle_payload(Studio *s, int index);

/**
 * @brief Repairs a rule's broken source, target, variable, audio, or timer.
 *
 * Records Undo/Redo history on repair so fixes are single-step reversible.
 *
 * @param s Active Studio state.
 * @param index Rule index.
 * @return True if a repair was applied.
 */
[[nodiscard]] bool studio_rule_fix_target(Studio *s, int index);

/**
 * @brief Renders the compact inline Event/Condition/Action editor bar.
 *
 * @param s Active Studio state.
 * @param rx Left X of the Rules drawer area.
 * @param ry Top Y for the editor bar.
 * @param rw Available width of the Rules drawer area.
 * @param out_bottom_y Receives the Y coordinate below the editor bar.
 */
void studio_rule_draw_editor_bar(Studio *s, float rx, float ry, float rw,
                                 float *out_bottom_y);

#endif

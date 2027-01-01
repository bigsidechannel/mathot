#ifndef MATHOT_EDITOR_RULES_H
#define MATHOT_EDITOR_RULES_H

#include <mathot/editor_events.h>
#include <mathot/editor_logic.h>
#include <mathot/editor_scene.h>
#include <mathot/editor_vars.h>
#include <mathot/log.h>
#include <mathot/script_vm.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_rules.h
 * @brief Headless C23 unified Event + Condition + Action rule model and bridge
 * between mathot-rules-v1/v2/v3 and Mathot Script 2.0.
 *
 * The module performs zero heap allocation and has no SDL3 or Vulkan
 * dependencies so the same code serves the Studio editor, the player runtime,
 * Inspector/Drawer rule authoring, and headless unit tests.
 */

/** @brief Capacity limits shared by the rule text format and the bridge. */
enum : uint32_t {
  MT_RULES_MAX = 64U,              /**< Maximum rules per document. */
  MT_RULE_SCRIPT_ARGS_MAX = 8U,    /**< Maximum arguments per script call. */
  MT_RULES_PAYLOAD_MAX = 256U,     /**< Maximum rule payload bytes. */
  MT_RULES_SCRIPT_PATH_MAX = 128U, /**< Maximum script path bytes. */
  MT_RULES_COND_STR_MAX = 64U,     /**< Maximum condition string bytes. */
  MT_RULES_COND_TEXT_MAX = 192U,   /**< Maximum serialized condition bytes. */
  MT_RULES_BRIDGE_HOST_COUNT = 16U /**< Canonical rule host binding count. */
};

/** @brief Event trigger kinds understood by the unified visual rule engine. */
typedef enum {
  MT_RULE_TRIG_INPUT = 0,      /**< Per-frame input direction trigger. */
  MT_RULE_TRIG_COLLIDE = 1,    /**< Source/target overlap trigger. */
  MT_RULE_TRIG_TIMER = 2,      /**< Interval timer trigger. */
  MT_RULE_TRIG_VAR_CHANGED = 3 /**< Variable mutation trigger (v3). */
} MtRuleTrigger;

/** @brief Effect/action kinds understood by the unified visual rule engine. */
typedef enum {
  MT_RULE_ACT_MOVE = 0,         /**< Move the source node on input. */
  MT_RULE_ACT_PLAY_AUDIO = 1,   /**< Play an audio asset. */
  MT_RULE_ACT_SWITCH_SCENE = 2, /**< Switch to another scene. */
  MT_RULE_ACT_ADD_SCORE = 3,    /**< Add score points. */
  MT_RULE_ACT_COLLECT = 4,      /**< Remove the target node. */
  MT_RULE_ACT_SET_VAR = 5,      /**< Assign or accumulate a rule variable. */
  MT_RULE_ACT_IF_VAR_SCENE = 6, /**< Legacy conditional scene switch (v1/v2). */
  MT_RULE_ACT_FSM_TRIGGER = 7,  /**< Trigger an FSM event. */
  MT_RULE_ACT_CALL_SCRIPT = 8   /**< Invoke a Script 2.0 function. */
} MtRuleEffect;

/** @brief Condition categories evaluated before a rule action runs (v3). */
typedef enum : uint32_t {
  MT_RULE_COND_NONE = 0U, /**< Unconditional rule (always passes). */
  MT_RULE_COND_VAR = 1U   /**< Compare a typed variable against a literal. */
} MtRuleCondKind;

/** @brief Comparison operators supported by MT_RULE_COND_VAR. */
typedef enum : uint32_t {
  MT_RULE_CMP_EQ = 0U, /**< == */
  MT_RULE_CMP_NE = 1U, /**< != */
  MT_RULE_CMP_LT = 2U, /**< <  */
  MT_RULE_CMP_LE = 3U, /**< <= */
  MT_RULE_CMP_GT = 4U, /**< >  */
  MT_RULE_CMP_GE = 5U  /**< >= */
} MtRuleCompareOp;

/** @brief Unified condition attached to an MtRuleEntry (zero padding/heap). */
typedef struct {
  uint64_t var_id;      /**< Optional stable MtVarStore ID (0 = by name). */
  int64_t int_value;    /**< Operand for MT_VAR_INT64 or MT_VAR_BOOL (0/1). */
  MtRuleCondKind kind;  /**< Condition kind tag. */
  MtRuleCompareOp op;   /**< Comparison operator for MT_RULE_COND_VAR. */
  MtVarType value_type; /**< Variable/literal value type. */
  float float_value;    /**< Finite operand for MT_VAR_FLOAT. */
  char var_name[MT_VAR_NAME_MAX]; /**< Validated variable identifier. */
  char string_value[MT_RULES_COND_STR_MAX]; /**< Operand for MT_VAR_STRING. */
} MtRuleCondition;

/** @brief One unified Event + Condition + Action visual rule entry. */
typedef struct {
  int trigger;               /**< MtRuleTrigger value. */
  int effect;                /**< MtRuleEffect value. */
  uint64_t source_id;        /**< Source node identifier (0 = none). */
  uint64_t target_id;        /**< Target node identifier (0 = none). */
  float speed;               /**< Movement speed for MT_RULE_ACT_MOVE. */
  uint32_t interval_ms;      /**< Timer period for MT_RULE_TRIG_TIMER. */
  MtRuleCondition condition; /**< Unified v3 condition (NONE = always). */
  char payload[MT_RULES_PAYLOAD_MAX]; /**< NUL-terminated effect payload. */
} MtRuleEntry;

/** @brief Canonical rule presets shared by Inspector, Drawer, and EditorApp. */
typedef enum : uint32_t {
  MT_RULE_PRESET_INPUT_MOVE = 0U,      /**< Input direction moves source. */
  MT_RULE_PRESET_COLLIDE_AUDIO = 1U,   /**< Collide plays audio asset. */
  MT_RULE_PRESET_COLLIDE_SCORE = 2U,   /**< Collide adds score points. */
  MT_RULE_PRESET_COLLIDE_COLLECT = 3U, /**< Collide collects target node. */
  MT_RULE_PRESET_TIMER_SCORE = 4U,     /**< Periodic timer adds score points. */
  MT_RULE_PRESET_TIMER_SCENE = 5U,     /**< Periodic timer switches scene. */
  MT_RULE_PRESET_COLLIDE_SET_VAR = 6U, /**< Collide increments rule variable. */
  MT_RULE_PRESET_COLLIDE_IF_SCENE =
      7U,                            /**< Collide + var cond switches scene. */
  MT_RULE_PRESET_COLLIDE_FSM = 8U,   /**< Collide triggers FSM event. */
  MT_RULE_PRESET_COLLIDE_SCRIPT = 9U /**< Collide calls Script 2.0 fn. */
} MtRulePreset;

/** @brief Parameters passed to mt_rules_build_preset. */
typedef struct {
  uint64_t source_id;   /**< Source node ID (required by input/collide). */
  uint64_t target_id;   /**< Target node ID (required by collide). */
  float speed;          /**< Optional movement speed (<= 0 uses 3.0f). */
  uint32_t interval_ms; /**< Optional timer interval (0 uses preset default). */
  const char *payload;  /**< Optional payload override (NULL uses default). */
} MtRulePresetSpec;

/** @brief Argument kinds accepted inside a rule script call payload. */
typedef enum {
  MT_RULE_ARG_INT = 0,       /**< Signed integer literal. */
  MT_RULE_ARG_BOOL = 1,      /**< `true` or `false` literal. */
  MT_RULE_ARG_FIXED = 2,     /**< Micro-fixed decimal literal. */
  MT_RULE_ARG_SOURCE_ID = 3, /**< `$source_id` placeholder. */
  MT_RULE_ARG_TARGET_ID = 4, /**< `$target_id` placeholder. */
  MT_RULE_ARG_SCORE = 5,     /**< `$score` placeholder. */
  MT_RULE_ARG_DX = 6,        /**< `$dx` placeholder. */
  MT_RULE_ARG_DY = 7,        /**< `$dy` placeholder. */
  MT_RULE_ARG_VAR = 8        /**< `$var:<name>` rule variable placeholder. */
} MtRuleScriptArgKind;

/** @brief One parsed script call argument. */
typedef struct {
  MtRuleScriptArgKind kind; /**< Argument kind tag. */
  int64_t value;            /**< Literal value or placeholder filler. */
  char var_name[32];        /**< Rule variable name for MT_RULE_ARG_VAR. */
} MtRuleScriptArg;

/** @brief Parsed `<script_path>#<func_name>(<args>)` rule payload. */
typedef struct {
  char script_path[MT_RULES_SCRIPT_PATH_MAX]; /**< Validated relative path. */
  char func_name[32];                         /**< Validated identifier. */
  MtRuleScriptArg args[MT_RULE_SCRIPT_ARGS_MAX]; /**< Parsed arguments. */
  size_t arg_count; /**< Number of parsed arguments (0..8). */
} MtRuleScriptCall;

/** @brief Bounded text output descriptor used by the formatting helpers. */
typedef struct {
  char *buf;       /**< Destination buffer (may be NULL only when cap is 0). */
  size_t cap;      /**< Destination capacity in bytes including the NUL. */
  size_t *out_len; /**< Optional pointer receiving the written byte count. */
} MtRuleTextOut;

/** @brief Bounded parse output descriptor used by mt_rules_parse_text. */
typedef struct {
  MtRuleEntry *rules;    /**< Destination rule array. */
  size_t cap;            /**< Capacity of rules in entries. */
  size_t *out_count;     /**< Optional pointer receiving the parsed count. */
  uint32_t *out_version; /**< Optional pointer receiving the file version. */
} MtRuleParseOut;

/** @brief Formatting options for mt_rules_format_text. */
typedef struct {
  bool force_v2;         /**< Force at least the mathot-rules-v2 header. */
  bool force_v3;         /**< Force the mathot-rules-v3 header. */
  uint32_t *out_version; /**< Optional pointer receiving the chosen version. */
} MtRuleFormatOpts;

/**
 * @brief Computes the FNV-1a 64-bit digest of a byte range.
 * @param data Byte range to hash (may be NULL only when len is 0).
 * @param len Number of bytes in data.
 * @return FNV-1a 64-bit digest.
 */
uint64_t mt_rules_checksum(const char *data, size_t len);

/**
 * @brief Validates a relative script path accepted inside a rule payload.
 *
 * Rejects empty paths, absolute paths, backslashes, drive colons, control
 * characters, `|`, empty path segments, `..` segments, and paths that do not
 * end with `.mt2` or `.mtscript` after a non-empty stem.
 *
 * @param path NUL-terminated candidate path.
 * @return true when the path is a safe relative script path.
 */
bool mt_rules_validate_script_path(const char *path);

/**
 * @brief Validates an MtRuleCondition value, operator, and identifier.
 * @param cond Condition descriptor to validate.
 * @return true when cond is well-formed.
 */
bool mt_rules_condition_valid(const MtRuleCondition *cond);

/**
 * @brief Parses a serialized v3 condition (`always` or
 * `var:<name>[#<id>]:<type><op><literal>`).
 *
 * Leaves *out untouched on any error.
 *
 * @param text NUL-terminated condition string.
 * @param out Destination condition descriptor.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_parse_condition(const char *text,
                                                MtRuleCondition *out);

/**
 * @brief Formats a validated MtRuleCondition into canonical v3 text.
 * @param cond Validated condition descriptor.
 * @param out Bounded text output descriptor.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_rules_format_condition(const MtRuleCondition *cond,
                                                 MtRuleTextOut out);

/**
 * @brief Validates a complete unified MtRuleEntry (trigger, condition, effect,
 * and payload).
 * @param rule Rule entry to validate.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_validate_entry(const MtRuleEntry *rule);

/**
 * @brief Upgrades a rule array in memory to canonical v3 form without writing
 * any files (converting legacy MT_RULE_ACT_IF_VAR_SCENE entries into
 * MT_RULE_COND_VAR + MT_RULE_ACT_SWITCH_SCENE).
 *
 * Leaves out.rules untouched on any error.
 *
 * @param rules Input rule array.
 * @param count Number of input rules (0..MT_RULES_MAX).
 * @param out Destination array descriptor (out_version receives 3 on success).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_upgrade_v3(const MtRuleEntry *rules,
                                           size_t count, MtRuleParseOut out);

/**
 * @brief Builds a validated canonical MtRuleEntry from a shared UI preset.
 *
 * Leaves *out untouched on any error.
 *
 * @param preset Preset kind shared by Inspector, Drawer, and EditorApp.
 * @param spec Node IDs and optional parameter overrides.
 * @param out Destination rule entry.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_build_preset(MtRulePreset preset,
                                             MtRulePresetSpec spec,
                                             MtRuleEntry *out);

/**
 * @brief Projects a compatible unified MtRuleEntry into a legacy
 * MtBehaviorRule.
 *
 * Leaves *out untouched on any error.
 *
 * @param entry Validated unified rule entry.
 * @param out Destination behavior rule.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_to_behavior(const MtRuleEntry *entry,
                                            MtBehaviorRule *out);

/**
 * @brief Converts a validated MtBehaviorRule into the unified MtRuleEntry
 * model.
 *
 * Leaves *out untouched on any error.
 *
 * @param beh Source behavior rule.
 * @param out Destination unified rule entry.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_from_behavior(const MtBehaviorRule *beh,
                                              MtRuleEntry *out);

/**
 * @brief Maps a rule trigger enumerator to its canonical MtEventSource.
 * @param trigger MtRuleTrigger value.
 * @param out_source Optional destination event source (untouched on error).
 * @return true when trigger is valid.
 */
bool mt_rules_trigger_event_source(int trigger, MtEventSource *out_source);

/**
 * @brief Evaluates a validated MtRuleCondition against an MtVarStore.
 *
 * Resolves by stable var_id when non-zero, otherwise searches NODE(owner),
 * SCENE, then PROJECT scopes by var_name. Leaves *out_matched untouched on
 * invalid condition, missing variable, or type mismatch.
 *
 * @param cond Condition to evaluate.
 * @param vars Initialized variable store (may be NULL only for COND_NONE).
 * @param owner_node_id Optional node owner ID for NODE-scoped variable lookup.
 * @param out_matched Destination boolean result.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_eval_condition(const MtRuleCondition *cond,
                                               const MtVarStore *vars,
                                               uint64_t owner_node_id,
                                               bool *out_matched);

/**
 * @brief Checks whether a dispatched MtEventRecord matches a validated rule's
 * event trigger and target binding.
 *
 * Leaves *out_matched untouched on any error.
 *
 * @param rule Validated unified rule entry.
 * @param event Dispatched event record from MtEventQueue.
 * @param out_matched Destination boolean result.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_rules_match_event(const MtRuleEntry *rule,
                                            const MtEventRecord *event,
                                            bool *out_matched);

/**
 * @brief Parses a `<script_path>#<func_name>(<args>)` rule payload.
 * @param payload NUL-terminated rule payload text.
 * @param out Destination call descriptor, zeroed on any error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_rules_parse_script_call(const char *payload, MtRuleScriptCall *out);

/**
 * @brief Formats a script call descriptor into canonical payload text.
 * @param call Validated call descriptor.
 * @param out Bounded text output descriptor.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_rules_format_script_call(const MtRuleScriptCall *call,
                                     MtRuleTextOut out);

/**
 * @brief Parses a mathot-rules-v1, mathot-rules-v2, or mathot-rules-v3
 * document into unified MtRuleEntry records in memory without writing files.
 *
 * The caller rule array is left untouched unless the whole document parses.
 *
 * @param text Document bytes (NUL bytes are rejected).
 * @param len Number of bytes in text.
 * @param out Bounded parse output descriptor.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_rules_parse_text(const char *text, size_t len, MtRuleParseOut out);

/**
 * @brief Formats rules into a checksummed mathot-rules-v1/v2/v3 document.
 * @param rules Rule array to serialize.
 * @param count Number of rules (0..MT_RULES_MAX).
 * @param opts Formatting options selecting the document version.
 * @param out Bounded text output descriptor.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_rules_format_text(const MtRuleEntry *rules, size_t count,
                              MtRuleFormatOpts opts, MtRuleTextOut out);

/**
 * @brief Fills the canonical rule host binding table used by Script 2.0.
 *
 * Every returned binding has a NULL callback: callers bind their own runtime
 * callbacks. The function always reports MT_RULES_BRIDGE_HOST_COUNT.
 *
 * @param out_hosts Destination binding array (may be NULL).
 * @param cap Capacity of out_hosts in entries.
 * @return Total number of canonical bindings (MT_RULES_BRIDGE_HOST_COUNT).
 */
size_t mt_rules_bridge_host_specs(MtVm2HostBinding *out_hosts, size_t cap);

/**
 * @brief Transpiles visual rules (v1/v2/v3) into compilable Mathot Script 2.0
 * source.
 *
 * The generated program defines `fn rules_step(dx: int, dy: int, dt_ms: int)
 * -> int` and only calls the canonical host bindings reported by
 * mt_rules_bridge_host_specs.
 *
 * @param rules Rule array to transpile.
 * @param count Number of rules (0..MT_RULES_MAX).
 * @param scene Optional scene used for node names in comments.
 * @param out Bounded text output descriptor.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_rules_export_script2(const MtRuleEntry *rules, size_t count,
                                 const MtEditorScene *scene, MtRuleTextOut out);

#endif

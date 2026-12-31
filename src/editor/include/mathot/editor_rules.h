#ifndef MATHOT_EDITOR_RULES_H
#define MATHOT_EDITOR_RULES_H

#include <mathot/editor_scene.h>
#include <mathot/log.h>
#include <mathot/script_vm.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_rules.h
 * @brief Headless C23 bridge between the visual rule format
 * (mathot-rules-v1/v2) and Mathot Script 2.0.
 *
 * The bridge is allocation-free and free of SDL3/Vulkan dependencies so the
 * same code serves the Studio editor, the player runtime, and unit tests.
 */

/** @brief Capacity limits shared by the rule text format and the bridge. */
enum : uint32_t {
  MT_RULES_MAX = 64U,              /**< Maximum rules per document. */
  MT_RULE_SCRIPT_ARGS_MAX = 8U,    /**< Maximum arguments per script call. */
  MT_RULES_PAYLOAD_MAX = 256U,     /**< Maximum rule payload bytes. */
  MT_RULES_SCRIPT_PATH_MAX = 128U, /**< Maximum script path bytes. */
  MT_RULES_BRIDGE_HOST_COUNT = 16U /**< Canonical rule host binding count. */
};

/** @brief Trigger kinds understood by the visual rule engine. */
typedef enum {
  MT_RULE_TRIG_INPUT = 0,   /**< Per-frame input direction trigger. */
  MT_RULE_TRIG_COLLIDE = 1, /**< Source/target overlap trigger. */
  MT_RULE_TRIG_TIMER = 2    /**< Interval timer trigger. */
} MtRuleTrigger;

/** @brief Effect kinds understood by the visual rule engine. */
typedef enum {
  MT_RULE_ACT_MOVE = 0,         /**< Move the source node on input. */
  MT_RULE_ACT_PLAY_AUDIO = 1,   /**< Play an audio asset. */
  MT_RULE_ACT_SWITCH_SCENE = 2, /**< Switch to another scene. */
  MT_RULE_ACT_ADD_SCORE = 3,    /**< Add score points. */
  MT_RULE_ACT_COLLECT = 4,      /**< Remove the target node. */
  MT_RULE_ACT_SET_VAR = 5,      /**< Assign or accumulate a rule variable. */
  MT_RULE_ACT_IF_VAR_SCENE = 6, /**< Conditional scene switch on a variable. */
  MT_RULE_ACT_FSM_TRIGGER = 7,  /**< Trigger an FSM event. */
  MT_RULE_ACT_CALL_SCRIPT = 8   /**< Invoke a Script 2.0 function. */
} MtRuleEffect;

/** @brief One serialized visual rule entry. */
typedef struct {
  int trigger;          /**< MtRuleTrigger value. */
  int effect;           /**< MtRuleEffect value. */
  uint64_t source_id;   /**< Source node identifier (0 = none). */
  uint64_t target_id;   /**< Target node identifier (0 = none). */
  float speed;          /**< Movement speed for MT_RULE_ACT_MOVE. */
  uint32_t interval_ms; /**< Timer period for MT_RULE_TRIG_TIMER. */
  char payload[MT_RULES_PAYLOAD_MAX]; /**< NUL-terminated effect payload. */
} MtRuleEntry;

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
  bool force_v2;         /**< Force the mathot-rules-v2 header. */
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
 * @brief Parses a mathot-rules-v1 or mathot-rules-v2 document.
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
 * @brief Formats rules into a checksummed mathot-rules-v1/v2 document.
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
 * @brief Transpiles visual rules into compilable Mathot Script 2.0 source.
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

#ifndef MATHOT_EDITOR_VARS_H
#define MATHOT_EDITOR_VARS_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_vars.h
 * @brief Allocation-free, typed, scoped variable store with stable IDs.
 *
 * The store performs zero heap allocation and has no SDL3 or Vulkan
 * dependencies so the same core serves Studio, the player runtime, rules,
 * scripts, and headless unit tests.
 */

/** @brief Fixed capacity limits for the variable store. */
enum : uint32_t {
  MT_VAR_STORE_MAX = 64U,  /**< Maximum live variables per store. */
  MT_VAR_NAME_MAX = 64U,   /**< Maximum variable name bytes including NUL. */
  MT_VAR_STRING_MAX = 128U /**< Maximum string value bytes including NUL. */
};

/** @brief Supported variable value types. */
typedef enum : uint32_t {
  MT_VAR_BOOL = 0U,  /**< Boolean value. */
  MT_VAR_INT64 = 1U, /**< Signed 64-bit integer value. */
  MT_VAR_FLOAT = 2U, /**< Finite 32-bit IEEE-754 float value. */
  MT_VAR_STRING = 3U /**< Fixed-buffer NUL-terminated string value. */
} MtVarType;

/** @brief Variable lifetime and ownership scope. */
typedef enum : uint32_t {
  MT_VAR_SCOPE_PROJECT = 0U, /**< Project-wide scope (owner_node_id == 0). */
  MT_VAR_SCOPE_SCENE = 1U,   /**< Scene-local scope (owner_node_id == 0). */
  MT_VAR_SCOPE_NODE = 2U     /**< Node-owned scope (owner_node_id != 0). */
} MtVarScope;

/** @brief Reset policy passed to mt_var_reset_scope. */
typedef enum : uint32_t {
  MT_VAR_RESET_NON_PERSISTENT = 0U, /**< Reset non-persistent entries only. */
  MT_VAR_RESET_ALL = 1U /**< Reset all entries including persistent ones. */
} MtVarResetMode;

/** @brief Scope and owner tuple used for uniqueness, lookup, and reset. */
typedef struct {
  MtVarScope scope;       /**< Variable scope. */
  uint64_t owner_node_id; /**< 0 for PROJECT/SCENE, non-zero for NODE. */
} MtVarScopeKey;

/** @brief Tagged, canonicalized variable value (zero heap allocation). */
typedef struct {
  int64_t as_int64;                  /**< Payload for MT_VAR_INT64. */
  MtVarType type;                    /**< Active value type tag. */
  float as_float;                    /**< Payload for MT_VAR_FLOAT. */
  char as_string[MT_VAR_STRING_MAX]; /**< Payload for MT_VAR_STRING. */
  bool as_bool;                      /**< Payload for MT_VAR_BOOL. */
} MtVarValue;

/** @brief Pair of values compared by mt_var_value_equal. */
typedef struct {
  const MtVarValue *lhs; /**< First value. */
  const MtVarValue *rhs; /**< Second value. */
} MtVarValuePair;

/** @brief Declaration passed to mt_var_define. */
typedef struct {
  uint64_t owner_node_id;   /**< 0 for PROJECT/SCENE, non-zero for NODE. */
  const char *name;         /**< Validated identifier unique in scope key. */
  MtVarValue initial_value; /**< Declared initial value. */
  MtVarScope scope;         /**< Variable scope. */
  MtVarType type;           /**< Fixed value type (must match initial_value). */
  bool persistent;          /**< Whether the variable persists across saves. */
} MtVarSpec;

/** @brief One variable record owned inside MtVarStore. */
typedef struct {
  uint64_t id;                /**< Stable monotonic identifier (>= 1). */
  uint64_t owner_node_id;     /**< 0 for PROJECT/SCENE, non-zero for NODE. */
  uint64_t change_counter;    /**< Increments only on actual value change. */
  MtVarValue initial_value;   /**< Declared initial value. */
  MtVarValue current_value;   /**< Live runtime value. */
  MtVarScope scope;           /**< Variable scope. */
  MtVarType type;             /**< Fixed value type. */
  char name[MT_VAR_NAME_MAX]; /**< NUL-terminated validated identifier. */
  bool persistent;            /**< Persistence flag. */
} MtVarEntry;

/** @brief Fixed-capacity, allocation-free variable store. */
typedef struct {
  MtVarEntry entries[MT_VAR_STORE_MAX]; /**< Active entries [0..count-1]. */
  size_t count;                         /**< Live entry count. */
  uint64_t next_id;                     /**< Next monotonic ID (>= 1). */
  uint64_t change_counter;              /**< Total actual value changes. */
} MtVarStore;

/**
 * @brief Initializes a variable store to the empty valid state (next_id = 1).
 * @param store Store to initialize (NULL is ignored).
 */
void mt_var_store_init(MtVarStore *store);

/**
 * @brief Validates a variable identifier.
 *
 * Accepts ASCII identifiers matching `[A-Za-z_][A-Za-z0-9_]*` with length
 * `1 .. MT_VAR_NAME_MAX - 1`.
 *
 * @param name Candidate NUL-terminated name.
 * @return true when valid.
 */
bool mt_var_name_valid(const char *name);

/**
 * @brief Validates a scope and owner_node_id pair.
 *
 * PROJECT and SCENE require `owner_node_id == 0`; NODE requires
 * `owner_node_id != 0`.
 *
 * @param key Scope key to validate.
 * @return true when valid.
 */
bool mt_var_scope_key_valid(MtVarScopeKey key);

/** @brief Builds a canonical MT_VAR_BOOL value. */
MtVarValue mt_var_value_bool(bool value);

/** @brief Builds a canonical MT_VAR_INT64 value. */
MtVarValue mt_var_value_int64(int64_t value);

/**
 * @brief Builds an MT_VAR_FLOAT value.
 *
 * Non-finite floats (NaN/Inf) are preserved so define/set calls reject them
 * explicitly rather than silently coercing them.
 */
MtVarValue mt_var_value_float(float value);

/**
 * @brief Builds a canonical MT_VAR_STRING value without truncation.
 * @param text NUL-terminated string shorter than MT_VAR_STRING_MAX bytes.
 * @param out Destination value (left untouched on error).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_value_string(const char *text, MtVarValue *out);

/**
 * @brief Compares two variable values for canonical equality.
 * @param pair Pair of value pointers to compare.
 * @return true when both values are valid, have the same type, and are equal.
 */
bool mt_var_value_equal(MtVarValuePair pair);

/**
 * @brief Defines a new variable with a stable monotonic ID.
 *
 * Rejects capacity overflow (MT_ERROR_OUT_OF_MEMORY), invalid/duplicate names,
 * scope/owner mismatches, type mismatches, non-finite floats, and unterminated
 * string buffers without modifying the store or out_id.
 *
 * @param store Initialized variable store.
 * @param spec Variable specification.
 * @param out_id Optional pointer receiving the assigned ID on success.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_var_define(MtVarStore *store, const MtVarSpec *spec,
                                     uint64_t *out_id);

/**
 * @brief Removes a variable by stable ID without recycling its ID.
 * @param store Initialized variable store.
 * @param id Variable identifier to remove.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_remove(MtVarStore *store, uint64_t id);

/**
 * @brief Removes all NODE-scoped variables belonging to owner_node_id.
 * @param store Initialized variable store.
 * @param owner_node_id Non-zero node identifier.
 * @param out_removed Optional count of removed variables (set on success only).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_remove_node(MtVarStore *store,
                                          uint64_t owner_node_id,
                                          size_t *out_removed);

/**
 * @brief Renames a variable while preserving its stable ID and value history.
 * @param store Initialized variable store.
 * @param id Variable identifier to rename.
 * @param new_name New validated name unique within the variable's scope key.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_rename(MtVarStore *store, uint64_t id,
                                     const char *new_name);

/**
 * @brief Updates a variable's live current_value by stable ID.
 *
 * Increments entry and store change_counter only when the canonical value
 * actually changes. On any error the store is byte-for-byte unchanged.
 *
 * @param store Initialized variable store.
 * @param id Variable identifier.
 * @param value New value matching the variable's fixed type.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_set(MtVarStore *store, uint64_t id,
                                  MtVarValue value);

/**
 * @brief Updates a variable's declared initial_value without changing
 * current_value or change_counter.
 * @param store Initialized variable store.
 * @param id Variable identifier.
 * @param value New initial value matching the variable's fixed type.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_set_initial(MtVarStore *store, uint64_t id,
                                          MtVarValue value);

/**
 * @brief Updates a variable's persistent flag by stable ID.
 * @param store Initialized variable store.
 * @param id Variable identifier.
 * @param persistent New persistence flag.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_set_persistent(MtVarStore *store, uint64_t id,
                                             bool persistent);

/**
 * @brief Resets one variable's current_value back to its initial_value.
 * @param store Initialized variable store.
 * @param id Variable identifier.
 * @param out_changed Optional flag set to true if the value changed.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_reset_one(MtVarStore *store, uint64_t id,
                                        bool *out_changed);

/**
 * @brief Resets matching variables in a scope key back to initial_value.
 * @param store Initialized variable store.
 * @param scope_key Validated scope and owner_node_id pair.
 * @param mode Whether persistent entries are preserved or also reset.
 * @param out_changed Optional count of entries whose current_value changed.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_reset_scope(MtVarStore *store,
                                          MtVarScopeKey scope_key,
                                          MtVarResetMode mode,
                                          size_t *out_changed);

/** @brief Looks up a variable entry by stable ID (NULL when missing). */
const MtVarEntry *mt_var_get(const MtVarStore *store, uint64_t id);

/** @brief Looks up a variable entry by (scope, owner_node_id, name). */
const MtVarEntry *mt_var_find(const MtVarStore *store, MtVarScopeKey scope_key,
                              const char *name);

/** @brief Returns the entry at 0-based index or NULL when out of bounds. */
const MtVarEntry *mt_var_at(const MtVarStore *store, size_t index);

/**
 * @brief Copies a variable's current_value by stable ID.
 * @param store Initialized variable store.
 * @param id Variable identifier.
 * @param out_value Destination value (left untouched on error).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_var_get_value(const MtVarStore *store, uint64_t id,
                                        MtVarValue *out_value);

/** @brief Counts persistent variables currently stored. */
size_t mt_var_count_persistent(const MtVarStore *store);

/** @brief Counts variables matching a validated scope key. */
size_t mt_var_count_scope(const MtVarStore *store, MtVarScopeKey scope_key);

/**
 * @brief Computes a deterministic FNV-1a 64-bit state digest of the store.
 *
 * Includes next_id, change_counter, count, and all active entries' metadata,
 * initial_value, and current_value in canonical little-endian order.
 *
 * @param store Variable store (returns FNV-1a offset basis when NULL).
 * @return Deterministic 64-bit FNV-1a digest.
 */
uint64_t mt_var_store_hash(const MtVarStore *store);

#endif

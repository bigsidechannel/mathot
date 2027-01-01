#ifndef MATHOT_EDITOR_HUD_H
#define MATHOT_EDITOR_HUD_H

#include <mathot/editor_rules.h>
#include <mathot/editor_vars.h>
#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_hud.h
 * @brief Allocation-free, data-driven HUD variable binding core (UI v2).
 *
 * Binds HUD text, progress bar, and visibility properties to stable
 * MtVarStore variable IDs (rename-resilient), upgrades legacy UI v1
 * `bind:score` actions in memory without touching disk, and emits safe
 * diagnostics on missing variable IDs, type mismatches, invalid bar ranges,
 * and capacity overflow. Zero heap allocation and zero SDL3/Vulkan
 * dependencies.
 */

/** @brief Fixed capacity limits for the HUD binding core. */
enum : uint32_t {
  MT_HUD_BIND_MAX = 64U,      /**< Maximum HUD bindings per bank. */
  MT_HUD_TEXT_MAX = 96U,      /**< Maximum template/formatted text bytes. */
  MT_HUD_DIAG_MAX = 32U,      /**< Stored HUD diagnostic ring capacity. */
  MT_HUD_STRING_ARG_MAX = 64U /**< Maximum comparison string bytes. */
};

/** @brief Target widget property updated by a HUD binding. */
typedef enum : uint32_t {
  MT_HUD_BIND_TEXT = 0U,   /**< Formats variable into widget text. */
  MT_HUD_BIND_BAR = 1U,    /**< Maps numeric variable onto [min, max] bar. */
  MT_HUD_BIND_VISIBLE = 2U /**< Controls widget visibility from variable. */
} MtHudBindKind;

/** @brief Visibility evaluation mode for MT_HUD_BIND_VISIBLE. */
typedef enum : uint32_t {
  MT_HUD_VIS_BOOL = 0U,   /**< Direct MT_VAR_BOOL read (optional invert). */
  MT_HUD_VIS_COMPARE = 1U /**< Typed variable comparison against literal. */
} MtHudVisMode;

/** @brief Diagnostic kinds emitted by the HUD binding core. */
typedef enum : uint32_t {
  MT_HUD_DIAG_NONE = 0U,            /**< Healthy binding evaluation. */
  MT_HUD_DIAG_MISSING_VAR = 1U,     /**< Variable ID or name not found. */
  MT_HUD_DIAG_TYPE_MISMATCH = 2U,   /**< Variable type incompatible. */
  MT_HUD_DIAG_INVALID_RANGE = 3U,   /**< Bar max <= min or non-finite value. */
  MT_HUD_DIAG_INVALID_BINDING = 4U, /**< Malformed binding specification. */
  MT_HUD_DIAG_OVERFLOW = 5U         /**< Binding bank capacity exceeded. */
} MtHudDiagKind;

/** @brief Legacy UI v1 widget category used during in-memory upgrade. */
typedef enum : uint32_t {
  MT_HUD_LEGACY_LABEL = 0U, /**< Text/label widget (bind text only). */
  MT_HUD_LEGACY_BAR = 1U    /**< Progress bar widget (bind bar + text). */
} MtHudLegacyWidgetKind;

/** @brief Bounded finite range for MT_HUD_BIND_BAR (max_value > min_value). */
typedef struct {
  float min_value; /**< Lower bound (finite). */
  float max_value; /**< Upper bound (finite, strictly > min_value). */
} MtHudBarRange;

/** @brief Bounded text output descriptor for serialization helpers. */
typedef struct {
  char *buf;       /**< Destination buffer (NULL allowed only if cap == 0). */
  size_t cap;      /**< Destination capacity in bytes including NUL. */
  size_t *out_len; /**< Optional written byte count excluding NUL. */
} MtHudTextOut;

/** @brief Single data-driven HUD property binding (zero heap allocation). */
typedef struct {
  uint32_t widget_id;      /**< Non-zero target widget identifier. */
  MtHudBindKind kind;      /**< Bound property kind (text/bar/visible). */
  uint64_t var_id;         /**< Stable MtVarStore ID (0 = resolve by name). */
  uint64_t owner_node_id;  /**< Optional node owner ID for name fallback. */
  MtHudBarRange bar_range; /**< Validated range for MT_HUD_BIND_BAR. */
  MtHudVisMode vis_mode;   /**< Visibility mode for MT_HUD_BIND_VISIBLE. */
  MtRuleCompareOp cmp_op;  /**< Comparison op for MT_HUD_VIS_COMPARE. */
  MtVarType cmp_type;      /**< Expected variable type for comparison. */
  int64_t cmp_int;         /**< Operand for MT_VAR_INT64 or MT_VAR_BOOL. */
  float cmp_float;         /**< Finite operand for MT_VAR_FLOAT. */
  bool invert_bool;        /**< Invert boolean for MT_HUD_VIS_BOOL. */
  char var_name[MT_VAR_NAME_MAX]; /**< Optional name for legacy lookup. */
  char format[MT_HUD_TEXT_MAX];   /**< Template with optional `{value}`. */
  char cmp_string[MT_HUD_STRING_ARG_MAX]; /**< Operand for MT_VAR_STRING. */
} MtHudBinding;

/** @brief Diagnostic record produced on broken/invalid HUD bindings. */
typedef struct {
  uint32_t widget_id;      /**< Offending widget identifier. */
  uint64_t var_id;         /**< Offending variable ID (0 if by name). */
  MtHudBindKind kind;      /**< Binding property kind. */
  MtHudDiagKind diag_kind; /**< Diagnostic category. */
  MtVarType expected_type; /**< Expected variable type when applicable. */
  MtVarType actual_type;   /**< Observed variable type when applicable. */
  char detail[96];         /**< Human-readable English diagnostic. */
} MtHudDiag;

/** @brief Optional caller hooks passed during HUD evaluation. */
typedef struct {
  /** @brief Resolves `@key` localized text templates (may be NULL). */
  const char *(*resolve_text)(void *user_data, const char *raw_text);
  void *user_data; /**< Borrowed context passed to resolve_text. */
} MtHudEvalHooks;

/** @brief Evaluated output for one HUD binding. */
typedef struct {
  uint32_t widget_id;          /**< Target widget ID. */
  MtHudBindKind kind;          /**< Property kind evaluated. */
  uint64_t resolved_var_id;    /**< Resolved stable variable ID (0 on err). */
  uint64_t var_change_counter; /**< Variable change_counter at eval time. */
  float bar_value;             /**< Clamped finite bar value. */
  float bar_min;               /**< Evaluated bar lower bound. */
  float bar_max;               /**< Evaluated bar upper bound. */
  float bar_ratio;             /**< Normalized fill ratio in [0.0f, 1.0f]. */
  bool visible;                /**< Evaluated visibility flag. */
  bool ok;                     /**< true on clean evaluation. */
  char text[MT_HUD_TEXT_MAX];  /**< Formatted text for MT_HUD_BIND_TEXT. */
} MtHudEvalOut;

/** @brief Input parameters for in-memory legacy UI v1 action upgrade. */
typedef struct {
  uint32_t widget_id;                /**< Target widget identifier. */
  MtHudLegacyWidgetKind widget_kind; /**< Label vs progress bar widget. */
  const char *action;                /**< Legacy action string (bind:...). */
  const char *fallback_label;        /**< Optional label/i18n prefix. */
  MtHudBarRange bar_range;           /**< Range used when widget_kind == BAR. */
} MtHudLegacySpec;

/** @brief Fixed-capacity, allocation-free HUD binding bank. */
typedef struct {
  MtHudBinding items[MT_HUD_BIND_MAX]; /**< Active bindings [0..count-1]. */
  size_t count;                        /**< Active binding count. */
  MtHudDiag diags[MT_HUD_DIAG_MAX];    /**< Recent diagnostics. */
  size_t diag_count;                   /**< Stored diagnostic count. */
  uint64_t diag_total;                 /**< Cumulative diagnostic count. */
  uint64_t eval_generation;            /**< Monotonic evaluation counter. */
} MtHudBindBank;

/** @brief Callback receiving each cleanly evaluated binding in eval_all. */
typedef void (*MtHudApplyFn)(const MtHudEvalOut *eval, void *user_data);

/** @brief Initializes a binding bank to the empty state. */
void mt_hud_bank_init(MtHudBindBank *bank);

/** @brief Clears all bindings and diagnostics in a bank. */
void mt_hud_bank_clear(MtHudBindBank *bank);

/** @brief Clears stored diagnostics while keeping bindings intact. */
void mt_hud_bank_clear_diagnostics(MtHudBindBank *bank);

/** @brief Returns a stable English name for a binding kind. */
const char *mt_hud_bind_kind_name(MtHudBindKind kind);

/** @brief Returns a stable English name for a diagnostic kind. */
const char *mt_hud_diag_name(MtHudDiagKind kind);

/** @brief Validates a bar range (both finite and max_value > min_value). */
bool mt_hud_bar_range_valid(MtHudBarRange range);

/** @brief Validates a single HUD binding descriptor. */
bool mt_hud_binding_valid(const MtHudBinding *binding);

/**
 * @brief Inserts or updates a binding keyed by (widget_id, kind).
 *
 * Rejects invalid bindings with MT_ERROR_INVALID_ARGUMENT and capacity
 * overflow with MT_ERROR_OUT_OF_MEMORY (recording MT_HUD_DIAG_OVERFLOW)
 * without mutating existing bindings.
 *
 * @param bank Initialized binding bank.
 * @param binding Binding descriptor to add or replace.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_hud_bank_set(MtHudBindBank *bank,
                                       const MtHudBinding *binding);

/**
 * @brief Removes one binding identified by (widget_id, kind).
 * @param bank Initialized binding bank.
 * @param widget_id Target widget identifier.
 * @param kind Binding property kind.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult
mt_hud_bank_remove(MtHudBindBank *bank, uint32_t widget_id, MtHudBindKind kind);

/**
 * @brief Removes all bindings targeting widget_id.
 * @param bank Initialized binding bank.
 * @param widget_id Target widget identifier.
 * @return Number of bindings removed.
 */
size_t mt_hud_bank_remove_widget(MtHudBindBank *bank, uint32_t widget_id);

/** @brief Finds a binding by (widget_id, kind) or returns NULL. */
const MtHudBinding *mt_hud_bank_find(const MtHudBindBank *bank,
                                     uint32_t widget_id, MtHudBindKind kind);

/**
 * @brief Upgrades a legacy UI v1 `bind:<name>` (including `bind:score`) action
 * into UI v2 bindings in memory without writing any files.
 *
 * Non-`bind:` actions are ignored cleanly and return MT_SUCCESS.
 *
 * @param bank Initialized binding bank.
 * @param spec Legacy widget descriptor and action text.
 * @param vars Optional variable store used to pin stable var_id immediately.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_hud_bank_upgrade_legacy(MtHudBindBank *bank,
                                                  MtHudLegacySpec spec,
                                                  const MtVarStore *vars);

/**
 * @brief Pins stable variable IDs onto any name-only bindings (var_id == 0)
 * found in vars so subsequent variable renames keep the bindings alive.
 *
 * @param bank Initialized binding bank.
 * @param vars Initialized variable store.
 * @return Number of bindings whose var_id was resolved.
 */
size_t mt_hud_bank_resolve_ids(MtHudBindBank *bank, const MtVarStore *vars);

/**
 * @brief Evaluates one HUD binding against an MtVarStore.
 *
 * Looks up by stable var_id first (rename-resilient), falling back to
 * (NODE, SCENE, PROJECT) name lookup only when var_id == 0. On any error
 * (missing variable, type mismatch, invalid bar range), populates safe
 * fallback values in *out (ok == false), writes a diagnostic into *out_diag
 * when non-NULL, and returns MT_ERROR_INVALID_ARGUMENT without crashing.
 *
 * @param binding Binding to evaluate.
 * @param vars Variable store to read.
 * @param hooks Optional text resolver hooks (may be NULL).
 * @param out Destination evaluation result (must be non-NULL).
 * @param out_diag Optional diagnostic output populated on failure.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_hud_eval_binding(const MtHudBinding *binding,
                                           const MtVarStore *vars,
                                           const MtHudEvalHooks *hooks,
                                           MtHudEvalOut *out,
                                           MtHudDiag *out_diag);

/**
 * @brief Evaluates all bindings in bank against vars in deterministic order.
 *
 * Replaces stored evaluation diagnostics with diagnostics from this pass,
 * increments eval_generation, and invokes apply_fn for every binding that
 * evaluated cleanly. Broken bindings emit diagnostics without aborting other
 * bindings.
 *
 * @param bank Initialized binding bank.
 * @param vars Variable store to evaluate against.
 * @param hooks Optional text resolver hooks (may be NULL).
 * @param apply_fn Optional callback receiving each clean evaluation.
 * @param apply_user_data Borrowed context passed to apply_fn.
 * @return Number of bindings that evaluated cleanly.
 */
size_t mt_hud_bank_eval_all(MtHudBindBank *bank, const MtVarStore *vars,
                            const MtHudEvalHooks *hooks, MtHudApplyFn apply_fn,
                            void *apply_user_data);

/**
 * @brief Formats a validated binding into a UI v2 `bind=...` line (no newline).
 * @param binding Validated binding to format.
 * @param out Bounded output buffer descriptor.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_hud_format_binding(const MtHudBinding *binding,
                                             MtHudTextOut out);

/**
 * @brief Parses a UI v2 `bind=...` line into a validated MtHudBinding.
 *
 * Leaves *out untouched on any parse or validation error.
 *
 * @param line NUL-terminated line starting with `bind=`.
 * @param out Destination binding descriptor.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_hud_parse_binding(const char *line,
                                            MtHudBinding *out);

/**
 * @brief Computes a deterministic FNV-1a 64-bit digest of all bindings in bank.
 * @param bank Binding bank (returns seed when NULL).
 * @param seed Starting FNV-1a hash state.
 * @return Updated 64-bit FNV-1a digest.
 */
uint64_t mt_hud_bank_hash(const MtHudBindBank *bank, uint64_t seed);

#endif

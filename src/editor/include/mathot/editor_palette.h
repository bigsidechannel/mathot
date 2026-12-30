#ifndef MATHOT_EDITOR_PALETTE_H
#define MATHOT_EDITOR_PALETTE_H

#include <stddef.h>
#include <stdint.h>

/** @file editor_palette.h
 * @brief Zero-allocation fuzzy matcher and category-prefixed Command Palette
 * filter for Mathot Studio.
 */

/** @brief Command Palette capacity constants. */
enum : uint32_t {
  MT_PALETTE_LABEL_MAX = 64U,  /**< Max bytes per item label. */
  MT_PALETTE_DETAIL_MAX = 96U, /**< Max bytes per item secondary detail. */
  MT_PALETTE_MAX_ITEMS = 256U  /**< Recommended Studio palette buffer size. */
};

/** @brief Categories exposed by the universal Ctrl+K Command Palette. */
typedef enum {
  MT_PAL_COMMAND = 0, /**< Editor commands (prefix '>'). */
  MT_PAL_NODE = 1,    /**< Scene hierarchy nodes (prefix '@'). */
  MT_PAL_ASSET = 2,   /**< Loaded project assets (prefix '#'). */
  MT_PAL_SETTING = 3, /**< Editor toggles and view settings (prefix ','). */
  MT_PAL_HELP = 4     /**< Documentation/help topics (prefix '?'). */
} MtPaletteCategory;

/** @brief Single searchable entry registered in the Command Palette. */
typedef struct {
  MtPaletteCategory category;         /**< Entry category. */
  int32_t id;                         /**< Caller action/index identifier. */
  int32_t extra;                      /**< Secondary caller parameter. */
  char label[MT_PALETTE_LABEL_MAX];   /**< Primary display text. */
  char detail[MT_PALETTE_DETAIL_MAX]; /**< Detail, path, or shortcut text. */
} MtPaletteItem;

/** @brief Ranked match returned by mt_palette_filter. */
typedef struct {
  size_t item_index; /**< Index into caller's source items array. */
  int32_t score;     /**< Deterministic fuzzy match score (higher is better). */
} MtPaletteMatch;

/** @brief Query and buffer specification for mt_palette_filter. */
typedef struct {
  const MtPaletteItem *items;  /**< Source entry array. */
  size_t item_count;           /**< Number of entries in items. */
  const char *query;           /**< UTF-8 search query (optional prefix). */
  MtPaletteMatch *out_matches; /**< Destination ranked match buffer. */
  size_t max_matches;          /**< Capacity of out_matches. */
} MtPaletteFilterSpec;

/** @brief Query/candidate pair for mt_palette_fuzzy_score. */
typedef struct {
  const char *query;     /**< NUL-terminated UTF-8 search query. */
  const char *candidate; /**< NUL-terminated UTF-8 candidate string. */
} MtPaletteScoreSpec;

/**
 * @brief Computes a deterministic case-insensitive fuzzy score for spec.query
 * against spec.candidate (0 means empty query match, < 0 means no match).
 * @param spec Query and candidate UTF-8 strings.
 * @return Non-negative match score on match, or -1 if query does not match.
 */
int32_t mt_palette_fuzzy_score(MtPaletteScoreSpec spec);

/**
 * @brief Filters and ranks palette entries with optional category prefixes:
 * '>' commands, '@' nodes, '#' assets, ',' settings, '?' help topics.
 * @param spec Input items, query text, and output match buffer.
 * @return Number of ranked matches written to spec.out_matches.
 */
size_t mt_palette_filter(MtPaletteFilterSpec spec);

#endif

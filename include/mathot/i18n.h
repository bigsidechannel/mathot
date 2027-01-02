#ifndef MATHOT_I18N_H
#define MATHOT_I18N_H

#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file i18n.h
 * @brief UTF-8-capable key-value localization table, runtime language
 * switching, and singular/plural selection helper.
 */

enum {
  MT_I18N_MAX_ENTRIES = 128, /**< Maximum number of translation entries in the
                                table. */
  MT_I18N_LOCALE_MAX = 16,   /**< Language code buffer length. */
  MT_I18N_KEY_MAX = 48,      /**< Key buffer length. */
  MT_I18N_VALUE_MAX = 128    /**< Translation text buffer length. */
};

/** @brief Single locale-key-text translation record. */
typedef struct {
  char locale[MT_I18N_LOCALE_MAX]; /**< Language code (e.g. "tr", "en"). */
  char key[MT_I18N_KEY_MAX];       /**< Translation key. */
  char value[MT_I18N_VALUE_MAX];   /**< UTF-8 translation text. */
} MtI18nEntry;

/** @brief Binding definition for adding a new translation. */
typedef struct {
  const char *locale; /**< Language code. */
  const char *key;    /**< Translation key. */
  const char *value;  /**< UTF-8 translation value. */
} MtI18nBinding;

/** @brief Singular/plural key pair for selecting the plural form. */
typedef struct {
  const char *singular_key; /**< Key used when count == 1. */
  const char *plural_key;   /**< Key used for other counts. */
  uint64_t count;           /**< Item count. */
} MtI18nPluralQuery;

/** @brief Runtime localization table. */
typedef struct {
  char active_locale[MT_I18N_LOCALE_MAX];   /**< Active language code. */
  MtI18nEntry entries[MT_I18N_MAX_ENTRIES]; /**< Registered translations. */
  size_t count;                             /**< Number of records. */
} MtI18n;

/**
 * @brief Resets the localization table with the specified initial language.
 * @param table Table to initialize.
 * @param default_locale Initial language code (must not be empty).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_i18n_init(MtI18n *table, const char *default_locale);

/**
 * @brief Changes the active language at runtime.
 * @param table Target table.
 * @param locale New language code.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_i18n_set_locale(MtI18n *table, const char *locale);

/**
 * @brief Adds a new translation to the table or updates an existing
 * locale+key entry.
 * @param table Target table.
 * @param binding Language, key, and text definition.
 * @return MT_SUCCESS or an error code on a limit/input error.
 */
MtResult mt_i18n_add(MtI18n *table, MtI18nBinding binding);

/**
 * @brief Returns the UTF-8 text for the key in the active language.
 * If not found, returns the key itself as a fallback.
 * @param table Localization table.
 * @param key Key to look up.
 * @return Translation text or key if not found ("" on NULL input).
 */
const char *mt_i18n_get(const MtI18n *table, const char *key);

/**
 * @brief Returns the translation of the singular or plural key based on the
 * count.
 * @param table Localization table.
 * @param query Singular/plural keys and count information.
 * @return Appropriate translation text or the key fallback.
 */
const char *mt_i18n_plural(const MtI18n *table, MtI18nPluralQuery query);

#endif

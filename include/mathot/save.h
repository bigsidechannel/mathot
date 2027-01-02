#ifndef MATHOT_SAVE_H
#define MATHOT_SAVE_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file save.h
 * @brief Versioned and integrity-checked save and settings store.
 */

/** @brief Save/settings object holding key-value pairs. */
typedef struct MtSave MtSave;

/**
 * @brief Creates an empty save/settings object.
 * @param out Address taking ownership on success. Released with
 * mt_save_destroy.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_save_create(MtSave **out);

/** @brief Releases the save object and all copied text. NULL is a no-op. */
void mt_save_destroy(MtSave *save);

/** @brief Returns the number of stored keys. Returns 0 for NULL. */
size_t mt_save_count(const MtSave *save);

/** @brief Supported save/settings value types. */
typedef enum {
  MT_SAVE_INT = 0,    /**< 64-bit signed integer. */
  MT_SAVE_NUMBER = 1, /**< Finite double-precision decimal number. */
  MT_SAVE_BOOL = 2,   /**< Boolean value. */
  MT_SAVE_STRING = 3, /**< NUL-terminated UTF-8 text. */
} MtSaveType;

/** @brief Single save/settings value together with its type. */
typedef struct {
  MtSaveType type;    /**< Value type. */
  int64_t integer;    /**< MT_SAVE_INT value. */
  double number;      /**< MT_SAVE_NUMBER value (finite). */
  bool boolean;       /**< MT_SAVE_BOOL value. */
  const char *string; /**< MT_SAVE_STRING value (copied). */
} MtSaveValue;

/**
 * @brief Stores or updates a value for the key with the selected type.
 * @param save Live save object.
 * @param key Non-empty key made of [A-Za-z0-9_.-] characters.
 * @param value Valid save value with its type and content.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_save_set(MtSave *save, const char *key, MtSaveValue value);

/**
 * @brief Reads the integer value of the key.
 * @param save Live save object.
 * @param key Key to look up.
 * @param out Memory receiving the value on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a missing key/type
 * mismatch.
 */
MtResult mt_save_get_int(const MtSave *save, const char *key, int64_t *out);

/**
 * @brief Reads the decimal number of the key.
 * @param save Live save object.
 * @param key Key to look up.
 * @param out Memory receiving the value on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a missing key/type
 * mismatch.
 */
MtResult mt_save_get_number(const MtSave *save, const char *key, double *out);

/**
 * @brief Reads the boolean value of the key.
 * @param save Live save object.
 * @param key Key to look up.
 * @param out Memory receiving the value on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a missing key/type
 * mismatch.
 */
MtResult mt_save_get_bool(const MtSave *save, const char *key, bool *out);

/**
 * @brief Reads the text of the key as a borrowed pointer.
 * The returned text is valid until the save object is modified or released.
 * @param save Live save object.
 * @param key Key to look up.
 * @param out Memory receiving the text pointer on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a missing key/type
 * mismatch.
 */
MtResult mt_save_get_string(const MtSave *save, const char *key,
                            const char **out);

/**
 * @brief Writes the save object to a versioned text file with an integrity
 * checksum.
 * @param save Live save object.
 * @param path Target file path (UTF-8, must not be empty).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_IO.
 */
MtResult mt_save_write_file(const MtSave *save, const char *path);

/**
 * @brief Reads the versioned save file and validates its integrity and all
 * fields.
 * A missing file returns MT_ERROR_IO; a corrupt checksum, unsupported
 * version, or bad line returns MT_ERROR_INVALID_ARGUMENT and leaves out
 * unchanged.
 * @param path File path to read (UTF-8, must not be empty).
 * @param out Address taking ownership of the new save object on success.
 * @return MT_SUCCESS, MT_ERROR_IO, MT_ERROR_INVALID_ARGUMENT, or
 * MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_save_read_file(const char *path, MtSave **out);

/** @brief Version information passed to the save version upgrade callback. */
typedef struct {
  uint32_t from_version;   /**< Original format version read from the file. */
  uint32_t target_version; /**< Targeted current format version. */
  void *user_data;         /**< Context provided by the caller. */
} MtSaveMigrateInfo;

/** @brief Callback type converting an old-version save to the target
 * version. */
typedef MtResult (*MtSaveMigrateFn)(MtSave *save, MtSaveMigrateInfo info);

/** @brief Versioned and migration-capable save read options. */
typedef struct {
  uint32_t min_version; /**< Lowest accepted format version (>= 1). */
  uint32_t target_version; /**< Targeted highest format version. */
  MtSaveMigrateFn migrate; /**< Optional function upgrading old versions. */
  void *user_data; /**< User context passed to the callback. */
} MtSaveReadOptions;

/** @brief Pair of save objects for content comparison. */
typedef struct {
  const MtSave *first;  /**< First save object. */
  const MtSave *second; /**< Second save object. */
} MtSavePair;

/**
 * @brief Returns the active format version of the save object.
 * @param save Save object (may be NULL).
 * @return Active version number, or 0 for NULL.
 */
uint32_t mt_save_version(const MtSave *save);

/**
 * @brief Removes the specified key from the save object.
 * @param save Live save object.
 * @param key Valid key name to remove.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a missing/invalid key.
 */
MtResult mt_save_remove(MtSave *save, const char *key);

/**
 * @brief Atomically writes the save object to a file with the specified
 * version header.
 * @param save Live save object.
 * @param version Format version to write (1..1000000).
 * @param path Target file path (UTF-8, must not be empty).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_IO.
 */
MtResult mt_save_write_versioned(const MtSave *save, uint32_t version,
                                 const char *path);

/**
 * @brief Validates the versioned save file and, if needed, upgrades it to the
 * target version with a migration callback.
 * @param path File path to read (UTF-8, must not be empty).
 * @param options Accepted version range and migration callback options.
 * @param out Address taking ownership of the new save object on success.
 * @param out_source_version Optionally receives the original version in the
 * file.
 * @return MT_SUCCESS, MT_ERROR_IO, MT_ERROR_INVALID_ARGUMENT,
 * MT_ERROR_OUT_OF_MEMORY, or the migration function's error code.
 */
MtResult mt_save_read_migrated(const char *path, MtSaveReadOptions options,
                               MtSave **out, uint32_t *out_source_version);

/**
 * @brief Checks whether two save objects have the same keys and bit-identical
 * values.
 * @param pair Save pair to compare.
 * @return True if the contents are exactly equal, false otherwise.
 */
bool mt_save_equal(MtSavePair pair);

#endif

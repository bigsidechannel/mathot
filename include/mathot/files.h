#ifndef MATHOT_FILES_H
#define MATHOT_FILES_H
#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file files.h
 * @brief Folder- and package-based logical paths and TOML values.
 */

/** @brief Read-only file root. */
typedef struct MtVfs MtVfs;
/** @brief Parsed TOML document. */
typedef struct MtSettings MtSettings;
/** @brief NUL-terminated binary data and byte count excluding the NUL. */
typedef struct {
  uint8_t *bytes; /**< NUL-terminated content. */
  size_t size;    /**< Byte count excluding the terminator. */
} MtBlob;
/** @brief Supported TOML scalar types. */
typedef enum { MT_INTEGER, MT_NUMBER, MT_BOOLEAN, MT_STRING } MtValueType;
/** @brief Value with the type selected in the query. Text belongs to the
 * settings object. */
typedef union {
  int64_t integer;    /**< Signed integer. */
  double number;      /**< Finite decimal number. */
  bool boolean;       /**< Boolean value. */
  const char *string; /**< Text borrowed from the settings. */
} MtValue;

/** @brief Copies a local UTF-8 folder path. Files are opened on read.
 * On success out takes ownership. NULL, empty root, or allocation failure
 * preserves the output.
 */
MtResult mt_vfs_open(const char *root, MtVfs **out);
/** @brief Loads a small .pak v1 archive from a local UTF-8 path into memory.
 * On success out takes a caller-owned root. Released with mt_vfs_close.
 * Invalid input, allocation, missing, or corrupt package errors preserve the
 * output.
 */
MtResult mt_vfs_open_package(const char *path, MtVfs **out);
/** @brief Releases the file root. NULL is a no-op. */
void mt_vfs_close(MtVfs *files);
/** @brief Reads a relative UTF-8 path. The separator is a forward slash.
 * @param files Live root.
 * @param path Non-empty logical path valid for the call.
 * @param out Independent data to own on success. Release with mt_blob_free.
 * @return MT_SUCCESS or an input, allocation, or I/O error. On error the
 * output is preserved.
 */
MtResult mt_vfs_read(const MtVfs *files, const char *path, MtBlob *out);
/** @brief Releases the caller's data and zeroes the fields. NULL is a no-op.
 */
void mt_blob_free(MtBlob *blob);

/** @brief Parses TOML data at a UTF-8 logical path from a live root.
 * On success out takes an independent object, released with
 * mt_settings_destroy. Invalid TOML, invalid input, allocation, or I/O errors
 * preserve the output.
 */
MtResult mt_settings_load(const MtVfs *files, const char *path,
                          MtSettings **out);
/** @brief Releases the settings and borrowed text. NULL is a no-op. */
void mt_settings_destroy(MtSettings *settings);
/** @brief Reads a dot-separated 1–255 byte key as the selected type.
 * @param settings Live settings.
 * @param key Multi-part key valid for the call.
 * @param type Requested type. The number type accepts finite TOML decimals.
 * @param out Value copy on success. Text is valid until the settings are
 * released.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a missing field, type
 * mismatch, or invalid input. On error the output is preserved.
 */
MtResult mt_settings_get(const MtSettings *settings, const char *key,
                         MtValueType type, MtValue *out);
#endif

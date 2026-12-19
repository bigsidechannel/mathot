#include "internal.h"
#include <tomlc17.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct MtSettings {
  toml_result_t document;
  char *path;
};

void mt_settings_destroy(MtSettings *settings) {
  if (settings) {
    toml_free(settings->document);
    free(settings->path);
    free(settings);
  }
}

MtResult mt_settings_load(const MtVfs *files, const char *path,
                          MtSettings **out) {
  if (!out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "settings", "load",
                   "Missing output");
  MtBlob source = {0};
  MtResult result = mt_vfs_read(files, path, &source);
  if (result != MT_SUCCESS)
    return result;
  if (source.size > INT_MAX || memchr(source.bytes, 0, source.size)) {
    mt_blob_free(&source);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "settings", path,
                   "Invalid TOML size or embedded NUL");
  }
  MtSettings *settings = calloc(1, sizeof(*settings));
  if (settings)
    settings->path = mt_path_copy(path);
  if (!settings || !settings->path) {
    free(settings);
    mt_blob_free(&source);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "settings", path,
                   "Cannot allocate settings");
  }
  settings->document = toml_parse((const char *)source.bytes, (int)source.size);
  mt_blob_free(&source);
  if (!settings->document.ok) {
    result = MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "settings", path,
                     settings->document.errmsg);
    mt_settings_destroy(settings);
    return result;
  }
  *out = settings;
  return MT_SUCCESS;
}

MtResult mt_settings_get(const MtSettings *settings, const char *key,
                         MtValueType type, MtValue *out) {
  if (!settings || !key || !*key || strlen(key) > 255 || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "settings", "get",
                   "Invalid key, settings or output");
  toml_datum_t value = toml_seek(settings->document.toptab, key);
  if (type == MT_INTEGER && value.type == TOML_INT64)
    out->integer = value.u.int64;
  else if (type == MT_NUMBER && value.type == TOML_FP64 &&
           isfinite(value.u.fp64))
    out->number = value.u.fp64;
  else if (type == MT_BOOLEAN && value.type == TOML_BOOLEAN)
    out->boolean = value.u.boolean;
  else if (type == MT_STRING && value.type == TOML_STRING &&
           (size_t)value.u.str.len == strlen(value.u.str.ptr))
    out->string = value.u.str.ptr;
  else {
    char message[320];
    // Anahtar en fazla 255 bayt. Sabit biçim ve açıklama kalan 65 bayta sığar.
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    snprintf(message, sizeof(message), "%s: %s", key,
             value.type == TOML_UNKNOWN ? "missing setting"
                                        : "invalid setting type or value");
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "settings", settings->path,
                   message);
  }
  return MT_SUCCESS;
}

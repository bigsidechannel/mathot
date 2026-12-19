#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

int main(int argc, char **argv) {
  CHECK(argc == 2);
  MtVfs *files = NULL;
  CHECK(mt_vfs_open(argv[1], &files) == MT_SUCCESS);
  MtBlob blob = {0};
  const char *invalid[] = {"",
                           "../config/app.toml",
                           "config/./app.toml",
                           "/app.toml",
                           "config\\app.toml",
                           "C:/app.toml",
                           "config//app.toml",
                           "config/"};
  for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i)
    CHECK(mt_vfs_read(files, invalid[i], &blob) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vfs_read(files, "config/app.toml", &blob) == MT_SUCCESS);
  CHECK(blob.size > 0 && blob.bytes[blob.size] == 0);
  uint8_t *bytes = blob.bytes;
  CHECK(mt_vfs_read(files, "config/absent.toml", &blob) == MT_ERROR_IO);
  CHECK(bytes == blob.bytes);
  MtSettings *settings = NULL;
  CHECK(mt_settings_load(files, "config/app.toml", &settings) == MT_SUCCESS);
  CHECK(mt_settings_load(files, "config/broken.toml", &settings) ==
        MT_ERROR_INVALID_ARGUMENT);
  mt_vfs_close(files);
  CHECK(strstr((const char *)blob.bytes, "[window]"));
  mt_blob_free(&blob);
  mt_blob_free(&blob);
  MtValue value = {0};
  CHECK(mt_settings_get(settings, "window.title", MT_STRING, &value) ==
        MT_SUCCESS);
  CHECK(strcmp(value.string, "mathot") == 0);
  CHECK(mt_settings_get(settings, "window.fullscreen", MT_BOOLEAN, &value) ==
            MT_SUCCESS &&
        !value.boolean);
  CHECK(mt_settings_get(settings, "audio.volume", MT_NUMBER, &value) ==
            MT_SUCCESS &&
        value.number == 0.75);
  CHECK(mt_settings_get(settings, "window.width", MT_INTEGER, &value) ==
            MT_SUCCESS &&
        value.integer == 960);
  CHECK(mt_settings_get(settings, "window.width", MT_STRING, &value) ==
            MT_ERROR_INVALID_ARGUMENT &&
        value.integer == 960);
  CHECK(mt_settings_get(settings, "window.height", MT_INTEGER, &value) ==
            MT_ERROR_INVALID_ARGUMENT &&
        value.integer == 960);
  mt_settings_destroy(settings);
  return 0;
}

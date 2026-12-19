#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

int main(int argc, char **argv) {
  CHECK(argc >= 4);
  MtVfs *root = NULL, *pak = NULL;
  CHECK(mt_vfs_open(argv[1], &root) == MT_SUCCESS);
  CHECK(mt_vfs_open_package(argv[2], &pak) == MT_SUCCESS);
  CHECK(mt_vfs_open_package("missing.pak", &pak) == MT_ERROR_IO);
  for (int i = 3; i < argc; ++i)
    CHECK(mt_vfs_open_package(argv[i], &pak) == MT_ERROR_IO);
  const char *names[] = {"config/app.toml", "images/red.png",
                         "images/blue.jpg", "audio/tone.wav",
                         "audio/tone.flac", "audio/tone.mp3",
                         "empty",           "utf8/\xc3\xa7.txt"};
  for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
    MtBlob a, b;
    CHECK(mt_vfs_read(root, names[i], &a) == MT_SUCCESS);
    CHECK(mt_vfs_read(pak, names[i], &b) == MT_SUCCESS);
    CHECK(a.size == b.size && b.bytes[b.size] == 0 &&
          memcmp(a.bytes, b.bytes, a.size) == 0);
    mt_blob_free(&a);
    mt_blob_free(&b);
  }
  MtBlob absent = {0};
  CHECK(mt_vfs_read(pak, "missing.png", &absent) == MT_ERROR_IO);
  MtSettings *settings;
  CHECK(mt_settings_load(pak, "config/app.toml", &settings) == MT_SUCCESS);
  MtValue width;
  CHECK(mt_settings_get(settings, "window.width", MT_INTEGER, &width) ==
            MT_SUCCESS &&
        width.integer == 960);
  mt_settings_destroy(settings);
  mt_vfs_close(root);
  mt_vfs_close(pak);
  return 0;
}

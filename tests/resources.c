#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

static const char scratch[] = "mathot-reload.png";
static const char renamed[] = "mathot-reload-renamed.png";
static const char conflict_path[] = "mathot-reload-conflict.png";

static void write_file_blob(const char *path, const MtBlob *blob, bool create) {
  FILE *file = fopen(path, create ? "wbx" : "wb");
  CHECK(file);
  CHECK(fwrite(blob->bytes, 1, blob->size, file) == blob->size);
  CHECK(fclose(file) == 0);
}

static void replace_image(const char *path, const MtBlob *blob) {
  static bool scratch_created = false;
  if (strcmp(path, scratch) == 0) {
    write_file_blob(path, blob, !scratch_created);
    scratch_created = true;
    return;
  }
  write_file_blob(path, blob, false);
}

#ifdef MATHOT_HAS_GRAPHICS
static void verify_pixel(MtRenderer *r, const MtImage *image,
                         unsigned channel) {
  if (!r)
    return;
  MtTexture texture = {0};
  CHECK(mt_texture_create(r, *image, &texture) == MT_SUCCESS);
  CHECK(mt_renderer_background(r, texture) == MT_SUCCESS);
  CHECK(mt_texture_release(r, texture) == MT_SUCCESS);
  MtImage output = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &output) == MT_SUCCESS);
  CHECK(output.rgba && output.rgba[channel] > 100);
  mt_image_free(&output);
}
#endif

int main(int argc, char **argv) {
  CHECK(argc == 2 || argc == 3);
#ifdef MATHOT_HAS_GRAPHICS
  MtWindow *window = NULL;
  MtRenderer *renderer = NULL;
  if (argc == 3) {
    CHECK(mt_window_create((MtWindowConfig){.title = "mathot reload",
                                            .width = 320,
                                            .height = 200},
                           &window) == MT_SUCCESS);
    CHECK(mt_renderer_create(window, &renderer) == MT_SUCCESS);
  }
#endif
  MtVfs *fixtures = NULL, *local = NULL;
  MtResources *resources = NULL;
  CHECK(mt_vfs_open(argv[1], &fixtures) == MT_SUCCESS);
  CHECK(mt_resources_create(fixtures, &resources) == MT_SUCCESS);
  MtAsset jpeg;
  CHECK(mt_asset_acquire(resources, "images/blue.jpg", MT_ASSET_IMAGE, &jpeg) ==
        MT_SUCCESS);
  const MtImage *image = mt_asset_image(resources, jpeg);
  CHECK(image && image->width == 16 && image->height == 12 &&
        image->rgba[2] > 240);
  CHECK(!mt_asset_bytes(resources, jpeg));
#ifdef MATHOT_HAS_GRAPHICS
  verify_pixel(renderer, image, 2);
#endif
  CHECK(mt_asset_release(resources, jpeg) == MT_SUCCESS);
  mt_resources_destroy(resources);
  MtBlob red, green;
  CHECK(mt_vfs_read(fixtures, "images/red.png", &red) == MT_SUCCESS);
  CHECK(mt_vfs_read(fixtures, "images/green.png", &green) == MT_SUCCESS);
  mt_vfs_close(fixtures);

  replace_image(scratch, &red);
  CHECK(mt_vfs_open(".", &local) == MT_SUCCESS);
  CHECK(mt_resources_create(local, &resources) == MT_SUCCESS);
  CHECK(!mt_resources_is_cached(resources, scratch, MT_ASSET_IMAGE));
  MtAsset first, second;
  CHECK(mt_asset_acquire(resources, scratch, MT_ASSET_IMAGE, &first) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(resources, scratch, MT_ASSET_IMAGE, &second) ==
        MT_SUCCESS);
  CHECK(first.id != second.id && mt_resources_stats(resources).loaded == 1);
  CHECK(mt_resources_is_cached(resources, scratch, MT_ASSET_IMAGE));
  CHECK(!mt_resources_is_cached(resources, scratch, MT_ASSET_BYTES));
  CHECK(strcmp(mt_asset_path(resources, first), scratch) == 0);
  image = mt_asset_image(resources, first);
  CHECK(image && image == mt_asset_image(resources, second));
  const uint8_t *pixels = image->rgba;
  CHECK(pixels[0] > 240 && pixels[1] < 10);
  CHECK(mt_asset_release(resources, first) == MT_SUCCESS);
  CHECK(!mt_asset_image(resources, first));
  CHECK(!mt_asset_path(resources, first));
  CHECK(mt_asset_release(resources, first) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_resources_stats(resources).released == 0);

  uint8_t broken[] = {1, 2, 3};
  replace_image(scratch, &(MtBlob){broken, sizeof(broken)});
  CHECK(mt_resources_refresh(resources) == MT_ERROR_IO);
  CHECK(mt_asset_image(resources, second)->rgba == pixels && pixels[0] > 240);
#ifdef MATHOT_HAS_GRAPHICS
  verify_pixel(renderer, mt_asset_image(resources, second), 0);
#endif

  /* 10.06: Dosya yeniden adlandırma / relocate — sahip kimliği korunur. */
  CHECK(mt_resources_relocate(resources, (MtAssetRelocate){NULL, renamed}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_resources_relocate(resources, (MtAssetRelocate){scratch, ""}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_resources_relocate(resources,
                              (MtAssetRelocate){"missing.png", renamed}) ==
        MT_ERROR_INVALID_ARGUMENT);
  (void)remove(renamed);
  CHECK(rename(scratch, renamed) == 0);
  CHECK(mt_resources_relocate(resources, (MtAssetRelocate){scratch, renamed}) ==
        MT_SUCCESS);
  CHECK(mt_resources_relocate(resources, (MtAssetRelocate){renamed, renamed}) ==
        MT_SUCCESS);
  CHECK(strcmp(mt_asset_path(resources, second), renamed) == 0);
  CHECK(!mt_resources_is_cached(resources, scratch, MT_ASSET_IMAGE));
  CHECK(mt_resources_is_cached(resources, renamed, MT_ASSET_IMAGE));
  MtAsset third = {0};
  CHECK(mt_asset_acquire(resources, renamed, MT_ASSET_IMAGE, &third) ==
        MT_SUCCESS);
  CHECK(mt_resources_stats(resources).loaded == 1);
  CHECK(mt_asset_image(resources, third) == image);
  CHECK(mt_asset_release(resources, third) == MT_SUCCESS);

  /* Çakışan hedefe taşıma reddedilir ve eski yol korunur. */
  write_file_blob(conflict_path, &red, false);
  MtAsset clash = {0};
  CHECK(mt_asset_acquire(resources, conflict_path, MT_ASSET_BYTES, &clash) ==
        MT_SUCCESS);
  CHECK(mt_resources_relocate(resources,
                              (MtAssetRelocate){renamed, conflict_path}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(strcmp(mt_asset_path(resources, second), renamed) == 0);
  CHECK(mt_asset_release(resources, clash) == MT_SUCCESS);
  CHECK(remove(conflict_path) == 0);
  CHECK(!mt_resources_is_cached(resources, conflict_path, MT_ASSET_BYTES));

  /* 10.07: Yeni yolda bozuk yenileme eski pikselleri korur. */
  replace_image(renamed, &(MtBlob){broken, sizeof(broken)});
  CHECK(mt_resources_refresh(resources) == MT_ERROR_IO);
  CHECK(mt_asset_image(resources, second)->rgba == pixels && pixels[0] > 240);
  replace_image(renamed, &green);
  CHECK(mt_resources_refresh(resources) == MT_SUCCESS);
  CHECK(mt_resources_refresh(resources) == MT_SUCCESS);
  CHECK(mt_resources_stats(resources).reloaded == 1);
  image = mt_asset_image(resources, second);
  CHECK(image && image->rgba[1] > 100 && image->rgba[0] < 10);
#ifdef MATHOT_HAS_GRAPHICS
  verify_pixel(renderer, image, 1);
  mt_renderer_destroy(renderer);
  mt_window_destroy(window);
#endif

  /* 10.08: Silinen kaynağın önbelleği son sahip bırakılınca temizlenir. */
  CHECK(remove(renamed) == 0);
  CHECK(mt_resources_refresh(resources) == MT_ERROR_IO);
  CHECK(mt_asset_image(resources, second)->rgba[1] > 100);
  const uint64_t rel_before = mt_resources_stats(resources).released;
  CHECK(mt_asset_release(resources, second) == MT_SUCCESS);
  CHECK(!mt_asset_path(resources, second));
  CHECK(!mt_resources_is_cached(resources, renamed, MT_ASSET_IMAGE));
  CHECK(mt_resources_stats(resources).current_bytes == 0);
  CHECK(mt_resources_stats(resources).released == rel_before + 1u);
  MtAsset gone = {0};
  CHECK(mt_asset_acquire(resources, renamed, MT_ASSET_IMAGE, &gone) ==
        MT_ERROR_IO);
  CHECK(mt_resources_stats(resources).current_bytes == 0);
  mt_blob_free(&red);
  mt_blob_free(&green);
  mt_resources_destroy(resources);
  mt_vfs_close(local);
  return 0;
}

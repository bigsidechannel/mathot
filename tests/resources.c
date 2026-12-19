#include <mathot/mathot.h>
#include "check.h"

static const char scratch[] = "mathot-reload.png";

static void replace_image(const MtBlob *blob) {
  static bool created = false;
  FILE *file = fopen(scratch, created ? "wb" : "wbx");
  CHECK(file);
  created = true;
  CHECK(fwrite(blob->bytes, 1, blob->size, file) == blob->size);
  CHECK(fclose(file) == 0);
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
    CHECK(mt_window_create((MtWindowConfig){"mathot reload", 320, 200},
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

  replace_image(&red);
  CHECK(mt_vfs_open(".", &local) == MT_SUCCESS);
  CHECK(mt_resources_create(local, &resources) == MT_SUCCESS);
  MtAsset first, second;
  CHECK(mt_asset_acquire(resources, scratch, MT_ASSET_IMAGE, &first) ==
        MT_SUCCESS);
  CHECK(mt_asset_acquire(resources, scratch, MT_ASSET_IMAGE, &second) ==
        MT_SUCCESS);
  CHECK(first.id != second.id && mt_resources_stats(resources).loaded == 1);
  image = mt_asset_image(resources, first);
  CHECK(image && image == mt_asset_image(resources, second));
  const uint8_t *pixels = image->rgba;
  CHECK(pixels[0] > 240 && pixels[1] < 10);
  CHECK(mt_asset_release(resources, first) == MT_SUCCESS);
  CHECK(!mt_asset_image(resources, first));
  CHECK(mt_asset_release(resources, first) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_resources_stats(resources).released == 0);

  uint8_t broken[] = {1, 2, 3};
  replace_image(&(MtBlob){broken, sizeof(broken)});
  CHECK(mt_resources_refresh(resources) == MT_ERROR_IO);
  CHECK(mt_asset_image(resources, second)->rgba == pixels && pixels[0] > 240);
#ifdef MATHOT_HAS_GRAPHICS
  verify_pixel(renderer, mt_asset_image(resources, second), 0);
#endif
  replace_image(&green);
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
  CHECK(mt_asset_release(resources, second) == MT_SUCCESS);
  CHECK(mt_resources_stats(resources).released == 1);
  CHECK(remove(scratch) == 0);
  mt_blob_free(&red);
  mt_blob_free(&green);
  mt_resources_destroy(resources);
  mt_vfs_close(local);
  return 0;
}

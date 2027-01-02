#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

void test_texture_reuse(MtRenderer *renderer, bool measure);
void test_texture_mipmaps(MtRenderer *renderer, const char *d167_report_dir);

int main(int argc, char **argv) {
  const bool measure = argc == 2 && strcmp(argv[1], "--measure") == 0;
  const char *d167_report_dir =
      (argc == 3 && strcmp(argv[1], "--d167-report") == 0) ? argv[2] : NULL;
  CHECK(argc == 1 || measure || d167_report_dir != NULL);
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot texture",
                                          .width = measure ? 1200 : 320,
                                          .height = measure ? 760 : 200},
                         &w) == MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  if (d167_report_dir) {
    test_texture_mipmaps(r, d167_report_dir);
    mt_renderer_destroy(r);
    mt_window_destroy(w);
    return 0;
  }
  uint8_t pixels[] = {255, 0, 0, 255};
  MtImage source = {1, 1, pixels};
  MtTexture texture = {0};
  CHECK(mt_texture_create(r, source, &texture) == MT_SUCCESS);
  CHECK(mt_renderer_background(r, texture) == MT_SUCCESS);
  CHECK(mt_texture_release(r, texture) == MT_SUCCESS);
  CHECK(mt_renderer_background(r, texture) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_texture_release(r, texture) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_stats(r).textures_destroyed == 0);
  MtTexture old = texture;
  pixels[0] = 0;
  MtImage capture = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 1, 1}, &capture) == MT_SUCCESS);
  CHECK(capture.rgba && capture.width && capture.height);
  for (size_t i = 0; i < (size_t)capture.width * capture.height * 4; i += 4)
    CHECK(capture.rgba[i] == 255 && capture.rgba[i + 1] == 0 &&
          capture.rgba[i + 2] == 0);
  mt_image_free(&capture);
  CHECK(mt_renderer_stats(r).textures_destroyed == 1);

  CHECK(mt_texture_create(r, source, &texture) == MT_SUCCESS &&
        texture.id != old.id);
  CHECK(mt_renderer_background(r, old) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_background(r, texture) == MT_SUCCESS);
  CHECK(mt_texture_release(r, texture) == MT_SUCCESS);
  mt_renderer_cancel(r);
  mt_renderer_cancel(r);
  CHECK(mt_renderer_stats(r).textures_destroyed == 2);

  CHECK(mt_texture_create(r, source, &texture) == MT_SUCCESS);
  CHECK(mt_renderer_background(r, texture) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 1, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).frames == 2);
  CHECK(mt_texture_release(r, texture) == MT_SUCCESS);
  mt_renderer_cancel(r);
  CHECK(mt_renderer_stats(r).textures_destroyed == 2);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == 3);
  test_texture_reuse(r, measure);
  if (!measure)
    test_texture_mipmaps(r, nullptr);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return 0;
}

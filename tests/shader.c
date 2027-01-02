#include <mathot/mathot.h>
#include "check.h"

static void verify(MtRenderer *r, unsigned channel) {
  MtImage image = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &image) == MT_SUCCESS);
  CHECK(image.rgba && image.width > 0 && image.height > 0);
  for (unsigned i = 0; i < 3; ++i)
    CHECK(image.rgba[i] == (i == channel ? 255 : 0));
  mt_image_free(&image);
}

#ifdef MATHOT_DEVELOPER
static const char path[] = "mathot test.frag";
static void write_source(const char *source) {
  static bool created = false;
  FILE *file = fopen(path, created ? "wb" : "wbx");
  created = true;
  CHECK(file);
  CHECK(fputs(source, file) >= 0);
  CHECK(fclose(file) == 0);
}
#endif

int main(void) {
  MtWindow *window = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot shader",
                                          .width = 320,
                                          .height = 200},
                         &window) == MT_SUCCESS);
  CHECK(mt_renderer_create(window, &r) == MT_SUCCESS);
  CHECK(mt_renderer_effect(r, true) == MT_SUCCESS);
  verify(r, 2);
#ifdef MATHOT_DEVELOPER
  write_source("#version 450\nlayout(location=0)out vec4 c; void "
               "main(){c=vec4(1,0,0,1);}");
  CHECK(mt_renderer_watch_fragment(r, path) == MT_SUCCESS);
  verify(r, 0);
  write_source("#version 450\ninvalid shader");
  verify(r, 0);
  verify(r, 0);
  write_source("#version 450\nlayout(location=0)out vec4 c; void "
               "main(){c=vec4(0,1,0,1);}");
  verify(r, 1);
  CHECK(remove(path) == 0);
  verify(r, 1);
  CHECK(mt_renderer_watch_fragment(r, NULL) == MT_SUCCESS);
#endif
  mt_renderer_destroy(r);
  mt_window_destroy(window);
  return 0;
}

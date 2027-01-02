#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <string.h>

static const uint8_t *pixel_at(const MtImage *img, unsigned x, unsigned y) {
  CHECK(x < img->width && y < img->height);
  return img->rgba + ((size_t)y * img->width + x) * 4;
}

static MtImage render_parabola(MtRenderer *r, MtCamera2 camera) {
  const MtCurve2 curve = {.start = {-80, -40},
                          .control = {0, 120},
                          .end = {80, -40},
                          .color = {0, 1, 0, 1},
                          .thickness = 8,
                          .segments = 32};
  CHECK(mt_renderer_curve(r, camera, curve) == MT_SUCCESS);
  MtImage image = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &image) == MT_SUCCESS);
  CHECK(image.rgba && image.width >= 240 && image.height >= 180);
  return image;
}

int main(void) {
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot curves",
                                          .width = 320,
                                          .height = 240},
                         &w) == MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);

  const MtCamera2 camera = {.zoom = 1};
  MtVec2 pair[2] = {{0, 0}, {20, 0}};

  // Girdi doğrulama kontrolleri.
  CHECK(mt_renderer_polyline(NULL, camera,
                             (MtPolyline2){.points = pair,
                                           .count = 2,
                                           .color = {1, 1, 1, 1},
                                           .thickness = 2}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_polyline(r, camera,
                             (MtPolyline2){.points = pair,
                                           .count = 1,
                                           .color = {1, 1, 1, 1},
                                           .thickness = 2}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_polyline(r, camera,
                             (MtPolyline2){.points = NULL,
                                           .count = 2,
                                           .color = {1, 1, 1, 1},
                                           .thickness = 2}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_curve(r, camera,
                          (MtCurve2){.start = {0, 0},
                                     .control = {10, 10},
                                     .end = {20, 0},
                                     .color = {1, 1, 1, 1},
                                     .thickness = 2,
                                     .segments = 0}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_curve(r, camera,
                          (MtCurve2){.start = {0, 0},
                                     .control = {10, 10},
                                     .end = {20, 0},
                                     .color = {1, 1, 1, 1},
                                     .thickness = 2,
                                     .segments = 4097}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_curve(r, camera,
                          (MtCurve2){.start = {0, 0},
                                     .control = {NAN, 10},
                                     .end = {20, 0},
                                     .color = {1, 1, 1, 1},
                                     .thickness = 2,
                                     .segments = 8}) ==
        MT_ERROR_INVALID_ARGUMENT);

  // Kapalı çoklu doğru (dikdörtgen çerçeve), kopyalama ve hata atomikliği.
  MtVec2 box[4] = {{-60, -40}, {60, -40}, {60, 40}, {-60, 40}};
  CHECK(mt_renderer_polyline(r, camera,
                             (MtPolyline2){.points = box,
                                           .count = 4,
                                           .color = {1, 0, 0, 1},
                                           .thickness = 8,
                                           .closed = true}) == MT_SUCCESS);
  for (unsigned i = 0; i < 4; ++i)
    box[i] = (MtVec2){0, 0};

  MtVec2 bad_poly[3] = {{0, 0}, {10, 0}, {NAN, 5}};
  CHECK(mt_renderer_polyline(r, camera,
                             (MtPolyline2){.points = bad_poly,
                                           .count = 3,
                                           .color = {1, 1, 1, 1},
                                           .thickness = 4}) ==
        MT_ERROR_INVALID_ARGUMENT);

  MtImage poly_img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &poly_img) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1);
  const unsigned cx = poly_img.width / 2;
  const unsigned cy = poly_img.height / 2;
  // Dört kenar kırmızı, iç merkez siyah olmalı.
  const uint8_t *top = pixel_at(&poly_img, cx, cy - 40);
  const uint8_t *bottom = pixel_at(&poly_img, cx, cy + 40);
  const uint8_t *left = pixel_at(&poly_img, cx - 60, cy);
  const uint8_t *right = pixel_at(&poly_img, cx + 60, cy);
  const uint8_t *inside = pixel_at(&poly_img, cx, cy);
  CHECK(top[0] > 240 && top[1] == 0 && top[2] == 0);
  CHECK(bottom[0] > 240 && bottom[1] == 0 && bottom[2] == 0);
  CHECK(left[0] > 240 && left[1] == 0 && left[2] == 0);
  CHECK(right[0] > 240 && right[1] == 0 && right[2] == 0);
  CHECK(inside[0] == 0 && inside[1] == 0 && inside[2] == 0);

  // Kuadratik Bézier eğrisi: tekil vs toplu çizim eşitliği ve tepe noktası.
  mt_renderer_batching(r, false);
  MtImage single = render_parabola(r, camera);
  CHECK(mt_renderer_stats(r).draw_calls == 32);
  mt_renderer_batching(r, true);
  MtImage batch = render_parabola(r, camera);
  CHECK(mt_renderer_stats(r).draw_calls == 1);
  CHECK(single.width == batch.width && single.height == batch.height);
  CHECK(memcmp(single.rgba, batch.rgba,
               (size_t)batch.width * batch.height * 4) == 0);

  // B(0.5) = (0, +40) -> ekran (cx, cy - 40) yeşil.
  // B(0.25) = (-40, +20) -> ekran (cx - 40, cy - 20) yeşil.
  // Kontrol noktası (0, +120) ve kiriş ortası (0, -40) siyah.
  const uint8_t *apex = pixel_at(&batch, cx, cy - 40);
  const uint8_t *quarter = pixel_at(&batch, cx - 40, cy - 20);
  const uint8_t *chord = pixel_at(&batch, cx, cy + 40);
  const uint8_t *ctrl = pixel_at(&batch, cx, 0);
  CHECK(apex[1] > 240 && apex[0] == 0 && apex[2] == 0);
  CHECK(quarter[1] > 240 && quarter[0] == 0 && quarter[2] == 0);
  CHECK(chord[0] == 0 && chord[1] == 0 && chord[2] == 0);
  CHECK(ctrl[0] == 0 && ctrl[1] == 0 && ctrl[2] == 0);

  // Ekran uzayı eğrisi hareketli kameradan etkilenmez.
  const MtCamera2 moved = {.position = {90, -50}, .radians = 0.8f, .zoom = 2};
  CHECK(mt_renderer_curve(r, moved,
                          (MtCurve2){.start = {20, 180},
                                     .control = {160, 20},
                                     .end = {300, 180},
                                     .color = {1, 1, 0, 1},
                                     .thickness = 8,
                                     .segments = 24,
                                     .screen_space = true}) == MT_SUCCESS);
  MtImage scr = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &scr) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1);
  // B(0.5) = (160, 100) sarı, kiriş (160, 180) siyah.
  const uint8_t *scr_apex = pixel_at(&scr, 160, 100);
  const uint8_t *scr_chord = pixel_at(&scr, 160, 180);
  CHECK(scr_apex[0] > 240 && scr_apex[1] > 240 && scr_apex[2] == 0);
  CHECK(scr_chord[0] == 0 && scr_chord[1] == 0 && scr_chord[2] == 0);

  mt_image_free(&poly_img);
  mt_image_free(&single);
  mt_image_free(&batch);
  mt_image_free(&scr);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == 0);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return 0;
}

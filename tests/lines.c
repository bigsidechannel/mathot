#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <string.h>

static const uint8_t *pixel_at(const MtImage *img, unsigned x, unsigned y) {
  CHECK(x < img->width && y < img->height);
  return img->rgba + ((size_t)y * img->width + x) * 4;
}

static MtImage render_world(MtRenderer *r, MtCamera2 camera) {
  MtLine2 lines[3] = {
      {.start = {-100, 0},
       .end = {100, 0},
       .color = {1, 0, 0, 1},
       .thickness = 8},
      {.start = {0, -80},
       .end = {0, 80},
       .color = {0, 1, 0, 0.5f},
       .thickness = 8},
      {.start = {-60, -60},
       .end = {60, 60},
       .color = {0, 0, 1, 1},
       .thickness = 6},
  };
  CHECK(mt_renderer_lines(r, camera, lines, 3) == MT_SUCCESS);
  // Çağıran diziyi sıfırlasa da kopyalanan komutlar korunmalı.
  for (unsigned i = 0; i < 3; ++i)
    lines[i] = (MtLine2){0};

  // Geçersiz ikinci öğe önceki kuyruğu bozmamalı.
  const MtLine2 bad[2] = {
      {.start = {0, 0}, .end = {10, 0}, .color = {1, 1, 1, 1}, .thickness = 2},
      {.start = {0, 0}, .end = {10, 0}, .color = {1, 1, 1, 1}, .thickness = 0},
  };
  CHECK(mt_renderer_lines(r, camera, bad, 2) == MT_ERROR_INVALID_ARGUMENT);

  MtImage image = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &image) == MT_SUCCESS);
  CHECK(image.rgba && image.width >= 240 && image.height >= 180);
  return image;
}

int main(void) {
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot lines",
                                          .width = 320,
                                          .height = 240},
                         &w) == MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);

  const MtCamera2 camera = {.zoom = 1};
  const MtLine2 valid = {
      .start = {0, 0}, .end = {10, 0}, .color = {1, 1, 1, 1}, .thickness = 2};

  // Girdi doğrulama kontrolleri.
  CHECK(mt_renderer_lines(NULL, camera, &valid, 1) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_lines(r, camera, NULL, 1) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_lines(r, camera, NULL, 0) == MT_SUCCESS);
  CHECK(mt_renderer_lines(r, (MtCamera2){.zoom = 0}, &valid, 1) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_lines(r, (MtCamera2){.zoom = NAN}, &valid, 1) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtLine2 nan_end = {
      .start = {0, 0}, .end = {NAN, 0}, .color = {1, 1, 1, 1}, .thickness = 2};
  const MtLine2 bad_color = {.start = {0, 0},
                             .end = {10, 0},
                             .color = {1.5f, 0, 0, 1},
                             .thickness = 2};
  CHECK(mt_renderer_lines(r, camera, &nan_end, 1) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_lines(r, camera, &bad_color, 1) ==
        MT_ERROR_INVALID_ARGUMENT);

  // Tekil ve toplu çizim piksel eşitliği.
  mt_renderer_batching(r, false);
  MtImage single = render_world(r, camera);
  CHECK(mt_renderer_stats(r).draw_calls == 3);
  mt_renderer_batching(r, true);
  MtImage batch = render_world(r, camera);
  CHECK(mt_renderer_stats(r).draw_calls == 1);
  CHECK(single.width == batch.width && single.height == batch.height);
  CHECK(memcmp(single.rgba, batch.rgba,
               (size_t)batch.width * batch.height * 4) == 0);

  const unsigned cx = batch.width / 2;
  const unsigned cy = batch.height / 2;

  // Yatay kırmızı çizgi üzeri ve dışı.
  const uint8_t *horiz = pixel_at(&batch, cx - 80, cy);
  CHECK(horiz[0] > 240 && horiz[1] == 0 && horiz[2] == 0);
  const uint8_t *empty = pixel_at(&batch, cx - 80, cy - 30);
  CHECK(empty[0] == 0 && empty[1] == 0 && empty[2] == 0);

  // Dikey yarı saydam yeşil çizgi.
  const uint8_t *vert = pixel_at(&batch, cx, cy - 60);
  CHECK(vert[0] == 0 && vert[1] > 100 && vert[2] == 0);

  // Çapraz mavi çizgi: dünya Y yukarı olduğundan (+40, +40) ekran üst-sağdır.
  const uint8_t *diag_tr = pixel_at(&batch, cx + 40, cy - 40);
  const uint8_t *diag_bl = pixel_at(&batch, cx - 40, cy + 40);
  const uint8_t *diag_off = pixel_at(&batch, cx + 40, cy + 40);
  CHECK(diag_tr[2] > 240 && diag_tr[0] == 0 && diag_tr[1] == 0);
  CHECK(diag_bl[2] > 240 && diag_bl[0] == 0 && diag_bl[1] == 0);
  CHECK(diag_off[0] == 0 && diag_off[1] == 0 && diag_off[2] == 0);

  // Merkezde mavi çizgi en üstte çizildiğinden mavi baskındır.
  const uint8_t *mid = pixel_at(&batch, cx, cy);
  CHECK(mid[2] > 240);

  // Ekran uzayı çapraz çizgisi (sol üstten sağa-aşağı) ve hareketli kamera.
  const MtCamera2 moved = {
      .position = {40, 0}, .radians = 1.57079632679f, .zoom = 1.5f};
  const MtLine2 screen_and_world[2] = {
      {.start = {0, 0},
       .end = {60, 0},
       .color = {1, 0, 0, 1},
       .thickness = 8,
       .screen_space = false},
      {.start = {20, 20},
       .end = {100, 60},
       .color = {1, 1, 0, 1},
       .thickness = 6,
       .screen_space = true},
  };
  CHECK(mt_renderer_lines(r, moved, screen_and_world, 2) == MT_SUCCESS);
  MtImage cam_img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &cam_img) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1);
  // Ekran çizgisinin ortası (60, 40) sarı, üst-sağ (100, 20) siyah olmalı.
  const uint8_t *scr_mid = pixel_at(&cam_img, 60, 40);
  const uint8_t *scr_off = pixel_at(&cam_img, 100, 20);
  CHECK(scr_mid[0] > 240 && scr_mid[1] > 240 && scr_mid[2] == 0);
  CHECK(scr_off[0] == 0 && scr_off[1] == 0 && scr_off[2] == 0);
  // Dünya çizgisi kamera (40,0) etrafında +90° döndüğü için (40,0) merkezde,
  // (0,0) noktası yukarıya (cy - 60 px), (60,0) aşağıya (cy + 30 px) taşınır.
  const uint8_t *world_mid =
      pixel_at(&cam_img, cam_img.width / 2, cam_img.height / 2);
  const uint8_t *world_up =
      pixel_at(&cam_img, cam_img.width / 2, cam_img.height / 2 - 45);
  const uint8_t *world_past =
      pixel_at(&cam_img, cam_img.width / 2, cam_img.height / 2 + 45);
  CHECK(world_mid[0] > 240 && world_mid[1] == 0 && world_mid[2] == 0);
  CHECK(world_up[0] > 240 && world_up[1] == 0 && world_up[2] == 0);
  CHECK(world_past[0] == 0 && world_past[1] == 0 && world_past[2] == 0);

  // Sıfır uzunluklu çizgi (start == end) kalınlık boyutunda nokta çizer.
  const MtLine2 dot_line = {
      .start = {0, 0}, .end = {0, 0}, .color = {0, 1, 1, 1}, .thickness = 10};
  CHECK(mt_renderer_lines(r, camera, &dot_line, 1) == MT_SUCCESS);
  MtImage dot_img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &dot_img) == MT_SUCCESS);
  const uint8_t *dot_mid =
      pixel_at(&dot_img, dot_img.width / 2, dot_img.height / 2);
  CHECK(dot_mid[0] == 0 && dot_mid[1] > 240 && dot_mid[2] > 240);
  mt_image_free(&dot_img);

  // Sprite ile karışık çizim sırası ve dahili beyaz doku sayaç ayrımı.
  uint8_t white_px[] = {255, 255, 255, 255};
  MtTexture tex = {0};
  CHECK(mt_texture_create(r, (MtImage){1, 1, white_px}, &tex) == MT_SUCCESS);
  const MtSprite bg_sprite = {
      .texture = tex, .center = {0, 0}, .size = {60, 60}, .tint = {1, 0, 0, 1}};
  const MtLine2 overlay_line = {.start = {-30, 0},
                                .end = {30, 0},
                                .color = {0, 0, 1, 0.5f},
                                .thickness = 10};
  CHECK(mt_renderer_sprites(r, camera, &bg_sprite, 1) == MT_SUCCESS);
  CHECK(mt_renderer_lines(r, camera, &overlay_line, 1) == MT_SUCCESS);
  MtImage mixed = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &mixed) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 2);
  const uint8_t *mix_mid = pixel_at(&mixed, mixed.width / 2, mixed.height / 2);
  CHECK(mix_mid[0] > 100 && mix_mid[1] == 0 && mix_mid[2] > 100);

  mt_image_free(&single);
  mt_image_free(&batch);
  mt_image_free(&cam_img);
  mt_image_free(&mixed);
  CHECK(mt_texture_release(r, tex) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == 1);

  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return 0;
}

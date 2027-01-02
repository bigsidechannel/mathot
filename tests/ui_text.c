#include <mathot/mathot.h>
#include "check.h"
#include <stdbool.h>

void mt_test_ui_font_gpu(MtRenderer *r);

static const uint8_t *pixel_at(const MtImage *img, unsigned x, unsigned y) {
  CHECK(x < img->width && y < img->height);
  return img->rgba + ((size_t)y * img->width + x) * 4;
}

static bool lit(const uint8_t *px) {
  return px[0] > 200 && px[1] > 200 && px[2] > 200;
}

static bool dark(const uint8_t *px) {
  return px[0] < 20 && px[1] < 20 && px[2] < 20;
}

static void wait_resize(MtWindow *w, MtRenderer *r, unsigned target_w,
                        unsigned target_h) {
  CHECK(mt_window_resize(w, (int)target_w, (int)target_h) == MT_SUCCESS);
  for (unsigned attempt = 0; attempt < 120; ++attempt) {
    MtEvent event;
    while (mt_window_poll(w, &event)) {
    }
    CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
    MtFrameStats stats = mt_renderer_stats(r);
    if (stats.width == target_w && stats.height == target_h)
      return;
    mt_delay_ms(10);
  }
}

static void check_responsive_panel(MtRenderer *r) {
  MtFrameStats stats = mt_renderer_stats(r);
  const float w = (float)stats.width;
  const float h = (float)stats.height;
  const MtRect vp = {0, 0, w, h};
  const MtVec2 panel_size = {140, 44};
  const MtVec2 margin = {16, 12};
  MtRect br = {0};
  CHECK(mt_ui_anchor_rect(vp, panel_size, MT_ALIGN_END, MT_ALIGN_END, margin,
                          &br) == MT_SUCCESS);

  const char *label = "Yörünge";
  MtVec2 text_size = {0};
  CHECK(mt_ui_text_measure(label, 2, &text_size) == MT_SUCCESS);
  MtRect text_box = {0};
  CHECK(mt_ui_anchor_rect(br, text_size, MT_ALIGN_CENTER, MT_ALIGN_CENTER,
                          (MtVec2){0, 0}, &text_box) == MT_SUCCESS);

  CHECK(mt_ui_rect(r, br, (MtColor){0, 0, 0.8f, 1}) == MT_SUCCESS);
  CHECK(mt_ui_text(r, (MtVec2){text_box.x, text_box.y}, 2, label,
                   (MtColor){1, 1, 1, 1}) == MT_SUCCESS);

  MtImage img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  CHECK(img.width == stats.width && img.height == stats.height);
  CHECK(mt_renderer_stats(r).draw_calls == 1);

  // Panel içi kenar mavi, kenar boşluğu siyah olmalı.
  const uint8_t *in_panel =
      pixel_at(&img, (unsigned)(br.x + 4), (unsigned)(br.y + 4));
  const uint8_t *outside = pixel_at(&img, img.width - 4, img.height - 4);
  CHECK(in_panel[2] > 180 && in_panel[0] < 20);
  CHECK(dark(outside));

  // Metin kutusu içinde beyaz pikseller bulunmalı.
  unsigned white_pixels = 0;
  for (unsigned y = (unsigned)text_box.y;
       y < (unsigned)(text_box.y + text_box.height); ++y) {
    for (unsigned x = (unsigned)text_box.x;
         x < (unsigned)(text_box.x + text_box.width); ++x) {
      if (lit(pixel_at(&img, x, y)))
        ++white_pixels;
    }
  }
  CHECK(white_pixels > 40);
  mt_image_free(&img);
}

int main(void) {
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot ui text",
                                          .width = 400,
                                          .height = 300},
                         &w) == MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);

  // 1. Türkçe diakritik piksel doğrulaması (scale = 2, karakter adımı = 12).
  // Dizinler: 0:I 1:İ 2:i 3:ı 4:C 5:Ç 6:S 7:Ş 8:G 9:Ğ 10:O 11:Ö 12:U 13:Ü
  const char *turkish = "IİiıCÇSŞGĞOÖUÜ";
  const unsigned x0 = 16, y0 = 20, s = 2, step = 6 * s;
  CHECK(mt_ui_text(r, (MtVec2){(float)x0, (float)y0}, (float)s, turkish,
                   (MtColor){1, 1, 1, 1}) == MT_SUCCESS);
  // Bozuk UTF-8 kuyruğu bozmamalı.
  CHECK(mt_ui_text(r, (MtVec2){(float)x0, (float)y0}, (float)s, "\xC3",
                   (MtColor){1, 0, 0, 1}) == MT_ERROR_INVALID_ARGUMENT);

  MtImage img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1);

  // I (0) üst nokta boş, İ (1) üst nokta dolu (sütun 2, satır 0).
  CHECK(dark(pixel_at(&img, x0 + 0 * step + 2 * s + 1, y0 + 1)));
  CHECK(lit(pixel_at(&img, x0 + 1 * step + 2 * s + 1, y0 + 1)));
  // i (2) üst nokta dolu, ı (3) üst nokta boş.
  CHECK(lit(pixel_at(&img, x0 + 2 * step + 2 * s + 1, y0 + 1)));
  CHECK(dark(pixel_at(&img, x0 + 3 * step + 2 * s + 1, y0 + 1)));
  // C (4) alt çengel boş, Ç (5) alt çengel dolu (sütun 2, satır 9).
  CHECK(dark(pixel_at(&img, x0 + 4 * step + 2 * s + 1, y0 + 9 * s + 1)));
  CHECK(lit(pixel_at(&img, x0 + 5 * step + 2 * s + 1, y0 + 9 * s + 1)));
  // S (6) alt çengel boş, Ş (7) alt çengel dolu.
  CHECK(dark(pixel_at(&img, x0 + 6 * step + 2 * s + 1, y0 + 9 * s + 1)));
  CHECK(lit(pixel_at(&img, x0 + 7 * step + 2 * s + 1, y0 + 9 * s + 1)));
  // G (8) üst breve boş, Ğ (9) üst breve dolu (sütun 2, satır 1).
  CHECK(dark(pixel_at(&img, x0 + 8 * step + 2 * s + 1, y0 + 1 * s + 1)));
  CHECK(lit(pixel_at(&img, x0 + 9 * step + 2 * s + 1, y0 + 1 * s + 1)));
  // O (10) ve U (12) çift nokta boş, Ö (11) ve Ü (13) dolu (sütun 1, satır 0).
  CHECK(dark(pixel_at(&img, x0 + 10 * step + 1 * s + 1, y0 + 1)));
  CHECK(lit(pixel_at(&img, x0 + 11 * step + 1 * s + 1, y0 + 1)));
  CHECK(dark(pixel_at(&img, x0 + 12 * step + 1 * s + 1, y0 + 1)));
  CHECK(lit(pixel_at(&img, x0 + 13 * step + 1 * s + 1, y0 + 1)));
  mt_image_free(&img);

  // 2. İki farklı pencere boyutunda sağ-alt panel ve ortalanmış Türkçe metin.
  check_responsive_panel(r);
  wait_resize(w, r, 640, 360);
  CHECK(mt_renderer_stats(r).width == 640 &&
        mt_renderer_stats(r).height == 360);
  check_responsive_panel(r);

  // 3. 09.05: Dar 160x80 kutuda sarilmis Turkce UTF-8 piksel siniri.
  const MtRect box = {24.0f, 32.0f, 160.0f, 80.0f};
  CHECK(mt_ui_text_wrapped(r, box, 1.0f,
                           "Çiftçi Ğürkan: İleri Şehir Özeti 45° uzun metin "
                           "satır sarma doğrulaması",
                           (MtColor){1, 1, 1, 1}) == MT_SUCCESS);
  CHECK(mt_ui_text_wrapped(r, box, 1.0f, "\xC3", (MtColor){1, 0, 0, 1}) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtImage wimg = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &wimg) == MT_SUCCESS);
  unsigned inside_lit = 0;
  unsigned outside_lit = 0;
  for (unsigned y = 0; y < wimg.height; ++y) {
    for (unsigned x = 0; x < wimg.width; ++x) {
      if (!lit(pixel_at(&wimg, x, y)))
        continue;
      if (x >= (unsigned)box.x && x < (unsigned)(box.x + box.width) &&
          y >= (unsigned)box.y && y < (unsigned)(box.y + box.height))
        ++inside_lit;
      else
        ++outside_lit;
    }
  }
  CHECK(inside_lit > 40 && outside_lit == 0);
  mt_image_free(&wimg);

  // 4. D19.6: Custom TTF font loading, glyph atlas, fallback & lifetime.
  mt_test_ui_font_gpu(r);

  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return 0;
}

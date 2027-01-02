#include "check.h"
#include "ttf_test_fixture.h"
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  unsigned x;
  unsigned y;
} PxCoord;

static const uint8_t *font_px(const MtImage *img, PxCoord pt) {
  CHECK(pt.x < img->width && pt.y < img->height);
  return img->rgba + ((size_t)pt.y * img->width + pt.x) * 4u;
}

static bool font_px_lit(const uint8_t *px) {
  return px[0] > 100 || px[1] > 100 || px[2] > 100;
}

static unsigned count_lit_in_box(const MtImage *img, MtRect box,
                                 unsigned *outside_out) {
  unsigned inside = 0u;
  unsigned outside = 0u;
  for (unsigned y = 0u; y < img->height; ++y) {
    for (unsigned x = 0u; x < img->width; ++x) {
      if (!font_px_lit(font_px(img, (PxCoord){x, y})))
        continue;
      if ((float)x >= box.x - 2.0f && (float)x <= box.x + box.width + 2.0f &&
          (float)y >= box.y - 2.0f && (float)y <= box.y + box.height + 2.0f)
        ++inside;
      else
        ++outside;
    }
  }
  if (outside_out)
    *outside_out = outside;
  return inside;
}

void mt_test_ui_font_gpu(MtRenderer *r) {
  TtfTestBuf full_ttf = {0};
  TtfTestBuf min_ttf = {0};
  CHECK(ttf_build_test_font(&full_ttf, true));
  CHECK(ttf_build_test_font(&min_ttf, false));

  MtFont *font = NULL;
  CHECK(mt_font_load_memory(full_ttf.data, full_ttf.len,
                            (MtFontConfig){.pixel_height = 24.0f},
                            &font) == MT_SUCCESS);
  CHECK(font != NULL);

  // 1. Custom TTF draw (ASCII + Turkish UTF-8 + multi-line), batched in 1 draw.
  const char *sample = "Merhaba Şehir\nÇĞİÖŞÜ 2027";
  MtVec2 measured = {0};
  CHECK(mt_font_measure(font, 1.0f, sample, &measured) == MT_SUCCESS);
  CHECK(measured.x > 100.0f && measured.y > 40.0f);

  const MtVec2 pos = {20.0f, 24.0f};
  CHECK(mt_ui_draw_text(r, font, pos, 1.0f, sample, (MtColor){1, 1, 1, 1}) ==
        MT_SUCCESS);

  // Error calls must NOT disturb the already-queued draw.
  CHECK(mt_ui_draw_text(r, font, pos, 1.0f, "\xC3", (MtColor){1, 0, 0, 1}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_draw_text(r, font, pos, 0.0f, "bad", (MtColor){1, 0, 0, 1}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_draw_text(r, font, pos, 1.0f, "bad", (MtColor){-1, 0, 0, 1}) ==
        MT_ERROR_INVALID_ARGUMENT);

  MtImage img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1u);
  unsigned outside = 0u;
  const unsigned inside = count_lit_in_box(
      &img, (MtRect){pos.x, pos.y, measured.x, measured.y}, &outside);
  CHECK(inside > 300u && outside == 0u);
  mt_image_free(&img);

  // 2. Missing glyph fallback: both .notdef glyph (full_ttf) and synthetic box
  // (min_ttf with empty .notdef and no '?').
  MtFont *min_font = NULL;
  CHECK(mt_font_load_memory(min_ttf.data, min_ttf.len,
                            (MtFontConfig){.pixel_height = 24.0f},
                            &min_font) == MT_SUCCESS);
  CHECK(!mt_font_has_glyph(font, 0x2603u));
  CHECK(!mt_font_has_glyph(min_font, 0x2603u));

  CHECK(mt_ui_draw_text(r, font, (MtVec2){24.0f, 30.0f}, 1.0f, "\xE2\x98\x83",
                        (MtColor){0, 1, 0, 1}) == MT_SUCCESS);
  CHECK(mt_ui_draw_text(r, min_font, (MtVec2){80.0f, 30.0f}, 1.0f,
                        "\xE2\x98\x83",
                        (MtColor){0, 0.8f, 1, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  const unsigned fb1 =
      count_lit_in_box(&img, (MtRect){20.0f, 24.0f, 32.0f, 36.0f}, NULL);
  const unsigned fb2 =
      count_lit_in_box(&img, (MtRect){76.0f, 24.0f, 32.0f, 36.0f}, NULL);
  CHECK(fb1 > 20u && fb2 > 20u);
  mt_image_free(&img);

  // 3. Wrapped custom TTF text stays inside target bounds.
  const MtRect wrap_box = {24.0f, 40.0f, 150.0f, 90.0f};
  CHECK(mt_ui_draw_text_wrapped(
            r, font, wrap_box, 1.0f,
            "Çiftçi Ğürkan uzun metin satır sarma doğrulaması 2027",
            (MtColor){1, 0.9f, 0.2f, 1}) == MT_SUCCESS);
  CHECK(mt_ui_draw_text_wrapped(r, font, (MtRect){0, 0, 100.0f, 4.0f}, 1.0f,
                                "too short", (MtColor){1, 1, 1, 1}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  unsigned wrap_out = 0u;
  const unsigned wrap_in = count_lit_in_box(&img, wrap_box, &wrap_out);
  CHECK(wrap_in > 200u && wrap_out == 0u);
  mt_image_free(&img);

  // 4. NULL font fallback renders byte-identical pixels to mt_ui_text.
  MtImage ref_img = {0};
  MtImage null_img = {0};
  CHECK(mt_ui_text(r, (MtVec2){16.0f, 16.0f}, 2.0f, "Yörünge",
                   (MtColor){1, 1, 1, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &ref_img) == MT_SUCCESS);
  CHECK(mt_ui_draw_text(r, NULL, (MtVec2){16.0f, 16.0f}, 2.0f, "Yörünge",
                        (MtColor){1, 1, 1, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &null_img) == MT_SUCCESS);
  CHECK(ref_img.width == null_img.width && ref_img.height == null_img.height);
  CHECK(memcmp(ref_img.rgba, null_img.rgba,
               (size_t)ref_img.width * ref_img.height * 4u) == 0);
  mt_image_free(&ref_img);
  mt_image_free(&null_img);

  // 5. Optional real system TTF sanity test if present on the runner.
  static const char *const sys_fonts[] = {
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
      "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Regular.ttf",
  };
  bool sys_tested = false;
  for (size_t i = 0u; i < sizeof(sys_fonts) / sizeof(sys_fonts[0]); ++i) {
    MtFont *sys_font = NULL;
    if (mt_font_load_file(sys_fonts[i], (MtFontConfig){.pixel_height = 22.0f},
                          &sys_font) == MT_SUCCESS) {
      CHECK(mt_ui_draw_text(r, sys_font, (MtVec2){16.0f, 20.0f}, 1.0f,
                            "Mathot C23 Şehir",
                            (MtColor){1, 1, 1, 1}) == MT_SUCCESS);
      CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
      const unsigned sys_lit =
          count_lit_in_box(&img, (MtRect){12.0f, 14.0f, 300.0f, 48.0f}, NULL);
      CHECK(sys_lit > 80u);
      mt_image_free(&img);
      mt_font_destroy(sys_font);
      sys_tested = true;
      break;
    }
  }

  // Normal destruction order: destroy fonts before main renderer.
  mt_font_destroy(min_font);
  mt_font_destroy(font);

  // 6. Reverse destruction order: destroy renderer BEFORE font (must detach
  // atlas cleanly with zero UAF / zero Vulkan leaks).
  MtWindow *w2 = NULL;
  MtRenderer *r2 = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot font lifetime",
                                          .width = 256,
                                          .height = 192},
                         &w2) == MT_SUCCESS);
  CHECK(mt_renderer_create(w2, &r2) == MT_SUCCESS);
  MtFont *late_font = NULL;
  CHECK(mt_font_load_memory(full_ttf.data, full_ttf.len,
                            (MtFontConfig){.pixel_height = 20.0f},
                            &late_font) == MT_SUCCESS);
  CHECK(mt_ui_draw_text(r2, late_font, (MtVec2){12.0f, 12.0f}, 1.0f, "Detach",
                        (MtColor){1, 1, 1, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_present(r2, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  mt_renderer_destroy(r2);
  mt_window_destroy(w2);
  // Destroying font AFTER its renderer is gone must be completely safe.
  mt_font_destroy(late_font);

  ttf_buf_free(&min_ttf);
  ttf_buf_free(&full_ttf);
  printf("UI_FONT_GPU_D196_OK sys_ttf=%d\n", sys_tested ? 1 : 0);
}

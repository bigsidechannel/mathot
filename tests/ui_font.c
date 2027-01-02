#include "check.h"
#include "ttf_test_fixture.h"
#include "ttf_validate.h"
#include <mathot/mathot.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void copy_u8(uint8_t *dst, const uint8_t *src, size_t n) {
  for (size_t i = 0u; i < n; ++i)
    dst[i] = src[i];
}

static void patch_u32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v >> 24u);
  p[1] = (uint8_t)((v >> 16u) & 0xFFu);
  p[2] = (uint8_t)((v >> 8u) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static void patch_u16(uint8_t *p, uint16_t v) {
  p[0] = (uint8_t)(v >> 8u);
  p[1] = (uint8_t)(v & 0xFFu);
}

static size_t find_table_off(const TtfTestBuf *buf, uint32_t tag) {
  if (!buf || buf->len < 12u)
    return 0u;
  const uint8_t *ttf = buf->data;
  const uint16_t n = (uint16_t)(((unsigned)ttf[4] << 8u) | (unsigned)ttf[5]);
  for (uint16_t i = 0u; i < n; ++i) {
    const size_t rec = 12u + (size_t)i * 16u;
    const uint32_t t =
        ((uint32_t)ttf[rec] << 24u) | ((uint32_t)ttf[rec + 1u] << 16u) |
        ((uint32_t)ttf[rec + 2u] << 8u) | (uint32_t)ttf[rec + 3u];
    if (t == tag) {
      return (size_t)(((uint32_t)ttf[rec + 8u] << 24u) |
                      ((uint32_t)ttf[rec + 9u] << 16u) |
                      ((uint32_t)ttf[rec + 10u] << 8u) |
                      (uint32_t)ttf[rec + 11u]);
    }
  }
  return 0u;
}

static void test_ttf_validator(const TtfTestBuf *valid) {
  CHECK(mt_ttf_validate(valid->data, valid->len));
  CHECK(!mt_ttf_validate(NULL, valid->len));
  CHECK(!mt_ttf_validate(valid->data, 0u));
  CHECK(!mt_ttf_validate(valid->data, 11u));
  CHECK(!mt_ttf_validate(valid->data, (size_t)MT_FONT_MAX_BYTES + 1u));
  CHECK(!mt_ttf_validate(valid->data, valid->len / 2u));

  // Corrupt mutations must all be rejected cleanly without OOB reads.
  uint8_t *mut = malloc(valid->len);
  CHECK(mut != NULL);

  // 1. Bad SFNT magic (OTTO / garbage).
  copy_u8(mut, valid->data, valid->len);
  patch_u32(mut, 0x4F54544Fu);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 2. Zero tables & excessive tables.
  copy_u8(mut, valid->data, valid->len);
  patch_u16(mut + 4u, 0u);
  CHECK(!mt_ttf_validate(mut, valid->len));
  patch_u16(mut + 4u, 65u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 3. Table offset past EOF & overflow.
  copy_u8(mut, valid->data, valid->len);
  patch_u32(mut + 12u + 8u, 0xFFFFFFF0u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 4. Bad head magic, zero unitsPerEm, invalid indexToLocFormat.
  const size_t head_off = find_table_off(valid, 0x68656164u);
  CHECK(head_off > 0u);
  copy_u8(mut, valid->data, valid->len);
  patch_u32(mut + head_off + 12u, 0xDEADBEEFu);
  CHECK(!mt_ttf_validate(mut, valid->len));
  copy_u8(mut, valid->data, valid->len);
  patch_u16(mut + head_off + 18u, 0u);
  CHECK(!mt_ttf_validate(mut, valid->len));
  copy_u8(mut, valid->data, valid->len);
  patch_u16(mut + head_off + 50u, 2u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 5. Non-monotonic loca offset.
  const size_t loca_off = find_table_off(valid, 0x6C6F6361u);
  CHECK(loca_off > 0u);
  copy_u8(mut, valid->data, valid->len);
  patch_u16(mut + loca_off, 500u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 6. Out-of-bounds cmap subtable offset.
  const size_t cmap_off = find_table_off(valid, 0x636D6170u);
  CHECK(cmap_off > 0u);
  copy_u8(mut, valid->data, valid->len);
  patch_u32(mut + cmap_off + 8u, 999999u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 7. Corrupt glyf endPtsOfContours past point count / glyph length.
  const size_t glyf_off = find_table_off(valid, 0x676C7966u);
  CHECK(glyf_off > 0u);
  copy_u8(mut, valid->data, valid->len);
  patch_u16(mut + glyf_off + 10u, 999u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  // 8. Corrupt kern pair count overflow.
  const size_t kern_off = find_table_off(valid, 0x6B65726Eu);
  CHECK(kern_off > 0u);
  copy_u8(mut, valid->data, valid->len);
  patch_u16(mut + kern_off + 10u, 5000u);
  CHECK(!mt_ttf_validate(mut, valid->len));

  free(mut);
}

int main(void) {
  TtfTestBuf valid = {0};
  CHECK(ttf_build_test_font(&valid, true));
  test_ttf_validator(&valid);

  // Embedded headless text measurement must remain intact in all builds.
  MtVec2 emb_sz = {0};
  CHECK(mt_ui_text_measure("Çığlık 45°", 1.0f, &emb_sz) == MT_SUCCESS);
  CHECK(emb_sz.x > 0.0f && emb_sz.y > 0.0f);

#ifndef MATHOT_HAS_GRAPHICS
  // Headless build: custom font API cleanly returns MT_ERROR_UNSUPPORTED and
  // preserves all caller outputs.
  MtFont *sentinel_font = (MtFont *)(uintptr_t)0x1234u;
  MtFont *font_out = sentinel_font;
  const MtFontConfig cfg24 = {.pixel_height = 24.0f};
  CHECK(mt_font_load_file("missing.ttf", cfg24, &font_out) ==
        MT_ERROR_UNSUPPORTED);
  CHECK(font_out == sentinel_font);
  CHECK(mt_font_load_memory(valid.data, valid.len, cfg24, &font_out) ==
        MT_ERROR_UNSUPPORTED);
  CHECK(font_out == sentinel_font);

  MtFontMetrics m = {.pixel_height = 77.0f, .line_height = 88.0f};
  CHECK(mt_font_metrics(NULL, &m) == MT_ERROR_UNSUPPORTED);
  CHECK(m.pixel_height == 77.0f && m.line_height == 88.0f);

  MtVec2 sz = {12.5f, 34.5f};
  CHECK(mt_font_measure(NULL, 1.0f, "Hello", &sz) == MT_ERROR_UNSUPPORTED);
  CHECK(sz.x == 12.5f && sz.y == 34.5f);

  CHECK(!mt_font_has_glyph(NULL, 'A'));
  mt_font_destroy(NULL);
  puts("UI_FONT_HEADLESS_OK");
#else
  // Graphics build: full CPU-side load, metrics, measure, fallback, error
  // paths.
  MtFont *sentinel_font = (MtFont *)(uintptr_t)0x1234u;
  MtFont *out = sentinel_font;

  const MtFontConfig cfg24 = {.pixel_height = 24.0f};
  // Invalid memory load arguments preserve output.
  CHECK(mt_font_load_memory(NULL, valid.len, cfg24, &out) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory(valid.data, 0u, cfg24, &out) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory(valid.data, valid.len,
                            (MtFontConfig){.pixel_height = 0.0f},
                            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory(valid.data, valid.len,
                            (MtFontConfig){.pixel_height = -4.0f},
                            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory(valid.data, valid.len,
                            (MtFontConfig){.pixel_height = NAN},
                            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory(
            valid.data, valid.len,
            (MtFontConfig){.pixel_height =
                               (float)MT_FONT_MAX_PIXEL_HEIGHT + 1.0f},
            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory("not a ttf", 9u, cfg24, &out) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_memory(valid.data, valid.len, cfg24, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);

  // Valid memory load + metrics + glyph coverage + measurement.
  MtFont *font = NULL;
  CHECK(mt_font_load_memory(valid.data, valid.len, cfg24, &font) == MT_SUCCESS);
  CHECK(font != NULL);

  MtFontMetrics metrics = {0};
  CHECK(mt_font_metrics(font, &metrics) == MT_SUCCESS);
  CHECK(fabsf(metrics.pixel_height - 24.0f) < 0.01f);
  CHECK(metrics.ascent > 0.0f && metrics.descent < 0.0f);
  CHECK(metrics.line_height > metrics.pixel_height);
  CHECK(mt_font_metrics(font, NULL) == MT_ERROR_INVALID_ARGUMENT);

  CHECK(mt_font_has_glyph(font, 'A'));
  CHECK(mt_font_has_glyph(font, 0x0130u));  // İ
  CHECK(mt_font_has_glyph(font, 0x011Eu));  // Ğ
  CHECK(!mt_font_has_glyph(font, 0x2603u)); // Missing snowman glyph

  // Measurement: empty, single-line, multi-line, kerning, missing glyph, UTF-8
  // error.
  MtVec2 sz = {99.0f, 99.0f};
  CHECK(mt_font_measure(font, 1.0f, "", &sz) == MT_SUCCESS);
  CHECK(sz.x == 0.0f && sz.y == 0.0f);

  MtVec2 sz_single = {0};
  MtVec2 sz_multi = {0};
  CHECK(mt_font_measure(font, 1.0f, "Merhaba Şehir", &sz_single) == MT_SUCCESS);
  CHECK(sz_single.x > 80.0f && sz_single.y >= 24.0f);
  CHECK(mt_font_measure(font, 1.0f, "Satır 1\nSatır 2", &sz_multi) ==
        MT_SUCCESS);
  CHECK(sz_multi.y > sz_single.y + metrics.line_height * 0.9f);

  // Kerning pair ('A', 'V') reduces width compared to ('A', 'A').
  MtVec2 sz_aa = {0};
  MtVec2 sz_av = {0};
  CHECK(mt_font_measure(font, 1.0f, "AA", &sz_aa) == MT_SUCCESS);
  CHECK(mt_font_measure(font, 1.0f, "AV", &sz_av) == MT_SUCCESS);
  CHECK(sz_av.x < sz_aa.x - 1.0f);

  // Missing glyph still measures to a positive fallback width.
  MtVec2 sz_missing = {0};
  CHECK(mt_font_measure(font, 1.0f, "\xE2\x98\x83", &sz_missing) == MT_SUCCESS);
  CHECK(sz_missing.x > 4.0f && sz_missing.y >= 24.0f);

  // Invalid UTF-8 and invalid scale preserve output.
  MtVec2 keep = {42.0f, 24.0f};
  CHECK(mt_font_measure(font, 1.0f, "\xC3", &keep) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(keep.x == 42.0f && keep.y == 24.0f);
  CHECK(mt_font_measure(font, 0.0f, "Hi", &keep) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(keep.x == 42.0f && keep.y == 24.0f);
  CHECK(mt_font_measure(font, NAN, "Hi", &keep) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(keep.x == 42.0f && keep.y == 24.0f);

  // NULL font fallback matches embedded 5x11 font.
  MtFontMetrics emb_m = {0};
  MtVec2 emb_via_font = {0};
  CHECK(mt_font_metrics(NULL, &emb_m) == MT_SUCCESS);
  CHECK(emb_m.pixel_height == 11.0f && emb_m.line_height == 13.0f);
  CHECK(mt_font_has_glyph(NULL, 'A'));
  CHECK(mt_font_has_glyph(NULL, 0x011Eu));
  CHECK(!mt_font_has_glyph(NULL, 0x2603u));
  CHECK(mt_font_measure(NULL, 1.0f, "Çığlık 45°", &emb_via_font) == MT_SUCCESS);
  CHECK(emb_via_font.x == emb_sz.x && emb_via_font.y == emb_sz.y);

  // File load: missing file, invalid path, corrupt file, and valid file.
  out = sentinel_font;
  CHECK(mt_font_load_file("", cfg24, &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);
  CHECK(mt_font_load_file("definitely_missing_mathot_font.ttf", cfg24, &out) ==
        MT_ERROR_IO);
  CHECK(out == sentinel_font);

  const char *tmp_good = "mathot_test_font_good.ttf";
  const char *tmp_bad = "mathot_test_font_bad.ttf";
  FILE *fp = fopen(tmp_good, "wb");
  CHECK(fp != NULL);
  CHECK(fwrite(valid.data, 1u, valid.len, fp) == valid.len);
  fclose(fp);

  fp = fopen(tmp_bad, "wb");
  CHECK(fp != NULL);
  CHECK(fwrite("corrupt-ttf", 1u, 11u, fp) == 11u);
  fclose(fp);

  out = sentinel_font;
  CHECK(mt_font_load_file(tmp_bad, cfg24, &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel_font);

  MtFont *file_font = NULL;
  CHECK(mt_font_load_file(tmp_good, cfg24, &file_font) == MT_SUCCESS);
  CHECK(file_font != NULL);
  MtVec2 sz_file = {0};
  CHECK(mt_font_measure(file_font, 1.0f, "Merhaba Şehir", &sz_file) ==
        MT_SUCCESS);
  CHECK(fabsf(sz_file.x - sz_single.x) < 0.01f &&
        fabsf(sz_file.y - sz_single.y) < 0.01f);

  mt_font_destroy(file_font);
  mt_font_destroy(font);
  mt_font_destroy(NULL);
  remove(tmp_good);
  remove(tmp_bad);
  puts("UI_FONT_GRAPHICS_CPU_OK");
#endif

  ttf_buf_free(&valid);
  return 0;
}

#include <assert.h>
#include <math.h>
#include <mathot/soft2d.h>
#include <string.h>

static void test_blends_and_primitives(void) {
  MtSoft2D *fb = NULL;
  assert(mt_soft2d_create(64, 48, &fb) == MT_SUCCESS && fb != NULL);
  assert(mt_soft2d_width(fb) == 64 && mt_soft2d_height(fb) == 48);

  const MtSoft2DColor bg = {10, 20, 30, 255};
  assert(mt_soft2d_clear(fb, bg) == MT_SUCCESS);
  assert(mt_soft2d_draw_calls(fb) == 0);
  const uint8_t *px = mt_soft2d_pixels(fb);
  assert(px[0] == 10 && px[1] == 20 && px[2] == 30 && px[3] == 255);

  /* Fill rect + opaque alpha blend. */
  assert(mt_soft2d_fill_rect(fb, (MtVec2){4.0f, 4.0f}, (MtVec2){10.0f, 10.0f},
                             (MtSoft2DColor){200, 50, 20, 255},
                             MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  const size_t idx = ((size_t)6 * 64 + 6) * 4;
  assert(px[idx] == 200 && px[idx + 1] == 50 && px[idx + 2] == 20);

  /* Additive blend clamps at 255. */
  assert(mt_soft2d_fill_rect(fb, (MtVec2){4.0f, 4.0f}, (MtVec2){4.0f, 4.0f},
                             (MtSoft2DColor){100, 240, 10, 255},
                             MT_SOFT2D_BLEND_ADDITIVE) == MT_SUCCESS);
  assert(px[idx] == 255 && px[idx + 1] == 255 && px[idx + 2] == 30);

  /* Multiply blend modulates existing channels. */
  assert(mt_soft2d_fill_rect(fb, (MtVec2){16.0f, 4.0f}, (MtVec2){4.0f, 4.0f},
                             (MtSoft2DColor){200, 100, 50, 255},
                             MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  assert(mt_soft2d_fill_rect(fb, (MtVec2){16.0f, 4.0f}, (MtVec2){4.0f, 4.0f},
                             (MtSoft2DColor){128, 255, 0, 255},
                             MT_SOFT2D_BLEND_MULTIPLY) == MT_SUCCESS);
  const size_t midx = ((size_t)5 * 64 + 17) * 4;
  assert(px[midx] >= 99 && px[midx] <= 101 && px[midx + 1] == 100 &&
         px[midx + 2] == 0);

  /* Zero-alpha draw leaves destination untouched. */
  assert(mt_soft2d_fill_rect(fb, (MtVec2){16.0f, 4.0f}, (MtVec2){4.0f, 4.0f},
                             (MtSoft2DColor){255, 0, 255, 0},
                             MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  assert(px[midx + 1] == 100 && px[midx + 2] == 0);

  /* Stroke rect outline leaves interior untouched. */
  assert(mt_soft2d_clear(fb, bg) == MT_SUCCESS);
  assert(mt_soft2d_stroke_rect(fb, (MtVec2){10.0f, 10.0f}, (MtVec2){8.0f, 6.0f},
                               (MtSoft2DColor){250, 240, 230, 255}) ==
         MT_SUCCESS);
  const size_t edge_idx = ((size_t)10 * 64 + 12) * 4;
  const size_t inner_idx = ((size_t)12 * 64 + 12) * 4;
  assert(px[edge_idx] == 250 && px[inner_idx] == 10);
  assert(mt_soft2d_stroke_rect(fb, (MtVec2){1.0f, 1.0f}, (MtVec2){0.0f, 0.0f},
                               (MtSoft2DColor){255, 0, 0, 255}) == MT_SUCCESS);

  /* Fill circle. */
  assert(mt_soft2d_fill_circle(fb, (MtVec2){32.0f, 24.0f}, 6.0f,
                               (MtSoft2DColor){0, 220, 180, 255},
                               MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  const size_t cidx = ((size_t)24 * 64 + 32) * 4;
  assert(px[cidx + 1] == 220 && px[cidx + 2] == 180);

  /* Draw line (in-bounds and huge off-screen Liang-Barsky clipped). */
  assert(mt_soft2d_draw_line(fb, (MtVec2){0.0f, 0.0f}, (MtVec2){15.0f, 0.0f},
                             (MtSoft2DColor){255, 255, 255, 255}) ==
         MT_SUCCESS);
  assert(px[0] == 255 && px[4] == 255);
  assert(mt_soft2d_draw_line(fb, (MtVec2){-1.0e8f, 2.0f},
                             (MtVec2){1.0e8f, 2.0f},
                             (MtSoft2DColor){12, 240, 34, 255}) == MT_SUCCESS);
  const size_t lidx = ((size_t)2 * 64 + 32) * 4;
  assert(px[lidx] == 12 && px[lidx + 1] == 240 && px[lidx + 2] == 34);
  assert(mt_soft2d_draw_line(fb, (MtVec2){-1.0e7f, -50.0f},
                             (MtVec2){1.0e7f, -50.0f},
                             (MtSoft2DColor){255, 0, 0, 255}) == MT_SUCCESS);

  /* Blit 2x2 sprite with tint AND sub-pixel fractional dst_pos (UBSan check).
   */
  const uint8_t sprite[16] = {
      255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255,
  };
  assert(mt_soft2d_blit_rgba(fb, (MtSoft2DBlit){
                                     .src_rgba = sprite,
                                     .src_w = 2,
                                     .src_h = 2,
                                     .dst_pos = {40.5f, 2.5f},
                                     .dst_size = {4.0f, 4.0f},
                                     .tint = {255, 255, 255, 255},
                                     .blend = MT_SOFT2D_BLEND_ALPHA,
                                 }) == MT_SUCCESS);
  /* Pixel (41, 3) has center (41.5, 3.5) -> top-left red texel (0, 0). */
  const size_t sidx = ((size_t)3 * 64 + 41) * 4;
  assert(px[sidx] == 255 && px[sidx + 1] == 0 && px[sidx + 2] == 0);
  /* Pixel (43, 5) has center (43.5, 5.5) -> bottom-right white texel (1, 1). */
  const size_t sidx2 = ((size_t)5 * 64 + 43) * 4;
  assert(px[sidx2] == 255 && px[sidx2 + 1] == 255 && px[sidx2 + 2] == 255);

  /* Huge off-screen rect, circle, blit, and text do not overflow or crash. */
  assert(mt_soft2d_fill_rect(fb, (MtVec2){-1.0e12f, -1.0e12f},
                             (MtVec2){10.0f, 10.0f}, bg,
                             MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  assert(mt_soft2d_fill_circle(fb, (MtVec2){1.0e12f, 1.0e12f}, 5.0f, bg,
                               MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  assert(mt_soft2d_blit_rgba(fb, (MtSoft2DBlit){
                                     .src_rgba = sprite,
                                     .src_w = 2,
                                     .src_h = 2,
                                     .dst_pos = {-1.0e9f, -1.0e9f},
                                     .dst_size = {4.0f, 4.0f},
                                     .tint = {255, 255, 255, 255},
                                     .blend = MT_SOFT2D_BLEND_ALPHA,
                                 }) == MT_SUCCESS);
  assert(mt_soft2d_draw_text(fb, (MtVec2){-1.0e9f, 10.0f}, 1,
                             (MtSoft2DColor){255, 255, 255, 255},
                             "OFFSCREEN") == MT_SUCCESS);

  /* Text rendering. */
  assert(mt_soft2d_draw_text(fb, (MtVec2){2.0f, 36.0f}, 1,
                             (MtSoft2DColor){255, 240, 100, 255},
                             "HP:99") == MT_SUCCESS);
  assert(mt_soft2d_draw_calls(fb) >= 10);

  mt_soft2d_destroy(fb);
}

static void test_invalid_arguments(void) {
  MtSoft2D *fb = NULL;
  assert(mt_soft2d_create(0, 10, &fb) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_create(10, 0, &fb) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_create(4097, 10, &fb) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_create(16, 16, NULL) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_pixels(NULL) == NULL);
  assert(mt_soft2d_width(NULL) == 0);
  assert(mt_soft2d_height(NULL) == 0);
  assert(mt_soft2d_draw_calls(NULL) == 0);
  mt_soft2d_destroy(NULL);

  assert(mt_soft2d_create(16, 16, &fb) == MT_SUCCESS);
  const MtSoft2DColor white = {255, 255, 255, 255};
  const uint8_t px4[4] = {255, 255, 255, 255};
  assert(mt_soft2d_fill_rect(fb, (MtVec2){NAN, 0.0f}, (MtVec2){4.0f, 4.0f},
                             white, MT_SOFT2D_BLEND_ALPHA) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_fill_rect(fb, (MtVec2){0.0f, 0.0f}, (MtVec2){-1.0f, 4.0f},
                             white, MT_SOFT2D_BLEND_ALPHA) ==
         MT_ERROR_INVALID_ARGUMENT);
  MtSoft2DBlend bad_blend = MT_SOFT2D_BLEND_ALPHA;
  const int raw_bad_blend = 99;
  memcpy(&bad_blend, &raw_bad_blend, sizeof(bad_blend));
  assert(mt_soft2d_fill_rect(fb, (MtVec2){0.0f, 0.0f}, (MtVec2){4.0f, 4.0f},
                             white, bad_blend) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_stroke_rect(fb, (MtVec2){INFINITY, 0.0f},
                               (MtVec2){4.0f, 4.0f},
                               white) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_fill_circle(fb, (MtVec2){4.0f, 4.0f}, -1.0f, white,
                               MT_SOFT2D_BLEND_ALPHA) ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_draw_line(fb, (MtVec2){0.0f, 0.0f}, (MtVec2){NAN, 1.0f},
                             white) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_blit_rgba(fb, (MtSoft2DBlit){
                                     .src_rgba = px4,
                                     .src_w = 1,
                                     .src_h = 1,
                                     .dst_pos = {NAN, 0.0f},
                                     .dst_size = {2.0f, 2.0f},
                                     .tint = white,
                                     .blend = MT_SOFT2D_BLEND_ALPHA,
                                 }) == MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_draw_text(fb, (MtVec2){NAN, 0.0f}, 1, white, "A") ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_draw_text(fb, (MtVec2){0.0f, 0.0f}, 0, white, "A") ==
         MT_ERROR_INVALID_ARGUMENT);
  assert(mt_soft2d_draw_text(fb, (MtVec2){0.0f, 0.0f}, 65, white, "A") ==
         MT_ERROR_INVALID_ARGUMENT);
  mt_soft2d_destroy(fb);
}

int main(void) {
  test_blends_and_primitives();
  test_invalid_arguments();
  return 0;
}

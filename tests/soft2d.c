#include <assert.h>
#include <mathot/soft2d.h>

int main(void) {
  MtSoft2D *fb = NULL;
  assert(mt_soft2d_create(64, 48, &fb) == MT_SUCCESS && fb != NULL);
  assert(mt_soft2d_width(fb) == 64 && mt_soft2d_height(fb) == 48);

  const MtSoft2DColor bg = {10, 20, 30, 255};
  assert(mt_soft2d_clear(fb, bg) == MT_SUCCESS);
  const uint8_t *px = mt_soft2d_pixels(fb);
  assert(px[0] == 10 && px[1] == 20 && px[2] == 30 && px[3] == 255);

  /* Fill rect + additive blend. */
  assert(mt_soft2d_fill_rect(fb, 4.0f, 4.0f, 10.0f, 10.0f,
                             (MtSoft2DColor){200, 50, 20, 255},
                             MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  const size_t idx = (6U * 64U + 6U) * 4U;
  assert(px[idx] == 200 && px[idx + 1] == 50 && px[idx + 2] == 20);

  assert(mt_soft2d_fill_circle(fb, 32.0f, 24.0f, 6.0f,
                               (MtSoft2DColor){0, 220, 180, 255},
                               MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  const size_t cidx = (24U * 64U + 32U) * 4U;
  assert(px[cidx + 1] == 220 && px[cidx + 2] == 180);

  assert(mt_soft2d_draw_line(fb, 0.0f, 0.0f, 15.0f, 0.0f,
                             (MtSoft2DColor){255, 255, 255, 255}) == MT_SUCCESS);
  assert(px[0] == 255 && px[4] == 255);

  /* Blit 2x2 sprite with tint. */
  const uint8_t sprite[16] = {
      255, 255, 255, 255, 255, 255, 255, 255,
      255, 255, 255, 255, 255, 255, 255, 255,
  };
  assert(mt_soft2d_blit_rgba(fb, sprite, 2, 2, 40.0f, 2.0f, 4.0f, 4.0f,
                             (MtSoft2DColor){128, 64, 32, 255},
                             MT_SOFT2D_BLEND_ALPHA) == MT_SUCCESS);
  const size_t sidx = (3U * 64U + 41U) * 4U;
  assert(px[sidx] == 128 && px[sidx + 1] == 64 && px[sidx + 2] == 32);

  /* Text rendering. */
  assert(mt_soft2d_draw_text(fb, 2.0f, 36.0f, 1,
                             (MtSoft2DColor){255, 240, 100, 255},
                             "HP:99") == MT_SUCCESS);
  assert(mt_soft2d_draw_calls(fb) >= 5);

  mt_soft2d_destroy(fb);
  return 0;
}

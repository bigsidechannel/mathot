#ifndef MATHOT_SOFT2D_H
#define MATHOT_SOFT2D_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file soft2d.h
 * @brief Pure C23 software 2D RGBA8 renderer backend for headless/CPU
 * verification and WebAssembly Canvas2D output without Vulkan or C++.
 */

typedef struct MtSoft2D MtSoft2D;

/** @brief 8-bit RGBA color. */
typedef struct {
  uint8_t r;
  uint8_t g;
  uint8_t b;
  uint8_t a;
} MtSoft2DColor;

/** @brief Blend modes matching the 2D graphics pipeline. */
typedef enum {
  MT_SOFT2D_BLEND_ALPHA = 0,
  MT_SOFT2D_BLEND_ADDITIVE = 1,
  MT_SOFT2D_BLEND_MULTIPLY = 2,
} MtSoft2DBlend;

/** @brief Create an RGBA8 framebuffer of size width x height. */
MtResult mt_soft2d_create(uint32_t width, uint32_t height, MtSoft2D **out);

/** @brief Destroy framebuffer and release memory. NULL is a no-op. */
void mt_soft2d_destroy(MtSoft2D *fb);

/** @brief Clear entire framebuffer to solid RGBA color and reset draw_calls. */
MtResult mt_soft2d_clear(MtSoft2D *fb, MtSoft2DColor color);

/** @brief Fill an axis-aligned rectangle in pixel coordinates. */
MtResult mt_soft2d_fill_rect(MtSoft2D *fb, float x, float y, float w, float h,
                             MtSoft2DColor color, MtSoft2DBlend blend);

/** @brief Draw a 1px rectangle outline in pixel coordinates. */
MtResult mt_soft2d_stroke_rect(MtSoft2D *fb, float x, float y, float w, float h,
                               MtSoft2DColor color);

/** @brief Fill a 2D circle in pixel coordinates. */
MtResult mt_soft2d_fill_circle(MtSoft2D *fb, float cx, float cy, float radius,
                               MtSoft2DColor color, MtSoft2DBlend blend);

/** @brief Draw a 2D line segment using Bresenham rasterization. */
MtResult mt_soft2d_draw_line(MtSoft2D *fb, float x0, float y0, float x1,
                             float y1, MtSoft2DColor color);

/** @brief Blit an RGBA8 sprite with nearest scaling, tint, and blend mode. */
MtResult mt_soft2d_blit_rgba(MtSoft2D *fb, const uint8_t *src_rgba,
                             uint32_t src_w, uint32_t src_h, float dst_x,
                             float dst_y, float dst_w, float dst_h,
                             MtSoft2DColor tint, MtSoft2DBlend blend);

/** @brief Draw ASCII HUD text with built-in 5x7 bitmap font. */
MtResult mt_soft2d_draw_text(MtSoft2D *fb, float x, float y, int scale,
                             MtSoft2DColor color, const char *text);

/** @brief Read-only pointer to packed RGBA8 pixel data (width * height * 4). */
const uint8_t *mt_soft2d_pixels(const MtSoft2D *fb);

/** @brief Framebuffer width, height, and draw call count since last clear. */
uint32_t mt_soft2d_width(const MtSoft2D *fb);
uint32_t mt_soft2d_height(const MtSoft2D *fb);
uint32_t mt_soft2d_draw_calls(const MtSoft2D *fb);

#endif

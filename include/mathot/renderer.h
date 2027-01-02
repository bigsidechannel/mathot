#ifndef MATHOT_RENDERER_H
#define MATHOT_RENDERER_H
#include <mathot/window.h>
#include <mathot/math2.h>
#include <mathot/image.h>
#include <stddef.h>

/** @file renderer.h
 * @brief Single-window drawing interface. Used on the main thread.
 */

/** @brief Renderer owning GPU resources. */
typedef struct MtRenderer MtRenderer;

/** @brief Linear RGBA. Each component is in [0, 1]. */
typedef struct {
  float r; /**< Red. */
  float g; /**< Green. */
  float b; /**< Blue. */
  float a; /**< Opacity. */
} MtColor;

/** @brief Total presented frames and pixel dimensions of the last configured
 * surface. */
typedef struct {
  uint64_t frames;             /**< Total presented frames. */
  uint64_t textures_destroyed; /**< Total destroyed textures. */
  unsigned width;              /**< Surface width (pixels). */
  unsigned height;             /**< Surface height (pixels). */
  unsigned draw_calls;         /**< Draw call count of the last frame. */
} MtFrameStats;

/**
 * @brief Opens a renderer supporting Vulkan 1.3.
 * @param window Open window that outlives the renderer.
 * @param out Address taking renderer ownership on success. Released with
 * mt_renderer_destroy.
 * @return MT_SUCCESS or an invalid input, allocation, support, or driver
 * error. On error the output is unchanged.
 */
MtResult mt_renderer_create(MtWindow *window, MtRenderer **out);

/** @brief Waits for the GPU and releases the renderer. NULL is a no-op. */
void mt_renderer_destroy(MtRenderer *renderer);

/** @brief Presents a frame with a linear background color on an open
 * renderer.
 * Skips the frame on a minimized or temporarily unavailable surface. In the
 * MT_SUCCESS case, distinguish presentation with mt_renderer_stats. Fix
 * invalid input and retry. On a driver error release the renderer.
 */
MtResult mt_renderer_present(MtRenderer *renderer, MtColor clear);

/** @brief Returns a copy of the last counters. All zero for NULL. */
MtFrameStats mt_renderer_stats(const MtRenderer *renderer);
/** @brief Renderer-specific texture identifier. Zero is invalid. */
typedef struct {
  uint64_t id; /**< Renderer-specific identifier, zero is invalid. */
} MtTexture;

/** @brief Copies the image to the GPU. Pixel memory is borrowed only for the
 * call.
 * Dimensions are positive. The address provides at least 4 × width × height
 * bytes. On success out takes the new identifier. Released with
 * mt_texture_release. Invalid input, allocation, or driver error leaves the
 * output unchanged.
 */
MtResult mt_texture_create(MtRenderer *renderer, MtImage image, MtTexture *out);

/** @brief Immediately invalidates a live identifier. Pending work keeps the
 * resource alive.
 * Success returns MT_SUCCESS, an invalid identifier returns
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_texture_release(MtRenderer *renderer, MtTexture texture);

/** @brief Selects the texture filling the window on the next frame. The last
 * request wins. An invalid identifier preserves the previous request and
 * returns an error.
 */
MtResult mt_renderer_background(MtRenderer *renderer, MtTexture texture);

/** @brief Releases the unsubmitted frame and its retained resources. NULL is
 * a no-op.
 */
void mt_renderer_cancel(MtRenderer *renderer);

/** @brief Waits for the submitted frame and collects resources whose work is
 * done.
 * Returns an error code on an invalid renderer or driver error.
 */
MtResult mt_renderer_wait(MtRenderer *renderer);

/** @brief Presents a frame and copies the GPU image. Color range is [0,1].
 * On success out takes ownership. Returns an empty image on a skipped frame.
 * On error the output is preserved. Release with mt_image_free.
 */
MtResult mt_renderer_capture(MtRenderer *renderer, MtColor clear, MtImage *out);

/** @brief Releases the captured image memory and zeroes the fields. NULL is a
 * no-op. */
void mt_image_free(MtImage *image);
/** @brief Enables the full-screen effect. Uses embedded SPIR-V.
 * Returns MT_ERROR_INVALID_ARGUMENT on a NULL renderer, MT_SUCCESS on success.
 */
MtResult mt_renderer_effect(MtRenderer *renderer, bool enabled);

/** @brief Center, positive size, counter-clockwise radians, and RGBA
 * multiplier.
 * If screen_space is on, position is measured in pixels from the top left to
 * the right and down. Otherwise center and size are in world units.
 */
typedef struct {
  MtTexture texture; /**< Texture belonging to the renderer. */
  MtVec2 center;     /**< Center position. */
  MtVec2 size;       /**< Positive width and height. */
  MtColor tint;      /**< Linear color multiplier. */
  float radians;     /**< Rotation angle (radians). */
  bool screen_space; /**< Whether to use screen pixels. */
} MtSprite;

/** @brief Texture sampling filter for sprite and region drawing. */
typedef enum {
  /** @brief Smooth linear sampling. */
  MT_FILTER_LINEAR = 0,
  /** @brief Crisp pixel-art sampling. */
  MT_FILTER_NEAREST = 1,
} MtFilterMode;

/** @brief Color blending mode for sprite and region drawing. */
typedef enum {
  /** @brief Standard alpha blending. */
  MT_BLEND_ALPHA = 0,
  /** @brief Additive blending for glow and particles. */
  MT_BLEND_ADDITIVE = 1,
  /** @brief Multiplicative blending for 2D light maps and shadows. */
  MT_BLEND_MULTIPLY = 2,
  /** @brief Premultiplied alpha blending. */
  MT_BLEND_PREMULTIPLIED = 3,
} MtBlendMode;

/** @brief 2D draw item supporting a UV sub-region, filter, and blend mode.
 * If texture is zero, a 1x1 white texture is used. uv_min and uv_max are in
 * [0, 1]; {0, 0}–{1, 1} draws the whole texture.
 */
typedef struct {
  /** @brief Texture belonging to the renderer (white texture if zero). */
  MtTexture texture;
  /** @brief Center position. */
  MtVec2 center;
  /** @brief Positive width and height. */
  MtVec2 size;
  /** @brief Top-left normalized UV coordinate [0, 1]. */
  MtVec2 uv_min;
  /** @brief Bottom-right normalized UV coordinate [0, 1]. */
  MtVec2 uv_max;
  /** @brief Linear color multiplier. */
  MtColor tint;
  /** @brief Rotation angle (radians). */
  float radians;
  /** @brief Whether to use screen pixels. */
  bool screen_space;
  /** @brief Linear or nearest-neighbor filter. */
  MtFilterMode filter;
  /** @brief Alpha or additive blend mode. */
  MtBlendMode blend;
} MtSpriteRegion;

/**
 * @brief Queues a copy of a 2D sprite array with atlas UV sub-regions,
 * pixel-art filtering, and additive blending.
 * @param renderer Open renderer.
 * @param camera Finite values, positive zoom.
 * @param regions Array valid for the call. May be NULL when empty.
 * @param count Item count. Total frame counter must stay within uint32_t
 * range.
 * @return MT_SUCCESS or an invalid input or allocation error. On error the
 * previous queue is preserved.
 */
MtResult mt_renderer_sprite_regions(MtRenderer *renderer, MtCamera2 camera,
                                    const MtSpriteRegion *regions,
                                    size_t count);

/**
 * @brief Copies all commands and the camera and retains texture references
 * before the call returns. Releases them on cancel or GPU completion.
 * @param renderer Open renderer.
 * @param camera Finite values, positive zoom.
 * @param sprites Array valid for the call. May be NULL when empty.
 * @param count Item count. Total frame counter must stay within uint32_t
 * range.
 * @return MT_SUCCESS or an invalid input or allocation error. On error the
 * previous queue is preserved. Transparency order is preserved across calls
 * too.
 */
MtResult mt_renderer_sprites(MtRenderer *renderer, MtCamera2 camera,
                             const MtSprite *sprites, size_t count);

/** @brief 2D line segment between two points with positive thickness.
 * If screen_space is on, endpoints and thickness are in pixels from the top
 * left to the right and down. Otherwise they are in world units.
 */
typedef struct {
  MtVec2 start;      /**< Start point. */
  MtVec2 end;        /**< End point. */
  MtColor color;     /**< Linear RGBA color. */
  float thickness;   /**< Positive line thickness. */
  bool screen_space; /**< Whether to use screen pixels. */
} MtLine2;

/**
 * @brief Copies all 2D line commands and the camera before the call returns.
 * @param renderer Open renderer.
 * @param camera Finite values, positive zoom.
 * @param lines Array valid for the call. May be NULL when empty.
 * @param count Item count. Total frame counter must stay within uint32_t
 * range.
 * @return MT_SUCCESS or an invalid input or allocation error. On error the
 * previous queue is preserved. Lines are presented in the same draw order as
 * sprites.
 */
MtResult mt_renderer_lines(MtRenderer *renderer, MtCamera2 camera,
                           const MtLine2 *lines, size_t count);

/** @brief 2D polyline connecting consecutive points.
 * If screen_space is on, points and thickness are in pixels from the top left
 * to the right and down. Otherwise they are in world units.
 */
typedef struct {
  const MtVec2 *points; /**< Array containing at least two finite points. */
  size_t count;         /**< Point count (at least 2). */
  MtColor color;        /**< Linear RGBA color. */
  float thickness;      /**< Positive line thickness. */
  bool closed;          /**< Closed loop (count >= 3). */
  bool screen_space;    /**< Whether to use screen pixels. */
} MtPolyline2;

/**
 * @brief Copies the polyline into the queue before the call returns.
 * @param renderer Open renderer.
 * @param camera Finite values, positive zoom.
 * @param polyline At least two finite points, positive thickness, and valid
 * color.
 * @return MT_SUCCESS or an invalid input or allocation error. On error the
 * previous queue is preserved.
 */
MtResult mt_renderer_polyline(MtRenderer *renderer, MtCamera2 camera,
                              MtPolyline2 polyline);

/** @brief Quadratic Bézier 2D curve (B(t) = (1-t)²P0 + 2(1-t)tP1 + t²P2).
 * If screen_space is on, points and thickness are in screen pixels; otherwise
 * they are in world units.
 */
typedef struct {
  MtVec2 start;      /**< Start point (P0). */
  MtVec2 control;    /**< Control point (P1). */
  MtVec2 end;        /**< End point (P2). */
  MtColor color;     /**< Linear RGBA color. */
  float thickness;   /**< Positive line thickness. */
  unsigned segments; /**< Positive segment count (at most 4096). */
  bool screen_space; /**< Whether to use screen pixels. */
} MtCurve2;

/**
 * @brief Splits the quadratic Bézier curve into segments and copies it into
 * the queue.
 * @param renderer Open renderer.
 * @param camera Finite values, positive zoom.
 * @param curve Finite points, positive thickness, and [1, 4096] segment
 * count.
 * @return MT_SUCCESS or an invalid input or allocation error. On error the
 * previous queue is preserved.
 */
MtResult mt_renderer_curve(MtRenderer *renderer, MtCamera2 camera,
                           MtCurve2 curve);

/** @brief Merges consecutive compatible commands in later presentations.
 * Enabled initially. NULL does nothing.
 */
void mt_renderer_batching(MtRenderer *renderer, bool enabled);

/**
 * @brief Sets the maximum draw call budget per frame.
 * A value of 0 disables budget checking. If the draw call count in a
 * presented frame exceeds this limit, the exceeded counter increments and an
 * MT_LOG_WARN log is written; the frame is still drawn.
 * @param renderer Open renderer.
 * @param max_draw_calls Maximum allowed draw calls per frame (0 = off).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a NULL renderer.
 */
MtResult mt_renderer_draw_budget(MtRenderer *renderer, unsigned max_draw_calls);

/** @brief Returns the active draw call budget. 0 for NULL or when disabled. */
unsigned mt_renderer_draw_budget_limit(const MtRenderer *renderer);

/** @brief Returns the total number of presented frames exceeding the budget.
 * 0 for NULL. */
uint64_t mt_renderer_draw_budget_exceeded(const MtRenderer *renderer);

/** @brief Resets the budget exceeded counter. Does not change the limit; NULL
 * is a no-op. */
void mt_renderer_draw_budget_reset(MtRenderer *renderer);

/** @brief Off-screen 2D render target identifier. Zero is invalid. */
typedef struct {
  /** @brief Renderer-specific render target identifier, zero is invalid. */
  uint64_t id;
} MtRenderTarget;

/**
 * @brief Creates an off-screen sRGB RGBA8 2D render target.
 * @param renderer Open renderer.
 * @param width Positive pixel width (cannot exceed the device limit).
 * @param height Positive pixel height (cannot exceed the device limit).
 * @param out Memory receiving the target identifier on success. Released
 * with mt_render_target_release.
 * @return MT_SUCCESS or an invalid input, support, allocation, or driver
 * error. On error the output is unchanged.
 */
MtResult mt_render_target_create(MtRenderer *renderer, uint32_t width,
                                 uint32_t height, MtRenderTarget *out);

/**
 * @brief Invalidates the off-screen render target and deletes it once GPU
 * work completes.
 * An active (between begin/end) target cannot be released.
 * @param renderer Open renderer.
 * @param target Live render target.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_render_target_release(MtRenderer *renderer, MtRenderTarget target);

/**
 * @brief Returns the sampleable texture identifier of the render target.
 * The returned identifier cannot be released with mt_texture_release; it is
 * owned by MtRenderTarget.
 * @param renderer Open renderer.
 * @param target Live render target.
 * @return Valid MtTexture or zero identifier on an invalid target.
 */
MtTexture mt_render_target_texture(const MtRenderer *renderer,
                                   MtRenderTarget target);

/**
 * @brief Directs subsequent 2D draw commands to the off-screen target.
 * The main scene queue is preserved; the target is processed with
 * mt_renderer_end_target.
 * @param renderer Open renderer.
 * @param target Live render target.
 * @param clear Linear clear color ([0, 1] components).
 * @return MT_SUCCESS or an error code on invalid input or state.
 */
MtResult mt_renderer_begin_target(MtRenderer *renderer, MtRenderTarget target,
                                  MtColor clear);

/**
 * @brief Processes the active off-screen render target and returns the queue
 * to the main scene.
 * The target cannot be sampled within itself.
 * @param renderer Open renderer.
 * @return MT_SUCCESS or a driver/input error.
 */
MtResult mt_renderer_end_target(MtRenderer *renderer);

/** @brief GPU 2D full-screen or region post-process effect type. */
typedef enum {
  /** @brief Effect off. */
  MT_POST_NONE = 0,
  /** @brief Cinematic vignette and slight contrast. */
  MT_POST_VIGNETTE = 1,
  /** @brief Warm sunset color grading. */
  MT_POST_SUNSET = 2,
  /** @brief Cool moonlight night grading. */
  MT_POST_NIGHT = 3,
  /** @brief Retro sepia color matrix. */
  MT_POST_SEPIA = 4,
  /** @brief High contrast black-and-white look. */
  MT_POST_NOIR = 5,
  /** @brief Light 9-sample bright-pass glow (bloom) effect. */
  MT_POST_BLOOM_LITE = 6,
  /** @brief CRT effect with horizontal scanlines and slight chromatic
   * aberration. */
  MT_POST_CRT = 7,
} MtPostEffect;

/** @brief GPU 2D post-process configuration. */
typedef struct {
  /** @brief Effect type to apply. */
  MtPostEffect effect;
  /** @brief Effect blend strength ([0, 1]). */
  float strength;
  /** @brief Effect-specific first parameter (e.g. bloom threshold, 0 =
   * default). */
  float param0;
  /** @brief Effect-specific second parameter (e.g. radius or aberration, 0 =
   * default).
   */
  float param1;
  /** @brief Extra color multiplier. When tint.a = 0 it behaves as neutral
   * ({1, 1, 1}). */
  MtColor tint;
  /** @brief Active screen pixel region. If width or height is 0, full screen.
   */
  MtRect region;
} MtPostProcess2;

/**
 * @brief Updates the GPU 2D post-process settings.
 * @param renderer Open renderer.
 * @param config Settings with finite fields and valid color/strength ranges.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_renderer_post_process(MtRenderer *renderer, MtPostProcess2 config);

/**
 * @brief Loads a custom Vulkan 1.3 fragment SPIR-V for the post-process pass.
 * spirv == NULL and bytes == 0 returns to the embedded post2d.frag shader.
 * If compilation fails, the previous working pipeline is preserved.
 * @param renderer Open renderer.
 * @param spirv 4-byte aligned SPIR-V data or NULL.
 * @param bytes Size in bytes (at least 20 and a multiple of 4) or 0.
 * @return MT_SUCCESS or an invalid input, allocation, or driver error.
 */
MtResult mt_renderer_post_shader(MtRenderer *renderer, const uint32_t *spirv,
                                 size_t bytes);

/** @brief GPU 2D point light definition (normalized screen [-1, 1]
 * coordinates).
 */
typedef struct {
  MtVec2 position; /**< Light position (NDC [-1, 1]). */
  float radius;    /**< Influence radius (NDC units, > 0). */
  float intensity; /**< Light intensity (>= 0). */
  MtColor color;   /**< Linear light color. */
  float falloff;   /**< Falloff exponent (default 1.5). */
} MtPointLight2D;

/** @brief GPU 2D dynamic lighting and SDF material state. */
typedef struct {
  bool enabled;         /**< Whether dynamic lighting is enabled. */
  MtColor ambient;      /**< Ambient light color. */
  uint32_t light_count; /**< 0–3 lights. Zero keeps ambient and emission when
                           enabled. */
  MtPointLight2D lights[3]; /**< Dynamic point lights. */
  bool sdf_mode;            /**< Whether SDF/MSDF edge smoothing is enabled. */
  float sdf_edge;           /**< SDF transition width (default 0.08). */
  float emissive_boost;     /**< Self-illumination contribution (>= 0). */
} MtLighting2D;

/**
 * @brief Updates GPU lighting and SDF settings for the Vulkan 2D sprite
 * pipeline.
 * @param renderer Open renderer.
 * @param lighting Lighting configuration (if NULL, lighting is disabled).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_renderer_set_lighting2d(MtRenderer *renderer,
                                    const MtLighting2D *lighting);

#ifdef MATHOT_DEVELOPER
/** @brief Watches a trusted GLSL fragment source in a development build.
 * @param renderer Live renderer. Also enable the effect separately.
 * @param path Copied UTF-8 file path. NULL stops watching.
 * @return Success, invalid input, or allocation error. Compilation happens on
 * the next active frame. A compilation error preserves the previous working
 * effect.
 */
MtResult mt_renderer_watch_fragment(MtRenderer *renderer, const char *path);
#endif
#endif

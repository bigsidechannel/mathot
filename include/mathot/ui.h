#ifndef MATHOT_UI_H
#define MATHOT_UI_H
#include <mathot/input.h>
#include <mathot/math2.h>
#include <stddef.h>
#include <stdint.h>

/** @file ui.h
 * @brief Fixed-step menu, anchored panels, UTF-8 text layout, and custom fonts.
 */

/** @brief Application-owned menu preserving selection across fixed steps. */
typedef struct {
  unsigned count;    /**< Positive number of menu items. */
  unsigned selected; /**< Selected item index in [0, count). */
  unsigned previous; /**< Action index moving to the previous item. */
  unsigned next;     /**< Action index moving to the next item. */
  unsigned confirm;  /**< Action index confirming the selection. */
} MtMenu;

/** @brief Advances menu selection cyclically from a fixed input step.
 * @param menu Valid application-owned menu state and action mapping.
 * @param step Borrowed fixed-step input snapshot.
 * @param confirmed Set to true on success if confirm triggered, else false.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 * Preserves selection and outputs on error.
 */
MtResult mt_ui_menu_step(MtMenu *menu, const MtStep *step, bool *confirmed);

/** @brief Horizontal or vertical alignment mode. */
typedef enum {
  MT_ALIGN_START = 0,  /**< Left or top edge. */
  MT_ALIGN_CENTER = 1, /**< Center axis. */
  MT_ALIGN_END = 2,    /**< Right or bottom edge. */
} MtAlign;

/** @brief Computes an aligned rectangle inside a container viewport.
 * @param viewport Container bounds with finite position and positive size.
 * @param size Positive pixel size to place.
 * @param horizontal Horizontal alignment.
 * @param vertical Vertical alignment.
 * @param margin Finite pixel margin from anchored edges.
 * @param out Receives the positioned rectangle on success.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 * Preserves @p out on error.
 */
MtResult mt_ui_anchor_rect(MtRect viewport, MtVec2 size, MtAlign horizontal,
                           MtAlign vertical, MtVec2 margin, MtRect *out);

/** @brief Measures pixel width and height of valid UTF-8 text using the
 * embedded 5x11 font.
 *
 * Supports ASCII, Turkish letters (C/G/S with cedilla or breve, O/U with
 * diaeresis, and dotted/dotless I in upper and lower case), degree
 * (°), and multi-line @c '\\n'. Empty text produces {0, 0}.
 * @param utf8 NUL-terminated valid UTF-8 string.
 * @param scale Positive finite pixel scale.
 * @param out Receives pixel width (x) and height (y) on success.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * malformed UTF-8. Preserves @p out on error.
 */
MtResult mt_ui_text_measure(const char *utf8, float scale, MtVec2 *out);

/** @brief Sentinel index indicating no widget is currently focused. */
#define MT_UI_NO_FOCUS SIZE_MAX

/** @brief Interactive UI widget descriptor (ID, hit bounds, enabled state). */
typedef struct {
  uint32_t id;   /**< Application-defined widget identifier. */
  MtRect bounds; /**< Screen-pixel hit rectangle. */
  bool enabled;  /**< Disabled widgets cannot be focused or activated. */
} MtUiWidget;

/** @brief Keyboard/action-driven UI focus state and action mapping. */
typedef struct {
  size_t focused;    /**< Focused widget index or MT_UI_NO_FOCUS. */
  unsigned previous; /**< Action index moving focus backward. */
  unsigned next;     /**< Action index moving focus forward. */
  unsigned confirm;  /**< Action index activating the focused widget. */
} MtUiFocus;

/** @brief Interaction result of a focus or pointer UI step. */
typedef struct {
  bool activated;         /**< True if an enabled widget was activated. */
  size_t activated_index; /**< Activated index or MT_UI_NO_FOCUS. */
  uint32_t activated_id;  /**< Activated widget ID (0 when none). */
  size_t focused_index;   /**< Focused widget index at end of step. */
} MtUiEvent;

/**
 * @brief Evaluates keyboard/action focus navigation and confirmation across
 * enabled widgets. Disabled widgets are skipped automatically; if none are
 * enabled, focus becomes MT_UI_NO_FOCUS.
 * @param focus Valid focus state with action indices. Unchanged on error.
 * @param widgets Widget array. May be NULL when @p count is 0.
 * @param count Number of widgets.
 * @param step Fixed-timestep input snapshot.
 * @param out Receives the interaction event on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_ui_focus_step(MtUiFocus *focus, const MtUiWidget *widgets,
                          size_t count, const MtStep *step, MtUiEvent *out);

/**
 * @brief Evaluates pointer hit-testing and click activation over enabled
 * widgets. Disabled widgets never match.
 * @param widgets Widget array. May be NULL when @p count is 0.
 * @param count Number of widgets.
 * @param pointer Finite screen-pixel pointer position from top-left.
 * @param pressed When true on a hit, updates focus and activates the widget.
 * @param focus Optional focus state to update (may be NULL).
 * @param out Receives the interaction event on success. Unchanged on error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_ui_pointer_hit(const MtUiWidget *widgets, size_t count,
                           MtVec2 pointer, bool pressed, MtUiFocus *focus,
                           MtUiEvent *out);

/**
 * @brief Evaluates pointer hover over enabled widgets without activating them.
 * Preserves existing keyboard focus when the pointer leaves widgets or hovers
 * a disabled widget.
 * @param widgets Widget array. May be NULL when @p count is 0.
 * @param count Number of widgets.
 * @param pointer Finite screen-pixel pointer position from top-left.
 * @param focus Optional focus state updated only over an enabled widget (may
 * be NULL).
 * @param out Receives hover result (activated is always false).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 * Preserves focus and outputs on error.
 */
MtResult mt_ui_pointer_hover(const MtUiWidget *widgets, size_t count,
                             MtVec2 pointer, MtUiFocus *focus, MtUiEvent *out);

/** @brief Parameters for UTF-8 text wrapping and truncation. */
typedef struct {
  float scale;      /**< Positive finite pixel scale. */
  float max_width;  /**< Positive maximum line width in pixels. */
  size_t max_lines; /**< Maximum allowed lines (0 = unlimited). */
} MtUiTextWrapSpec;

/** @brief Layout and truncation summary produced by mt_ui_text_wrap(). */
typedef struct {
  size_t line_count;   /**< Generated line count (0 for empty text). */
  size_t bytes_needed; /**< Required UTF-8 bytes excluding NUL terminator. */
  MtVec2 bounds;       /**< Measured pixel bounds of the wrapped text. */
  bool truncated;      /**< True if truncated due to @c max_lines. */
} MtUiTextLayout;

/**
 * @brief Wraps valid UTF-8 text at word and codepoint boundaries, truncating
 * with "..." (or "." in very narrow boxes) when exceeding @c max_lines.
 * @param utf8 NUL-terminated valid UTF-8 text.
 * @param spec Scale, maximum width, and line limit.
 * @param out Output buffer (pass NULL with capacity == 0 to query size only).
 * @param capacity Byte capacity of @p out including NUL terminator.
 * @param layout Optional layout summary output (may be NULL).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input/UTF-8, or
 * MT_ERROR_OUT_OF_MEMORY if @p capacity is insufficient. Preserves @p out and
 * @p layout on error.
 */
MtResult mt_ui_text_wrap(const char *utf8, MtUiTextWrapSpec spec, char *out,
                         size_t capacity, MtUiTextLayout *layout);

/**
 * @brief Computes a widget hit rectangle from a UTF-8 label, scale, and
 * padding.
 * @param utf8 NUL-terminated valid UTF-8 label.
 * @param scale Positive finite UI scale.
 * @param padding Non-negative horizontal and vertical padding at scale 1.0.
 * @param origin Finite top-left screen-pixel origin.
 * @param out Receives the computed hit rectangle on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_ui_control_rect(const char *utf8, float scale, MtVec2 padding,
                            MtVec2 origin, MtRect *out);

/**
 * @brief Resource limits for custom TrueType font loading.
 */
enum {
  /** Maximum custom font file or memory buffer size in bytes (32 MiB). */
  MT_FONT_MAX_BYTES = 32 * 1024 * 1024,
  /** Maximum requested font height in pixels. */
  MT_FONT_MAX_PIXEL_HEIGHT = 256,
};

/** @brief Loaded custom font owning glyph metrics and raster cache. */
typedef struct MtFont MtFont;

/** @brief Custom font creation parameters. */
typedef struct {
  float pixel_height; /**< Requested font height in pixels, in [1,
                         MT_FONT_MAX_PIXEL_HEIGHT]. */
} MtFontConfig;

/** @brief Vertical typography metrics for a font in screen pixels. */
typedef struct {
  float pixel_height; /**< Requested font height in pixels. */
  float ascent;       /**< Distance above the baseline in pixels (>= 0). */
  float descent;      /**< Distance below the baseline in pixels (<= 0). */
  float line_gap;     /**< Recommended extra spacing between lines in pixels. */
  float line_height;  /**< Baseline-to-baseline line step in pixels. */
} MtFontMetrics;

/**
 * @brief Loads a TrueType (.ttf) font from a filesystem path.
 *
 * In headless builds (without @c MATHOT_HAS_GRAPHICS), returns
 * @c MT_ERROR_UNSUPPORTED without modifying @p out.
 *
 * @param path Non-empty UTF-8 filesystem path to a TrueType font file.
 * @param config Font configuration (pixel_height in [1,
 * MT_FONT_MAX_PIXEL_HEIGHT]).
 * @param out Receives the newly allocated font on success; release with
 * mt_font_destroy(). Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_UNSUPPORTED in headless builds, MT_ERROR_IO if
 * the file cannot be read, MT_ERROR_INVALID_ARGUMENT for invalid parameters or
 * corrupt/oversized font data, or MT_ERROR_OUT_OF_MEMORY on allocation failure.
 */
MtResult mt_font_load_file(const char *path, MtFontConfig config, MtFont **out);

/**
 * @brief Loads a TrueType (.ttf) font from an in-memory byte buffer.
 *
 * The input bytes are validated and copied; callers may free @p data after this
 * function returns. In headless builds (without @c MATHOT_HAS_GRAPHICS),
 * returns @c MT_ERROR_UNSUPPORTED without modifying @p out.
 *
 * @param data Pointer to TrueType font bytes.
 * @param bytes Buffer size in bytes, in [1, MT_FONT_MAX_BYTES].
 * @param config Font configuration (pixel_height in [1,
 * MT_FONT_MAX_PIXEL_HEIGHT]).
 * @param out Receives the newly allocated font on success; release with
 * mt_font_destroy(). Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_UNSUPPORTED in headless builds,
 * MT_ERROR_INVALID_ARGUMENT for invalid parameters or corrupt/oversized font
 * data, or MT_ERROR_OUT_OF_MEMORY on allocation failure.
 */
MtResult mt_font_load_memory(const void *data, size_t bytes,
                             MtFontConfig config, MtFont **out);

/**
 * @brief Destroys a custom font and releases its CPU and GPU glyph caches.
 *
 * Safe to call with @c NULL, and safe whether called before or after
 * mt_renderer_destroy().
 *
 * @param font Font handle to destroy, or @c NULL.
 */
void mt_font_destroy(MtFont *font);

/**
 * @brief Queries vertical typography metrics for a custom font or embedded
 * fallback.
 *
 * In graphics builds, passing @c NULL for @p font returns metrics for the
 * embedded 5x11 fallback font. In headless builds, returns
 * @c MT_ERROR_UNSUPPORTED without modifying @p out.
 *
 * @param font Custom font handle, or @c NULL for the embedded fallback font.
 * @param out Receives font metrics on success. Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_UNSUPPORTED in headless builds, or
 * MT_ERROR_INVALID_ARGUMENT if @p out is @c NULL.
 */
MtResult mt_font_metrics(const MtFont *font, MtFontMetrics *out);

/**
 * @brief Measures the screen-pixel bounding box of a UTF-8 string.
 *
 * Supports multi-line text separated by @c '\\n' and kerning. In graphics
 * builds, passing @c NULL for @p font falls back to the embedded 5x11 font
 * (matching mt_ui_text_measure()). In headless builds, returns
 * @c MT_ERROR_UNSUPPORTED without modifying @p out.
 *
 * @param font Custom font handle, or @c NULL for the embedded fallback font.
 * @param scale Positive finite scale multiplier (1.0 draws at native
 * pixel_height).
 * @param utf8 NUL-terminated valid UTF-8 string. Empty string yields {0, 0}.
 * @param out Receives width (x) and height (y) in pixels. Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_UNSUPPORTED in headless builds, or
 * MT_ERROR_INVALID_ARGUMENT for invalid arguments or malformed UTF-8.
 */
MtResult mt_font_measure(const MtFont *font, float scale, const char *utf8,
                         MtVec2 *out);

/**
 * @brief Checks whether a font provides a native glyph for a Unicode codepoint.
 *
 * In graphics builds, passing @c NULL queries the embedded fallback font. In
 * headless builds, returns @c false.
 *
 * @param font Custom font handle, or @c NULL for the embedded fallback font.
 * @param codepoint Unicode scalar value.
 * @return @c true if natively mapped, @c false otherwise (missing glyphs use a
 * visible fallback glyph when drawn).
 */
bool mt_font_has_glyph(const MtFont *font, uint32_t codepoint);

#ifdef MATHOT_HAS_GRAPHICS
#include <mathot/renderer.h>

/** @brief Queues a textured screen-space rectangle.
 * @param renderer Open renderer.
 * @param texture Live texture handle (retained until frame submission).
 * @param bounds Finite screen-pixel rectangle.
 * @param tint Linear RGBA tint with each channel in [0, 1].
 * @return MT_SUCCESS or an input/allocation error. Preserves the queue on
 * error.
 */
MtResult mt_ui_panel(MtRenderer *renderer, MtTexture texture, MtRect bounds,
                     MtColor tint);

/** @brief Queues a solid-color screen-space rectangle without a texture.
 * @param renderer Open renderer.
 * @param bounds Finite screen-pixel rectangle with positive size.
 * @param color Linear RGBA color with each channel in [0, 1].
 * @return MT_SUCCESS or an input/allocation error. Preserves the queue on
 * error.
 */
MtResult mt_ui_rect(MtRenderer *renderer, MtRect bounds, MtColor color);

/** @brief Queues valid UTF-8 text in screen pixels using the embedded 5x11
 * font.
 * @param renderer Open renderer.
 * @param position Top-left origin in screen pixels.
 * @param scale Positive finite pixel scale.
 * @param utf8 NUL-terminated valid UTF-8 text.
 * @param color Linear RGBA color with each channel in [0, 1].
 * @return MT_SUCCESS or an invalid-argument, malformed UTF-8, or allocation
 * error. Preserves the existing draw queue on error.
 */
MtResult mt_ui_text(MtRenderer *renderer, MtVec2 position, float scale,
                    const char *utf8, MtColor color);

/**
 * @brief Wraps and queues valid UTF-8 text inside @p bounds using the embedded
 * 5x11 font. Overflowing lines are truncated with "..." (or "." in very narrow
 * boxes).
 * @param renderer Open renderer.
 * @param bounds Target screen-pixel box with positive size.
 * @param scale Positive finite pixel scale.
 * @param utf8 NUL-terminated valid UTF-8 text.
 * @param color Linear RGBA color with each channel in [0, 1].
 * @return MT_SUCCESS or an invalid-argument, malformed UTF-8, or allocation
 * error. Preserves the existing draw queue on error.
 */
MtResult mt_ui_text_wrapped(MtRenderer *renderer, MtRect bounds, float scale,
                            const char *utf8, MtColor color);

/**
 * @brief Queues UTF-8 text rendered with a custom font or embedded fallback.
 *
 * When @p font is @c NULL, delegates to the embedded 5x11 font via
 * mt_ui_text(). Missing glyphs in a custom font render a visible fallback
 * glyph. On any error, the renderer's existing draw queue is left unchanged.
 *
 * @param renderer Open renderer.
 * @param font Custom font handle, or @c NULL for the embedded fallback font.
 * @param position Top-left origin in screen pixels (finite).
 * @param scale Positive finite scale multiplier (1.0 = native pixel_height).
 * @param utf8 NUL-terminated valid UTF-8 text.
 * @param color Linear RGBA color with components in [0, 1].
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT for invalid parameters or
 * malformed UTF-8, or MT_ERROR_OUT_OF_MEMORY / driver error on cache/GPU
 * failure.
 */
MtResult mt_ui_draw_text(MtRenderer *renderer, MtFont *font, MtVec2 position,
                         float scale, const char *utf8, MtColor color);

/**
 * @brief Wraps and queues UTF-8 text within @p bounds using a custom font or
 * embedded fallback.
 *
 * Lines exceeding @p bounds height are truncated with an ellipsis. When @p font
 * is @c NULL, delegates to mt_ui_text_wrapped(). On any error, the renderer's
 * existing draw queue is left unchanged.
 *
 * @param renderer Open renderer.
 * @param font Custom font handle, or @c NULL for the embedded fallback font.
 * @param bounds Target screen-pixel box with finite coordinates and positive
 * size.
 * @param scale Positive finite scale multiplier (1.0 = native pixel_height).
 * @param utf8 NUL-terminated valid UTF-8 text.
 * @param color Linear RGBA color with components in [0, 1].
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT for invalid parameters,
 * malformed UTF-8, or bounds too small for a line, or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_ui_draw_text_wrapped(MtRenderer *renderer, MtFont *font,
                                 MtRect bounds, float scale, const char *utf8,
                                 MtColor color);
#endif
#endif

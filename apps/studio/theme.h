#ifndef MATHOT_STUDIO_THEME_H
#define MATHOT_STUDIO_THEME_H
/* Doku rengini değiştirmeyen çarpan, tema metin renginden bağımsızdır. */
enum { STUDIO_TEXTURE_NEUTRAL = 0xFFFFFFU };

#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Mathot 2D editörü merkezi Obsidian Dark tasarım sistemi yapısı.
 *
 * Tüm editör arayüz renkleri (sRGB 0xRRGGBB), boşluk ölçeği (4/8/12 px),
 * köşe yarıçapları (4/6 px), tutarlı çizgi ikon boyutları (16/14 px),
 * çizgi kalınlıkları ve saydamlık oranları tek bir C23 yapısında toplanır.
 * Oyun sahnesi çizim renkleri bu yapıdan bağımsız olarak korunur.
 */
typedef struct {
  /** Ana arka plan ve boşluk zemini (#0E1014). */
  uint32_t background;
  /** Yan ve alt panel zemini (#16191F). */
  uint32_t panel;
  /** Girdi, kart ve araç çubuğu yüzeyi (#1F242C). */
  uint32_t surface;
  /** İşaretçi üzerindeyken (hover) yüzey (#29303B). */
  uint32_t hover;
  /** Basılı (active) düğme yüzeyi (#242B36). */
  uint32_t active;
  /** Devre dışı (disabled) bileşen yüzeyi (#191D24). */
  uint32_t disabled;

  /** Standart 1 px kenarlık rengi (#2E3542). */
  uint32_t border;
  /** Devre dışı 1 px kenarlık rengi (#232934). */
  uint32_t border_disabled;
  /** Panel, araç çubuğu ve menü ayırıcı çizgisi (#232934). */
  uint32_t separator;

  /** Birincil metin rengi (#E6EAF0). */
  uint32_t text_primary;
  /** İkincil metin ve alan etiketi rengi (#9AA4B2). */
  uint32_t text_secondary;
  /** Soluk, ipucu ve devre dışı metin rengi (#636D7E). */
  uint32_t text_muted;
  /** Dolu vurgu veya taşıma düğmesi üzerindeki metin rengi (#F7FAFF). */
  uint32_t text_on_accent;

  /** Odak halkası ve 2 px sol seçim çizgisi rengi (#2D7FF9). */
  uint32_t focus;
  /** Odak vurgulu yüzey hover tonu (#223A5E). */
  uint32_t focus_hover;
  /** Seçili satır veya kart yumuşak arka plan tonu (#1B2B44). */
  uint32_t focus_tint;
  /** Basılı odak veya vurgu düğmesi yüzeyi (#256CE0). */
  uint32_t focus_active;

  /** Oynat (Play) vurgu rengi (#2EA043). */
  uint32_t play;
  /** Oynat (Play) hover tonu (#39B44F). */
  uint32_t play_hover;
  /** Etkin oynatma yumuşak arka plan tonu (#1A3022). */
  uint32_t play_tint;

  /** Duraklat (Pause) ve uyarı vurgu rengi (#D29922). */
  uint32_t pause;
  /** Duraklat (Pause) hover tonu (#E1A832). */
  uint32_t pause_hover;
  /** Etkin duraklatma ve uyarı arka plan tonu (#302819). */
  uint32_t pause_tint;

  /** Durdur (Stop) ve hata vurgu rengi (#D94A4A). */
  uint32_t stop;
  /** Durdur (Stop) hover tonu (#E65D5D). */
  uint32_t stop_hover;
  /** Hata ve durdur yumuşak arka plan tonu (#331E22). */
  uint32_t stop_tint;

  /** Dönüşüm X ekseni rengi (#E05252). */
  uint32_t axis_x;
  /** Dönüşüm Y ekseni rengi (#4BB543). */
  uint32_t axis_y;
  /** Dönüşüm Rotation (açı) rengi (#4C8BF5). */
  uint32_t axis_rotation;

  /** Sıkı boşluk ölçeği (4 px). */
  float space_xs;
  /** Standart öğe boşluğu (8 px). */
  float space_sm;
  /** Panel ve grup boşluğu (12 px). */
  float space_md;
  /** Large section spacing scale at 100% (16 px). */
  float space_lg;

  /** Düğme ve girdi köşe yarıçapı (4 px). */
  float radius_control;
  /** Kart, menü ve kapsül köşe yarıçapı (6 px). */
  float radius_card;

  /** Araç çubuğu ve başlık çizgi ikon boyutu (16 px). */
  float icon_md;
  /** Satır içi ve kompakt çizgi ikon boyutu (14 px). */
  float icon_sm;

  /** Standart kenarlık kalınlığı (1 px). */
  float border_width;
  /** Seçili öğe sol vurgu çizgisi kalınlığı (2 px). */
  float accent_bar_width;
  /** Odak halkası kalınlığı (2 px). */
  float focus_ring_width;

  /** Top toolbar height at 100% scale (44 px). */
  float toolbar_height;
  /** Bottom status bar height at 100% scale (24 px). */
  float statusbar_height;
  /** Panel and section header height at 100% scale (32 px). */
  float section_header_height;
  /** Bottom panel tab bar height at 100% scale (30 px). */
  float tab_bar_height;
  /** Standard interactive control height at 100% scale (28 px). */
  float control_height;
  /** Compact interactive control height at 100% scale (24 px). */
  float control_height_compact;
  /** Standard list/tree item row height at 100% scale (30 px). */
  float row_height;
  /** Vertical step between consecutive list/tree rows at 100% scale (32 px). */
  float row_pitch;

  /** Body UI font line height at 100% scale (14 px). */
  float font_height_body;
  /** Label/control UI font line height at 100% scale (16 px). */
  float font_height_label;
  /** Title/header UI font line height at 100% scale (20 px). */
  float font_height_title;

  /** Default Outliner panel width at 100% scale (240 px). */
  float outliner_default_w;
  /** Default Inspector panel width at 100% scale (320 px). */
  float inspector_default_w;
  /** Default bottom drawer height at 100% scale (240 px). */
  float bottom_default_h;
  /** Minimum Outliner panel width at 100% scale (152 px). */
  float outliner_min_w;
  /** Minimum Inspector panel width at 100% scale (204 px). */
  float inspector_min_w;
  /** Minimum bottom drawer height at 100% scale (154 px). */
  float bottom_min_h;
  /** Minimum viewport width at 100% scale (320 px). */
  float viewport_min_w;
  /** Minimum viewport height at 100% scale (180 px). */
  float viewport_min_h;
  /** Minimum bottom drawer width at 100% scale (608 px). */
  float bottom_min_w;

  /** Tuval üstü yüzer kapsül arka plan saydamlığı. */
  float overlay_alpha;
  /** İletişim kutusu arka plan perde saydamlığı. */
  float scrim_alpha;
  /** Tuval düzenleme ızgarası çizgi saydamlığı. */
  float grid_alpha;
} StudioTheme;

/**
 * @brief Resolved, pixel-snapped Studio UI metrics for an active scale and
 * window size.
 *
 * Serves as the single source of truth for chrome heights, spacing, padding,
 * typography line heights, corner radii, row/control geometry, and panel bounds
 * across layout, drawing, and hit-testing.
 */
typedef struct {
  /** Active clamped UI scale factor in [1.0, 2.0]. */
  float ui_scale;
  /** True when the logical window fits compact density thresholds. */
  bool compact;

  /** Resolved spacing scale (xs, sm, md, lg) in surface pixels. */
  float space_xs;
  float space_sm;
  float space_md;
  float space_lg;

  /** Resolved corner radii and stroke thicknesses in surface pixels. */
  float radius_control;
  float radius_card;
  float border_width;
  float accent_bar_width;
  float focus_ring_width;

  /** Resolved icon sizes in surface pixels. */
  float icon_md;
  float icon_sm;

  /** Resolved typography line heights in surface pixels. */
  float font_body_h;
  float font_label_h;
  float font_title_h;

  /** Resolved chrome and control heights in surface pixels. */
  float toolbar_h;
  float statusbar_h;
  float section_header_h;
  float tab_bar_h;
  float control_std_h;
  float control_compact_h;
  float control_h;
  float row_h;
  float row_pitch;

  /** Resolved inner padding and sibling gap for common controls. */
  float control_pad_x;
  float control_pad_y;
  float control_gap;

  /** Resolved panel defaults and minimums for the current viewport size. */
  float outliner_default_w;
  float inspector_default_w;
  float bottom_default_h;
  float outliner_min_w;
  float inspector_min_w;
  float bottom_min_h;
  float viewport_min_w;
  float viewport_min_h;
  float bottom_min_w;
} StudioMetrics;

/** @brief Varsayılan Obsidian Dark tema örneği. */
extern const StudioTheme studio_theme_obsidian_dark;

/**
 * @brief Etkin editör tasarım sistemi token yapısını döndürür.
 * @return Salt okunur merkezi StudioTheme işaretçisi.
 */
const StudioTheme *studio_theme_current(void);

/**
 * @brief sRGB 0xRRGGBB rengini doğrusal MtColor değerine dönüştürür.
 * @param rgb 24 bit sRGB renk değeri (0xRRGGBB).
 * @param alpha [0, 1] aralığında saydamlık değeri.
 * @return Vulkan çizicisine uygun doğrusal MtColor değeri.
 */
MtColor studio_theme_color(uint32_t rgb, float alpha);

/**
 * @brief Merkezi Obsidian Dark tema tokenlarının sözleşmeye uygunluğunu
 * doğrular.
 * @param theme Denetlenecek tema yapısı işaretçisi.
 * @return Tüm renk, boşluk, köşe yarıçapı ve ikon ölçüleri geçerliyse true.
 */
bool studio_theme_validate(const StudioTheme *theme);

/**
 * @brief Check whether a raw UI scale value is finite and within [1.0, 2.0].
 * @param raw_scale Candidate scale factor.
 * @return True if raw_scale is finite and within [1.0, 2.0].
 */
bool studio_ui_scale_valid(float raw_scale);

/**
 * @brief Sanitize a raw UI scale factor into the supported [1.0, 2.0] range.
 * @param raw_scale Candidate scale factor; non-finite or <= 0 falls back to
 * 1.0.
 * @return Clamped finite UI scale factor in [1.0, 2.0].
 */
float studio_ui_scale_sanitize(float raw_scale);

/**
 * @brief Input query parameters for resolving StudioMetrics.
 */
typedef struct {
  /** Desired UI scale factor (sanitized into [1.0, 2.0]). */
  float ui_scale;
  /** Surface width in pixels (must be >= 320). */
  uint32_t width;
  /** Surface height in pixels (must be >= 240). */
  uint32_t height;
} StudioMetricsQuery;

/**
 * @brief Resolve all Studio chrome, spacing, control, and panel metrics from
 * the central theme, scale factor, and surface dimensions.
 * @param theme Validated StudioTheme pointer.
 * @param query Scale and surface dimension query.
 * @param out Destination StudioMetrics struct (unchanged on failure).
 * @return True on success, false on invalid arguments or invalid theme.
 */
bool studio_metrics_resolve(const StudioTheme *theme, StudioMetricsQuery query,
                            StudioMetrics *out);

/**
 * @brief Snap a rectangle to exact pixel boundaries shared by drawing and
 * hit-testing.
 * @param r Candidate rectangle.
 * @return Pixel-snapped rectangle with non-negative dimensions, or zero rect if
 * non-finite.
 */
MtRect studio_metric_snap_rect(MtRect r);

/**
 * @brief Inset a rectangle uniformly on all four sides and snap to pixels.
 * @param r Source rectangle.
 * @param inset Non-negative inset amount in pixels.
 * @return Pixel-snapped inset rectangle.
 */
MtRect studio_metric_inset_rect(MtRect r, float inset);

/**
 * @brief Build a pixel-snapped common control rectangle using StudioMetrics.
 * @param origin Top-left coordinate in surface pixels.
 * @param width Control width in surface pixels.
 * @param m Resolved metrics (uses default 100% metrics if NULL).
 * @param force_compact When true, selects control_compact_h; otherwise
 * control_h.
 * @return Canonical pixel-snapped rectangle for both rendering and hit-testing.
 */
MtRect studio_metric_control_rect(MtVec2 origin, float width,
                                  const StudioMetrics *m, bool force_compact);

/**
 * @brief Build a pixel-snapped list/tree item row rectangle using
 * StudioMetrics.
 * @param origin Top-left coordinate in surface pixels.
 * @param width Row width in surface pixels.
 * @param m Resolved metrics (uses default 100% metrics if NULL).
 * @return Canonical pixel-snapped row rectangle.
 */
MtRect studio_metric_row_rect(MtVec2 origin, float width,
                              const StudioMetrics *m);

/**
 * @brief Perform half-open point-in-rectangle hit testing with NaN/Inf safety.
 * @param r Canonical rectangle.
 * @param p Query point in surface pixels.
 * @return True if r has positive finite size and p lies in [x, x+w) x [y, y+h).
 */
bool studio_metric_rect_contains(MtRect r, MtVec2 p);

/**
 * @brief Compare two rectangles for exact equality (draw vs hit-test parity).
 * @param a First rectangle.
 * @param b Second rectangle.
 * @return True if all four components are finite and identical.
 */
bool studio_metric_rects_equal(MtRect a, MtRect b);

/**
 * @brief Test whether two rectangles have positive-area overlap.
 * @param a First rectangle.
 * @param b Second rectangle.
 * @return True if the open interiors of a and b intersect.
 */
bool studio_metric_rects_overlap(MtRect a, MtRect b);

#endif

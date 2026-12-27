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

  /** Tuval üstü yüzer kapsül arka plan saydamlığı. */
  float overlay_alpha;
  /** İletişim kutusu arka plan perde saydamlığı. */
  float scrim_alpha;
  /** Tuval düzenleme ızgarası çizgi saydamlığı. */
  float grid_alpha;
} StudioTheme;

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

#endif

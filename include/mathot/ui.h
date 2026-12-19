#ifndef MATHOT_UI_H
#define MATHOT_UI_H
#include <mathot/input.h>

/** @file ui.h
 * @brief Sabit adımlı menü ve ekran pikseliyle arayüz çizimi.
 */

/** @brief Uygulamanın tuttuğu menü. Adımlar arasında seçimi korur. */
typedef struct {
  unsigned count;    /**< Pozitif seçenek sayısı. */
  unsigned selected; /**< [0, count) aralığında seçili dizin. */
  unsigned previous; /**< Önceki seçenek eylemi. */
  unsigned next;     /**< Sonraki seçenek eylemi. */
  unsigned confirm;  /**< Onay eylemi. */
} MtMenu;

/** @brief Adım başına bir kez çağır. Basışlarla seçimi döngüsel ilerletir.
 * @param menu Geçerli, uygulamaya ait durum ve eylem eşlemesi.
 * @param step Çağrıda ödünç alınan sabit adım.
 * @param confirmed Başarıda yeni seçim onaylandıysa true, aksi halde false.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 * Hata seçimi ve çıktıyı korur.
 */
MtResult mt_ui_menu_step(MtMenu *menu, const MtStep *step, bool *confirmed);

#ifdef MATHOT_HAS_GRAPHICS
#include <mathot/renderer.h>
/** @brief Sol üstten sağa ve aşağı piksel konumu ile pozitif boyutlar. */
typedef struct {
  float x;      /**< Soldan uzaklık (piksel). */
  float y;      /**< Üstten uzaklık (piksel). */
  float width;  /**< Genişlik (piksel). */
  float height; /**< Yükseklik (piksel). */
} MtRect;

/** @brief Ekrana sabit bir dikdörtgeni çizim sırasına ekler.
 * @param renderer Açık çizici.
 * @param texture Yaşayan doku. Kuyruk iş bitene kadar kendi başvurusunu tutar.
 * @param bounds Sonlu piksel koordinatları ve boyutları.
 * @param tint Her kanalı [0,1] aralığında doğrusal renk çarpanı.
 * @return MT_SUCCESS veya girdi ya da tahsis hatası. Hata kuyruğu korur.
 */
MtResult mt_ui_panel(MtRenderer *renderer, MtTexture texture, MtRect bounds,
                     MtColor tint);
#endif
#endif

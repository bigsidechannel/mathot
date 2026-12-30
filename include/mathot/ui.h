#ifndef MATHOT_UI_H
#define MATHOT_UI_H
#include <mathot/input.h>
#include <mathot/math2.h>
#include <stddef.h>
#include <stdint.h>

/** @file ui.h
 * @brief Sabit adımlı menü, hizalı panel ve Türkçe UTF-8 yazı arayüzü.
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

/** @brief Yatay veya dikey hizalama seçimi. */
typedef enum {
  MT_ALIGN_START = 0,  /**< Sol veya üst kenar. */
  MT_ALIGN_CENTER = 1, /**< Orta eksen. */
  MT_ALIGN_END = 2,    /**< Sağ veya alt kenar. */
} MtAlign;

/** @brief Kapsayıcı alan içinde hizalanmış dikdörtgen hesaplar.
 * @param viewport Sonlu konum ve pozitif boyutlu kapsayıcı alan.
 * @param size Yerleştirilecek pozitif boyut (piksel).
 * @param horizontal Yatay hizalama.
 * @param vertical Dikey hizalama.
 * @param margin Kenar boşluğu (sonlu piksel).
 * @param out Başarıda konumlandırılmış dikdörtgen.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 * Hata çıktıyı korur.
 */
MtResult mt_ui_anchor_rect(MtRect viewport, MtVec2 size, MtAlign horizontal,
                           MtAlign vertical, MtVec2 margin, MtRect *out);

/** @brief Geçerli UTF-8 metnin piksel genişlik ve yüksekliğini ölçer.
 * ASCII, Türkçe harfler (Ç, Ğ, İ, Ö, Ş, Ü, ç, ğ, ı, ö, ş, ü), derece (°) ve
 * çok satırlı '\\n' desteklenir. Boş metin {0, 0} verir.
 * @param utf8 Sıfır sonlandırmalı, geçerli UTF-8 metin.
 * @param scale Pozitif piksel ölçeği.
 * @param out Başarıda piksel genişliği (x) ve yüksekliği (y).
 * @return MT_SUCCESS veya geçersiz girdi / bozuk UTF-8'de
 * MT_ERROR_INVALID_ARGUMENT. Hata çıktıyı korur.
 */
MtResult mt_ui_text_measure(const char *utf8, float scale, MtVec2 *out);

/** @brief Etkin odak bulunmadığını gösteren dizin değeri. */
#define MT_UI_NO_FOCUS SIZE_MAX

/** @brief Etkileşimli arayüz denetiminin kimliği, alanı ve etkinliği. */
typedef struct {
  uint32_t id;   /**< Uygulamanın denetim kimliği. */
  MtRect bounds; /**< Ekran pikseli etkileşim alanı. */
  bool enabled;  /**< Devre dışıysa odaklanmaz ve etkinleşmez. */
} MtUiWidget;

/** @brief Klavye/eylem tabanlı arayüz odak durumu ve eylem eşlemesi. */
typedef struct {
  size_t focused;    /**< Odak dizini veya MT_UI_NO_FOCUS. */
  unsigned previous; /**< Önceki odak eylemi. */
  unsigned next;     /**< Sonraki odak eylemi. */
  unsigned confirm;  /**< Etkinleştirme eylemi. */
} MtUiFocus;

/** @brief Arayüz odak veya işaretçi adımının etkileşim sonucu. */
typedef struct {
  bool activated;         /**< Etkin bir denetim tetiklendi mi? */
  size_t activated_index; /**< Tetiklenen dizin veya MT_UI_NO_FOCUS. */
  uint32_t activated_id;  /**< Tetiklenen kimlik (yoksa 0). */
  size_t focused_index;   /**< Adım sonundaki odak dizini. */
} MtUiEvent;

/**
 * @brief Etkin denetimler arasında odak geçişi ve onay değerlendirmesi yapar.
 * Devre dışı denetimler otomatik atlanır; hiç etkin denetim yoksa odak
 * MT_UI_NO_FOCUS olur.
 * @param focus Geçerli eylem eşlemeli odak durumu. Hatada değişmez.
 * @param widgets Denetim dizisi. count == 0 ise NULL olabilir.
 * @param count Denetim sayısı.
 * @param step Sabit zaman adımı.
 * @param out Başarıda etkileşim sonucunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_ui_focus_step(MtUiFocus *focus, const MtUiWidget *widgets,
                          size_t count, const MtStep *step, MtUiEvent *out);

/**
 * @brief Ekran işaretçisi ile etkin denetim seçimi ve tıklama değerlendirir.
 * Devre dışı denetimler isabet üretmez.
 * @param widgets Denetim dizisi. count == 0 ise NULL olabilir.
 * @param count Denetim sayısı.
 * @param pointer Sol üstten piksel konumu (sonlu).
 * @param pressed Tıklama etkinse odak güncellenir ve denetim etkinleşir.
 * @param focus İsteğe bağlı odak durumu. NULL olabilir.
 * @param out Başarıda etkileşim sonucunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_ui_pointer_hit(const MtUiWidget *widgets, size_t count,
                           MtVec2 pointer, bool pressed, MtUiFocus *focus,
                           MtUiEvent *out);

/**
 * @brief İşaretçi konumuyla etkin denetim üzerine gelme (hover) olayını
 * değerlendirir. Denetim dışına çıkıldığında veya devre dışı denetimde mevcut
 * klavye odağını korur.
 * @param widgets Denetim dizisi. count == 0 ise NULL olabilir.
 * @param count Denetim sayısı.
 * @param pointer Sol üstten piksel konumu (sonlu).
 * @param focus İsteğe bağlı odak durumu. Yalnız etkin denetim üzerinde
 * güncellenir; boş alanda değişmez. NULL olabilir.
 * @param out Başarıda hover sonucunu (activated her zaman false) alan bellek.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 * Hata odak ve çıktıyı korur.
 */
MtResult mt_ui_pointer_hover(const MtUiWidget *widgets, size_t count,
                             MtVec2 pointer, MtUiFocus *focus, MtUiEvent *out);

/** @brief UTF-8 metin sarma ve kırpma parametreleri. */
typedef struct {
  float scale;      /**< Pozitif piksel ölçeği. */
  float max_width;  /**< Pozitif en büyük satır genişliği (piksel). */
  size_t max_lines; /**< İzin verilen en fazla satır (0 ise sınırsız). */
} MtUiTextWrapSpec;

/** @brief UTF-8 metin sarma çıktısının yerleşim ve taşma özeti. */
typedef struct {
  size_t line_count;   /**< Üretilen satır sayısı (boş metinde 0). */
  size_t bytes_needed; /**< Sıfır sonlandırıcı hariç gereken bayt sayısı. */
  MtVec2 bounds;       /**< Sarılmış metnin ölçülen piksel boyutu. */
  bool truncated;      /**< max_lines nedeniyle kısaltma yapıldı mı? */
} MtUiTextLayout;

/**
 * @brief Geçerli UTF-8 metni kod noktası ve kelime sınırlarında sarar; gerekirse
 * max_lines sınırında "..." (dar kutuda ".") ile kısaltır.
 * @param utf8 Sıfır sonlandırmalı geçerli UTF-8 metin.
 * @param spec Ölçek, maksimum genişlik ve satır sınırı.
 * @param out Sonuç tamponu (yalnız boyut sorgusu için NULL ve capacity == 0).
 * @param capacity out tamponunun bayt kapasitesi (sonlandırıcı dahil).
 * @param layout İsteğe bağlı yerleşim özeti çıktısı (NULL olabilir).
 * @return MT_SUCCESS, geçersiz girdide/bozuk UTF-8'de MT_ERROR_INVALID_ARGUMENT
 * veya yetersiz tampondan MT_ERROR_OUT_OF_MEMORY. Hata out ve layout'u korur.
 */
MtResult mt_ui_text_wrap(const char *utf8, MtUiTextWrapSpec spec, char *out,
                         size_t capacity, MtUiTextLayout *layout);

/**
 * @brief UTF-8 etiket metni, ölçek ve iç boşluktan etkileşim alanı hesaplar.
 * @param utf8 Sıfır sonlandırmalı geçerli UTF-8 metin.
 * @param scale Pozitif arayüz ölçeği.
 * @param padding Ölçek 1.0 için yatay ve dikey iç boşluk (negatif olamaz).
 * @param origin Dikdörtgenin sol üst ekran konumu (sonlu).
 * @param out Başarıda hesaplanan etkileşim alanı. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_ui_control_rect(const char *utf8, float scale, MtVec2 padding,
                            MtVec2 origin, MtRect *out);

#ifdef MATHOT_HAS_GRAPHICS
#include <mathot/renderer.h>

/** @brief Ekrana sabit bir dikdörtgeni çizim sırasına ekler.
 * @param renderer Açık çizici.
 * @param texture Yaşayan doku. Kuyruk iş bitene kadar kendi başvurusunu tutar.
 * @param bounds Sonlu piksel koordinatları ve boyutları.
 * @param tint Her kanalı [0,1] aralığında doğrusal renk çarpanı.
 * @return MT_SUCCESS veya girdi ya da tahsis hatası. Hata kuyruğu korur.
 */
MtResult mt_ui_panel(MtRenderer *renderer, MtTexture texture, MtRect bounds,
                     MtColor tint);

/** @brief Doku gerektirmeden ekrana sabit renkli dikdörtgen çizer.
 * @param renderer Açık çizici.
 * @param bounds Sonlu piksel koordinatları ve pozitif boyutlar.
 * @param color Doğrusal RGBA renk.
 * @return MT_SUCCESS veya girdi ya da tahsis hatası. Hata kuyruğu korur.
 */
MtResult mt_ui_rect(MtRenderer *renderer, MtRect bounds, MtColor color);

/** @brief Geçerli UTF-8 Türkçe metni ekran piksellerinde çizim sırasına ekler.
 * @param renderer Açık çizici.
 * @param position Sol üst başlangıç konumu (ekran pikseli).
 * @param scale Pozitif piksel ölçeği.
 * @param utf8 Sıfır sonlandırmalı, geçerli UTF-8 metin.
 * @param color Doğrusal RGBA renk.
 * @return MT_SUCCESS veya geçersiz girdi, bozuk UTF-8 ya da tahsis hatası.
 * Hata önceki kuyruğu korur.
 */
MtResult mt_ui_text(MtRenderer *renderer, MtVec2 position, float scale,
                    const char *utf8, MtColor color);

/**
 * @brief Geçerli UTF-8 Türkçe metni verilen sınır kutusu içinde sararak çizer.
 * Sığmayan satırlar "..." (çok dar kutuda ".") ile kırpılır.
 * @param renderer Açık çizici.
 * @param bounds Sol üstten ekran piksellerinde hedef kutu (pozitif boyut).
 * @param scale Pozitif piksel ölçeği.
 * @param utf8 Sıfır sonlandırmalı geçerli UTF-8 metin.
 * @param color Doğrusal RGBA renk.
 * @return MT_SUCCESS veya geçersiz girdi, bozuk UTF-8 ya da tahsis hatası.
 * Hata önceki çizim kuyruğunu korur.
 */
MtResult mt_ui_text_wrapped(MtRenderer *renderer, MtRect bounds, float scale,
                            const char *utf8, MtColor color);
#endif
#endif

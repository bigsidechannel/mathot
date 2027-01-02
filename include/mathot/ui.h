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
  size_t line_count; /**< Üretilen satır sayısı (boş metinde 0). */
  size_t bytes_needed; /**< Sıfır sonlandırıcı hariç gereken bayt sayısı. */
  MtVec2 bounds;       /**< Sarılmış metnin ölçülen piksel boyutu. */
  bool truncated;      /**< max_lines nedeniyle kısaltma yapıldı mı? */
} MtUiTextLayout;

/**
 * @brief Geçerli UTF-8 metni kod noktası ve kelime sınırlarında sarar;
 * gerekirse max_lines sınırında "..." (dar kutuda ".") ile kısaltır.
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

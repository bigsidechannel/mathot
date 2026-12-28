#ifndef MATHOT_RENDERER_H
#define MATHOT_RENDERER_H
#include <mathot/window.h>
#include <mathot/math2.h>
#include <mathot/image.h>
#include <stddef.h>

/** @file renderer.h
 * @brief Tek pencereli çizim arayüzü. Ana iş parçacığında kullanılır.
 */

/** @brief GPU kaynaklarına sahip çizici. */
typedef struct MtRenderer MtRenderer;

/** @brief Doğrusal RGBA. Her bileşen [0, 1] aralığında. */
typedef struct {
  float r; /**< Kırmızı. */
  float g; /**< Yeşil. */
  float b; /**< Mavi. */
  float a; /**< Opaklık. */
} MtColor;

/** @brief Sunulan toplam kare ve son kurulan yüzeyin piksel boyutları. */
typedef struct {
  uint64_t frames;             /**< Sunulan kare toplamı. */
  uint64_t textures_destroyed; /**< Silinen doku toplamı. */
  unsigned width;              /**< Yüzey genişliği (piksel). */
  unsigned height;             /**< Yüzey yüksekliği (piksel). */
  unsigned draw_calls;         /**< Son karenin çizim sayısı. */
} MtFrameStats;

/**
 * @brief Vulkan 1.3 destekleyen bir çizici açar.
 * @param window Çiziciden uzun yaşayan açık pencere.
 * @param out Başarıda çizici sahipliğini alan adres. mt_renderer_destroy ile
 * bırakılır.
 * @return MT_SUCCESS veya geçersiz girdi, tahsis, destek ya da sürücü
 * hatası. Hata çıktıyı değiştirmez.
 */
MtResult mt_renderer_create(MtWindow *window, MtRenderer **out);

/** @brief GPU'yu bekler ve çiziciyi bırakır. NULL etkisizdir. */
void mt_renderer_destroy(MtRenderer *renderer);

/** @brief Açık çizicide doğrusal arka plan rengiyle bir kare sunar.
 * Küçültülmüş veya geçici olarak hazır olmayan yüzeyde kareyi atlar.
 * MT_SUCCESS durumunda sunumu mt_renderer_stats ile ayırt et. Geçersiz
 * girdiyi düzeltip yeniden dene. Sürücü hatasında çiziciyi bırak.
 */
MtResult mt_renderer_present(MtRenderer *renderer, MtColor clear);

/** @brief Son sayaçların kopyasını verir. NULL için tümü sıfırdır. */
MtFrameStats mt_renderer_stats(const MtRenderer *renderer);
/** @brief Çiziciye özel doku kimliği. Sıfır geçersizdir. */
typedef struct {
  uint64_t id; /**< Çiziciye özgü kimlik, sıfır geçersiz. */
} MtTexture;

/** @brief Görseli GPU'ya kopyalar. Piksel belleği yalnız çağrıda ödünçtür.
 * Boyutlar pozitiftir. Adres en az 4 × genişlik × yükseklik bayt sunar.
 * Başarıda out yeni kimliği alır. mt_texture_release ile bırakılır.
 * Geçersiz girdi, tahsis veya sürücü hatası çıktıyı değiştirmez.
 */
MtResult mt_texture_create(MtRenderer *renderer, MtImage image, MtTexture *out);

/** @brief Canlı kimliği hemen geçersiz kılar. Bekleyen işler kaynağı korur.
 * Başarı MT_SUCCESS, geçersiz kimlik MT_ERROR_INVALID_ARGUMENT döndürür.
 */
MtResult mt_texture_release(MtRenderer *renderer, MtTexture texture);

/** @brief Sonraki karede pencereyi dolduran dokuyu seçer. En son istek
 * geçerlidir. Geçersiz kimlik önceki isteği korur ve hata döndürür.
 */
MtResult mt_renderer_background(MtRenderer *renderer, MtTexture texture);

/** @brief Gönderilmemiş kareyi ve tutulan kaynaklarını bırakır. NULL etkisiz.
 */
void mt_renderer_cancel(MtRenderer *renderer);

/** @brief Gönderilmiş kareyi bekler ve işi biten kaynakları toplar.
 * Geçersiz çizicide veya sürücü hatasında hata kodu verir.
 */
MtResult mt_renderer_wait(MtRenderer *renderer);

/** @brief Bir kare sunup GPU görüntüsünü kopyalar. Renk aralığı [0,1].
 * Başarıda out sahipliği alır. Atlanan karede boş görsel döner.
 * Hata çıktıyı korur. mt_image_free ile bırak.
 */
MtResult mt_renderer_capture(MtRenderer *renderer, MtColor clear, MtImage *out);

/** @brief Yakalanmış görselin belleğini bırakıp alanları sıfırlar. NULL
 * etkisiz. */
void mt_image_free(MtImage *image);
/** @brief Tam ekran efektini etkinleştirir. Gömülü SPIR-V kullanır.
 * NULL çizicide MT_ERROR_INVALID_ARGUMENT, başarıda MT_SUCCESS döner.
 */
MtResult mt_renderer_effect(MtRenderer *renderer, bool enabled);

/** @brief Merkez, pozitif boyut, saat yönünün tersine radyan ve RGBA çarpanı.
 * screen_space açıksa konum sol üstten sağa ve aşağı piksel olarak ölçülür.
 * Aksi halde merkez ve boyut dünya birimindedir.
 */
typedef struct {
  MtTexture texture; /**< Çiziciye ait doku. */
  MtVec2 center;     /**< Merkezin konumu. */
  MtVec2 size;       /**< Pozitif genişlik ve yükseklik. */
  MtColor tint;      /**< Doğrusal renk çarpanı. */
  float radians;     /**< Dönüş açısı (radyan). */
  bool screen_space; /**< Ekran pikseli kullanma seçimi. */
} MtSprite;

/** @brief Sprite ve bölge çizimlerinde doku örnekleme filtresi. */
typedef enum {
  /** @brief Yumuşak doğrusal örnekleme. */
  MT_FILTER_LINEAR = 0,
  /** @brief Keskin piksel sanatı örneklemesi. */
  MT_FILTER_NEAREST = 1,
} MtFilterMode;

/** @brief Sprite ve bölge çizimlerinde renk karışım kipi. */
typedef enum {
  /** @brief Standart alfa karışımı. */
  MT_BLEND_ALPHA = 0,
  /** @brief Parlama ve parçacıklar için toplamsal karışım. */
  MT_BLEND_ADDITIVE = 1,
} MtBlendMode;

/** @brief UV alt-bölgesi, filtre ve karışım kipi destekleyen 2D çizim öğesi.
 * texture sıfır ise 1x1 beyaz doku kullanılır. uv_min ve uv_max [0, 1]
 * aralığındadır; {0, 0}–{1, 1} tüm dokuyu çizer.
 */
typedef struct {
  /** @brief Çiziciye ait doku (sıfır ise beyaz doku). */
  MtTexture texture;
  /** @brief Merkezin konumu. */
  MtVec2 center;
  /** @brief Pozitif genişlik ve yükseklik. */
  MtVec2 size;
  /** @brief Sol-üst normalize UV koordinatı [0, 1]. */
  MtVec2 uv_min;
  /** @brief Sağ-alt normalize UV koordinatı [0, 1]. */
  MtVec2 uv_max;
  /** @brief Doğrusal renk çarpanı. */
  MtColor tint;
  /** @brief Dönüş açısı (radyan). */
  float radians;
  /** @brief Ekran pikseli kullanma seçimi. */
  bool screen_space;
  /** @brief Doğrusal veya en yakın komşu filtresi. */
  MtFilterMode filter;
  /** @brief Alfa veya toplamsal karışım kipi. */
  MtBlendMode blend;
} MtSpriteRegion;

/**
 * @brief Atlas UV alt-bölgesi, piksel sanatı filtresi ve toplamsal karışımla
 * 2D sprite dizisini kuyruğa kopyalar.
 * @param renderer Açık çizici.
 * @param camera Sonlu değerler, pozitif yakınlık.
 * @param regions Çağrı boyunca geçerli dizi. Boşsa NULL olabilir.
 * @param count Öğe sayısı. Toplam kare sayacı uint32_t aralığında kalmalı.
 * @return MT_SUCCESS veya geçersiz girdi ya da tahsis hatası. Hata önceki
 * kuyruğu korur.
 */
MtResult mt_renderer_sprite_regions(MtRenderer *renderer, MtCamera2 camera,
                                    const MtSpriteRegion *regions,
                                    size_t count);

/**
 * @brief Çağrı dönmeden tüm komutları ve kamerayı kopyalayıp doku
 * başvurularını tutar. İptal veya GPU tamamlanmasıyla bırakır.
 * @param renderer Açık çizici.
 * @param camera Sonlu değerler, pozitif yakınlık.
 * @param sprites Çağrı boyunca geçerli dizi. Boşsa NULL olabilir.
 * @param count Öğe sayısı. Toplam kare sayacı uint32_t aralığında kalmalı.
 * @return MT_SUCCESS veya geçersiz girdi ya da tahsis hatası. Hata
 * önceki kuyruğu korur. Saydamlık sırası çağrılar arasında da korunur.
 */
MtResult mt_renderer_sprites(MtRenderer *renderer, MtCamera2 camera,
                             const MtSprite *sprites, size_t count);

/** @brief İki nokta arasında pozitif kalınlıklı 2D çizgi parçası.
 * screen_space açıksa uç noktalar ve kalınlık sol üstten sağa ve aşağı piksel
 * cinsindendir. Aksi halde dünya birimindedir.
 */
typedef struct {
  MtVec2 start;      /**< Başlangıç noktası. */
  MtVec2 end;        /**< Bitiş noktası. */
  MtColor color;     /**< Doğrusal RGBA renk. */
  float thickness;   /**< Pozitif çizgi kalınlığı. */
  bool screen_space; /**< Ekran pikseli kullanma seçimi. */
} MtLine2;

/**
 * @brief Çağrı dönmeden tüm 2D çizgi komutlarını ve kamerayı kopyalar.
 * @param renderer Açık çizici.
 * @param camera Sonlu değerler, pozitif yakınlık.
 * @param lines Çağrı boyunca geçerli dizi. Boşsa NULL olabilir.
 * @param count Öğe sayısı. Toplam kare sayacı uint32_t aralığında kalmalı.
 * @return MT_SUCCESS veya geçersiz girdi ya da tahsis hatası. Hata önceki
 * kuyruğu korur. Çizgiler sprite'larla aynı çizim sırasını koruyarak sunulur.
 */
MtResult mt_renderer_lines(MtRenderer *renderer, MtCamera2 camera,
                           const MtLine2 *lines, size_t count);

/** @brief Ardışık noktaları birleştiren 2D çoklu doğru.
 * screen_space açıksa noktalar ve kalınlık sol üstten sağa ve aşağı piksel
 * cinsindendir. Aksi halde dünya birimindedir.
 */
typedef struct {
  const MtVec2 *points; /**< En az iki sonlu nokta içeren dizi. */
  size_t count;         /**< Nokta sayısı (en az 2). */
  MtColor color;        /**< Doğrusal RGBA renk. */
  float thickness;      /**< Pozitif çizgi kalınlığı. */
  bool closed;          /**< Kapalı döngü (count >= 3). */
  bool screen_space;    /**< Ekran pikseli kullanma seçimi. */
} MtPolyline2;

/**
 * @brief Çoklu doğruyu çağrı dönmeden kuyruğa kopyalar.
 * @param renderer Açık çizici.
 * @param camera Sonlu değerler, pozitif yakınlık.
 * @param polyline En az iki sonlu nokta, pozitif kalınlık ve geçerli renk.
 * @return MT_SUCCESS veya geçersiz girdi ya da tahsis hatası. Hata önceki
 * kuyruğu korur.
 */
MtResult mt_renderer_polyline(MtRenderer *renderer, MtCamera2 camera,
                              MtPolyline2 polyline);

/** @brief Kuadratik Bézier 2D eğrisi (B(t) = (1-t)²P0 + 2(1-t)tP1 + t²P2).
 * screen_space açıksa noktalar ve kalınlık ekran pikseli, aksi halde dünya
 * birimindedir.
 */
typedef struct {
  MtVec2 start;      /**< Başlangıç noktası (P0). */
  MtVec2 control;    /**< Kontrol noktası (P1). */
  MtVec2 end;        /**< Bitiş noktası (P2). */
  MtColor color;     /**< Doğrusal RGBA renk. */
  float thickness;   /**< Pozitif çizgi kalınlığı. */
  unsigned segments; /**< Pozitif parça sayısı (en fazla 4096). */
  bool screen_space; /**< Ekran pikseli kullanma seçimi. */
} MtCurve2;

/**
 * @brief Kuadratik Bézier eğrisini parçalara bölerek kuyruğa kopyalar.
 * @param renderer Açık çizici.
 * @param camera Sonlu değerler, pozitif yakınlık.
 * @param curve Sonlu noktalar, pozitif kalınlık ve [1, 4096] parça sayısı.
 * @return MT_SUCCESS veya geçersiz girdi ya da tahsis hatası. Hata önceki
 * kuyruğu korur.
 */
MtResult mt_renderer_curve(MtRenderer *renderer, MtCamera2 camera,
                           MtCurve2 curve);

/** @brief Sonraki sunumlarda ardışık uyumlu komutları birleştirir.
 * Başlangıçta açık. NULL işlem yapmaz.
 */
void mt_renderer_batching(MtRenderer *renderer, bool enabled);

#ifdef MATHOT_DEVELOPER
/** @brief Geliştirme derlemesinde güvenilen GLSL fragment kaynağını izler.
 * @param renderer Yaşayan çizici. Efekti ayrıca etkinleştir.
 * @param path Kopyalanan UTF-8 dosya yolu. NULL izlemeyi durdurur.
 * @return Başarı, geçersiz girdi veya tahsis hatası. Derleme bir sonraki
 * etkin karede yapılır. Derleme hatası önceki çalışan efekti korur.
 */
MtResult mt_renderer_watch_fragment(MtRenderer *renderer, const char *path);
#endif
#endif

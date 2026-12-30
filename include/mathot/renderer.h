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
  /** @brief 2D ışık haritası ve gölge için çarpımsal karışım. */
  MT_BLEND_MULTIPLY = 2,
  /** @brief Önceden çarpılmış alfa karışımı. */
  MT_BLEND_PREMULTIPLIED = 3,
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

/**
 * @brief Kare başına azami çizim çağrısı (draw call) bütçesini ayarlar.
 * 0 değeri bütçe denetimini kapatır. Sunulan bir karede çizim sayısı bu sınırı
 * aşarsa aşım sayacı artar ve MT_LOG_WARN günlüğü yazılır; kare yine de
 * çizilir.
 * @param renderer Açık çizici.
 * @param max_draw_calls Kare başına izin verilen azami çizim sayısı (0 =
 * kapalı).
 * @return MT_SUCCESS veya NULL çizicide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_renderer_draw_budget(MtRenderer *renderer, unsigned max_draw_calls);

/** @brief Etkin çizim çağrısı bütçesini döndürür. NULL veya kapalıysa 0. */
unsigned mt_renderer_draw_budget_limit(const MtRenderer *renderer);

/** @brief Bütçeyi aşan toplam sunulan kare sayısını döndürür. NULL için 0. */
uint64_t mt_renderer_draw_budget_exceeded(const MtRenderer *renderer);

/** @brief Bütçe aşım sayacını sıfırlar. Sınırı değiştirmez; NULL etkisiz. */
void mt_renderer_draw_budget_reset(MtRenderer *renderer);

/** @brief Ekran dışı 2D çizim hedefi kimliği. Sıfır geçersizdir. */
typedef struct {
  /** @brief Çiziciye özgü render target kimliği, sıfır geçersiz. */
  uint64_t id;
} MtRenderTarget;

/**
 * @brief Ekran dışı sRGB RGBA8 2D çizim hedefi oluşturur.
 * @param renderer Açık çizici.
 * @param width Pozitif piksel genişliği (aygıt sınırını aşamaz).
 * @param height Pozitif piksel yüksekliği (aygıt sınırını aşamaz).
 * @param out Başarıda hedef kimliğini alan bellek. mt_render_target_release
 * ile bırakılır.
 * @return MT_SUCCESS veya geçersiz girdi, destek, tahsis ya da sürücü hatası.
 * Hata çıktıyı değiştirmez.
 */
MtResult mt_render_target_create(MtRenderer *renderer, uint32_t width,
                                 uint32_t height, MtRenderTarget *out);

/**
 * @brief Ekran dışı çizim hedefini geçersiz kılar ve GPU işleri bitince siler.
 * Etkin (begin/end arasındaki) hedef bırakılamaz.
 * @param renderer Açık çizici.
 * @param target Canlı çizim hedefi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_render_target_release(MtRenderer *renderer, MtRenderTarget target);

/**
 * @brief Çizim hedefinin örneklenebilir doku kimliğini döndürür.
 * Dönen kimlik mt_texture_release ile bırakılamaz; sahip MtRenderTarget'tır.
 * @param renderer Açık çizici.
 * @param target Canlı çizim hedefi.
 * @return Geçerli MtTexture veya geçersiz hedefte sıfır kimlik.
 */
MtTexture mt_render_target_texture(const MtRenderer *renderer,
                                   MtRenderTarget target);

/**
 * @brief Sonraki 2D çizim komutlarını ekran dışı hedefe yönlendirir.
 * Ana sahne kuyruğu korunur; hedef mt_renderer_end_target ile işlenir.
 * @param renderer Açık çizici.
 * @param target Canlı çizim hedefi.
 * @param clear Doğrusal temizleme rengi ([0, 1] bileşenleri).
 * @return MT_SUCCESS veya geçersiz girdi ya da durumda hata kodu.
 */
MtResult mt_renderer_begin_target(MtRenderer *renderer, MtRenderTarget target,
                                  MtColor clear);

/**
 * @brief Etkin ekran dışı çizim hedefini işler ve kuyruğu ana sahneye döndürür.
 * Hedef kendi içinde örneklenemez.
 * @param renderer Açık çizici.
 * @return MT_SUCCESS veya sürücü/girdi hatası.
 */
MtResult mt_renderer_end_target(MtRenderer *renderer);

/** @brief GPU 2D tam ekran veya bölge içi post-process efekt türü. */
typedef enum {
  /** @brief Efekt kapalı. */
  MT_POST_NONE = 0,
  /** @brief Sinematik kenar karartma ve hafif kontrast. */
  MT_POST_VIGNETTE = 1,
  /** @brief Sıcak gün batımı renk derecelendirmesi. */
  MT_POST_SUNSET = 2,
  /** @brief Soğuk ay ışığı gece derecelendirmesi. */
  MT_POST_NIGHT = 3,
  /** @brief Retro sepya renk matrisi. */
  MT_POST_SEPIA = 4,
  /** @brief Yüksek kontrast siyah-beyaz görünüm. */
  MT_POST_NOIR = 5,
  /** @brief Hafif 9-örnekli parlak geçit ışıma (bloom) efekti. */
  MT_POST_BLOOM_LITE = 6,
  /** @brief Yatay tarama çizgili ve hafif kromatik ayrışmalı CRT efekti. */
  MT_POST_CRT = 7,
} MtPostEffect;

/** @brief GPU 2D post-process yapılandırması. */
typedef struct {
  /** @brief Uygulanacak efekt türü. */
  MtPostEffect effect;
  /** @brief Efekt karışım gücü ([0, 1]). */
  float strength;
  /** @brief Efekte özgü birinci parametre (ör. bloom eşiği, 0 = varsayılan). */
  float param0;
  /** @brief Efekte özgü ikinci parametre (ör. yarıçap veya ayrışma, 0 =
   * varsayılan).
   */
  float param1;
  /** @brief Ek renk çarpanı. tint.a = 0 iken nötr ({1, 1, 1}) davranır. */
  MtColor tint;
  /** @brief Etkin ekran piksel bölgesi. Genişlik veya yükseklik 0 ise tam
   * ekran.
   */
  MtRect region;
} MtPostProcess2;

/**
 * @brief GPU 2D post-process ayarlarını günceller.
 * @param renderer Açık çizici.
 * @param config Sonlu alanlara ve geçerli renk/güç aralıklarına sahip ayar.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_renderer_post_process(MtRenderer *renderer, MtPostProcess2 config);

/**
 * @brief Post-process geçişi için özel Vulkan 1.3 fragment SPIR-V yükler.
 * spirv == NULL ve bytes == 0 gömülü post2d.frag gölgelendiricisine döner.
 * Derleme başarısız olursa önceki çalışan işlem hattı korunur.
 * @param renderer Açık çizici.
 * @param spirv 4 bayt hizalı SPIR-V verisi veya NULL.
 * @param bytes Bayt cinsinden boyut (en az 20 ve 4'ün katı) veya 0.
 * @return MT_SUCCESS veya geçersiz girdi, tahsis ya da sürücü hatası.
 */
MtResult mt_renderer_post_shader(MtRenderer *renderer, const uint32_t *spirv,
                                 size_t bytes);

/** @brief GPU 2D nokta ışığı tanımı (normalize ekran [-1, 1] koordinatları).
 */
typedef struct {
  MtVec2 position; /**< Işık konumu (NDC [-1, 1]). */
  float radius;    /**< Etki yarıçapı (NDC birimi, > 0). */
  float intensity; /**< Işık şiddeti (>= 0). */
  MtColor color;   /**< Doğrusal ışık rengi. */
  float falloff;   /**< Sönümleme üssü (varsayılan 1.5). */
} MtPointLight2D;

/** @brief GPU 2D dinamik ışıklandırma ve SDF materyal durumu. */
typedef struct {
  bool enabled;         /**< Dinamik ışıklandırma etkin mi. */
  MtColor ambient;      /**< Ortam ışığı rengi. */
  uint32_t light_count; /**< 0–3 lights. Zero keeps ambient and emission when
                           enabled. */
  MtPointLight2D lights[3]; /**< Dinamik nokta ışıkları. */
  bool sdf_mode;            /**< SDF/MSDF kenar yumuşatma etkin mi. */
  float sdf_edge;           /**< SDF geçiş genişliği (varsayılan 0.08). */
  float emissive_boost;     /**< Kendinden parlayan katkı (>= 0). */
} MtLighting2D;

/**
 * @brief Vulkan 2D sprite işlem hattı için GPU ışıklandırma ve SDF ayarlarını
 * günceller.
 * @param renderer Açık çizici.
 * @param lighting Işıklandırma yapılandırması (NULL verilirse ışıklandırma
 * kapatılır).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_renderer_set_lighting2d(MtRenderer *renderer,
                                    const MtLighting2D *lighting);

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

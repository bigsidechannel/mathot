#ifndef MATHOT_RENDERER_H
#define MATHOT_RENDERER_H
#include <mathot/window.h>

/** @file renderer.h
 * @brief Tek pencereli çizim arayüzü. Ana iş parçacığında kullanılır.
 */

/** @brief GPU kaynaklarına sahip çizici. */
typedef struct MtRenderer MtRenderer;

/** @brief Doğrusal RGBA. Her bileşen [0, 1] aralığında. */
typedef struct {
  float r, g, b, a;
} MtColor;

/** @brief Sunulan toplam kare ve son kurulan yüzeyin piksel boyutları. */
typedef struct {
  uint64_t frames;
  uint64_t textures_destroyed;
  unsigned width, height;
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
  uint64_t id;
} MtTexture;

/** @brief Sol üstten satır sırasıyla sıkı RGBA8 sRGB piksel dizisi. */
typedef struct {
  unsigned width, height;
  uint8_t *rgba;
} MtImage;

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

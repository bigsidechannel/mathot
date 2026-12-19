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
#endif

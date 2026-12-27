#ifndef MATHOT_WINDOW_H
#define MATHOT_WINDOW_H
#include <mathot/log.h>
#include <stdint.h>
#include <stdbool.h>

/** @file window.h
 * @brief Grafik penceresi ve olayları. Tüm işlemler ana iş parçacığındadır.
 */

/** @brief SDL video başvurusuna sahip pencere. */
typedef struct MtWindow MtWindow;

/** @brief Pencere başlığı ve pencere birimiyle başlangıç boyutları. */
typedef struct {
  const char *title; /**< Çağrıda ödünç UTF-8 başlık. */
  int width;         /**< Pencere biriminde genişlik. */
  int height;        /**< Pencere biriminde yükseklik. */
} MtWindowConfig;

/** @brief Uygulamanın tek penceresinden alınabilen olaylar. */
typedef enum {
  MT_EVENT_CLOSE,
  MT_EVENT_RESIZE,
  MT_EVENT_MINIMIZE,
  MT_EVENT_RESTORE,
  MT_EVENT_KEY_DOWN,
  MT_EVENT_KEY_UP
} MtEventType;

/** @brief Zaman SDL başlangıcından itibaren ns, boyut piksel, tuş fiziksel
 * tarama kodudur. Olayla ilgisiz alanlar sıfırdır.
 */
typedef struct {
  MtEventType type; /**< Olay türü. */
  uint64_t time_ns; /**< SDL zaman tabanında nanosaniye. */
  int width;        /**< Piksel genişliği. */
  int height;       /**< Piksel yüksekliği. */
  uint32_t key;     /**< Fiziksel tarama kodu. */
} MtEvent;

/**
 * @brief Tek pencereli uygulama için yeniden boyutlandırılabilir pencere açar.
 * @param config Çağrı süresince geçerli UTF-8 başlık ve pozitif boyutlar.
 * @param out Başarıda sahipliği alır. mt_window_destroy ile bırakılır.
 * @return MT_SUCCESS veya geçersiz girdi, tahsis ya da video hatası.
 * Hatada çıktı değişmez, kısmi kaynaklar temizlenir.
 */
MtResult mt_window_create(MtWindowConfig config, MtWindow **out);

/** @brief Önce çiziciyi bırak. Pencereyi ve video başvurusunu bırakır.
 * NULL etkisizdir.
 */
void mt_window_destroy(MtWindow *window);

/** @brief Sıradaki olayı beklemeden kopyalar. Otomatik tuş tekrarlarını
 * süzer. Olay yoksa veya NULL girdide false döner, çıktı korunur.
 */
bool mt_window_poll(MtWindow *window, MtEvent *out);

/**
 * @brief Ana iş parçacığında aynı kuyruktan otomatik tekrarları da okur.
 * @param window Uygulamanın açık penceresi.
 * @param out Başarıda zaman damgalı olayın değer kopyasını alır.
 * @param repeated Başarıda yalnız yinelenen MT_EVENT_KEY_DOWN için true.
 * NULL verilirse mt_window_poll gibi otomatik tekrarlar süzülür.
 * @return Olay alındıysa true. Olay yoksa veya window ya da out NULL ise
 * false döner, iki çıktı da korunur. Aynı kuyruk için tek okuyucu kullan.
 */
bool mt_window_poll_with_repeat(MtWindow *window, MtEvent *out, bool *repeated);

/** @brief Geçerli pencere için pozitif pencere birimleriyle boyut ister.
 * MT_SUCCESS isteğin kabulüdür. Sonuç eşzamansızdır. Geçersiz girdi veya
 * platform hatasında hata kodu döner.
 */
MtResult mt_window_resize(MtWindow *window, int width, int height);

/** @brief true ile küçültme, false ile geri açma isteği yollar.
 * MT_SUCCESS kabul edilen istektir. Wayland oturumunda küçültülmüş pencereyi
 * programatik geri açma desteklenmediğinden MT_ERROR_UNSUPPORTED döner.
 * NULL veya platform hatasında hata döner.
 */
MtResult mt_window_minimize(MtWindow *window, bool minimized);

/** @brief Etkin pencere küçültülmüşse true döner. NULL için false döner. */
bool mt_window_minimized(const MtWindow *window);

/** @brief SDL zaman tabanında geçen nanosaniye. Pencere açıkken kullan. */
uint64_t mt_time_ns(void);
/** @brief Çağıran iş parçacığını belirtilen milisaniye kadar bekletir. */
void mt_delay_ms(uint32_t milliseconds);
#endif

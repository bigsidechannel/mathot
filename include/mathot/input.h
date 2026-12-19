#ifndef MATHOT_INPUT_H
#define MATHOT_INPUT_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stdint.h>

/** @file input.h
 * @brief Zaman damgalı tuşları sabit fizik adımlarına dağıtır.
 */

/** @brief Bir eşleyicideki eylem, tuş ve bekleyen olay sınırları. */
enum { MT_ACTIONS = 32, MT_BINDINGS = 64, MT_INPUT_EVENTS = 256 };

/** @brief Tek iş parçacığında kullanılan, uygulamaya ait eşleyici. */
typedef struct MtInput MtInput;

/** @brief Fiziksel tuşun başlangıca göre nanosaniye cinsinden değişimi. */
typedef struct {
  uint64_t time_ns; /**< Başlangıca göre zaman (ns). */
  uint32_t key;     /**< Fiziksel tuş kodu. */
  bool down;        /**< Basışta doğru, bırakmada yanlış. */
} MtKeyEvent;

/** @brief Bir adımda oluşan basış sayısı ve adım sonundaki durum. */
typedef struct {
  unsigned presses; /**< Adımdaki basış sayısı. */
  bool held;        /**< Adım sonunda basılı mı? */
} MtAction;

/** @brief Tamamlanan adımın bitiş zamanı ve bağımsız eylem kopyaları. */
typedef struct {
  uint64_t end_ns;              /**< Adım sonu (ns). */
  MtAction actions[MT_ACTIONS]; /**< Eylem dizinine göre durumlar. */
} MtStep;

/**
 * @brief Sıfırdan başlayan bir zaman çizelgesi oluşturur.
 * @param interval_ns Pozitif adım süresi, nanosaniye.
 * @param out Başarıda yeni eşleyiciyi alan geçerli adres.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 * Hata çıktıyı değiştirmez. Sahibi mt_input_destroy çağırır.
 */
MtResult mt_input_create(uint64_t interval_ns, MtInput **out);

/** @brief Sahip olunan eşleyiciyi ve olaylarını bırakır. NULL etkisizdir. */
void mt_input_destroy(MtInput *input);

/**
 * @brief Fiziksel tuşu uygulamanın seçtiği eyleme bağlar.
 * @param input Yaşayan eşleyici. İlk olaydan önce bağla.
 * @param key Sıfırdan farklı fiziksel tuş kodu.
 * @param action [0, MT_ACTIONS) aralığında uygulama dizini.
 * @return Aynı bağ için de MT_SUCCESS. Çakışma veya geçersiz girdide
 * MT_ERROR_INVALID_ARGUMENT, kapasite doluysa MT_ERROR_OUT_OF_MEMORY.
 * Hata mevcut bağları korur.
 */
MtResult mt_input_bind(MtInput *input, uint32_t key, unsigned action);

/**
 * @brief Bağlı tuş değişimini kopyalar. Bağsız tuşu yok sayar.
 * @param input Yaşayan eşleyici.
 * @param event Azalmayan zamanlı olay. Geç gelen olay ilk bekleyen adıma gider.
 * @return MT_SUCCESS veya geçersiz tuş, sıra ya da eşleyicide
 * MT_ERROR_INVALID_ARGUMENT. Dolu kuyrukta MT_ERROR_OUT_OF_MEMORY.
 * Hata halinde kuyruk korunur.
 */
MtResult mt_input_push(MtInput *input, MtKeyEvent event);

/**
 * @brief Hazırsa bir fizik adımı tüketir. Her görüntü karesinde false
 * alınana dek çağır. Önce karedeki tüm olayları zaman sırasıyla ilet.
 * @param input Yaşayan eşleyici.
 * @param elapsed_ns Başlangıçtan beri geçen toplam nanosaniye.
 * @param out Başarıda çağıranın aldığı değer kopyası.
 * @return Bir adım üretildiyse true. NULL veya yetersiz süre durumunda
 * false döner, durumu ve çıktıyı korur. Sınır anındaki olay adıma dahildir.
 */
bool mt_input_step(MtInput *input, uint64_t elapsed_ns, MtStep *out);

#endif

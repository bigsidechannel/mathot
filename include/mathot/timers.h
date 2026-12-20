#ifndef MATHOT_TIMERS_H
#define MATHOT_TIMERS_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stdint.h>

/** @file timers.h
 * @brief Sabit kapasiteli deterministik zamanlayıcı çizelgeleyici
 * (MtTimerScheduler) ve yetenek/eylem bekleme süresi yöneticisi (MtCooldown).
 */

/** @brief Çizelgeleyicide aynı anda etkin olabilecek en fazla zamanlayıcı. */
#define MT_SCHEDULER_MAX_TIMERS 64U

/** @brief Zamanlayıcı tetiklendiğinde çağrılan geri çağrı işlevi. */
typedef void (*MtTimerCallback)(uint32_t timer_id, void *user_data);

/** @brief Yeni zamanlayıcı ekleme parametreleri. */
typedef struct {
  uint32_t id;              /**< Sıfırdan farklı zamanlayıcı kimliği. */
  float duration;           /**< Pozitif tetiklenme süresi (saniye). */
  bool repeating;           /**< Yinelemeli olarak tekrarlansın mı? */
  MtTimerCallback callback; /**< Tetiklendiğinde çağrılacak işlev. */
  void *user_data;          /**< İşleve iletilen kullanıcı bağlamı. */
} MtTimerSpec;

/** @brief Çizelgeleyici içindeki tekil zamanlayıcı yuvası. */
typedef struct {
  MtTimerSpec spec; /**< Zamanlayıcı tanımı. */
  float remaining;  /**< Kalan süre (saniye). */
  bool active;      /**< Yuva etkin mi? */
} MtTimerSlot;

/** @brief Dinamik bellek ayırmayan deterministik zamanlayıcı çizelgeleyici. */
typedef struct {
  /** Zamanlayıcı yuvaları. */
  MtTimerSlot slots[MT_SCHEDULER_MAX_TIMERS];
  uint32_t active_count; /**< Etkin zamanlayıcı sayısı. */
} MtTimerScheduler;

/** @brief Tekil eylem/yetenek bekleme süresi (cooldown) sayacı. */
typedef struct {
  float duration;  /**< Pozitif bekleme süresi (saniye). */
  float remaining; /**< Kalan bekleme süresi (0 ise hazır). */
} MtCooldown;

/**
 * @brief Zamanlayıcı çizelgeleyiciyi boş durumda başlatır.
 * @param sched Başlatılacak çizelgeleyici. NULL ise etkisizdir.
 */
void mt_timer_scheduler_init(MtTimerScheduler *sched);

/**
 * @brief Çizelgeleyiciye tek seferlik veya yinelemeli zamanlayıcı ekler.
 * @param sched Etkin çizelgeleyici.
 * @param spec Kimlik (> 0), pozitif süre ve geri çağrı.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya
 * kapasite doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_timer_scheduler_add(MtTimerScheduler *sched, MtTimerSpec spec);

/**
 * @brief Verilen kimliğe sahip tüm etkin zamanlayıcıları iptal eder.
 * @param sched Etkin çizelgeleyici.
 * @param timer_id İptal edilecek kimlik (> 0).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_timer_scheduler_cancel(MtTimerScheduler *sched, uint32_t timer_id);

/**
 * @brief Çizelgeleyiciyi dt saniye ilerletip süresi dolanları tetikler.
 * @param sched Etkin çizelgeleyici.
 * @param dt Negatif olmayan sonlu zaman adımı (saniye).
 * @param out_fired İsteğe bağlı bu adımda tetiklenen toplam çağrı sayısı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_timer_scheduler_step(MtTimerScheduler *sched, float dt,
                                 uint32_t *out_fired);

/**
 * @brief Bekleme süresi (cooldown) sayacını hazır durumda başlatır.
 * @param duration Pozitif bekleme süresi (saniye).
 * @param out Başlatılacak sayaç.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_cooldown_init(float duration, MtCooldown *out);

/**
 * @brief Bekleme süresinin dolup dolmadığını döndürür.
 * @param cd Denetlenecek sayaç.
 * @return Hazırsa true.
 */
bool mt_cooldown_ready(const MtCooldown *cd);

/**
 * @brief Sayaç hazırsa bekleme süresini başlatır ve true döndürür.
 * @param cd Etkin sayaç.
 * @return Tetiklendiyse true, hâlâ beklemedeyse veya NULL ise false.
 */
bool mt_cooldown_trigger(MtCooldown *cd);

/**
 * @brief Bekleme süresini dt saniye azaltır (0 altına inmez).
 * @param cd Etkin sayaç.
 * @param dt Negatif olmayan sonlu zaman adımı (saniye).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_cooldown_step(MtCooldown *cd, float dt);

#endif

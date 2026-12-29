#ifndef MATHOT_ANIMATION_H
#define MATHOT_ANIMATION_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file animation.h
 * @brief Deterministik sprite animasyon zamanlaması ve durum geçişleri.
 */

/** @brief Animasyon klibinin son kareye ulaştığındaki davranışı. */
typedef enum {
  MT_ANIM_ONCE = 0, /**< Son karede durur ve tamamlandı olur. */
  MT_ANIM_LOOP = 1, /**< Başa sararak oynatmayı sürdürür. */
} MtAnimMode;

/** @brief Bir animasyon karesinin dizini ve pozitif gösterim süresi. */
typedef struct {
  uint32_t frame_index; /**< Uygulamanın kare veya atlas dizini. */
  uint64_t duration_ns; /**< Pozitif kare süresi (nanosaniye). */
} MtAnimFrame;

/** @brief Çağıranın sahip olduğu kare dizisi ve oynatma kipi. */
typedef struct {
  const MtAnimFrame *frames; /**< En az bir geçerli kare dizisi. */
  size_t frame_count;        /**< Pozitif kare sayısı. */
  MtAnimMode mode;           /**< Tek seferlik veya döngüsel kip. */
} MtAnimClip;

/** @brief Bir animasyon oynatımının anlık zaman ve durum kopyası. */
typedef struct {
  size_t current;            /**< Etkin karenin klip içi dizini. */
  uint64_t frame_elapsed_ns; /**< Etkin karede geçen süre (ns). */
  uint64_t total_elapsed_ns; /**< Toplam oynatılan süre (ns). */
  bool playing;              /**< Oynatım etkin mi? */
  bool finished;             /**< Tek seferlik klip bitti mi? */
} MtAnimState;

/**
 * @brief Klibin kare dizisini, kipini ve süre toplamını doğrular.
 * @param clip Geçerli kare dizisi, pozitif süreler ve geçerli kip.
 * @param total_duration_ns İsteğe bağlı toplam süre çıktısı (ns). NULL
 * olabilir; hatada değiştirilmez.
 * @return MT_SUCCESS veya geçersiz klip, sıfır kare süresi ya da toplam süre
 * taşmasında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_validate(MtAnimClip clip, uint64_t *total_duration_ns);

/**
 * @brief Klibi doğrulayıp animasyon durumunu ilk karede başlatır.
 * @param clip Geçerli animasyon klibi.
 * @param out Başarıda ilk durumu alan çağıran belleği. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz klip ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_init(MtAnimClip clip, MtAnimState *out);

/**
 * @brief Oynatmayı ilk kareye ve sıfır zamana döndürüp yeniden başlatır.
 * @param clip Geçerli animasyon klibi.
 * @param state Güncellenecek animasyon durumu. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz klip ya da NULL durumda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_restart(MtAnimClip clip, MtAnimState *state);

/**
 * @brief Oynatmayı mevcut kare ve zamanda duraklatır.
 * @param state Güncellenecek animasyon durumu.
 * @return MT_SUCCESS veya NULL durumda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_pause(MtAnimState *state);

/**
 * @brief Duraklatılmış ve tamamlanmamış oynatmayı kaldığı yerden sürdürür.
 * Tamamlanmış tek seferlik klip mt_anim_restart ile yeniden başlatılır.
 * @param state Güncellenecek animasyon durumu.
 * @return MT_SUCCESS veya NULL durumda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_resume(MtAnimState *state);

/**
 * @brief Animasyon durumunu nanosaniye cinsinden verilen aralıkla ilerletir.
 * Aynı toplam süre farklı pozitif aralıklarla bölündüğünde aynı kare ve
 * kare içi zamana ulaşır. Duraklatılmış veya tamamlanmış durumda değişmez.
 * @param clip Geçerli animasyon klibi.
 * @param state Klibe uyumlu animasyon durumu. Hatada değişmez.
 * @param delta_ns İlerletilecek süre (nanosaniye). Sıfır etkisizdir.
 * @return MT_SUCCESS veya geçersiz klip, uyumsuz durum ya da toplam süre
 * taşmasında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_step(MtAnimClip clip, MtAnimState *state, uint64_t delta_ns);

/** @brief Tek bir geçişte tek seferlik izlenen en fazla olay kimliği. */
enum { MT_ANIM_TRANSITION_MAX_FIRED = 32 };

/** @brief Klip içi deterministik animasyon olay işaretçisi. */
typedef struct {
  uint32_t event_id; /**< Uygulama tanımlı kararlı olay kimliği. */
  uint64_t time_ns;  /**< Klip içi tetik zamanı (nanosaniye, <= toplam süre). */
} MtAnimEvent;

/** @brief İki animasyon klibi arasındaki geçiş ve tek-tetikleme durumu. */
typedef struct {
  MtAnimState from_state; /**< Çıkan klibin anlık oynatım durumu. */
  MtAnimState to_state;   /**< Giren klibin anlık oynatım durumu. */
  uint64_t duration_ns;   /**< Geçiş (blend) toplam süresi (ns). */
  uint64_t elapsed_ns;    /**< Geçişte geçen süre (ns). */
  uint32_t
      fired_ids[MT_ANIM_TRANSITION_MAX_FIRED]; /**< Bu geçişte ateşlenen
                                                  kimlikler. */
  size_t fired_count;                          /**< Ateşlenen kimlik sayısı. */
  bool active;    /**< Geçiş hâlâ harmanlama aşamasında mı? */
  bool completed; /**< Geçiş tamamlanıp giren klibe geçildi mi? */
} MtAnimTransition;

/** @brief mt_anim_transition_step girdi paketi. */
typedef struct {
  MtAnimClip from_clip;           /**< Çıkan animasyon klibi. */
  const MtAnimEvent *from_events; /**< Çıkan klip olayları (boş olabilir). */
  size_t from_event_count;        /**< Çıkan klip olay sayısı. */
  MtAnimClip to_clip;             /**< Giren animasyon klibi. */
  const MtAnimEvent *to_events;   /**< Giren klip olayları (boş olabilir). */
  size_t to_event_count;          /**< Giren klip olay sayısı. */
  uint64_t delta_ns;              /**< İlerletilecek süre (nanosaniye). */
} MtAnimTransitionStep;

/** @brief mt_anim_transition_step çıktı tamponu ve ağırlığı. */
typedef struct {
  uint32_t *event_ids; /**< Tetiklenen olay kimliklerini alan çağıran dizisi. */
  size_t capacity;     /**< event_ids dizisinin eleman kapasitesi. */
  size_t count;        /**< Bu adımda tetiklenen toplam olay sayısı. */
  float weight;        /**< Giren klip harmanlama ağırlığı [0..1]. */
} MtAnimTransitionOut;

/**
 * @brief Etkin karenin uygulama dizinini döndürür.
 * @param clip Geçerli animasyon klibi.
 * @param state Klibe uyumlu animasyon durumu.
 * @param out_frame_index Başarıda kare dizinini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da uyumsuz durumda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_current_frame(MtAnimClip clip, const MtAnimState *state,
                               uint32_t *out_frame_index);

/**
 * @brief Çıkan klipten giren klibe deterministik bir geçiş başlatır.
 * Süre sıfırsa geçiş doğrudan tamamlanmış olarak giren klibe devredilir.
 * @param from_clip Çıkan geçerli animasyon klibi.
 * @param from_state Çıkan klibe uyumlu anlık durum.
 * @param to_clip Giren geçerli animasyon klibi.
 * @param duration_ns Harmanlama süresi (nanosaniye; 0 anlık geçiş).
 * @param out Başarıda geçiş durumunu alan çağıran belleği. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz klip, uyumsuz durum ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_transition_begin(MtAnimClip from_clip,
                                  const MtAnimState *from_state,
                                  MtAnimClip to_clip, uint64_t duration_ns,
                                  MtAnimTransition *out);

/**
 * @brief Animasyon geçişini ilerletir ve olayları geçiş başına bir kez
 * döndürür.
 * Aynı olay kimliği çıkan ve giren klipte birlikte bulunsa bile aktif geçiş
 * boyunca yalnızca bir kez üretilir. Çıktı tamponu dolsa da count toplam
 * tetiklenen sayıyı bildirir; kapasite dışındaki kimlikler yazılmaz.
 * @param transition Güncellenecek geçiş durumu. Hatada değişmez.
 * @param step İki klip, olay dizileri ve ilerletme süresi.
 * @param out Tetiklenen olaylar ve [0..1] ağırlığı. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi, aralık dışı olay zamanı, izleme
 * sınırı aşımı ya da süre taşmasında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_anim_transition_step(MtAnimTransition *transition,
                                 MtAnimTransitionStep step,
                                 MtAnimTransitionOut *out);

#endif

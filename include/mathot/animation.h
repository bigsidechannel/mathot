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

#endif

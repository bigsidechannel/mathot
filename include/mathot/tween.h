#ifndef MATHOT_TWEEN_H
#define MATHOT_TWEEN_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stdint.h>

/** @file tween.h
 * @brief 12 standart yumuşatma (easing) eğrisi, deterministik tween motoru
 * ve yumuşak takipli / sarsıntılı 2D kamera kontrolörü (MtCameraRig2).
 */

/** @brief Standart yumuşatma (easing) eğri türleri. */
typedef enum {
  MT_EASE_LINEAR = 0,       /**< Doğrusal geçiş. */
  MT_EASE_IN_QUAD = 1,      /**< İkinci derece hızlanma. */
  MT_EASE_OUT_QUAD = 2,     /**< İkinci derece yavaşlama. */
  MT_EASE_IN_OUT_QUAD = 3,  /**< İkinci derece yumuşak S eğrisi. */
  MT_EASE_IN_CUBIC = 4,     /**< Üçüncü derece hızlanma. */
  MT_EASE_OUT_CUBIC = 5,    /**< Üçüncü derece yavaşlama. */
  MT_EASE_IN_OUT_CUBIC = 6, /**< Üçüncü derece yumuşak S eğrisi. */
  MT_EASE_IN_SINE = 7,      /**< Sinüs hızlanma. */
  MT_EASE_OUT_SINE = 8,     /**< Sinüs yavaşlama. */
  MT_EASE_IN_OUT_SINE = 9,  /**< Sinüs S eğrisi. */
  MT_EASE_OUT_BACK = 10,    /**< Hedefi hafifçe aşıp oturan eğri. */
  MT_EASE_OUT_BOUNCE = 11   /**< Sekerek duran eğri. */
} MtEaseKind;

/** @brief Yeni tween başlatma parametreleri. */
typedef struct {
  float from;      /**< Başlangıç değeri. */
  float to;        /**< Bitiş değeri. */
  float duration;  /**< Pozitif süre (saniye). */
  MtEaseKind ease; /**< Yumuşatma eğrisi. */
  bool loop;       /**< Süre bitince başa sar. */
  bool ping_pong;  /**< Döngüde ileri-geri salın. */
} MtTweenSpec;

/** @brief Çalışan deterministik değer animasyonu (tween). */
typedef struct {
  float from;      /**< Başlangıç değeri. */
  float to;        /**< Bitiş değeri. */
  float duration;  /**< Pozitif süre (saniye). */
  float elapsed;   /**< Geçen süre (saniye). */
  MtEaseKind ease; /**< Yumuşatma eğrisi. */
  bool loop;       /**< Döngü etkin mi? */
  bool ping_pong;  /**< İleri-geri salınım etkin mi? */
  bool reverse;    /**< Şu an geri yönde mi? */
  bool finished;   /**< Tek seferlik animasyon bitti mi? */
} MtTween;

/** @brief 2D kamera yumuşak takip ve sarsıntı kontrolörü. */
typedef struct {
  MtCamera2 base;     /**< Sarsıntısız temel kamera. */
  float trauma;       /**< Sarsıntı enerjisi [0..1]. */
  float decay_rate;   /**< Travma sönüm hızı (1/s). */
  float max_offset;   /**< En fazla sarsıntı sapması (dünya). */
  float max_angle;    /**< En fazla sarsıntı açısı (radyan). */
  uint64_t rng_state; /**< Deterministik sarsıntı üreteci. */
} MtCameraRig2;

/** @brief 2D kamera takip adımı girdileri. */
typedef struct {
  MtVec2 target;   /**< İzlenecek hedef konumu (dünya). */
  float stiffness; /**< Takip sertliği (>= 0, 1/s). */
  float dt;        /**< Zaman adımı (saniye, >= 0). */
} MtCameraFollowSpec;

/** @brief Yumuşatma eğrisi hesaplama girdisi. */
typedef struct {
  MtEaseKind kind; /**< Eğri türü. */
  float t;         /**< [0..1] aralığına kırpılan ilerleme oranı. */
} MtEaseInput;

/**
 * @brief [0..1] aralığındaki t değeri için yumuşatma eğrisini hesaplar.
 * @param input Eğri türü ve ilerleme oranı.
 * @return Eğri çıktısı.
 */
float mt_ease(MtEaseInput input);

/**
 * @brief Verilen parametrelerle yeni tween başlatır.
 * @param spec Başlangıç, bitiş, süre ve eğri ayarları.
 * @param out Başlatılacak tween.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tween_init(MtTweenSpec spec, MtTween *out);

/**
 * @brief Tween animasyonunu dt saniye ilerletip güncel değeri üretir.
 * @param tween Etkin tween.
 * @param dt Negatif olmayan süre (saniye).
 * @param out_value Güncel hesaplanan değer.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tween_step(MtTween *tween, float dt, float *out_value);

/**
 * @brief 2D kamera takip ve sarsıntı kontrolörünü başlatır.
 * @param base Başlangıç temel kamerası.
 * @param out Başlatılacak kontrolör.
 * @return MT_SUCCESS veya geçersiz kamerada MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_rig2_init(MtCamera2 base, MtCameraRig2 *out);

/**
 * @brief Kamera kontrolörüne [0..1] aralığında sarsıntı travması ekler.
 * @param rig Etkin kontrolör.
 * @param trauma Eklenecek pozitif travma değeri.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_rig2_shake(MtCameraRig2 *rig, float trauma);

/**
 * @brief Kamerayı hedefe yumuşak yaklaştırır ve sarsıntılı çıktıyı üretir.
 * @param rig Etkin kontrolör.
 * @param spec Hedef, sertlik ve zaman adımı.
 * @param out_camera Sarsıntı uygulanmış güncel kamera.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_rig2_step(MtCameraRig2 *rig, MtCameraFollowSpec spec,
                             MtCamera2 *out_camera);

#endif

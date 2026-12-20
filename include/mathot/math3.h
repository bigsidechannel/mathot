#ifndef MATHOT_MATH3_H
#define MATHOT_MATH3_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>

/** @file math3.h
 * @brief 3B vektör, dörtlü (quaternion), 4x4 matris ve perspektif kamera
 * dönüşümleri. Sağ-el koordinat sistemi, sütun-öncelikli (column-major) matris.
 */

/** @brief 3B vektör (sağa X, yukarı Y, izleyiciye +Z). */
typedef struct {
  float x; /**< X bileşeni. */
  float y; /**< Y bileşeni. */
  float z; /**< Z bileşeni. */
} MtVec3;

/** @brief 4B homojen vektör. */
typedef struct {
  float x; /**< X bileşeni. */
  float y; /**< Y bileşeni. */
  float z; /**< Z bileşeni. */
  float w; /**< W bileşeni. */
} MtVec4;

/** @brief Birim dönüş dörtlüsü (x, y, z vektör; w skaler). */
typedef struct {
  float x; /**< X bileşeni. */
  float y; /**< Y bileşeni. */
  float z; /**< Z bileşeni. */
  float w; /**< Skaler bileşen. */
} MtQuat;

/** @brief Sütun-öncelikli 4x4 matris (m[col * 4 + row]). */
typedef struct {
  float m[16]; /**< 16 elemanlı sütun-öncelikli dizi. */
} MtMat4;

/** @brief 3B perspektif kamera tanımı. */
typedef struct {
  MtVec3 position;   /**< Kamera konumu. */
  MtVec3 target;     /**< Bakış hedefi. */
  MtVec3 up;         /**< Yukarı vektörü. */
  float fov_radians; /**< Dikey görüş açısı (radyan). */
  float aspect;      /**< En-boy oranı (> 0). */
  float near_plane;  /**< Yakın kırpma düzlemi (> 0). */
  float far_plane;   /**< Uzak kırpma düzlemi (> near). */
} MtCamera3;

/** @brief İki 3B vektörü toplar. */
MtVec3 mt_vec3_add(MtVec3 a, MtVec3 b);

/** @brief İki 3B vektörün farkını (a - b) döndürür. */
MtVec3 mt_vec3_sub(MtVec3 a, MtVec3 b);

/** @brief İki 3B vektörün nokta çarpımını döndürür. */
float mt_vec3_dot(MtVec3 a, MtVec3 b);

/** @brief İki 3B vektörün çapraz çarpımını (a x b) döndürür. */
MtVec3 mt_vec3_cross(MtVec3 a, MtVec3 b);

/**
 * @brief 3B vektörü birim uzunluğa indirger.
 * @param value Sıfırdan farklı sonlu vektör.
 * @param out Sonucu alan bellek.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_vec3_normalize(MtVec3 value, MtVec3 *out);

/**
 * @brief Eksen ve açıdan (radyan) birim dörtlü oluşturur.
 * @param axis Sıfırdan farklı dönüş ekseni.
 * @param radians Dönüş açısı (radyan).
 * @param out Sonucu alan bellek.
 * @return MT_SUCCESS veya geçersiz eksende MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_quat_from_axis_angle(MtVec3 axis, float radians, MtQuat *out);

/** @brief İki dörtlüyü çarpar (önce b, sonra a dönüşü). */
MtQuat mt_quat_mul(MtQuat a, MtQuat b);

/** @brief Birim dörtlü ile 3B vektörü döndürür. */
MtVec3 mt_quat_rotate_vec3(MtQuat q, MtVec3 v);

/** @brief 4x4 birim matrisi döndürür. */
MtMat4 mt_mat4_identity(void);

/** @brief İki 4x4 matrisi çarpar (a * b). */
MtMat4 mt_mat4_mul(MtMat4 a, MtMat4 b);

/** @brief 4x4 matris ile 4B vektörü çarpar. */
MtVec4 mt_mat4_mul_vec4(MtMat4 m, MtVec4 v);

/**
 * @brief 3B kamera için görünüm-projeksiyon (View * Proj) matrisi üretir.
 * @param camera Geçerli kamera parametreleri.
 * @param out Sonuç 4x4 matrisi.
 * @return MT_SUCCESS veya geçersiz kamerada MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera3_view_proj(const MtCamera3 *camera, MtMat4 *out);

/**
 * @brief 3B kürenin kamera görüş kesiti (frustum) içinde olup olmadığını
 * denetler.
 * @param camera Geçerli kamera.
 * @param center Küre merkezi.
 * @param radius Küre yarıçapı (>= 0).
 * @param out_visible Görünürse true.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera3_in_frustum(const MtCamera3 *camera, MtVec3 center,
                               float radius, bool *out_visible);

/** @brief Hedef çevresinde dönen 3B yörünge kamerası kontrolörü. */
typedef struct {
  MtVec3 target;     /**< Odak noktası. */
  float yaw;         /**< Yatay dönüş açısı (radyan). */
  float pitch;       /**< Dikey eğim açısı (radyan, -1.5..1.5). */
  float distance;    /**< Hedefe uzaklık (> 0.1). */
  float fov_radians; /**< Dikey görüş açısı (radyan). */
  float aspect;      /**< En-boy oranı (> 0). */
  float near_plane;  /**< Yakın kırpma düzlemi (> 0). */
  float far_plane;   /**< Uzak kırpma düzlemi (> near). */
} MtOrbitCamera3;

/**
 * @brief Yörünge kamerasının yaw/pitch açılarını sınırlar dahilinde günceller.
 * @param orbit Güncellenecek yörünge kamerası.
 * @param delta_angles x=yaw farkı, y=pitch farkı (radyan).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_orbit_camera3_rotate(MtOrbitCamera3 *orbit, MtVec2 delta_angles);

/**
 * @brief Yörünge kamerasının hedefe uzaklığını güvenli aralıkta değiştirir.
 * @param orbit Güncellenecek yörünge kamerası.
 * @param factor Pozitif yakınlaşma çarpanı (ör. 0.9 yakınlaştırır).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_orbit_camera3_zoom(MtOrbitCamera3 *orbit, float factor);

/**
 * @brief Yörünge kamerasını standart MtCamera3 yapısına dönüştürür.
 * @param orbit Geçerli yörünge kamerası.
 * @param out Hesaplanan 3B kamera.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_orbit_camera3_to_camera(const MtOrbitCamera3 *orbit,
                                    MtCamera3 *out);

#endif

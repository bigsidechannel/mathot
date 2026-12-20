#ifndef MATHOT_RENDER3_H
#define MATHOT_RENDER3_H

#include <mathot/log.h>
#include <mathot/math3.h>
#include <mathot/renderer.h>
#include <mathot/scene3.h>
#include <stddef.h>
#include <stdint.h>

/** @file render3.h
 * @brief 3B ağ (mesh) geometrisi, yönlü PBR ışıklandırma, Z-buffer derinlik
 * testi ve Vulkan doku sunumuna uyumlu RGBA8 3B çizim hattı.
 */

/** @brief 3B köşe noktası (konum ve birim yüzey normali). */
typedef struct {
  MtVec3 position; /**< Yerel 3B konum. */
  MtVec3 normal;   /**< Yerel yüzey normali. */
} MtVertex3;

/** @brief İndekslenmiş 3B üçgen ağı. */
typedef struct {
  const MtVertex3 *vertices; /**< Köşe dizisi. */
  size_t vertex_count;       /**< Köşe sayısı. */
  const uint32_t *indices;   /**< Üçgen indeks dizisi (3'ün katı). */
  size_t index_count;        /**< İndeks sayısı. */
} MtMesh3;

/** @brief Yönlü 3B ışık kaynağı. */
typedef struct {
  MtVec3 direction; /**< Işık yönü (kaynaktan yüzeye veya tersi). */
  MtColor color;    /**< Işık rengi [0..1]. */
  float intensity;  /**< Işık şiddeti (>= 0). */
  float ambient;    /**< Ortam aydınlatma çarpanı [0..1]. */
} MtDirLight3;

/** @brief 3B çizim için RGBA8 renk ve float Z-buffer hedefi. */
typedef struct {
  uint32_t width;  /**< Piksel genişliği (> 0). */
  uint32_t height; /**< Piksel yüksekliği (> 0). */
  uint8_t *rgba;   /**< width * height * 4 bayt RGBA8 arabelleği. */
  float *depth;    /**< width * height elemanlı derinlik arabelleği. */
} MtRender3Target;

/** @brief Tek bir 3B ağ çizim çağrısının parametreleri. */
typedef struct {
  MtMat4 model;           /**< Model-dünya dönüşüm matrisi. */
  MtPbrMaterial material; /**< PBR malzeme özellikleri. */
  MtDirLight3 light;      /**< Yönlü ışık tanımı. */
} MtDraw3Params;

/** @brief Hazır 3B birim küp ağı (24 köşe, 36 indeks) döndürür. */
MtMesh3 mt_mesh3_unit_cube(void);

/**
 * @brief PBR malzeme ve yönlü ışık için doğrusal yüzey rengini hesaplar.
 * @param normal Dünya uzayı yüzey normali.
 * @param view_dir Yüzeyden kameraya birim yön.
 * @param params Malzeme ve ışık bilgileri.
 * @return Doğrusal RGBA rengi [0..1].
 */
MtColor mt_pbr_shade(MtVec3 normal, MtVec3 view_dir,
                     const MtDraw3Params *params);

/**
 * @brief 3B çizim hedefinin RGBA8 rengini ve Z-buffer derinliğini sıfırlar.
 * @param target Geçerli 3B hedef.
 * @param clear Temizleme rengi.
 * @return MT_SUCCESS veya geçersiz hedefte MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_render3_clear(MtRender3Target *target, MtColor clear);

/**
 * @brief 3B ağı perspektif kamera, arka yüz budaması, Z-buffer derinlik
 * testi ve PBR ışıklandırmayla hedef arabelleğe çizer.
 * @param target Geçerli 3B hedef.
 * @param camera Geçerli 3B perspektif kamera.
 * @param mesh Geçerli üçgen ağı.
 * @param params Model matrisi, PBR malzeme ve ışık.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_render3_draw_mesh(MtRender3Target *target, const MtCamera3 *camera,
                              const MtMesh3 *mesh, const MtDraw3Params *params);

/**
 * @brief 3B sahnedeki tüm düğümleri kendi dünya matrisi ve PBR malzemesiyle
 * CPU Z-buffer hedefine çizer.
 * @param target Geçerli 3B hedef.
 * @param camera Geçerli 3B kamera.
 * @param scene Geçerli 3B sahne grafiği.
 * @param mesh Düğümler için kullanılacak 3B ağ.
 * @param light Yönlü ışık tanımı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_render3_draw_scene(MtRender3Target *target, const MtCamera3 *camera,
                               const MtScene3 *scene, const MtMesh3 *mesh,
                               MtDirLight3 light);

#ifdef MATHOT_HAS_GRAPHICS
/**
 * @brief 3B üçgen ağını doğrudan donanım Vulkan 1.3 PBR boru hattıyla
 * çizim kuyruğuna ekler.
 * @param renderer Açık Vulkan çizici.
 * @param camera Geçerli 3B perspektif kamera.
 * @param mesh Geçerli 3B üçgen ağı.
 * @param params Model matrisi, PBR malzeme ve yönlü ışık.
 * @return MT_SUCCESS veya geçersiz girdi/tahsis hatasında ilgili hata kodu.
 */
MtResult mt_renderer_mesh3(MtRenderer *renderer, const MtCamera3 *camera,
                           const MtMesh3 *mesh, const MtDraw3Params *params);

/**
 * @brief 3B sahnedeki tüm düğümleri dünya matrisleriyle doğrudan GPU Vulkan
 * 1.3 Z-buffer boru hattıyla çizim kuyruğuna ekler.
 * @param renderer Açık Vulkan çizici.
 * @param camera Geçerli 3B kamera.
 * @param scene Geçerli 3B sahne grafiği.
 * @param mesh Düğümler için kullanılacak 3B ağ.
 * @param light Yönlü ışık tanımı.
 * @return MT_SUCCESS veya geçersiz girdi/tahsis hatasında ilgili hata kodu.
 */
MtResult mt_renderer_scene3(MtRenderer *renderer, const MtCamera3 *camera,
                            const MtScene3 *scene, const MtMesh3 *mesh,
                            MtDirLight3 light);
#endif

#endif

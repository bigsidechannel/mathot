#ifndef MATHOT_SCENE3_H
#define MATHOT_SCENE3_H

#include <mathot/log.h>
#include <mathot/math3.h>
#include <mathot/renderer.h>
#include <stddef.h>
#include <stdint.h>

/** @file scene3.h
 * @brief 3B düğüm hiyerarşisi, PBR malzeme tanımı ve glTF 2.0 ikili (.glb)
 * başlık/JSON çözümleyicisi.
 */

enum {
  MT_SCENE3_MAX_NODES = 64, /**< Sahnedeki en fazla 3B düğüm sayısı. */
  MT_SCENE3_NAME_MAX = 48   /**< Düğüm adı arabellek uzunluğu. */
};

/** @brief Fiziksel tabanlı (PBR metallic-roughness) malzeme parametreleri. */
typedef struct {
  MtColor base_color; /**< Temel renk (albedo). */
  float metallic;     /**< Metaliklik [0..1]. */
  float roughness;    /**< Pürüzlülük [0..1]. */
} MtPbrMaterial;

/** @brief 3B sahne düğümü (yerel dönüşüm ve üst düğüm indeksi). */
typedef struct {
  char name[MT_SCENE3_NAME_MAX]; /**< UTF-8 düğüm adı. */
  int32_t parent;                /**< Üst düğüm (-1 ise kök). */
  MtVec3 position;               /**< Yerel konum. */
  MtQuat rotation;               /**< Yerel dönüş dörtlüsü. */
  MtVec3 scale;                  /**< Yerel ölçek. */
  MtPbrMaterial material;        /**< Düğüm PBR malzemesi. */
} MtScene3Node;

/** @brief Sabit kapasiteli 3B sahne grafiği. */
typedef struct {
  MtScene3Node nodes[MT_SCENE3_MAX_NODES]; /**< Düğüm dizisi. */
  size_t count;                            /**< Etkin düğüm sayısı. */
} MtScene3;

/** @brief İncelenmiş glTF 2.0 ikili (.glb) özet bilgisi. */
typedef struct {
  uint32_t version;     /**< glTF ikili sürümü (2 beklenir). */
  uint32_t total_bytes; /**< Başlıkta bildirilen toplam boyut. */
  uint32_t json_bytes;  /**< JSON parça uzunluğu. */
  uint32_t bin_bytes;   /**< İkili parça uzunluğu (yoksa 0). */
  bool has_scenes;      /**< JSON içinde "scenes" anahtarı var mı? */
  bool has_nodes;       /**< JSON içinde "nodes" anahtarı var mı? */
  bool has_meshes;      /**< JSON içinde "meshes" anahtarı var mı? */
  bool has_materials;   /**< JSON içinde "materials" anahtarı var mı? */
} MtGltfInfo;

/**
 * @brief 3B sahneyi boş olarak başlatır.
 * @param scene Başlatılacak sahne.
 * @return MT_SUCCESS veya NULL ise MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_scene3_init(MtScene3 *scene);

/**
 * @brief 3B sahneye yeni düğüm ekler.
 * @param scene Hedef sahne.
 * @param node Eklenecek düğüm tanımı.
 * @param out_index İsteğe bağlı eklenen düğüm indeksi.
 * @return MT_SUCCESS veya sınır/girdi hatasında hata kodu.
 */
MtResult mt_scene3_add_node(MtScene3 *scene, const MtScene3Node *node,
                            size_t *out_index);

/**
 * @brief Belirtilen 3B düğümün dünya uzayı 4x4 dönüşüm matrisini hesaplar.
 * @param scene Geçerli 3B sahne.
 * @param index Düğüm indeksi.
 * @param out Dünya dönüşüm matrisi.
 * @return MT_SUCCESS veya geçersiz indeks/döngüde hata kodu.
 */
MtResult mt_scene3_world_matrix(const MtScene3 *scene, size_t index,
                                MtMat4 *out);

/**
 * @brief Bellekteki glTF 2.0 ikili (.glb) verisinin başlık ve JSON
 * yapısını doğrular.
 * @param data İkili .glb baytları.
 * @param size Bayt uzunluğu.
 * @param out Çözümlenen özet bilgisi.
 * @return MT_SUCCESS veya geçersiz/bozuk .glb verisinde hata kodu.
 */
MtResult mt_gltf_inspect(const uint8_t *data, size_t size, MtGltfInfo *out);

#endif

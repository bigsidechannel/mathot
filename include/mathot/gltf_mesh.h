#ifndef MATHOT_GLTF_MESH_H
#define MATHOT_GLTF_MESH_H

#include <mathot/log.h>
#include <mathot/render3.h>
#include <stddef.h>
#include <stdint.h>

/** @file gltf_mesh.h
 * @brief glTF 2.0 ikili (.glb) 3B üçgen ağı yazma ve yükleme arayüzü.
 */

/** @brief Sahipliği çağıranın elinde olan dinamik 3B üçgen ağı. */
typedef struct {
  MtVertex3 *vertices; /**< Dinamik köşe dizisi. */
  size_t vertex_count; /**< Köşe sayısı. */
  uint32_t *indices;   /**< Dinamik indeks dizisi. */
  size_t index_count;  /**< İndeks sayısı. */
} MtOwnedMesh3;

/**
 * @brief 3B ağı standart glTF 2.0 ikili (.glb) dosyası olarak diske yazar.
 * @param mesh Yazılacak geçerli 3B ağ.
 * @param path Hedef UTF-8 dosya yolu.
 * @return MT_SUCCESS veya girdi/GÇ hatasında ilgili hata kodu.
 */
MtResult mt_gltf_mesh_write_glb(const MtMesh3 *mesh, const char *path);

/**
 * @brief glTF 2.0 ikili (.glb) dosyasından 3B köşe ve indeks verisini yükler.
 * @param path Okunacak UTF-8 dosya yolu.
 * @param out Sahipliği alan 3B ağ (mt_gltf_mesh_free ile bırakılır).
 * @return MT_SUCCESS veya bozuk/eksik dosyada hata kodu.
 */
MtResult mt_gltf_mesh_load_glb(const char *path, MtOwnedMesh3 *out);

/**
 * @brief mt_gltf_mesh_load_glb ile ayrılan belleği serbest bırakır.
 * @param mesh Temizlenecek ağ (NULL etkisiz).
 */
void mt_gltf_mesh_free(MtOwnedMesh3 *mesh);

#endif

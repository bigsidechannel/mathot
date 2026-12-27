#ifndef MATHOT_EDITOR_SCENE_H
#define MATHOT_EDITOR_SCENE_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_scene.h
 * @brief Sürümlü, atomik 2D sahne verisi kaydı ve geri yükleme arayüzü.
 */

/** @brief Sahne nesnesi metin sınırları. */
enum {
  MT_SCENE_NODE_NAME_MAX = 96,
  MT_SCENE_ASSET_PATH_MAX = 256,
};

/** @brief Düzenlenebilir 2D sahnedeki tek bir nesne kaydı. */
typedef struct {
  uint64_t id;                         /**< Sıfırdan farklı kimlik. */
  uint64_t parent_id;                  /**< Üst kimlik (0 = kök). */
  char name[MT_SCENE_NODE_NAME_MAX];   /**< Nesne adı (UTF-8). */
  char asset[MT_SCENE_ASSET_PATH_MAX]; /**< Göreli varlık yolu. */
  MtTransform2 transform;              /**< Konum, açı ve ölçek. */
  bool visible;                        /**< Görünürlük bayrağı. */
} MtEditorNode;

/** @brief Sürümlü 2D sahne belgesi. */
typedef struct {
  uint32_t format_version; /**< Sahne biçim sürümü (1). */
  MtEditorNode *nodes;     /**< Dinamik nesne dizisi. */
  size_t count;            /**< Etkin nesne sayısı. */
  size_t capacity;         /**< Ayrılmış kapasite. */
} MtEditorScene;

/** @brief Boş sahne belgesi başlatır. */
void mt_editor_scene_init(MtEditorScene *scene);

/** @brief Sahne belgesinin belleğini serbest bırakır. NULL etkisiz. */
void mt_editor_scene_free(MtEditorScene *scene);

/**
 * @brief Sahneye benzersiz kimlikli ve geçerli bir nesne ekler.
 * Yinelenen kimlik, sıfır kimlik veya sonlu olmayan dönüşüm reddedilir.
 * @param scene Yaşayan sahne belgesi.
 * @param node Eklenecek nesne verisi.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_editor_scene_add(MtEditorScene *scene, MtEditorNode node);

/**
 * @brief Sahnedeki tüm kimliklerin benzersiz, dönüşümlerin sonlu ve üst
 * bağlantılarının döngüsüz olduğunu doğrular.
 * @param scene Doğrulanacak sahne belgesi.
 * @return MT_SUCCESS, geçersiz yapıda MT_ERROR_INVALID_ARGUMENT veya
 * desteklenmeyen sürümde MT_ERROR_UNSUPPORTED, geçici kimlik dizini
 * ayrılamazsa MT_ERROR_OUT_OF_MEMORY. Sıfır sürüm v1 olarak kabul edilir.
 */
MtResult mt_editor_scene_validate(const MtEditorScene *scene);

/**
 * @brief Sahneyi geçici dosyaya yazıp atomik olarak hedef yola taşır.
 * Geçersiz sahnede hedef dosya korunur. Daha yeni bir şemada
 * MT_ERROR_UNSUPPORTED döner ve hedefe yazılmaz.
 * @param scene Geçerli sahne belgesi.
 * @param path Hedef UTF-8 dosya yolu.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY veya
 * MT_ERROR_IO.
 */
MtResult mt_editor_scene_save(const MtEditorScene *scene, const char *path);

/**
 * @brief Sürümlü sahne dosyasını okuyup bütünlüğünü ve şemasını doğrular.
 * Desteklenmeyen sürüm MT_ERROR_UNSUPPORTED, eksik dosya MT_ERROR_IO, yarım
 * yazma / bozuk sağlama toplamı / yinelenen kimlik MT_ERROR_INVALID_ARGUMENT
 * döndürür ve mevcut out sahnesini değiştirmez.
 * @param path Okunacak UTF-8 dosya yolu.
 * @param out Başarıda yeni sahneyle değiştirilen belge. Hatada korunur.
 * @return MT_SUCCESS veya ilgili hata kodu.
 */
MtResult mt_editor_scene_load(const char *path, MtEditorScene *out);

#endif

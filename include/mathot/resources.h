#ifndef MATHOT_RESOURCES_H
#define MATHOT_RESOURCES_H
#include <mathot/files.h>
#include <mathot/image.h>

/** @file resources.h
 * @brief Eşzamanlı, tek iş parçacıklı varlık deposu.
 */

/** @brief Yüklenen içerik ve sahip kayıtlarını tutar. */
typedef struct MtResources MtResources;
/** @brief Tek sahiplik hakkı. Değer kopyası yeni sahip oluşturmaz. */
typedef struct {
  uint64_t id; /**< Sahip kimliği, sıfır geçersiz. */
} MtAsset;
/** @brief Aynı yolun ikili ve çözülmüş biçimleri ayrı kaynaklardır. */
typedef enum { MT_ASSET_BYTES, MT_ASSET_IMAGE } MtAssetKind;
/** @brief İlk yükleme, son bırakma ve başarılı içerik değişikliği sayıları. */
typedef struct {
  uint64_t loaded;   /**< İlk yükleme sayısı. */
  uint64_t released; /**< Son sahip bırakma sayısı. */
  uint64_t reloaded; /**< Başarılı yenileme sayısı. */
} MtResourceStats;

/** @brief Yaşayan dosya kökünü ödünç alır. Başarıda out yeni depoyu alır.
 * NULL veya tahsis hatası çıktıyı değiştirmez. mt_resources_destroy ile bırak.
 */
MtResult mt_resources_create(const MtVfs *files, MtResources **out);
/** @brief Depoyu ve tüm sahipleri bırakır. Önce bağlı oynatıcıları kapat.
 * NULL etkisizdir.
 */
void mt_resources_destroy(MtResources *resources);
/** @brief Mantıksal yolu ve türü eşleşen veriyi paylaşır.
 * @param resources Yaşayan depo.
 * @param path Çağrı sırasında geçerli mantıksal UTF-8 yol.
 * @param kind İkili içerik veya PNG/JPEG.
 * @param out Başarıda ayrı sahip kimliği. mt_asset_release ile bırak.
 * @return MT_SUCCESS veya girdi, tahsis, okuma ya da çözme hatası.
 * Başarısızlıkta önceki veri ve çıktı korunur.
 */
MtResult mt_asset_acquire(MtResources *resources, const char *path,
                          MtAssetKind kind, MtAsset *out);
/** @brief Geçerli sahipten yeni sahip oluşturur. Hata çıktıyı korur.
 * Başarıda out kimliğini ayrı bırakmak gerekir.
 */
MtResult mt_asset_retain(MtResources *resources, MtAsset asset, MtAsset *out);
/** @brief Sahibi düşürür. Son sahipte veri bırakılır. Geçersiz kimlik
 * MT_ERROR_INVALID_ARGUMENT verir.
 */
MtResult mt_asset_release(MtResources *resources, MtAsset asset);
/** @brief Geçerli görseli salt okunur ödünç verir. Hatalı tür veya kimlik
 * için NULL. Piksel ömrü başarılı yenileme veya sahip bırakmayla biter.
 */
const MtImage *mt_asset_image(const MtResources *resources, MtAsset asset);
/** @brief Geçerli ikili içeriği sahip yaşadıkça salt okunur ödünç verir.
 * Geçersiz tür veya kimlik için NULL.
 */
const MtBlob *mt_asset_bytes(const MtResources *resources, MtAsset asset);
/** @brief Tüm görsellerde değişiklikleri denetler. Yeni görüntü çözülmeden
 * eskiyi bırakmaz. Başarılı dosyaları günceller, ilk hatayı veya MT_SUCCESS
 * döndürür. İkili varlıklar değişmez.
 */
MtResult mt_resources_refresh(MtResources *resources);
/** @brief Sayaç kopyası. NULL için tümü sıfır. */
MtResourceStats mt_resources_stats(const MtResources *resources);
#endif

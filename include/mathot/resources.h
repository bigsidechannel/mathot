#ifndef MATHOT_RESOURCES_H
#define MATHOT_RESOURCES_H
#include <mathot/files.h>
#include <mathot/image.h>

/** @file resources.h
 * @brief Eşzamanlı ve asenkron varlık deposu.
 */

/** @brief Yüklenen içerik ve sahip kayıtlarını tutar. */
typedef struct MtResources MtResources;
/** @brief Tek sahiplik hakkı. Değer kopyası yeni sahip oluşturmaz. */
typedef struct {
  uint64_t id; /**< Sahip kimliği, sıfır geçersiz. */
} MtAsset;
/** @brief Arka planda çalışan yükleme işi. Sıfır geçersizdir. */
typedef struct {
  uint64_t id; /**< İş kimliği, sıfır geçersiz. */
} MtAssetJob;
/** @brief Aynı yolun ikili ve çözülmüş biçimleri ayrı kaynaklardır. */
typedef enum { MT_ASSET_BYTES, MT_ASSET_IMAGE } MtAssetKind;
/** @brief Asenkron yükleme işinin durumu. */
typedef enum {
  MT_JOB_PENDING = 0,   /**< Arka planda sürüyor. */
  MT_JOB_READY = 1,     /**< Tamamlandı, varlık hazır. */
  MT_JOB_FAILED = 2,    /**< Okuma veya çözme başarısız. */
  MT_JOB_CANCELLED = 3, /**< İptal edildi. */
} MtJobState;
/** @brief Yükleme, bırakma, yenileme ve CPU bellek sayaçları. */
typedef struct {
  uint64_t loaded;      /**< İlk yükleme sayısı. */
  uint64_t released;    /**< Son sahip bırakma sayısı. */
  uint64_t reloaded;    /**< Başarılı yenileme sayısı. */
  size_t current_bytes; /**< Depodaki etkin bayt toplamı. */
  size_t peak_bytes;    /**< En yüksek depolanan bayt. */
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
/** @brief Yüklü varlıkların mantıksal yolunu taşıma isteği. */
typedef struct {
  const char *old_path; /**< Mevcut mantıksal UTF-8 yol. */
  const char *new_path; /**< Yeni mantıksal UTF-8 yol. */
} MtAssetRelocate;

/** @brief Mantıksal yolu değişen yüklü varlıkların kimliklerini koruyarak
 * yollarını atomik olarak günceller. Aynı yol için no-op MT_SUCCESS döner.
 * Boş/NULL yol, eksik old_path veya çakışan new_path MT_ERROR_INVALID_ARGUMENT
 * döndürür ve mevcut yolları korur.
 */
MtResult mt_resources_relocate(MtResources *resources, MtAssetRelocate spec);
/** @brief Yaşayan varlık sahibinin güncel mantıksal UTF-8 yolunu döndürür.
 * Geçersiz veya bırakılmış kimlikte NULL verir. Ömrü sahip/taşıma ile sınırlı.
 */
const char *mt_asset_path(const MtResources *resources, MtAsset asset);
/** @brief Verilen yol ve türde depoda canlı önbellek kaydı olup olmadığını
 * döndürür. NULL veya geçersiz girdide false verir.
 */
bool mt_resources_is_cached(const MtResources *resources, const char *path,
                            MtAssetKind kind);
/** @brief Sayaç kopyası. NULL için tümü sıfır. */
MtResourceStats mt_resources_stats(const MtResources *resources);

/** @brief Varlığı arka plan iş parçacığında okumaya ve çözmeye başlar.
 * @param resources Yaşayan depo.
 * @param path Çağrı sırasında geçerli mantıksal UTF-8 yol (kopyalanır).
 * @param kind İkili içerik veya PNG/JPEG/KTX2.
 * @param out Başarıda yeni iş kimliği. poll, wait veya cancel ile kapat.
 * @return MT_SUCCESS veya geçersiz girdi, tahsis ya da iş parçacığı hatası.
 */
MtResult mt_asset_acquire_async(MtResources *resources, const char *path,
                                MtAssetKind kind, MtAssetJob *out);

/** @brief Asenkron işin durumunu beklemeden denetler.
 * İş tamamlandıysa sonucu ana depoya aktarır ve iş kaydını kapatır.
 * @param resources Yaşayan depo.
 * @param job Canlı iş kimliği.
 * @param state Başarıda güncel iş durumu.
 * @param out İş hazır olduğunda yeni sahip kimliği (diğer durumlarda değişmez).
 * @return MT_SUCCESS (PENDING veya READY), işin hata kodu (FAILED) veya
 * geçersiz girdi hatası.
 */
MtResult mt_asset_job_poll(MtResources *resources, MtAssetJob job,
                           MtJobState *state, MtAsset *out);

/** @brief Asenkron iş bitene kadar bekler ve sonucu ana depoya aktarır.
 * @param resources Yaşayan depo.
 * @param job Canlı iş kimliği. Çağrı sonunda iş kaydı kapatılır.
 * @param out Başarıda yeni sahip kimliği. Hata çıktıyı korur.
 * @return MT_SUCCESS veya okuma/çözme/geçersiz girdi hatası.
 */
MtResult mt_asset_job_wait(MtResources *resources, MtAssetJob job,
                           MtAsset *out);

/** @brief Asenkron işi iptal eder, işçiyi bekler ve geçici veriyi bırakır.
 * Depoya yeni varlık eklenmez. Geçersiz kimlik MT_ERROR_INVALID_ARGUMENT verir.
 */
MtResult mt_asset_job_cancel(MtResources *resources, MtAssetJob job);
#endif

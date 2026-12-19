#ifndef MATHOT_FILES_H
#define MATHOT_FILES_H
#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file files.h
 * @brief Klasör ve paket tabanlı mantıksal yollar ve TOML değerleri.
 */

/** @brief Salt okunur dosya kökü. */
typedef struct MtVfs MtVfs;
/** @brief Ayrıştırılmış TOML belgesi. */
typedef struct MtSettings MtSettings;
/** @brief Sonuna sıfır eklenmiş ikili veri ve sıfır hariç bayt sayısı. */
typedef struct {
  uint8_t *bytes; /**< Sıfır sonlandırıcılı içerik. */
  size_t size;    /**< Sonlandırıcı hariç bayt sayısı. */
} MtBlob;
/** @brief Desteklenen TOML skaler türleri. */
typedef enum { MT_INTEGER, MT_NUMBER, MT_BOOLEAN, MT_STRING } MtValueType;
/** @brief Türü sorguda seçilen değer. Metin ayar nesnesine aittir. */
typedef union {
  int64_t integer;    /**< İşaretli tam sayı. */
  double number;      /**< Sonlu ondalık sayı. */
  bool boolean;       /**< Mantıksal değer. */
  const char *string; /**< Ayarlardan ödünç metin. */
} MtValue;

/** @brief Yerel UTF-8 klasör yolunu kopyalar. Dosyalar okumada açılır.
 * Başarıda out sahipliği alır. NULL, boş kök veya tahsis hatası çıktıyı korur.
 */
MtResult mt_vfs_open(const char *root, MtVfs **out);
/** @brief Yerel UTF-8 yoldan küçük bir .pak v1 arşivini belleğe alır.
 * Başarıda out çağırana ait kökü alır. mt_vfs_close ile bırakılır.
 * Geçersiz girdi, tahsis, eksik veya bozuk paket hatası çıktıyı korur.
 */
MtResult mt_vfs_open_package(const char *path, MtVfs **out);
/** @brief Dosya kökünü bırakır. NULL etkisizdir. */
void mt_vfs_close(MtVfs *files);
/** @brief Bağıl UTF-8 yolu okur. Ayraç eğik çizgidir.
 * @param files Yaşayan kök.
 * @param path Çağrı boyunca geçerli, boş olmayan mantıksal yol.
 * @param out Başarıda sahiplenilecek bağımsız veri. mt_blob_free ile bırak.
 * @return MT_SUCCESS veya girdi, tahsis ya da G/Ç hatası. Hata çıktıyı korur.
 */
MtResult mt_vfs_read(const MtVfs *files, const char *path, MtBlob *out);
/** @brief Çağıranın verisini bırakıp alanları sıfırlar. NULL etkisizdir. */
void mt_blob_free(MtBlob *blob);

/** @brief Yaşayan kökten UTF-8 mantıksal yoldaki TOML verisini ayrıştırır.
 * Başarıda out bağımsız nesneyi alır, mt_settings_destroy ile bırakır.
 * Hatalı TOML, geçersiz girdi, tahsis veya G/Ç hatası çıktıyı korur.
 */
MtResult mt_settings_load(const MtVfs *files, const char *path,
                          MtSettings **out);
/** @brief Ayarları ve ödünç metinleri bırakır. NULL etkisizdir. */
void mt_settings_destroy(MtSettings *settings);
/** @brief Noktayla ayrılmış 1–255 baytlık anahtarı seçilen türde okur.
 * @param settings Yaşayan ayarlar.
 * @param key Çağrıda geçerli çok parçalı anahtar.
 * @param type İstenen tür. Sayı türü sonlu TOML ondalıklarını kabul eder.
 * @param out Başarıda değer kopyası. Metin ayarlar bırakılana dek geçerlidir.
 * @return MT_SUCCESS veya eksik alan, tür uyuşmazlığı ya da geçersiz
 * girdide MT_ERROR_INVALID_ARGUMENT. Hata çıktıyı korur.
 */
MtResult mt_settings_get(const MtSettings *settings, const char *key,
                         MtValueType type, MtValue *out);
#endif

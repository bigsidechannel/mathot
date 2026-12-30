#ifndef MATHOT_SAVE_H
#define MATHOT_SAVE_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file save.h
 * @brief Sürümlü ve bütünlük doğrulamalı kayıt ile ayar deposu.
 */

/** @brief Anahtar-değer çiftlerini tutan kayıt/ayar nesnesi. */
typedef struct MtSave MtSave;

/**
 * @brief Boş bir kayıt/ayar nesnesi oluşturur.
 * @param out Başarıda sahipliği alan adres. mt_save_destroy ile bırakılır.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_save_create(MtSave **out);

/** @brief Kayıt nesnesini ve tüm kopyalanmış metinleri bırakır. NULL etkisiz.
 */
void mt_save_destroy(MtSave *save);

/** @brief Kayıtlı anahtar sayısını döndürür. NULL için 0 döner. */
size_t mt_save_count(const MtSave *save);

/** @brief Desteklenen kayıt/ayar değer türleri. */
typedef enum {
  MT_SAVE_INT = 0,    /**< 64 bit işaretli tam sayı. */
  MT_SAVE_NUMBER = 1, /**< Sonlu çift duyarlıklı ondalık sayı. */
  MT_SAVE_BOOL = 2,   /**< Mantıksal değer. */
  MT_SAVE_STRING = 3, /**< Sıfır sonlandırmalı UTF-8 metin. */
} MtSaveType;

/** @brief Türüyle birlikte tek bir kayıt/ayar değeri. */
typedef struct {
  MtSaveType type;    /**< Değerin türü. */
  int64_t integer;    /**< MT_SAVE_INT değeri. */
  double number;      /**< MT_SAVE_NUMBER değeri (sonlu). */
  bool boolean;       /**< MT_SAVE_BOOL değeri. */
  const char *string; /**< MT_SAVE_STRING değeri (kopyalanır). */
} MtSaveValue;

/**
 * @brief Anahtar için seçilen türde değer kaydeder veya günceller.
 * @param save Yaşayan kayıt nesnesi.
 * @param key Boş olmayan, [A-Za-z0-9_.-] karakterlerinden oluşan anahtar.
 * @param value Türü ve içeriği geçerli kayıt değeri.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_save_set(MtSave *save, const char *key, MtSaveValue value);

/**
 * @brief Anahtara ait tam sayı değerini okur.
 * @param save Yaşayan kayıt nesnesi.
 * @param key Aranan anahtar.
 * @param out Başarıda değeri alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya eksik/tür uyuşmazlığında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_save_get_int(const MtSave *save, const char *key, int64_t *out);

/**
 * @brief Anahtara ait ondalık sayıyı okur.
 * @param save Yaşayan kayıt nesnesi.
 * @param key Aranan anahtar.
 * @param out Başarıda değeri alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya eksik/tür uyuşmazlığında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_save_get_number(const MtSave *save, const char *key, double *out);

/**
 * @brief Anahtara ait mantıksal değeri okur.
 * @param save Yaşayan kayıt nesnesi.
 * @param key Aranan anahtar.
 * @param out Başarıda değeri alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya eksik/tür uyuşmazlığında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_save_get_bool(const MtSave *save, const char *key, bool *out);

/**
 * @brief Anahtara ait metni ödünç işaretçi olarak okur.
 * Döndürülen metin kayıt nesnesi değiştirilene veya bırakılana kadar
 * geçerlidir.
 * @param save Yaşayan kayıt nesnesi.
 * @param key Aranan anahtar.
 * @param out Başarıda metin işaretçisini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya eksik/tür uyuşmazlığında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_save_get_string(const MtSave *save, const char *key,
                            const char **out);

/**
 * @brief Kayıt nesnesini sürümlü ve bütünlük sağlama toplamlı metin dosyasına
 * yazar.
 * @param save Yaşayan kayıt nesnesi.
 * @param path Hedef dosya yolu (UTF-8, boş olamaz).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY veya
 * MT_ERROR_IO.
 */
MtResult mt_save_write_file(const MtSave *save, const char *path);

/**
 * @brief Sürümlü kayıt dosyasını okuyup bütünlüğünü ve tüm alanlarını doğrular.
 * Eksik dosya MT_ERROR_IO, bozuk sağlama toplamı, desteklenmeyen sürüm veya
 * hatalı satır MT_ERROR_INVALID_ARGUMENT döndürür ve out değişmez.
 * @param path Okunacak dosya yolu (UTF-8, boş olamaz).
 * @param out Başarıda yeni kayıt nesnesinin sahipliğini alan adres.
 * @return MT_SUCCESS, MT_ERROR_IO, MT_ERROR_INVALID_ARGUMENT veya
 * MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_save_read_file(const char *path, MtSave **out);

/** @brief Kayıt sürümü yükseltme geri çağrısına iletilen sürüm bilgisi. */
typedef struct {
  uint32_t from_version;   /**< Dosyadan okunan özgün biçim sürümü. */
  uint32_t target_version; /**< Hedeflenen güncel biçim sürümü. */
  void *user_data;         /**< Çağıran tarafından verilen bağlam. */
} MtSaveMigrateInfo;

/** @brief Eski sürüm kaydını hedef sürüme dönüştüren geri çağrı türü. */
typedef MtResult (*MtSaveMigrateFn)(MtSave *save, MtSaveMigrateInfo info);

/** @brief Sürümlü ve göç destekli kayıt okuma seçenekleri. */
typedef struct {
  uint32_t min_version;    /**< Kabul edilen en düşük biçim sürümü (>= 1). */
  uint32_t target_version; /**< Hedeflenen en yüksek biçim sürümü. */
  MtSaveMigrateFn migrate; /**< Eski sürümü yükselten isteğe bağlı işlev. */
  void *user_data;         /**< Geri çağrıya iletilecek kullanıcı bağlamı. */
} MtSaveReadOptions;

/** @brief İçerik karşılaştırması için iki kayıt nesnesi çifti. */
typedef struct {
  const MtSave *first;  /**< Birinci kayıt nesnesi. */
  const MtSave *second; /**< İkinci kayıt nesnesi. */
} MtSavePair;

/**
 * @brief Kayıt nesnesinin etkin biçim sürümünü döndürür.
 * @param save Kayıt nesnesi (NULL olabilir).
 * @return Etkin sürüm numarası veya NULL için 0.
 */
uint32_t mt_save_version(const MtSave *save);

/**
 * @brief Kayıt nesnesinden belirtilen anahtarı siler.
 * @param save Yaşayan kayıt nesnesi.
 * @param key Silinecek geçerli anahtar adı.
 * @return MT_SUCCESS veya eksik/geçersiz anahtarda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_save_remove(MtSave *save, const char *key);

/**
 * @brief Kayıt nesnesini belirtilen sürüm başlığıyla atomik olarak dosyaya
 * yazar.
 * @param save Yaşayan kayıt nesnesi.
 * @param version Yazılacak biçim sürümü (1..1000000).
 * @param path Hedef dosya yolu (UTF-8, boş olamaz).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY veya
 * MT_ERROR_IO.
 */
MtResult mt_save_write_versioned(const MtSave *save, uint32_t version,
                                 const char *path);

/**
 * @brief Sürümlü kayıt dosyasını doğrular, gerekirse göç geri çağrısıyla hedef
 * sürüme yükseltir.
 * @param path Okunacak dosya yolu (UTF-8, boş olamaz).
 * @param options Kabul edilen sürüm aralığı ve göç geri çağrısı seçenekleri.
 * @param out Başarıda yeni kayıt nesnesinin sahipliğini alan adres.
 * @param out_source_version İsteğe bağlı olarak dosyadaki özgün sürümü alır.
 * @return MT_SUCCESS, MT_ERROR_IO, MT_ERROR_INVALID_ARGUMENT,
 * MT_ERROR_OUT_OF_MEMORY veya göç işlevinin hata kodu.
 */
MtResult mt_save_read_migrated(const char *path, MtSaveReadOptions options,
                               MtSave **out, uint32_t *out_source_version);

/**
 * @brief İki kayıt nesnesinin aynı anahtarlara ve bit düzeyinde aynı değerlere
 * sahip olup olmadığını denetler.
 * @param pair Karşılaştırılacak kayıt çifti.
 * @return İçerikler birebir eşitse true, aksi halde false.
 */
bool mt_save_equal(MtSavePair pair);

#endif

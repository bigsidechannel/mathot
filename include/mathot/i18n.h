#ifndef MATHOT_I18N_H
#define MATHOT_I18N_H

#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file i18n.h
 * @brief UTF-8 destekli anahtar-değer yerelleştirme tablosu, çalışma zamanı
 * dil değişimi ve tekil/çoğul seçim yardımcısı.
 */

enum {
  MT_I18N_MAX_ENTRIES = 128, /**< Tablodaki en fazla çeviri girdisi. */
  MT_I18N_LOCALE_MAX = 16,   /**< Dil kodu arabellek uzunluğu. */
  MT_I18N_KEY_MAX = 48,      /**< Anahtar arabellek uzunluğu. */
  MT_I18N_VALUE_MAX = 128    /**< Çeviri metni arabellek uzunluğu. */
};

/** @brief Tek bir dil-anahtar-metin çeviri kaydı. */
typedef struct {
  char locale[MT_I18N_LOCALE_MAX]; /**< Dil kodu (ör. "tr", "en"). */
  char key[MT_I18N_KEY_MAX];       /**< Çeviri anahtarı. */
  char value[MT_I18N_VALUE_MAX];   /**< UTF-8 çeviri metni. */
} MtI18nEntry;

/** @brief Yeni çeviri eklemek için bağlama tanımı. */
typedef struct {
  const char *locale; /**< Dil kodu. */
  const char *key;    /**< Çeviri anahtarı. */
  const char *value;  /**< UTF-8 çeviri değeri. */
} MtI18nBinding;

/** @brief Çoğul biçimi seçimi için tekil/çoğul anahtar çifti. */
typedef struct {
  const char *singular_key; /**< Sayı == 1 iken kullanılacak anahtar. */
  const char *plural_key;   /**< Diğer sayılarda kullanılacak anahtar. */
  uint64_t count;           /**< Öğe sayısı. */
} MtI18nPluralQuery;

/** @brief Çalışma zamanı yerelleştirme tablosu. */
typedef struct {
  char active_locale[MT_I18N_LOCALE_MAX];   /**< Etkin dil kodu. */
  MtI18nEntry entries[MT_I18N_MAX_ENTRIES]; /**< Kayıtlı çeviriler. */
  size_t count;                             /**< Kayıt sayısı. */
} MtI18n;

/**
 * @brief Yerelleştirme tablosunu belirtilen başlangıç diliyle sıfırlar.
 * @param table Başlatılacak tablo.
 * @param default_locale Başlangıç dil kodu (boş olamaz).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_i18n_init(MtI18n *table, const char *default_locale);

/**
 * @brief Çalışma zamanında etkin dili değiştirir.
 * @param table Hedef tablo.
 * @param locale Yeni dil kodu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_i18n_set_locale(MtI18n *table, const char *locale);

/**
 * @brief Tabloya yeni çeviri ekler veya aynı dil+anahtar varsa günceller.
 * @param table Hedef tablo.
 * @param binding Dil, anahtar ve metin tanımı.
 * @return MT_SUCCESS veya sınır/girdi hatasında hata kodu.
 */
MtResult mt_i18n_add(MtI18n *table, MtI18nBinding binding);

/**
 * @brief Etkin dilde anahtara karşılık gelen UTF-8 metni döndürür.
 * Bulunamazsa anahtarın kendisini geri dönüş olarak döndürür.
 * @param table Yerelleştirme tablosu.
 * @param key Aranan anahtar.
 * @return Çeviri metni veya bulunamazsa key (NULL girdide "").
 */
const char *mt_i18n_get(const MtI18n *table, const char *key);

/**
 * @brief Sayıya göre tekil veya çoğul anahtarın çevirisini döndürür.
 * @param table Yerelleştirme tablosu.
 * @param query Tekil/çoğul anahtar ve sayı bilgisi.
 * @return Uygun çeviri metni veya anahtar geri dönüşü.
 */
const char *mt_i18n_plural(const MtI18n *table, MtI18nPluralQuery query);

#endif

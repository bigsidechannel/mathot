#ifndef MATHOT_EDITOR_PROJECT_H
#define MATHOT_EDITOR_PROJECT_H

#include <mathot/log.h>
#include <stdint.h>

/** @file editor_project.h
 * @brief Sürümlü editör projesi oluşturma, taşıma ve yeniden açma arayüzü.
 */

/** @brief Proje üstveri metin uzunluk sınırları. */
enum {
  MT_PROJECT_NAME_MAX = 128,
  MT_PROJECT_SCENE_MAX = 256,
  MT_PROJECT_VERSION_MAX = 32,
};

/** @brief Yeni proje oluşturma girdisi. */
typedef struct {
  const char *directory; /**< Hedef proje klasörü (UTF-8, boş olamaz). */
  const char *name;      /**< Proje adı (UTF-8, satır sonu içermez). */
} MtProjectCreateSpec;

/** @brief Açılan veya oluşturulan projenin mutlak yol içermeyen üstverisi. */
typedef struct {
  uint32_t format_version;                     /**< Biçim sürümü (1). */
  char name[MT_PROJECT_NAME_MAX];              /**< Proje adı. */
  char engine_version[MT_PROJECT_VERSION_MAX]; /**< Motor sürümü. */
  char main_scene[MT_PROJECT_SCENE_MAX];       /**< Ana sahne yolu. */
} MtEditorProject;

/**
 * @brief Boş veya yeni klasörde sürümlü bir mathot projesi oluşturur.
 * Dolu klasörde mevcut dosyaları korur ve MT_ERROR_INVALID_ARGUMENT döndürür.
 * Proje dosyası mutlak yol tutmadığından klasör taşındığında açılabilir.
 * @param spec Hedef UTF-8 klasör yolu ve proje adı.
 * @param out Başarıda proje üstverisini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS, dolu klasör veya geçersiz girdide
 * MT_ERROR_INVALID_ARGUMENT, disk hatasında MT_ERROR_IO veya bellek hatasında
 * MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_editor_project_create(MtProjectCreateSpec spec,
                                  MtEditorProject *out);

/**
 * @brief Verilen klasördeki project.mtproj dosyasını okuyup doğrular.
 * Eksik proje dosyası MT_ERROR_IO, desteklenmeyen sürüm MT_ERROR_UNSUPPORTED,
 * bozuk sağlama toplamı veya geçersiz alan MT_ERROR_INVALID_ARGUMENT döndürür.
 * @param directory Proje klasörü yolu (UTF-8, boş olamaz).
 * @param out Başarıda proje üstverisini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya ilgili hata kodu. Hata çıktıyı korur.
 */
MtResult mt_editor_project_open(const char *directory, MtEditorProject *out);

/**
 * @brief Projedeki başlangıç sahnesini (main_scene) atomik olarak günceller.
 * Geçersiz sahne yolu veya bozuk proje dosyasında mevcut dosyayı korur.
 * @param directory Proje klasörü yolu (UTF-8, boş olamaz).
 * @param main_scene Göreli sahne yolu (örn. "scenes/level2.mtscene").
 * @param out İsteğe bağlı güncellenmiş proje üstverisi (NULL olabilir).
 * @return MT_SUCCESS veya ilgili hata kodu.
 */
MtResult mt_editor_project_set_main_scene(const char *directory,
                                          const char *main_scene,
                                          MtEditorProject *out);

#endif

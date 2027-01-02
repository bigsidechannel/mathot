#ifndef MATHOT_EDITOR_PROJECT_H
#define MATHOT_EDITOR_PROJECT_H

#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_project.h
 * @brief Sürümlü editör projesi oluşturma, taşıma, yeniden açma ve Project Hub
 * şablon/son projeler arayüzü.
 */

/** @brief Proje üstveri metin uzunluk sınırları. */
enum {
  MT_PROJECT_NAME_MAX = 128,
  MT_PROJECT_SCENE_MAX = 256,
  MT_PROJECT_VERSION_MAX = 32,
  MT_HUB_RECENT_MAX = 16,
  MT_HUB_PATH_MAX = 512,
  MT_HUB_TEMPLATE_MAX = 64,
  MT_HUB_PREVIEW_NODES_MAX = 16,
};

/** @brief Tür şablonlarının öne çıkan motor yetenek bayrakları. */
enum : uint32_t {
  MT_TPL_FEAT_NONE = 0U,
  MT_TPL_FEAT_PHYSICS = 1U << 0U,
  MT_TPL_FEAT_TILEMAP = 1U << 1U,
  MT_TPL_FEAT_DIALOGUE = 1U << 2U,
  MT_TPL_FEAT_COMBAT = 1U << 3U,
  MT_TPL_FEAT_AUDIO_SYNC = 1U << 4U,
  MT_TPL_FEAT_MULTIPLAYER = 1U << 5U,
  MT_TPL_FEAT_CARDS_UI = 1U << 6U,
};

/** @brief Project Hub proje sağlık, SDK ve sürüm uyarı bayrakları. */
enum : uint32_t {
  MT_HUB_HEALTH_OK = 0U,
  MT_HUB_WARN_MISSING_PROJECT = 1U << 0U,
  MT_HUB_WARN_CORRUPT_PROJECT = 1U << 1U,
  MT_HUB_WARN_MISSING_SCENE = 1U << 2U,
  MT_HUB_WARN_MISSING_SDK = 1U << 3U,
  MT_HUB_WARN_VERSION_MISMATCH = 1U << 4U,
  MT_HUB_WARN_MISSING_ASSETS = 1U << 5U,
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

/** @brief Mini sahne önizlemesi için [0, 1] aralığına normalize edilmiş kutu.
 */
typedef struct {
  float x;            /**< Sol kenar [0, 1]. */
  float y;            /**< Alt kenar [0, 1]. */
  float w;            /**< Genişlik (0, 1]. */
  float h;            /**< Yükseklik (0, 1]. */
  uint32_t color_rgb; /**< sRGB 0xRRGGBB önizleme rengi. */
} MtHubPreviewBox;

/** @brief Project Hub son açılan proje kaydı ve canlı sağlık özeti. */
typedef struct {
  char path[MT_HUB_PATH_MAX];     /**< Proje klasör yolu (UTF-8). */
  char name[MT_PROJECT_NAME_MAX]; /**< Proje görünen adı. */
  char engine_version[MT_PROJECT_VERSION_MAX]; /**< Proje motor sürümü. */
  uint64_t last_opened_sec; /**< Son açılma Unix zaman damgası (sn). */
  uint32_t health_flags;    /**< MT_HUB_WARN_* bayrak maskesi. */
  size_t scene_node_count;  /**< Ana sahnedeki toplam düğüm sayısı. */
  size_t preview_count;     /**< Dolu önizleme kutusu sayısı. */
  MtHubPreviewBox preview[MT_HUB_PREVIEW_NODES_MAX]; /**< Önizleme kutuları. */
} MtHubRecentEntry;

/** @brief Project Hub son projeler listesi. */
typedef struct {
  MtHubRecentEntry entries[MT_HUB_RECENT_MAX]; /**< MRU sıralı kayıtlar. */
  size_t count;                                /**< Etkin kayıt sayısı. */
} MtHubRecentList;

/** @brief Metadata for a built-in project template. */
typedef struct {
  const char *id;       /**< Stable template ID (e.g. "metroidvania"). */
  const char *title;    /**< English title shown in Studio. */
  const char *category; /**< Category (Core, Action, Strategy, etc.). */
  const char *summary;  /**< Short English description. */
  uint32_t features;    /**< MT_TPL_FEAT_* capability flags. */
  uint32_t accent_rgb;  /**< Obsidian Dark card accent color. */
  size_t node_count;    /**< Initial node count in the main scene. */
  bool has_module;      /**< Whether the template includes C23 SDK & module. */
} MtHubTemplateInfo;

/** @brief Input parameters for computing a template catalog page window. */
typedef struct {
  size_t total_items;    /**< Total matching catalog items. */
  size_t per_page;       /**< Items per page (>= 1). */
  size_t requested_page; /**< Caller-requested 0-based page index. */
} MtHubPaginateSpec;

/** @brief Computed pagination slice for an arbitrary-size template catalog. */
typedef struct {
  size_t total_items;    /**< Total matching catalog items. */
  size_t per_page;       /**< Items per page (>= 1). */
  size_t requested_page; /**< Caller-requested 0-based page index. */
  size_t page_count;     /**< Total pages (>= 1). */
  size_t current_page;   /**< Clamped 0-based page index. */
  size_t start_index;    /**< First item index on current page. */
  size_t item_count;     /**< Number of items on current page. */
} MtHubPageWindow;

/** @brief Tür şablonundan yeni proje oluşturma girdisi. */
typedef struct {
  const char *directory;       /**< Hedef boş/yeni proje klasörü (UTF-8). */
  const char *name;            /**< Proje adı (NULL ise klasör adı). */
  const char *template_id;     /**< Şablon kimliği. */
  const char *editor_data_dir; /**< İsteğe bağlı editor-data klasörü. */
} MtHubCreateFromTemplateSpec;

/** @brief Vitrin (showcase) projesini çalışma klasörüne kopyalama girdisi. */
typedef struct {
  const char *showcase_dir;    /**< Kaynak vitrin dizini (UTF-8). */
  const char *target_dir;      /**< Hedef boş/yeni klasör (UTF-8). */
  const char *project_name;    /**< Oluşturulacak proje adı. */
  const char *editor_data_dir; /**< İsteğe bağlı editor-data klasörü. */
} MtHubCopyShowcaseSpec;

/** @brief Yerleşik başlangıç şablonu sayısını döndürür. */
size_t mt_editor_hub_template_count(void);

/** @brief Dizine göre şablon üstverisini döndürür; sınır dışında NULL. */
const MtHubTemplateInfo *mt_editor_hub_template_at(size_t index);

/** @brief Kimliğe göre şablon üstverisini arar; bulunamazsa NULL. */
const MtHubTemplateInfo *mt_editor_hub_template_find(const char *template_id);

/** @brief Her boyuttaki şablon kataloğu (0, 15, 17+) için sayfalama aralığını
 * hesaplar; kesme veya taşma yapmaz. */
MtHubPageWindow mt_editor_hub_paginate(MtHubPaginateSpec spec);

/**
 * @brief Seçilen tür şablonundan sürümlü Mathot projesi, ana sahne ve C23
 * oynanış modülü oluşturur.
 * @param spec Hedef klasör, proje adı, şablon kimliği ve isteğe bağlı varlık
 * kaynağı.
 * @param out Başarıda oluşturulan proje üstverisini alır. Hatada değişmez.
 * @return MT_SUCCESS veya uygun hata kodu.
 */
MtResult mt_editor_hub_create_from_template(MtHubCreateFromTemplateSpec spec,
                                            MtEditorProject *out);

/**
 * @brief Vitrin oyun kaynaklarını yeni bir Mathot Studio projesine güvenli
 * biçimde kopyalar.
 * @param spec Kaynak vitrin dizini, hedef boş klasör ve proje bilgileri.
 * @param out Başarıda oluşturulan proje üstverisini alır. Hatada değişmez.
 * @return MT_SUCCESS veya uygun hata kodu.
 */
MtResult mt_editor_hub_copy_showcase(MtHubCopyShowcaseSpec spec,
                                     MtEditorProject *out);

/**
 * @brief Proje klasörünün sürüm, SDK, sahne ve varlık sağlığını denetler ve
 * mini önizleme kutularını üretir.
 * @param directory Proje klasörü yolu (UTF-8).
 * @param out Başarıda sağlık özeti ve önizlemeyi alır. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_hub_inspect_project(const char *directory,
                                       MtHubRecentEntry *out);

/**
 * @brief Sürümlü son projeler dosyasını (mathot-hub-v1) doğrular ve yükler.
 * Dosya yoksa boş liste ile MT_SUCCESS döner.
 * @param file_path Kayıt dosyası yolu (UTF-8).
 * @param out Başarıda yüklenen ve canlı denetlenen listeyi alır. Hatada
 * değişmez.
 * @return MT_SUCCESS, sürüm uyuşmazlığında MT_ERROR_UNSUPPORTED veya bozuk
 * dosyada MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_hub_recent_load(const char *file_path, MtHubRecentList *out);

/**
 * @brief Son projeler listesini FNV-1a sağlama toplamıyla atomik olarak yazar.
 * @param file_path Hedef kayıt dosyası yolu (UTF-8).
 * @param list Kaydedilecek liste.
 * @return MT_SUCCESS veya uygun hata kodu.
 */
MtResult mt_editor_hub_recent_save(const char *file_path,
                                   const MtHubRecentList *list);

/**
 * @brief Bir proje klasörünü son projeler listesinin başına taşır veya ekler.
 * @param list Güncellenecek liste.
 * @param directory Proje klasör yolu (UTF-8).
 * @param timestamp_sec Unix zaman damgası (saniye).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_hub_recent_record(MtHubRecentList *list,
                                     const char *directory,
                                     uint64_t timestamp_sec);

/**
 * @brief Belirtilen proje klasörünü son projeler listesinden çıkarır.
 * @param list Güncellenecek liste.
 * @param directory Çıkarılacak proje klasör yolu (UTF-8).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_hub_recent_remove(MtHubRecentList *list,
                                     const char *directory);

#endif

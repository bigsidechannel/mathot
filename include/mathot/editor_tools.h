#ifndef MATHOT_EDITOR_TOOLS_H
#define MATHOT_EDITOR_TOOLS_H

#include <mathot/editor_scene.h>
#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_tools.h
 * @brief Varlık tarama/bağlama, sahne seçimi, hiyerarşi ve geri al/yinele.
 */

/** @brief Desteklenen varlık türleri. */
typedef enum {
  MT_EDITOR_ASSET_UNKNOWN = 0, /**< Tanınmayan dosya. */
  MT_EDITOR_ASSET_IMAGE = 1,   /**< PNG/KTX2 görsel varlığı. */
  MT_EDITOR_ASSET_AUDIO = 2,   /**< WAV/FLAC/MP3 ses varlığı. */
} MtEditorAssetKind;

/** @brief Bir varlığın proje dizinindeki sağlık durumu. */
typedef enum {
  MT_EDITOR_ASSET_OK = 0,      /**< Geçerli ve okunabilir. */
  MT_EDITOR_ASSET_MISSING = 1, /**< Dosya bulunamadı. */
  MT_EDITOR_ASSET_CORRUPT = 2, /**< Başlık/içerik bozuk. */
} MtEditorAssetStatus;

/** @brief Varlık tarayıcısı girdisi. */
typedef struct {
  char path[MT_SCENE_ASSET_PATH_MAX]; /**< Göreli varlık yolu. */
  MtEditorAssetKind kind;             /**< Varlık türü. */
  MtEditorAssetStatus status;         /**< Sağlık durumu. */
} MtEditorAssetInfo;

/** @brief Ekran noktasından sahne nesnesi seçimi için sorgu. */
typedef struct {
  MtCamera2 camera; /**< Etkin sahne kamerası. */
  uint32_t width;   /**< Yüzey genişliği (piksel). */
  uint32_t height;  /**< Yüzey yüksekliği (piksel). */
  MtVec2 screen;    /**< Tıklanan ekran pikseli. */
  float half_size;  /**< Varsayılan yarı seçim boyutu. */
} MtEditorPickQuery;

/** @brief Sürükleme/düzenleme geçmişini tutan geri al/yinele yığını. */
typedef struct MtEditorHistory MtEditorHistory;

/** @brief Varlık inceleme girdisi. */
typedef struct {
  const char *project_dir; /**< Proje kök klasörü (UTF-8). */
  const char *rel_path;    /**< Göreli varlık yolu (UTF-8). */
} MtAssetInspectQuery;

/** @brief Varlık yeniden bağlama girdisi. */
typedef struct {
  const char *old_path; /**< Eski göreli varlık yolu. */
  const char *new_path; /**< Yeni göreli varlık yolu. */
} MtAssetRelinkSpec;

/** @brief Hiyerarşi üst nesne değiştirme girdisi. */
typedef struct {
  uint64_t node_id;       /**< Taşınacak nesne kimliği. */
  uint64_t new_parent_id; /**< Yeni üst kimlik (0 = kök). */
} MtReparentSpec;

/**
 * @brief Proje kökündeki göreli varlık yolunun türünü ve sağlığını denetler.
 * PNG/WAV/FLAC sihirli baytlarını doğrular.
 * @param query Proje klasörü ve göreli varlık yolu.
 * @param out Başarıda varlık bilgisini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_asset_inspect(MtAssetInspectQuery query,
                                 MtEditorAssetInfo *out);

/**
 * @brief Sahnedeki eski varlık yolunu yeni göreli yolla yeniden bağlar.
 * @param scene Güncellenecek sahne belgesi.
 * @param spec Eski ve yeni göreli varlık yolları.
 * @param out_updated İsteğe bağlı güncellenen nesne sayısı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_asset_relink(MtEditorScene *scene, MtAssetRelinkSpec spec,
                                size_t *out_updated);

/**
 * @brief Ekran pikselindeki en üst görünür nesneyi seçer. Boş alanda 0 döner.
 * @param scene Okunacak sahne belgesi.
 * @param query Kamera, yüzey boyutu ve ekran koordinatı.
 * @param out_id Seçilen nesne kimliği (boşta 0). Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_scene_pick(const MtEditorScene *scene,
                              MtEditorPickQuery query, uint64_t *out_id);

/**
 * @brief Nesnenin üst bağlantısını döngü kontrolü yaparak değiştirir.
 * @param scene Güncellenecek sahne belgesi.
 * @param spec Taşınacak nesne ve yeni üst kimlik.
 * @return MT_SUCCESS veya döngü/eksik nesnede MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_scene_reparent(MtEditorScene *scene, MtReparentSpec spec);

/**
 * @brief Dünya koordinatını pozitif ızgara adımına yuvarlar.
 * @param point Sonlu dünya noktası.
 * @param grid_step Pozitif ızgara aralığı.
 * @param out Hizalanmış nokta. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_snap_grid(MtVec2 point, float grid_step, MtVec2 *out);

/**
 * @brief Verilen kapasiteyle geri al/yinele geçmişi oluşturur.
 * @param capacity Pozitif azami adım sayısı.
 * @param out Başarıda geçmiş sahipliğini alan adres.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_editor_history_create(size_t capacity, MtEditorHistory **out);

/** @brief Geçmiş belleğini serbest bırakır. NULL etkisiz. */
void mt_editor_history_destroy(MtEditorHistory *history);

/**
 * @brief Sahne anlık görüntüsünü geçmişe kaydeder. Yeni kayıt eski yineleme
 * dalını temizler. coalesce_tag != 0 ve önceki kayıtla aynıysa tek işlemde
 * birleştirilir.
 * @param history Yaşayan geçmiş.
 * @param scene Kaydedilecek geçerli sahne.
 * @param coalesce_tag Birleştirme etiketi (0 = birleştirme yok).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_editor_history_push(MtEditorHistory *history,
                                const MtEditorScene *scene,
                                uint64_t coalesce_tag);

/**
 * @brief Bir önceki sahne durumuna geri döner.
 * @param history Yaşayan geçmiş.
 * @param scene Güncellenecek sahne belgesi.
 * @param out_applied Geri alma uygulandıysa true.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_editor_history_undo(MtEditorHistory *history, MtEditorScene *scene,
                                bool *out_applied);

/**
 * @brief Geri alınmış bir sonraki sahne durumunu yeniden uygular.
 * @param history Yaşayan geçmiş.
 * @param scene Güncellenecek sahne belgesi.
 * @param out_applied Yineleme uygulandıysa true.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_editor_history_redo(MtEditorHistory *history, MtEditorScene *scene,
                                bool *out_applied);

#endif

#ifndef MATHOT_EDITOR_RUNTIME_H
#define MATHOT_EDITOR_RUNTIME_H

#include <mathot/animation.h>
#include <mathot/editor_scene.h>
#include <mathot/editor_tools.h>
#include <mathot/particles2.h>
#include <mathot/physics2.h>
#include <mathot/tilemap.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_runtime.h
 * @brief İzole oynatma önizlemesi, kaynak tanısı ve 2D içerik düzenleyicileri.
 */

/** @brief Önizleme oturumunun çalışma durumu. */
typedef enum {
  MT_PREVIEW_STOPPED = 0, /**< Düzenleme kipi. */
  MT_PREVIEW_PLAYING = 1, /**< Oynatma etkin. */
  MT_PREVIEW_PAUSED = 2,  /**< Oynatma duraklatıldı. */
} MtPreviewMode;

/** @brief Önizleme sırasında tespit edilen nesne/varlık kaynaklı hata. */
typedef struct {
  uint64_t node_id;                    /**< İlgili nesne kimliği. */
  char asset[MT_SCENE_ASSET_PATH_MAX]; /**< Sorunlu varlık yolu. */
  MtEditorAssetStatus status;          /**< Eksik veya bozuk durumu. */
} MtEditorDiagnostic;

/** @brief Düzenlenen sahneden izole oynatma önizleme oturumu. */
typedef struct {
  MtPreviewMode mode;    /**< Etkin önizleme kipi. */
  MtEditorScene runtime; /**< Yalnız oynatmada değişen kopya. */
  uint64_t elapsed_ns;   /**< Toplam oynatma süresi (ns). */
  uint64_t step_count;   /**< İşlenen sabit adım sayısı. */
} MtEditorPreview;

/** @brief Zaman çizelgesi kare düzenleyici kapasitesi. */
enum { MT_TIMELINE_MAX_FRAMES = 64 };

/** @brief Düzenlenebilir sprite animasyon zaman çizelgesi. */
typedef struct {
  MtAnimFrame frames[MT_TIMELINE_MAX_FRAMES]; /**< Kare dizisi. */
  size_t count;                               /**< Etkin kare sayısı. */
  MtAnimMode mode;                            /**< Tek seferlik/döngü. */
} MtEditorTimeline;

/** @brief Düzenlenebilir karo haritası ve katı karo boyama tuvali. */
typedef struct {
  uint32_t *tiles;  /**< Satır-öncelikli karo dizisi. */
  uint32_t columns; /**< Pozitif sütun sayısı. */
  uint32_t rows;    /**< Pozitif satır sayısı. */
  MtVec2 origin;    /**< Alt-sol dünya başlangıcı. */
  MtVec2 tile_size; /**< Pozitif karo boyutu. */
} MtEditorTileCanvas;

/** @brief Sahneyi bozmadan izole oynatma önizlemesini başlatır. */
MtResult mt_editor_preview_start(const MtEditorScene *authored,
                                 MtEditorPreview *preview);

/** @brief Oynatma önizlemesini duraklatır. */
MtResult mt_editor_preview_pause(MtEditorPreview *preview);

/** @brief Duraklatılmış önizlemeyi sürdürür. */
MtResult mt_editor_preview_resume(MtEditorPreview *preview);

/** @brief İzole önizlemeyi tek bir sabit adımda ilerletir. */
MtResult mt_editor_preview_step(MtEditorPreview *preview, uint64_t step_ns,
                                MtVec2 velocity);

/** @brief Önizlemeyi durdurur ve izole kopyanın belleğini serbest bırakır. */
void mt_editor_preview_stop(MtEditorPreview *preview);

/**
 * @brief Sahnedeki tüm varlık bağlantılarını proje dizininde denetler ve
 * eksik/bozuk kayıtları nesne kimliğiyle raporlar.
 */
MtResult mt_editor_scene_diagnose(const MtEditorScene *scene,
                                  const char *project_dir,
                                  MtEditorDiagnostic *out_items,
                                  size_t max_items, size_t *out_count);

/** @brief Zaman çizelgesine pozitif süreli kare ekler. */
MtResult mt_editor_timeline_add(MtEditorTimeline *tl, MtAnimFrame frame);

/** @brief Zaman çizelgesini oynatılabilir MtAnimClip görünümüne çevirir. */
MtResult mt_editor_timeline_clip(const MtEditorTimeline *tl, MtAnimClip *out);

/** @brief Düzenlenebilir karo boyama tuvali oluşturur. */
MtResult mt_editor_tile_canvas_create(MtTilemap2 spec, MtEditorTileCanvas *out);

/** @brief Karo tuvali belleğini bırakır. NULL etkisiz. */
void mt_editor_tile_canvas_free(MtEditorTileCanvas *canvas);

/** @brief Belirtilen hücreye karo kimliği boyar (0 = sil). */
MtResult mt_editor_tile_canvas_paint(MtEditorTileCanvas *canvas,
                                     MtTileCoord cell, uint32_t tile_id);

/** @brief Katı (sıfırdan farklı) karolardan çarpışma AABB kutuları üretir. */
MtResult mt_editor_tile_canvas_colliders(const MtEditorTileCanvas *canvas,
                                         MtAabb2 *out_boxes, size_t max_boxes,
                                         size_t *out_count);

#endif

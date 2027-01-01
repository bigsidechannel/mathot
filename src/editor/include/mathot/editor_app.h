#ifndef MATHOT_EDITOR_APP_H
#define MATHOT_EDITOR_APP_H

#include <mathot/editor_logic.h>
#include <mathot/editor_map.h>
#include <mathot/editor_rules.h>
#include <mathot/editor_runtime.h>
#include <mathot/editor_scene.h>
#include <mathot/editor_tools.h>
#include <mathot/ui.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_app.h
 * @brief Görsel 2D editör masaüstü oturumu, panel yerleşimi, fare seçimi/
 * sürükleme, karo/çarpışma boyama, kodsuz kurallar ve canlı oynatma yönetimi.
 */

/** @brief Görsel editör araç çubuğu ve klavye komutları. */
typedef enum {
  MT_ECMD_ADD_NODE = 0,        /**< Yeni 2D düğüm ekle. */
  MT_ECMD_DELETE_NODE = 1,     /**< Seçili düğümü kaldır. */
  MT_ECMD_UNDO = 2,            /**< Son değişikliği geri al. */
  MT_ECMD_REDO = 3,            /**< Geri alınan değişikliği yinele. */
  MT_ECMD_TOGGLE_PLAY = 4,     /**< İzole önizlemeyi başlat/durdur. */
  MT_ECMD_TOGGLE_SNAP = 5,     /**< Izgara hizalamayı aç/kapat. */
  MT_ECMD_ZOOM_IN = 6,         /**< Görünümü yakınlaştır. */
  MT_ECMD_ZOOM_OUT = 7,        /**< Görünümü uzaklaştır. */
  MT_ECMD_SAVE_SCENE = 8,      /**< Sahneyi diske atomik kaydet. */
  MT_ECMD_EXPORT_MANIFEST = 9, /**< Dağıtım manifestini dışa aktar. */
  MT_ECMD_ADD_RULE = 10,       /**< Seçili düğüme örnek kural ekle. */
  MT_ECMD_LOAD_SCENE = 11      /**< Kayıtlı sahneyi diskten yükle. */
} MtEditorCmd;

/** @brief Viewport etkileşim aracı seçimi. */
typedef enum {
  MT_ETOOL_SELECT = 0,        /**< Nesne seçimi ve taşıma. */
  MT_ETOOL_TILE_PAINT = 1,    /**< 2D karo boyama fırçası. */
  MT_ETOOL_COLLIDER_PAINT = 2 /**< Katı çarpışma karosu fırçası. */
} MtEditorTool;

enum {
  MT_EDITOR_TOOLBAR_BTNS = 6, /**< Üst araç çubuğu düğme sayısı. */
  MT_EDITOR_STATUS_MAX = 128, /**< Durum çubuğu mesaj arabelleği. */
  MT_EDITOR_TILE_COLS = 16,   /**< Yerleşik karo ızgarası sütunu. */
  MT_EDITOR_TILE_ROWS = 10,   /**< Yerleşik karo ızgarası satırı. */
  MT_EDITOR_TILE_CELLS = 160, /**< Toplam karo hücresi sayısı. */
  MT_EDITOR_MAX_RULES = 16    /**< En fazla kodsuz kural sayısı. */
};

/** @brief Seçili düğümün konum ve ölçeğini ince ayarlama girdisi. */
typedef struct {
  MtVec2 delta_pos;   /**< Konum farkı (dünya birimi). */
  MtVec2 delta_scale; /**< Ölçek farkı. */
} MtEditorNudgeSpec;

/** @brief Editör pencere panellerinin ekran piksel dikdörtgenleri. */
typedef struct {
  MtRect toolbar;   /**< Üst araç çubuğu alanı. */
  MtRect hierarchy; /**< Sol sahne hiyerarşisi paneli. */
  MtRect viewport;  /**< Orta 2D sahne görünümü. */
  MtRect inspector; /**< Sağ özellikler ve kurallar paneli. */
  MtRect statusbar; /**< Alt durum ve tanı çubuğu. */
  MtRect buttons[MT_EDITOR_TOOLBAR_BTNS]; /**< Araç düğmeleri. */
} MtEditorLayout;

/** @brief Görsel 2D editör oturum durumu. */
typedef struct {
  MtEditorScene scene;               /**< Düzenlenen sahne. */
  MtEditorHistory *history;          /**< Geri al / yinele yığını. */
  MtEditorPreview preview;           /**< İzole oynatma önizlemesi. */
  MtCamera2 camera;                  /**< Viewport 2D kamerası. */
  uint32_t width;                    /**< Pencere genişliği (px). */
  uint32_t height;                   /**< Pencere yüksekliği (px). */
  size_t selected;                   /**< Seçili düğüm veya SIZE_MAX. */
  bool playing;                      /**< Canlı önizleme etkin mi? */
  bool grid_snap;                    /**< Izgara hizalama etkin mi? */
  bool dragging;                     /**< Fare sürükleme etkin mi? */
  float grid_size;                   /**< Izgara adımı (dünya). */
  uint64_t next_id;                  /**< Yeni düğüm kimlik sayacı. */
  char save_path[128];               /**< Etkin sahne dosya yolu. */
  char status[MT_EDITOR_STATUS_MAX]; /**< Son durum mesajı. */
  MtEditorTool tool;                 /**< Etkin viewport aracı. */

  /** Karo ve çarpışma ızgarası (0=boş, 1=karo, 2=çarpışma). */
  uint8_t tiles[MT_EDITOR_TILE_CELLS];
  /** Kodsuz davranış kural dizisi. */
  MtBehaviorRule rules[MT_EDITOR_MAX_RULES];
  /** Unified v3 rule entries synchronized with rules[0..rule_count-1]. */
  MtRuleEntry rule_entries[MT_EDITOR_MAX_RULES];
  size_t rule_count;     /**< Etkin kural sayısı. */
  int64_t preview_score; /**< Önizleme puanı. */
  char export_path[128]; /**< Manifest yolu. */
  /** Borrowed from the current scene attachment. */
  const MtMap2D *world_map;
} MtEditorApp;

/**
 * @brief Pencere boyutuna göre editör panel yerleşimini hesaplar.
 * @param width Pencere genişliği (px, >= 320).
 * @param height Pencere yüksekliği (px, >= 240).
 * @param out Hesaplanan yerleşim dikdörtgenleri.
 * @return MT_SUCCESS veya geçersiz boyutta MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_layout(uint32_t width, uint32_t height,
                              MtEditorLayout *out);

/**
 * @brief Editör oturumunu örnek 2D sahne ve varsayılan kamerayla başlatır.
 * @param app Başlatılacak oturum.
 * @param width Başlangıç pencere genişliği (px).
 * @param height Başlangıç pencere yüksekliği (px).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_init(MtEditorApp *app, uint32_t width, uint32_t height);

/**
 * @brief Starts an editor session with an empty scene: zero nodes, selection
 * cleared, first node id 1 and a history that holds the empty scene.
 * @param app Session to initialise.
 * @param width Initial window width (px).
 * @param height Initial window height (px).
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT for invalid sizes.
 */
MtResult mt_editor_app_init_empty(MtEditorApp *app, uint32_t width,
                                  uint32_t height);

/**
 * @brief Editör oturumunun ayırdığı sahne, önizleme ve geçmiş belleğini
 * serbest bırakır. NULL etkisizdir.
 * @param app Kapatılacak oturum.
 */
void mt_editor_app_shutdown(MtEditorApp *app);

/**
 * @brief Editör komutunu (ekle, sil, geri al, oynat, kaydet, dışa aktar vb.)
 * yürütür.
 * @param app Etkin editör oturumu.
 * @param cmd Yürütülecek komut.
 * @return MT_SUCCESS veya komut hatasında ilgili hata kodu.
 */
MtResult mt_editor_app_command(MtEditorApp *app, MtEditorCmd cmd);

/**
 * @brief Etkin viewport aracını (seçim, karo boyama, çarpışma boyama) seçer.
 * @param app Etkin editör oturumu.
 * @param tool Seçilecek araç.
 * @return MT_SUCCESS veya geçersiz araçta MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_set_tool(MtEditorApp *app, MtEditorTool tool);

/**
 * @brief Dünya koordinatına etkin fırçayla karo veya çarpışma boyar.
 * @param app Etkin editör oturumu.
 * @param world_pos Boyanacak dünya noktası.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_paint_at(MtEditorApp *app, MtVec2 world_pos);

/**
 * @brief Oturumun kodsuz kural listesine yeni bir davranış kuralı ekler.
 * @param app Etkin editör oturumu.
 * @param rule Eklenecek kural.
 * @return MT_SUCCESS veya sınır aşımında MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_add_rule(MtEditorApp *app, MtBehaviorRule rule);

/**
 * @brief Validates and appends a unified MtRuleEntry to the editor session.
 * @param app Active editor session.
 * @param rule Validated unified rule entry.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT (app untouched on error).
 */
[[nodiscard]] MtResult mt_editor_app_add_rule_entry(MtEditorApp *app,
                                                    const MtRuleEntry *rule);

/**
 * @brief Seçili düğümün konum ve ölçeğini ince olarak değiştirir.
 * @param app Etkin editör oturumu.
 * @param spec Konum ve ölçek farkları.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_nudge(MtEditorApp *app, MtEditorNudgeSpec spec);

/**
 * @brief Viewport kamerasını ekran piksel farkıyla kaydırır (pan).
 * @param app Etkin editör oturumu.
 * @param delta_px Ekran piksel cinsinden kaydırma farkı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_pan(MtEditorApp *app, MtVec2 delta_px);

/**
 * @brief Sol fare tıklamasını araç çubuğu, hiyerarşi veya 2D viewport'ta
 * değerlendirir.
 * @param app Etkin editör oturumu.
 * @param pointer Sol üstten piksel konumu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_click(MtEditorApp *app, MtVec2 pointer);

/**
 * @brief Seçili düğümü 2D viewport içinde sürükleyerek taşır veya boyar.
 * @param app Etkin editör oturumu.
 * @param pointer Güncel fare piksel konumu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_drag(MtEditorApp *app, MtVec2 pointer);

/**
 * @brief Oynatma kipinde izole önizlemeyi ve kodsuz kuralları ilerletir.
 * @param app Etkin editör oturumu.
 * @param dt Saniye cinsinden zaman adımı (> 0).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_tick(MtEditorApp *app, float dt);

#endif

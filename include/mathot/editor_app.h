#ifndef MATHOT_EDITOR_APP_H
#define MATHOT_EDITOR_APP_H

#include <mathot/editor_logic.h>
#include <mathot/editor_runtime.h>
#include <mathot/editor_scene.h>
#include <mathot/editor_tools.h>
#include <mathot/ui.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_app.h
 * @brief Görsel 2D editör masaüstü oturumu, panel yerleşimi, fare seçimi/
 * sürükleme ve canlı oynatma yönetimi (grafik arka ucundan bağımsız).
 */

/** @brief Görsel editör araç çubuğu ve klavye komutları. */
typedef enum {
  MT_ECMD_ADD_NODE = 0,    /**< Yeni 2D düğüm ekle. */
  MT_ECMD_DELETE_NODE = 1, /**< Seçili düğümü kaldır. */
  MT_ECMD_UNDO = 2,        /**< Son değişikliği geri al. */
  MT_ECMD_REDO = 3,        /**< Geri alınan değişikliği yinele. */
  MT_ECMD_TOGGLE_PLAY = 4, /**< İzole önizlemeyi başlat/durdur. */
  MT_ECMD_TOGGLE_SNAP = 5, /**< Izgara hizalamayı aç/kapat. */
  MT_ECMD_ZOOM_IN = 6,     /**< Görünümü yakınlaştır. */
  MT_ECMD_ZOOM_OUT = 7,    /**< Görünümü uzaklaştır. */
  MT_ECMD_SAVE_SCENE = 8   /**< Sahneyi diske atomik kaydet. */
} MtEditorCmd;

enum {
  MT_EDITOR_TOOLBAR_BTNS = 6, /**< Üst araç çubuğu düğme sayısı. */
  MT_EDITOR_STATUS_MAX = 128  /**< Durum çubuğu mesaj arabelleği. */
};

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
 * @brief Editör oturumunun ayırdığı sahne, önizleme ve geçmiş belleğini
 * serbest bırakır. NULL etkisizdir.
 * @param app Kapatılacak oturum.
 */
void mt_editor_app_shutdown(MtEditorApp *app);

/**
 * @brief Editör komutunu (ekle, sil, geri al, oynat, kaydet vb.) yürütür.
 * @param app Etkin editör oturumu.
 * @param cmd Yürütülecek komut.
 * @return MT_SUCCESS veya komut hatasında ilgili hata kodu.
 */
MtResult mt_editor_app_command(MtEditorApp *app, MtEditorCmd cmd);

/**
 * @brief Sol fare tıklamasını araç çubuğu, hiyerarşi veya 2D viewport'ta
 * değerlendirir.
 * @param app Etkin editör oturumu.
 * @param pointer Sol üstten piksel konumu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_click(MtEditorApp *app, MtVec2 pointer);

/**
 * @brief Seçili düğümü 2D viewport içinde sürükleyerek taşır.
 * @param app Etkin editör oturumu.
 * @param pointer Güncel fare piksel konumu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_drag(MtEditorApp *app, MtVec2 pointer);

/**
 * @brief Oynatma kipinde izole önizlemeyi sabit adımda ilerletir.
 * @param app Etkin editör oturumu.
 * @param dt Saniye cinsinden zaman adımı (> 0).
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_editor_app_tick(MtEditorApp *app, float dt);

#endif

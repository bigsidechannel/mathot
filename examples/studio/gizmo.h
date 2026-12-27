#ifndef MATHOT_STUDIO_GIZMO_H
#define MATHOT_STUDIO_GIZMO_H
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>

/** @brief Bağımsız oyuncu (mathot-player) standart pencere genişliği (px). */
#define STUDIO_GAME_CAM_W 960.0f
/** @brief Bağımsız oyuncu (mathot-player) standart pencere yüksekliği (px). */
#define STUDIO_GAME_CAM_H 600.0f
/** @brief Bağımsız oyuncu kamerasının dünya/piksel yakınlaştırma katsayısı. */
#define STUDIO_GAME_CAM_ZOOM 60.0f

/** @brief 2D doğrudan dönüşüm gizmosu çalışma kipi. */
typedef enum {
  STUDIO_GIZMO_MOVE = 0,   /**< W: Eksen okları ve merkez serbest taşıma. */
  STUDIO_GIZMO_ROTATE = 1, /**< E: Mavi döndürme halkası ve canlı açı. */
  STUDIO_GIZMO_SCALE = 2 /**< R: Yerel X/Y eksen ve orantılı köşe ölçek. */
} StudioGizmoMode;

/** @brief 2D gizmo etkileşimli tutamak kimliği. */
typedef enum {
  STUDIO_GIZMO_HANDLE_NONE = 0,           /**< Tutamak dışı. */
  STUDIO_GIZMO_HANDLE_MOVE_X = 1,         /**< Kırmızı X taşıma oku. */
  STUDIO_GIZMO_HANDLE_MOVE_Y = 2,         /**< Yeşil Y taşıma oku. */
  STUDIO_GIZMO_HANDLE_MOVE_FREE = 3,      /**< Merkez serbest taşıma. */
  STUDIO_GIZMO_HANDLE_ROTATE_RING = 4,    /**< Mavi döndürme halkası. */
  STUDIO_GIZMO_HANDLE_SCALE_X = 5,        /**< Kırmızı yerel X ölçek. */
  STUDIO_GIZMO_HANDLE_SCALE_Y = 6,        /**< Yeşil yerel Y ölçek. */
  STUDIO_GIZMO_HANDLE_SCALE_CORNER_0 = 7, /**< Sol-üst orantılı köşe. */
  STUDIO_GIZMO_HANDLE_SCALE_CORNER_1 = 8, /**< Sağ-üst orantılı köşe. */
  STUDIO_GIZMO_HANDLE_SCALE_CORNER_2 = 9, /**< Sağ-alt orantılı köşe. */
  STUDIO_GIZMO_HANDLE_SCALE_CORNER_3 = 10 /**< Sol-alt orantılı köşe. */
} StudioGizmoHandle;

/** @brief Gizmo sürüklemesinden etkilenen tekil sahne düğümü başlangıç kaydı.
 */
typedef struct {
  uint64_t node_id;             /**< Hedef sahne düğümü kimliği. */
  MtTransform2 start_transform; /**< Gesture başlangıcındaki dönüşüm. */
  bool is_primary;              /**< Birincil seçili düğümse true. */
} StudioGizmoTarget;

/** @brief Çizim ve hit sınaması için paylaşılan ekran/dünya gizmo geometrisi.
 */
typedef struct {
  bool valid;               /**< Geçerli seçili nesne ve görünür gizmo. */
  bool locked;              /**< Birincil seçili düğüm kilitliyse true. */
  bool is_group;            /**< Çoklu seçim grup Move gizmosu ise true. */
  StudioGizmoMode mode;     /**< Etkin gizmo kipi. */
  float density;            /**< Pencere piksel yoğunluğu (HiDPI). */
  MtRect viewport;          /**< Kırpma için etkin tuval dikdörtgeni. */
  MtVec2 origin_world;      /**< Gizmo merkezinin dünya konumu. */
  MtVec2 origin_screen;     /**< Gizmo merkezinin ekran konumu. */
  MtVec2 group_min_screen;  /**< Çoklu seçim grup ekran sol-üst sınırı. */
  MtVec2 group_max_screen;  /**< Çoklu seçim grup ekran sağ-alt sınırı. */
  MtVec2 corners_world[4];  /**< Nesnenin döndürülmüş 4 dünya köşesi. */
  MtVec2 corners_screen[4]; /**< Nesnenin döndürülmüş 4 ekran köşesi. */
  MtVec2 move_x_dir_screen; /**< Dünya +X ekseninin birim ekran yönü. */
  MtVec2 move_y_dir_screen; /**< Dünya +Y ekseninin birim ekran yönü. */
  MtVec2 move_x_end;        /**< X taşıma okunun ekran uç noktası. */
  MtVec2 move_y_end;        /**< Y taşıma okunun ekran uç noktası. */
  float center_half;        /**< Merkez serbest sürükleme yarı boyutu. */
  float ring_radius;        /**< Döndürme halkası yarıçapı (piksel). */
  float ring_hit_band;      /**< Döndürme halkası hit bant genişliği. */
  MtVec2 rotate_knob;       /**< Halka üzerindeki mevcut açı tutamacı. */
  MtVec2 scale_x_dir_world; /**< Nesnenin yerel +X dünya birim yönü. */
  MtVec2 scale_y_dir_world; /**< Nesnenin yerel +Y dünya birim yönü. */
  MtVec2 scale_x_dir_screen; /**< Nesnenin yerel +X ekran birim yönü. */
  MtVec2 scale_y_dir_screen; /**< Nesnenin yerel +Y ekran birim yönü. */
  MtVec2 scale_x_end;        /**< X ölçek tutamacının ekran konumu. */
  MtVec2 scale_y_end;        /**< Y ölçek tutamacının ekran konumu. */
  float handle_half; /**< Ölçek kare tutamaçlarının yarı boyutu. */
} StudioGizmoGeom;

/** @brief Etkin gizmo sürükleme oturumu ve dinamik hedef belleği durumu. */
typedef struct {
  bool active;               /**< Etkin bir gizmo sürüklemesi varsa true. */
  StudioGizmoMode mode;      /**< Gesture başlangıcındaki gizmo kipi. */
  StudioGizmoHandle handle;  /**< Yakalanan tutamak kimliği. */
  StudioGizmoHandle hover;   /**< İşaretçi altındaki tutamak kimliği. */
  uint64_t primary_id;       /**< Birincil seçili düğüm kimliği. */
  MtVec2 start_mouse_screen; /**< Başlangıç işaretçi ekran konumu. */
  MtVec2 start_world_mouse;  /**< Başlangıç işaretçi dünya konumu. */
  MtTransform2 start_primary; /**< Birincil düğüm başlangıç dönüşümü. */
  float start_pointer_angle; /**< Döndürme başlangıç işaretçi açısı (rad). */
  float last_pointer_angle; /**< Açı sarma takibi için son işaretçi açısı. */
  float raw_delta_rad;      /**< Sarma açılmış ham açı farkı (rad). */
  float current_delta_rad; /**< Uygulanan (snapli/serbest) açı farkı. */
  float start_axis_proj;   /**< Ölçek eksen başlangıç izdüşümü. */
  MtVec2 start_corner_dir; /**< Köşe ölçek başlangıç birim dünya yönü. */
  float start_corner_dist; /**< Köşe ölçek başlangıç dünya uzaklığı. */
  bool changed;            /**< Gerçek değişiklik oluştuysa true. */
  StudioGizmoTarget *targets; /**< Başlangıç dönüşüm listesi (SDL_calloc). */
  int target_count;           /**< Etkilenen hedef düğüm sayısı. */
} StudioGizmoDrag;

struct Studio;

/**
 * @brief Bir düğümün veya katmanının kilitli olup olmadığını sınar.
 * @param s Aktif stüdyo durumu.
 * @param node_id Sorgulanacak düğüm kimliği.
 * @return Düğüm veya katmanı kilitliyse true, aksi halde false.
 */
bool studio_gizmo_node_locked(const struct Studio *s, uint64_t node_id);

/**
 * @brief Dünya koordinatını etkin viewport yüzey pikseline dönüştürür.
 * @param s Aktif stüdyo durumu.
 * @param world Dünya koordinatı.
 * @param out Ekran (yüzey piksel) koordinatı çıktısı.
 * @return Dönüşüm geçerliyse true, aksi halde false.
 */
bool studio_gizmo_world_to_screen(const struct Studio *s, MtVec2 world,
                                  MtVec2 *out);

/**
 * @brief Ekran (yüzey piksel) koordinatını dünya koordinatına dönüştürür.
 * @param s Aktif stüdyo durumu.
 * @param screen Ekran (yüzey piksel) koordinatı.
 * @param out Dünya koordinatı çıktısı.
 * @return Dönüşüm geçerliyse true, aksi halde false.
 */
bool studio_gizmo_screen_to_world(const struct Studio *s, MtVec2 screen,
                                  MtVec2 *out);

/**
 * @brief Çizim ve hit sınaması için güncel gizmo tutamak geometrisini hesaplar.
 * @param s Aktif stüdyo durumu.
 * @param out Hesaplanan geometri çıktısı.
 * @return Geçerli ve görünür bir gizmo geometrisi üretildiyse true.
 */
bool studio_gizmo_compute(const struct Studio *s, StudioGizmoGeom *out);

/**
 * @brief Verilen ekran noktasının gizmo tutamaçlarına isabetini sınar.
 * Viewport dışındaki noktalar her zaman STUDIO_GIZMO_HANDLE_NONE döner.
 * @param s Aktif stüdyo durumu.
 * @param pointer Yüzey pikseli cinsinden fare konumu.
 * @return İsabet eden tutamak kimliği veya STUDIO_GIZMO_HANDLE_NONE.
 */
StudioGizmoHandle studio_gizmo_hit(const struct Studio *s, MtVec2 pointer);

/**
 * @brief İşaretçi konumu için gizmo hover durumunu günceller.
 * @param s Aktif stüdyo durumu.
 */
void studio_gizmo_update_hover(struct Studio *s);

/**
 * @brief Seçili nesne (ve çoklu seçim + alt düğümler) için gizmo sürüklemesi
 * başlatır.
 * @param s Aktif stüdyo durumu.
 * @param handle Yakalanan tutamak kimliği.
 * @param pointer Başlangıç fare ekran konumu.
 * @return Sürükleme başlatıldıysa true, kilitli veya geçersizse false.
 */
bool studio_gizmo_begin(struct Studio *s, StudioGizmoHandle handle,
                        MtVec2 pointer);

/**
 * @brief Etkin gizmo sürüklemesini yeni fare konumuna göre günceller.
 * @param s Aktif stüdyo durumu.
 * @param pointer Güncel fare ekran konumu.
 */
void studio_gizmo_update(struct Studio *s, MtVec2 pointer);

/**
 * @brief Etkin gizmo sürüklemesini sonlandırır; gerçek değişiklik varsa
 * prefab override işler ve tek atomik undo/redo kaydı ekler.
 * @param s Aktif stüdyo durumu.
 * @return Geçmişe yeni bir atomik kayıt eklendiyse true, no-op ise false.
 */
bool studio_gizmo_end(struct Studio *s);

/**
 * @brief Etkin gizmo sürüklemesini iptal eder, tüm başlangıç dönüşümlerini
 * geri yükler ve ayrılan hedef belleğini temizler.
 * @param s Aktif stüdyo durumu.
 * @param notify Kullanıcıya iptal durum iletisi yazılacaksa true.
 */
void studio_gizmo_cancel(struct Studio *s, bool notify);

/**
 * @brief Kapanışta veya sahne değişiminde gizmo belleğini ve durumunu sıfırlar.
 * @param s Aktif stüdyo durumu.
 */
void studio_gizmo_reset(struct Studio *s);

/**
 * @brief Seçili nesnenin etkileşimli 2D gizmosunu viewport kırpmasıyla çizer.
 * @param s Aktif stüdyo durumu.
 * @param scene Etkin düzenleme sahnesi.
 */
void studio_gizmo_draw(struct Studio *s, const MtEditorScene *scene);

/**
 * @brief Gerçek oyuncu kamerası (960x600) sınırlarının dünya köşelerini ve
 * ekran dikdörtgenini hesaplar.
 * @param s Aktif stüdyo durumu.
 * @param out_corners_screen 4 köşenin ekran konumları (NULL olabilir).
 * @param out_bounds_screen Kırpılmamış ekran sınırlayıcı dikdörtgeni (NULL
 * olabilir).
 * @return Geçerli kamera dönüşümü üretildiyse true.
 */
bool studio_camera_bounds_compute(const struct Studio *s,
                                  MtVec2 out_corners_screen[4],
                                  MtRect *out_bounds_screen);

/**
 * @brief Oyun kamera sınırlarını (Camera Bounds) yalnızca düzenleme kipinde ve
 * viewport kırpmasıyla çizer.
 * @param s Aktif stüdyo durumu.
 */
void studio_camera_bounds_draw(struct Studio *s);

/**
 * @brief Gizmo tutamağı veya etkin sürükleme için İngilizce durum/ipucu metni
 * üretir.
 * @param s Aktif stüdyo durumu.
 * @param out Çıktı metin tamponu.
 * @param cap Tampon kapasitesi.
 * @return Metin yazıldıysa true, gizmo ipucu gerekmiyorsa false.
 */
bool studio_gizmo_hint(const struct Studio *s, char *out, size_t cap);

#endif

#ifndef MATHOT_STUDIO_H
#define MATHOT_STUDIO_H
#include "engine_systems.h"
#include "gizmo.h"
#include "mathot_sdk2d.h"
#include "theme.h"
#include <SDL3/SDL.h>
#include <mathot/mathot.h>

enum {
  LIB_MAX = 64,
  GLYPHS = 128,
  ICONS = 24,
  HIT_MAX = 384,
  DIAG_MAX = 16,
  STUDIO_TICK_NS = 16666667,
  STUDIO_MAX_TICKS = 6,
  STUDIO_RULES_MAX = 32,

  STUDIO_ATLAS_MAX = 16,
  STUDIO_ATLAS_MAX_FRAMES = 256,
  STUDIO_FOLDERS_MAX = 32,
  STUDIO_LEFT_MIN_W = 152,
  STUDIO_RIGHT_MIN_W = 204,
  STUDIO_BOTTOM_MIN_H = 154,
  STUDIO_TAB_HEIGHT = 30,
  STUDIO_TOOLBAR_HEIGHT = 40,
  STUDIO_VIEWPORT_MIN_W = 320,
  STUDIO_VIEWPORT_MIN_H = 180,
  STUDIO_BOTTOM_MIN_W = 608
};

/** @brief Content Drawer sol klasör ağacı düğümü. */
typedef struct {
  char path[MT_SCENE_ASSET_PATH_MAX];
  char name[64];
  int depth;
  int parent;
  bool has_children;
  bool collapsed;
} StudioFolder;

/** @brief Animasyon kare kaynağının tür etiketi (#145 Seçenek 3). */
typedef enum {
  /** @brief Kaynak atanmamış (eski v1 kare dizini). */
  STUDIO_ANIM_SRC_NONE = 0,
  /** @brief Proje içi göreli PNG yolu (Faz 1). */
  STUDIO_ANIM_SRC_PNG_PATH = 1,
  /** @brief mathot-atlas-v1 kararlı kare kimliği (Faz 2). */
  STUDIO_ANIM_SRC_ATLAS_ID = 2
} StudioAnimSourceKind;

/** @brief Tür etiketli animasyon kare kaynağı kaydı. */
typedef struct {
  StudioAnimSourceKind kind; /**< Kare kaynağı türü. */
  union {
    struct {
      char path[MT_SCENE_ASSET_PATH_MAX]; /**< Göreli PNG dosya yolu. */
    } png;
    struct {
      char
          atlas_path[MT_SCENE_ASSET_PATH_MAX]; /**< Atlas dosya yolu (Faz 2). */
      char frame_id[64]; /**< Kararlı kare kimliği (Faz 2). */
    } atlas;
  } data;
} StudioAnimFrameSource;

/** @brief Nesne kimliğine bağlı 2D sprite animasyon klibi. */
typedef struct {
  uint64_t node_id;    /**< Klibin bağlı olduğu sahne nesnesi kimliği. */
  MtAnimMode mode;     /**< Tek seferlik veya döngüsel oynatma kipi. */
  size_t count;        /**< Etkin kare sayısı (0 = boş klip). */
  size_t capacity;     /**< Ayrılmış kare kapasitesi. */
  MtAnimFrame *frames; /**< Motor zamanlama kareleri. */
  StudioAnimFrameSource *sources; /**< Kare kaynakları. */
} StudioAnimClip;

/** @brief Sahnedeki nesneye bağlı animasyon klipleri koleksiyonu. */
typedef struct {
  StudioAnimClip *clips; /**< Dinamik klip dizisi. */
  int count;             /**< Etkin klip sayısı. */
  int capacity;          /**< Ayrılmış klip kapasitesi. */
} StudioAnimBank;

/** @brief Oynatma önizlemesi ve bağımsız oyuncu için klip çalışma durumu. */
typedef struct {
  uint64_t node_id;  /**< Klibin bağlı olduğu nesne kimliği. */
  MtAnimState state; /**< Motor MtAnimState zamanlama durumu. */
  int clip_index;    /**< Önbellekli klip dizini (-1 yok). */
  bool active;       /**< Etkin oynatma durumu. */
} StudioAnimRuntime;

/** @brief 2D çarpışma alanı (collider) geometrisi. */
typedef enum {
  STUDIO_COLLIDER_NONE = 0,   /**< Çarpışma alanı yok. */
  STUDIO_COLLIDER_BOX = 1,    /**< Eksen hizalı dikdörtgen kutu (AABB). */
  STUDIO_COLLIDER_CIRCLE = 2, /**< Yarıçaplı daire. */
  STUDIO_COLLIDER_POLYGON = 3 /**< Dışbükey 2D poligon (en çok 8 köşe). */
} StudioColliderShape;

/** @brief Poligon collider için en fazla köşe sayısı. */
enum { STUDIO_COLLIDER_MAX_VERTS = 8 };

/** @brief 2D fizik gövdesi hareket türü. */
typedef enum {
  /** @brief Sabit gövde (zemin, duvar). */
  STUDIO_BODY_STATIC = 0,
  /** @brief Yerçekimi ve çarpışma tepkili hareketli gövde. */
  STUDIO_BODY_DYNAMIC = 1,
  /** @brief Kural veya senaryo kontrollü katı gövde. */
  STUDIO_BODY_KINEMATIC = 2
} StudioBodyType;

/** @brief Tek tıkla hazır 2D karakter kontrolcü kipi. */
typedef enum {
  /** @brief Genel fizik gövdesi (hazır kontrolcü yok). */
  STUDIO_CHAR_NONE = 0,
  /** @brief Yandan görünüş platformer (yerçekimi, coyote ve zıplama). */
  STUDIO_CHAR_PLATFORMER = 1,
  /** @brief Üstten görünüş 8 yönlü karakter (yerçekimsiz, normalize). */
  STUDIO_CHAR_TOPDOWN = 2
} StudioCharMode;

/** @brief Nesne kimliğine bağlı 2D collider ve fizik özellikleri. */
typedef struct {
  /** Bağlı olduğu sahne nesnesi kimliği. */
  uint64_t node_id;
  /** Çarpışma şekli (None/Box/Circle). */
  StudioColliderShape shape;
  /** Fizik gövdesi türü. */
  StudioBodyType body_type;
  /** Yalnız tetikleyici (katı itme yok). */
  bool is_trigger;
  /** Nesne merkezine göre ofset (dünya birimi). */
  MtVec2 offset;
  /** Kutu genişlik ve yüksekliği (dünya birimi). */
  MtVec2 size;
  /** Daire yarıçapı (dünya birimi). */
  float radius;
  /** Yerçekimi çarpanı (varsayılan 1.0). */
  float gravity_scale;
  /** Sürtünme katsayısı [0, 1]. */
  float friction;
  /** Sekme katsayısı [0, 1]. */
  float restitution;
  /** Çarpışma katmanı bit maskesi. */
  uint32_t layer;
  /** Çarpışılacak katmanlar bit maskesi. */
  uint32_t mask;
  /** Hazır karakter kontrolcü kipi. */
  StudioCharMode char_mode;
  /** Karakter yatay veya üstten görünüş hareket hızı (birim/sn). */
  float move_speed;
  /** Süpürmeli alt-adım tünelleme koruması (CCD). */
  bool ccd;
  /** Poligon köşe sayısı (3..STUDIO_COLLIDER_MAX_VERTS). */
  int poly_count;
  /** Nesne merkezine ve ofsete göre yerel CCW köşeler. */
  MtVec2 poly_verts[STUDIO_COLLIDER_MAX_VERTS];
} StudioCollider;

/** @brief Sahnedeki tüm nesne collider ve fizik kayıtları. */
typedef struct {
  StudioCollider *items; /**< Dinamik kayıt dizisi. */
  int count;             /**< Etkin kayıt sayısı. */
  int capacity;          /**< Ayrılmış kapasite. */
} StudioPhysicsBank;

/** @brief Play kipinde canlı hata çizimi için en fazla temas kaydı. */
enum { STUDIO_DEBUG_CONTACTS_MAX = 64 };

/** @brief Play kipinde canlı hata çizimi için kaydedilen 2D temas noktası. */
typedef struct {
  /** @brief Dünya koordinatında temas noktası. */
  MtVec2 point;
  /** @brief Çarpışma yüzey normali (birim vektör). */
  MtVec2 normal;
  /** @brief Tetikleyici (trigger) örtüşmesi mi? */
  bool is_trigger;
} StudioPhysicsContact;

/** @brief Oynatma önizlemesi ve bağımsız oyuncu için anlık fizik durumu. */
typedef struct {
  uint64_t node_id;   /**< Bağlı nesne kimliği. */
  MtVec2 velocity;    /**< Anlık hız (dünya birimi / sn). */
  bool grounded;      /**< Son adımda zemine temas etti mi? */
  bool hit_last_step; /**< Son adımda katı çarpışma yaşadı mı? */
  /** @brief Platformer coyote time sayacı (sn). */
  float coyote_timer;
  /** @brief Platformer jump buffer sayacı (sn). */
  float jump_buffer_timer;
} StudioPhysicsRuntime;

/** @brief Anahtar kare zaman çizelgesinde canlandırılabilen özellik kanalı. */
typedef enum {
  STUDIO_PROP_POS_X = 0,   /**< Konum X (dünya birimi). */
  STUDIO_PROP_POS_Y = 1,   /**< Konum Y (dünya birimi). */
  STUDIO_PROP_ROT = 2,     /**< Dönüş açısı (radyan). */
  STUDIO_PROP_SCALE_X = 3, /**< Yatay ölçek. */
  STUDIO_PROP_SCALE_Y = 4, /**< Dikey ölçek. */
  STUDIO_PROP_VISIBLE = 5, /**< Görünürlük (0 veya 1, basamaklı). */
  STUDIO_PROP_COUNT = 6
} StudioTrackProp;

/** @brief İki anahtar kare arasındaki geçiş (easing) eğrisi. */
typedef enum {
  STUDIO_EASE_LINEAR = 0,      /**< Doğrusal geçiş. */
  STUDIO_EASE_EASE_IN = 1,     /**< Yavaş başlayan hızlanma. */
  STUDIO_EASE_EASE_OUT = 2,    /**< Yavaşlayarak durma. */
  STUDIO_EASE_EASE_IN_OUT = 3, /**< Yumuşak başlangıç ve bitiş. */
  STUDIO_EASE_STEP = 4,        /**< Basamaklı anlık geçiş. */
  STUDIO_EASE_COUNT = 5
} StudioEaseKind;

/** @brief Tek bir zaman çizelgesi anahtar karesi. */
typedef struct {
  uint32_t time_ms;    /**< Milisaniye cinsinden zaman damgası. */
  float value;         /**< Bu andaki hedef özellik değeri. */
  StudioEaseKind ease; /**< Bir sonraki kareye geçiş eğrisi. */
} StudioKeyframe;

/** @brief Tek bir özellik kanalı için sıralı anahtar kare dizisi. */
typedef struct {
  StudioKeyframe *keys; /**< time_ms'ye göre artan anahtar kareler. */
  int count;            /**< Etkin anahtar kare sayısı. */
  int capacity;         /**< Ayrılmış kapasite. */
} StudioKeyTrack;

/** @brief Tek bir sahne nesnesine bağlı çok kanallı zaman çizelgesi klibi. */
typedef struct {
  uint64_t node_id;                         /**< Hedef sahne nesnesi. */
  uint32_t duration_ms;                     /**< Klip süresi (ms). */
  bool loop;                                /**< Döngüsel oynatma. */
  StudioKeyTrack tracks[STUDIO_PROP_COUNT]; /**< Özellik kanalları. */
} StudioNodeTimeline;

/** @brief Sahnedeki tüm anahtar kare zaman çizelgeleri koleksiyonu. */
typedef struct {
  StudioNodeTimeline *items; /**< Dinamik nesne zaman çizelgeleri. */
  int count;                 /**< Etkin nesne sayısı. */
  int capacity;              /**< Ayrılmış kapasite. */
} StudioTimelineBank;

/** @brief Oynatma önizlemesi ve bağımsız oyuncu için zaman çizelgesi durumu. */
typedef struct {
  uint64_t node_id;          /**< Bağlı nesne kimliği. */
  uint64_t elapsed_ns;       /**< Geçen süre (nanosaniye). */
  int item_index;            /**< Önbellekli banka dizini (-1 yok). */
  uint32_t event_fired_mask; /**< Etkin döngüde ateşlenen olay bit maskesi. */
  bool active;               /**< Etkin oynatma durumu. */
  bool finished;             /**< Tek seferlik klip bitti mi? */
} StudioTimelineRuntime;

/** @brief 2D ışık kaynağı türü. */
typedef enum {
  STUDIO_LIGHT_POINT = 0,      /**< Yarıçaplı noktasal 2D ışık. */
  STUDIO_LIGHT_DIRECTIONAL = 1 /**< Küresel yönlü gün/ay ışığı. */
} StudioLightKind;

/** @brief Sahne renk derecelendirme ve ekran shader ön ayarı. */
typedef enum {
  /** @brief Doğal görünüm (işlem yok). */
  STUDIO_SHADER_NONE = 0,
  /** @brief Sinematik kenar karartma. */
  STUDIO_SHADER_VIGNETTE = 1,
  /** @brief Sıcak gün batımı tonu. */
  STUDIO_SHADER_SUNSET = 2,
  /** @brief Soğuk ay ışığı gece tonu. */
  STUDIO_SHADER_NIGHT = 3,
  /** @brief Retro sepya tonu. */
  STUDIO_SHADER_SEPIA = 4,
  /** @brief Yüksek kontrast siyah-beyaz. */
  STUDIO_SHADER_NOIR = 5,
  /** @brief Parlak geçit ışıma (bloom) efekti. */
  STUDIO_SHADER_BLOOM = 6,
  /** @brief Yatay tarama çizgili CRT efekti. */
  STUDIO_SHADER_CRT = 7,
  /** @brief Toplam shader ön ayarı sayısı. */
  STUDIO_SHADER_COUNT = 8
} StudioShaderPreset;

/** @brief Tek bir 2D sahne ışığı tanımı. */
typedef struct {
  /** Bağlı nesne kimliği (0 = serbest dünya konumu). */
  uint64_t node_id;
  /** Işık türü. */
  StudioLightKind kind;
  /** Dünya konumu veya bağlı nesneye göre ofset. */
  MtVec2 position;
  /** Etki yarıçapı (dünya birimi). */
  float radius;
  /** Parlaklık çarpanı [0, 3]. */
  float intensity;
  /** sRGB 0xRRGGBB ışık rengi. */
  uint32_t color_hex;
  /** Engel gölgesi hesapla. */
  bool cast_shadows;
  /** Işık etkin mi? */
  bool enabled;
} StudioLight;

/** @brief Sahnenin 2D ışıklandırma, gölge ve shader durumu. */
typedef struct {
  /** 2D dinamik ışıklandırma etkin mi? */
  bool enabled;
  /** Ortam ışığı düzeyi [0.05, 1.0]. */
  float ambient;
  /** Ortam ışığı sRGB rengi. */
  uint32_t ambient_hex;
  /** 2D gölge dökümü etkin mi? */
  bool shadows_enabled;
  /** Gölge koyuluğu [0, 1]. */
  float shadow_strength;
  /** Renk/shader ön ayarı. */
  StudioShaderPreset shader_preset;
  /** Shader etki gücü [0, 1]. */
  float shader_strength;
  /** Vulkan SPIR-V tam ekran efekti. */
  bool gpu_post_fx;
  /** Dinamik ışık dizisi. */
  StudioLight *lights;
  /** Etkin ışık sayısı. */
  int count;
  /** Ayrılmış kapasite. */
  int capacity;
} StudioLightingState;

/** @brief Bir mathot-atlas-v1 karesinin kimliği, kaynak dikdörtgeni ve dokusu.
 */
typedef struct {
  char id[64];   /**< Kararlı kare kimliği. */
  int x;         /**< Kaynak PNG içi X (piksel). */
  int y;         /**< Kaynak PNG içi Y (piksel). */
  int w;         /**< Kaynak genişlik (piksel). */
  int h;         /**< Kaynak yükseklik (piksel). */
  float pivot_x; /**< Dönme merkezi X ([0, 1]). */
  float pivot_y; /**< Dönme merkezi Y ([0, 1]). */
  /** @brief En-boy oranı (w / h). */
  float aspect;
  /** @brief Sol-üst normalize atlas UV koordinatı [0, 1]. */
  MtVec2 uv_min;
  /** @brief Sağ-alt normalize atlas UV koordinatı [0, 1]. */
  MtVec2 uv_max;
  /** @brief Atlas sayfasına ait ödünç GPU dokusu (sahibi StudioAtlas). */
  MtTexture texture;
} StudioAtlasFrame;

/** @brief Yüklü mathot-atlas-v1 dosyası ve çözümlenmiş kareleri. */
typedef struct {
  char path[MT_SCENE_ASSET_PATH_MAX];  /**< Atlas yolu. */
  char name[MT_SCENE_ASSET_PATH_MAX];  /**< Kısa ad. */
  char image[MT_SCENE_ASSET_PATH_MAX]; /**< PNG yolu. */
  char error[128];                     /**< Hata özeti. */
  int cell_w;                          /**< Hücre genişliği. */
  int cell_h;                          /**< Hücre yüksekliği. */
  int margin;                          /**< Kenar boşluğu. */
  int spacing;                         /**< Hücre aralığı. */
  /** @brief Tek-sayfa atlas GPU dokusu. */
  MtTexture sheet_texture;
  /** @brief Atlas kaynak PNG genişliği (piksel). */
  int sheet_w;
  /** @brief Atlas kaynak PNG yüksekliği (piksel). */
  int sheet_h;
  /** @brief Kare sayısı. */
  int frame_count;
  /** @brief Kare dizisi. */
  StudioAtlasFrame *frames;
  /** @brief Bozuk bayrağı. */
  bool broken;
} StudioAtlas;

/** @brief Çizim anında nesne için çözümlenmiş doku ve kaynak dikdörtgeni. */
typedef struct {
  MtTexture texture; /**< Çizilecek GPU dokusu. */
  int src_x;         /**< Atlas kaynak X (piksel). */
  int src_y;         /**< Atlas kaynak Y (piksel). */
  int src_w;         /**< Atlas kaynak genişlik. */
  int src_h;         /**< Atlas kaynak yükseklik. */
  /** @brief Sol-üst normalize UV koordinatı [0, 1]. */
  MtVec2 uv_min;
  /** @brief Sağ-alt normalize UV koordinatı [0, 1]. */
  MtVec2 uv_max;
  /** @brief Görsel en-boy oranı. */
  float aspect;
  /** @brief Atlas karesi ise true. */
  bool is_atlas;
  /** @brief Geçerli doku varsa true. */
  bool valid;
} StudioAnimResolved;

typedef struct {
  char name[32];
  int order;
  bool visible;
  bool locked;
  bool prev_visible;
} StudioLayer;

typedef struct {
  uint64_t node_id;
  int layer_index;
  char tag[32];
} StudioNodeMeta;

enum {
  PREFAB_OVR_POS = 1 << 0,
  PREFAB_OVR_SCALE = 1 << 1,
  PREFAB_OVR_ASSET = 1 << 2,
  PREFAB_OVR_NAME = 1 << 3,
  PREFAB_OVR_ROT = 1 << 4,
  PREFAB_OVR_VISIBLE = 1 << 5,
  PREFAB_OVR_PHYSICS = 1 << 6
};

typedef struct {
  char name[MT_SCENE_NODE_NAME_MAX];
  char asset[MT_SCENE_ASSET_PATH_MAX];
  MtVec2 scale;
  float radians;
  bool hidden;
  bool has_physics;
  StudioCollider physics;
  char child_prefab[MT_SCENE_ASSET_PATH_MAX];
} StudioPrefab;

typedef struct {
  uint64_t node_id;
  char prefab_path[MT_SCENE_ASSET_PATH_MAX];
  uint32_t override_mask;
} StudioPrefabRef;

typedef enum {
  SR_TRIG_INPUT = 0,
  SR_TRIG_COLLIDE = 1,
  SR_TRIG_TIMER = 2
} StudioTrigger;

typedef enum {
  SR_ACT_MOVE = 0,
  SR_ACT_PLAY_AUDIO = 1,
  SR_ACT_SWITCH_SCENE = 2,
  SR_ACT_ADD_SCORE = 3,
  /** @brief Temasta hedef nesneyi çalışma anında kaldırır. */
  SR_ACT_COLLECT = 4,
  /** @brief Çalışma anı kural değişkenini değiştirir (var=val, +=, -=). */
  SR_ACT_SET_VAR = 5,
  /** @brief Değişken koşulu tutarsa sahne değiştirir (var>=val:scene). */
  SR_ACT_IF_VAR_SCENE = 6,
  /** @brief FSM üzerinde olay tetikler. */
  SR_ACT_FSM_TRIGGER = 7
} StudioEffect;

/** @brief En fazla çalışma anı kural değişkeni sayısı. */
enum { STUDIO_VARS_MAX = 16 };

/** @brief Adlandırılmış çalışma anı kural değişkeni. */
typedef struct {
  /** @brief Değişken adı. */
  char name[32];
  /** @brief Değişken tamsayı değeri. */
  int64_t value;
} StudioVar;

/** @brief Kural motoru değişken deposu. */
typedef struct {
  /** @brief Kayıtlı değişkenler. */
  StudioVar items[STUDIO_VARS_MAX];
  /** @brief Etkin değişken sayısı. */
  int count;
} StudioVarBank;

typedef struct {
  int trigger;
  int effect;
  uint64_t source_id;
  uint64_t target_id;
  float speed;
  uint32_t interval_ms;
  uint64_t elapsed_ns;
  bool contact_latch;
  /** @brief Yalnız çalışma anı: toplama kuralı hedefi kaldırdı. */
  bool consumed;
  /** @brief Yalnız hata ayıklama: kural tetiklenince oynatmayı duraklat. */
  bool breakpoint;
  char payload[MT_SCENE_ASSET_PATH_MAX];
} StudioRule;
typedef struct {
  uint64_t node_id;
  char message[128];
} DiagEntry;
typedef struct {
  char path[MT_SCENE_ASSET_PATH_MAX], name[MT_SCENE_ASSET_PATH_MAX];
  MtTexture texture;
  float aspect;
  bool audio, broken, stale_preview;
} Media;

typedef enum {
  COMMAND,
  TOOL,
  SELECT,
  VISIBLE,
  PROPERTY,
  CENTER,
  GRID,
  FILTER,
  ASSET,
  BACKDROP,
  BROWSER_PREV,
  BROWSER_NEXT,
  RENAME,
  PARENT_PICK,
  PARENT_CLEAR,
  PROJECT_NEW,
  PROJECT_OPEN,
  PROMPT_SAVE,
  PROMPT_DISCARD,
  PROMPT_CANCEL,
  RECOVERY_APPLY,
  RECOVERY_DISCARD,
  PREVIEW_PAUSE,
  PREVIEW_STEP,
  DIAG_JUMP,
  ANIM_ADD,
  ANIM_DELETE,
  ANIM_MOVE_LEFT,
  ANIM_MOVE_RIGHT,
  ANIM_DEC_MS,
  ANIM_INC_MS,
  ANIM_MODE,
  ANIM_PLAY,
  ANIM_SELECT,
  ANIM_ADD_PNG,
  ANIM_BIND_PNG,
  ANIM_NEXT_PNG,
  ANIM_ADD_ATLAS,
  ANIM_BIND_ATLAS,
  ANIM_NEXT_ATLAS,
  ANIM_NEXT_ATLAS_FRAME,
  ANIM_RELOAD_ATLAS,
  TILE_LAYER,
  TILE_ERASE,
  TILE_MODE,
  TILE_PALETTE,
  TILE_CLEAR,
  FX_LIFE_DEC,
  FX_LIFE_INC,
  FX_VOL_DEC,
  FX_VOL_INC,
  FX_HUD_H,
  FX_HUD_V,
  FX_BURST,
  FX_RESET,
  RULE_DECREASE,
  RULE_INCREASE,
  RULE_NEXT_SOURCE,
  RULE_NEXT_TARGET,
  RULE_NEXT_AUDIO,
  RULE_NEXT_SCENE,
  RULE_DELETE,
  RULE_MOVE_UP,
  RULE_MOVE_DOWN,
  RULE_UNDO,
  RULE_TRACE_TOGGLE,
  RULE_ADD_COLLIDE_SCORE,
  RULE_ADD_MOVE,
  RULE_ADD_COLLIDE_AUDIO,
  RULE_ADD_TIMER_SCENE,
  RULE_ADD_COLLIDE_COLLECT,
  RULE_ADD_VAR,
  RULE_ADD_IF_SCENE,
  RULE_ADD_FSM,
  RULE_BREAKPOINT,
  RULE_CLEAR,
  EXPORT_GAME,
  TREE_SEARCH,
  TREE_SEARCH_CLEAR,
  ASSET_SEARCH,
  ASSET_SEARCH_CLEAR,
  SCENE_NEW,
  SCENE_NEXT,
  SCENE_DUPLICATE,
  SCENE_SET_START,
  SCENE_DELETE,
  DUPLICATE_NODE,
  REBIND_ASSET,
  LOCK_NODE,
  PREFAB_SAVE,
  PREFAB_PLACE,
  PREFAB_SYNC,
  PREFAB_APPLY,
  PREFAB_RESET,
  PREFAB_DETACH,
  SHELL_MENU,
  SHELL_PANEL,
  SHELL_LOG,
  SHELL_SPEED,
  SHELL_GIZMO,
  SHELL_HELP,
  TREE_TOGGLE,
  INSPECTOR_CARD,
  INSPECTOR_SCROLL,
  INSPECTOR_ANIM_EDIT,
  BOTTOM_TAB,
  CONSOLE_VIEW,
  FOLDER_SELECT,
  FOLDER_TOGGLE,
  FOLDER_SCROLL,
  ANIM_SCROLL,
  GIZMO_MODE,
  CAMERA_BOUNDS,
  ROTATE_STEP,
  ALIGN_NODES,
  ZORDER_NODE,
  ZORDER_OUTLINER,
  PHYSICS_SHAPE,
  PHYSICS_BODY,
  PHYSICS_TRIGGER,
  PHYSICS_LAYER,
  PHYSICS_MASK,
  PHYSICS_PROP,
  PHYSICS_OVERLAY,
  PHYSICS_CHAR_MODE,
  PHYSICS_CCD,
  PHYSICS_FRIC_DEC,
  PHYSICS_FRIC_INC,
  ANIM_VIEW_MODE,
  TL_PLAY,
  TL_REWIND,
  TL_ADD_KEY,
  TL_KEY_ALL,
  TL_DEL_KEY,
  TL_EASE,
  TL_LOOP,
  TL_DUR_DEC,
  TL_DUR_INC,
  TL_SNAP,
  TL_SELECT_TRACK,
  TL_RULER,
  TL_KEY_HIT,
  TL_ADD_EVENT,
  FX_VIEW_MODE,
  LIGHT_TOGGLE,
  LIGHT_SHADOWS,
  LIGHT_AMBIENT_DEC,
  LIGHT_AMBIENT_INC,
  SHADER_PRESET,
  SHADER_GPU_FX,
  LIGHT_ADD_POINT,
  LIGHT_ADD_DIR,
  LIGHT_BIND_NODE,
  LIGHT_COLOR,
  LIGHT_RAD_DEC,
  LIGHT_RAD_INC,
  LIGHT_INT_DEC,
  LIGHT_INT_INC,
  LIGHT_CAST,
  LIGHT_DEL,
  LIGHT_SELECT,
  PARTICLE_ADD_PRESET,
  PARTICLE_BURST_ALL,
  PARTICLE_CLEAR,
  PARTICLE_SELECT,
  PARTICLE_ATTACH,
  PARTICLE_TOGGLE_LOOP,
  PARTICLE_REMOVE,
  SYS_UI_ADD,
  SYS_AUDIO_MUTE,
  SYS_CAM_TOGGLE,
  SYS_FSM_ACTION,
  SYS_DEBUG_TOGGLE,
  SYS_OPEN_PANEL,
  SYS_PAGE,
  SYS_INPUT_REBIND,
  SYS_INPUT_DEADZONE,
  SYS_INPUT_RESET,
  SYS_UI_ANCHOR,
  SYS_UI_BIND_SCORE,
  SYS_UI_PREVIEW,
  SYS_UI_SELECT,
  SYS_UI_LOCALE,
  SYS_UI_TEXT_SCALE,
  SYS_UI_ASPECT,
  SYS_INPUT_ADD,
  SYS_AUDIO_VOL,
  SYS_AUDIO_SOLO,
  SYS_AUDIO_FADE,
  SYS_AUDIO_BIND_CUE,
  SYS_AUDIO_TEST,
  SYS_AUDIO_SELECT_BUS,
  SYS_AUDIO_VOL_STEP,
  SYS_AUDIO_DUCK,
  SYS_AUDIO_CUE_PRESET,
  SYS_AUDIO_CUE_LOOP,
  SYS_CAM_DAMPING,
  SYS_CAM_CLEAR_PARALLAX,
  SYS_PHYS_MAT,
  SYS_NAV_TOGGLE,
  SYS_SKEL_ADD,
  SYS_SAVE_SLOT,
  SYS_LOAD_SLOT,
  SYS_C23_INIT,
  SYS_C23_BUILD,
  SYS_C23_UNLOAD,
  SYS_DBG_PAUSE,
  SYS_DBG_STEP,
  SYS_DBG_LAYER,
  /** @brief Etkileşimli atlas ızgara dilimleyici panelini aç/kapat. */
  ANIM_SLICE_TOGGLE,
  /** @brief Seçili PNG görselini ızgara ayarlarıyla atomik dilimle. */
  ANIM_SLICE_PNG,
  /** @brief Dilimleyici hücre genişliğini değiştir (-1/+1). */
  ANIM_SLICE_CW,
  /** @brief Dilimleyici hücre yüksekliğini değiştir (-1/+1). */
  ANIM_SLICE_CH,
  /** @brief Dilimleyici kenar boşluğunu (margin) değiştir (-1/+1). */
  ANIM_SLICE_MARGIN,
  /** @brief Dilimleyici hücre aralığını (spacing) değiştir (-1/+1). */
  ANIM_SLICE_SPACING,
  /** @brief Düzenleme kipinde canlı parçacık önizlemesini aç/kapat. */
  PARTICLE_PREVIEW_TOGGLE,
  /** @brief Seçili parçacık emitörü parametresini ayarla. */
  PARTICLE_PARAM,
  /** @brief 2D kamera ölü bölgesini (deadzone) değiştir (-1/+1). */
  SYS_CAM_DEADZONE,
  /** @brief Ön plan karolarından (su hariç) otomatik çarpışma üret. */
  TILE_AUTO_COLLISION,
  /** @brief Karo haritasında aktif atlas kareleriyle dokulu çizimi aç/kapat. */
  TILE_ATLAS_TOGGLE,
  /** @brief Seçili nesneye AI/yol bulma ajanı ekle veya güncelle. */
  SYS_AI_ADD,
  /** @brief Seçili veya ilk AI ajanının davranış kipini değiştir. */
  SYS_AI_MODE,
  /** @brief Proje scripts/scene.mtvm başlangıç VM betiğini oluştur ve yükle. */
  SYS_VM_INIT,
  /** @brief Yüklü MtScriptVm programını hemen bir kez çalıştır. */
  SYS_VM_RUN,
  /** @brief Canlı C23 ve .mtvm hot-reload dosya izlemeyi aç/kapat. */
  SYS_HOT_WATCH,
  /** @brief Eksik varlık bağlantılarını tek tıkla otomatik onar. */
  DIAG_REPAIR_ALL,
  /** @brief Konsol satırından bağlı sahne nesnesine atla. */
  LOG_JUMP,
  /** @brief Deterministik MtReplayLog kaydını başlat veya durdur. */
  SYS_REPLAY_REC,
  /** @brief Kaydedilen MtReplayLog girdilerini deterministik geri oynat. */
  SYS_REPLAY_PLAY,
  /** @brief Kaydı mathot-replay-test-v1 regresyon dosyası olarak dışa aktar. */
  SYS_REPLAY_EXPORT,
  /** @brief Sahneye yeni düzenleme katmanı ekle. */
  LAYER_ADD,
  /** @brief Outliner katman süzgecini döndür (All -> katmanlar). */
  LAYER_FILTER,
  /** @brief Etkin katmanın kilidini aç/kapat. */
  LAYER_LOCK,
  /** @brief Etkin katmanın görünürlüğünü aç/kapat. */
  LAYER_VIS,
  /** @brief Etkin katmanı tek başına göster (solo) aç/kapat. */
  LAYER_SOLO,
  /** @brief Seçili nesnenin atandığı katmanı döndür. */
  NODE_LAYER_CYCLE,
  /** @brief Seçili nesnenin etiketini döndür. */
  NODE_TAG_CYCLE
} Action;

/** @brief Sahne çizim sırası (Z-Order) değiştirme işlemi. */
typedef enum {
  STUDIO_ZORDER_BACK = 0,     /**< En arkaya al (dizin 0). */
  STUDIO_ZORDER_BACKWARD = 1, /**< Bir adım arkaya al (Alt+Up). */
  STUDIO_ZORDER_FORWARD = 2,  /**< Bir adım öne al (Alt+Down). */
  STUDIO_ZORDER_FRONT = 3     /**< En öne al (son dizin). */
} StudioZOrderOp;

typedef struct {
  uint32_t particle_life_ms;
  float audio_volume;
  MtAlign hud_h;
  MtAlign hud_v;
} SceneEffects;

typedef struct {
  uint8_t bg[MT_EDITOR_TILE_CELLS];
  uint8_t fg[MT_EDITOR_TILE_CELLS];
  uint8_t col[MT_EDITOR_TILE_CELLS];
} TileSnap;

typedef enum {
  PENDING_NONE = 0,
  PENDING_QUIT = 1,
  PENDING_LOAD = 2,
  PENDING_NEW_PROJECT = 3,
  PENDING_OPEN_PROJECT = 4,
  PENDING_NEW_SCENE = 5,
  PENDING_SWITCH_SCENE = 6,
  PENDING_OPEN_SCENE = 7,
  PENDING_DUPLICATE_SCENE = 8,
  PENDING_DELETE_SCENE = 9
} PendingAction;
typedef struct {
  StudioRule items[STUDIO_RULES_MAX];
  int count;
} RuleSnap;

typedef struct {
  MtRect area;
  Action action;
  int index;
} Hit;
enum { STUDIO_SYS_HIST_MAX = 32 };

typedef struct {
  uint64_t hash;
  uint64_t scene_hash;
  StudioLightingState lighting;
  StudioInputMap input_map;
  StudioGameUiBank game_ui;
  StudioAudioMixer audio_mixer;
  StudioCamera2D camera2d;
  StudioParticleBank particle_bank;
  StudioFsmBank fsm_bank;
  StudioAiBank ai_bank;
  StudioTimerBank timer_bank;
  StudioPhysicsBank physics_bank;
  StudioTimelineBank timeline_bank;
  StudioAnimEventTrack anim_events;
  RuleSnap rules;
  MtCamera2 edit_camera;
} StudioSysSnap;

typedef struct StudioEditData StudioEditData;
#ifdef MATHOT_STUDIO_EDITOR
struct StudioEditData {
  int project_scene_count, scene_index;
  int diag_count;
  int diag_selected;
  bool diag_focus;
  TileSnap *tile_hist;
  int tile_hist_count, tile_hist_cursor;
  RuleSnap *rule_hist;
  int rule_hist_count;
  StudioSysSnap *sys_hist;
  int sys_hist_count, sys_hist_cursor;
  Hit hits[HIT_MAX];
  DiagEntry diags[DIAG_MAX];
  char (*scenes)[MT_SCENE_ASSET_PATH_MAX];
  size_t scene_capacity;
  RuleSnap play_backup_rules;
  TileSnap play_backup_tiles;
  SceneEffects play_backup_fx;
  MtEditorTimeline play_backup_timeline;
  StudioAnimBank play_backup_anim_bank;
  StudioPhysicsBank play_backup_physics_bank;
  StudioTimelineBank play_backup_timeline_bank;
  StudioAnimEventTrack play_backup_anim_events;
  StudioLightingState play_backup_lighting;
  StudioAiBank play_backup_ai_bank;
  StudioSysSnap play_backup_sys;
  bool play_backup_valid;
  PendingAction pending;
  char pending_path[1024];
  char pending_name[MT_PROJECT_NAME_MAX];
  int save_fail_commit, save_fail_rollback;
  uint64_t saved_hash;
  bool has_recovery, recovery_banner_drawn;
  char layout_cfg_path[1024];
  char export_out_dir[1024];
  char export_base_override[1024];
  char last_prefab_path[MT_SCENE_ASSET_PATH_MAX];
  StudioFolder folders[STUDIO_FOLDERS_MAX];
  int folder_count;
  int folder_scroll;
};
#endif

typedef struct Studio {
  void (*before_scene_switch)(struct Studio *s);
  void (*refresh_folders)(struct Studio *s);
  StudioEditData *edit; /**< Yalnız editörde ayrılır, oyuncuda NULL. */
  MtEditorApp app;
  MtRenderer *renderer;
  SDL_Window *window;
  /* Aygıt sahneye veya geri alma geçmişine değil, oturuma aittir. */
  SDL_Gamepad *gamepad;
  SDL_JoystickID gamepad_id;
  bool gamepad_initialized;
  MtEditorLayout layout;
  MtVec2 mouse, grab;
  bool pan, grid, sky, ok, editing, opened, picking_parent, dragged_field;
  bool has_project, quit_now;
  uint64_t tick_remainder_ns;
  MtEditorProject project;
  char project_dir[1024];
  char scene_path[1024];

  char input[MT_SCENE_NODE_NAME_MAX];
  char tree_filter[64];
  bool searching_tree;
  char asset_filter[64];
  bool searching_assets;
  char asset_folder[MT_SCENE_ASSET_PATH_MAX];
  int drawer_grid_cols;
  int anim_scroll;
  MtTexture glyph[3][GLYPHS], icons[ICONS], valley, light_radial_tex;
  MtRenderTarget lightmap_rt;
  uint32_t lightmap_w, lightmap_h;
  int advances[3][GLYPHS];
  Media media[LIB_MAX];
  int builtin_count, count, filter, offset, row, drag_asset, selected_asset,
      field, edit_field;
  StudioAtlas atlases[STUDIO_ATLAS_MAX];
  int atlas_count, selected_atlas, selected_atlas_frame;
  int atlas_slice_w, atlas_slice_h, atlas_slice_margin, atlas_slice_spacing;
  bool anim_slicer_open;
  float start_x, start_value, home_zoom;
  uint64_t gesture;
  SDL_AudioStream *sound;

  int hit_count;

  MtEditorTimeline timeline;
  StudioAnimBank anim_bank;
  StudioAnimRuntime *anim_runtime;
  StudioPhysicsBank physics_bank;
  StudioPhysicsRuntime *physics_runtime;
  StudioPhysicsContact debug_contacts[STUDIO_DEBUG_CONTACTS_MAX];
  int debug_contact_count;
  int physics_runtime_count;
  int physics_runtime_capacity;
  StudioTimelineBank timeline_bank;
  StudioTimelineRuntime *timeline_runtime;
  int timeline_runtime_count;
  int timeline_runtime_capacity;
  int anim_view_mode;
  uint32_t tl_playhead_ms;
  uint64_t tl_preview_rem_ns;
  bool tl_playing;
  int tl_selected_prop;
  int tl_selected_key;
  bool tl_scrubbing;
  bool tl_dragging_key;
  uint32_t tl_drag_key_orig_ms;
  bool tl_snap_off;
  MtRect tl_ruler_rect;
  MtRect tl_track_area;
  StudioLightingState lighting;
  int selected_light;
  int fx_subtab;
  StudioInputMap input_map;
  StudioGameUiBank game_ui;
  StudioAudioMixer audio_mixer;
  StudioCamera2D camera2d;
  StudioParticleBank particle_bank;
  StudioFsmBank fsm_bank;
  StudioTimerBank timer_bank;
  StudioHotModule hot_module;
  StudioAssetRegistry asset_registry;
  StudioLiveDebugger live_debugger;
  StudioAnimEventTrack anim_events;
  StudioSkeleton2D skeleton;
  StudioPhysMaterialKind phys_material;
  uint64_t nav_agent_id;
  uint64_t nav_target_id;
  StudioGridCell nav_path[64];
  int nav_path_len;
  bool nav_active;
  uint32_t nav_step_counter;
  uint32_t tile_col_rev;
  uint32_t nav_last_col_rev;
  uint32_t ai_last_col_rev;
  StudioSaveSlot quick_save;
  bool quick_save_valid;
  MtSdk2D sdk2d_host;
  uint32_t hot_poll_counter;
  /** @brief Sahne AI/yol bulma ajan bankası (.ai). */
  StudioAiBank ai_bank;
  /** @brief Canlı yenilenen MtScriptVm betik yürütücüsü (.mtvm). */
  StudioScriptVm script_vm;
  /** @brief Canlı C23 kaynak dosya içerik damgası. */
  MtFileStamp c23_src_stamp;
  /** @brief Oyun sırasında .mtvm ve C23 kaynak değişimini izle. */
  bool hot_watch_enabled;
  uint32_t last_anim_ms;
  uint32_t anim_events_fired_total;
  uint32_t anim_event_first_frame;
  uint32_t cam_shake_start_frame;
  uint32_t particle_burst_start_frame;
  char last_anim_event_name[32];
  int sys_page;
  int selected_emitter;
  bool particle_edit_preview;
  int selected_ui_widget;
  int game_ui_overflow_count;
  uint32_t game_ui_activations;
  char game_ui_last_action[64];
  int selected_audio_bus;
  int selected_audio_cue_preset;
  int rebind_action_idx;
  bool hud_edit_preview;
  int hud_preview_aspect;
  bool show_colliders;
  int collider_drag_handle;
  MtVec2 collider_drag_origin;
  StudioCollider collider_drag_start;
  int anim_runtime_count;
  int anim_runtime_capacity;
  uint64_t anim_min_node_id;
  uint64_t anim_max_node_id;
  uint64_t anim_preview_node_id;
  MtAnimState anim_state;
  bool anim_playing;
  int anim_selected;
  TileSnap tiles;
  int tile_layer;
  bool tile_erase;
  bool tile_use_atlas;
  uint8_t tile_brush;
  int tile_mode;
  bool tile_rect_active;
  MtVec2 tile_rect_start;
  MtVec2 tile_rect_end;
  SceneEffects fx;
  MtParticlePool2 *particles;
  MtRect last_hud_rect;
  StudioRule studio_rules[STUDIO_RULES_MAX];
  int studio_rule_count;
  int rule_audio_fires;
  int rule_scene_switches;
  char switched_scene[MT_SCENE_ASSET_PATH_MAX];
  bool runtime_scene_switched;
  int expected_density;
  float panel_left_w, panel_right_w, panel_bottom_h;
  bool layout_custom, layout_overflow;
  bool hide_left, hide_right, hide_bottom, swap_sides;
  int drag_split;
  SDL_Cursor *cursor_default;
  SDL_Cursor *cursor_ew;
  SDL_Cursor *cursor_ns;
  int active_cursor;
  MtRect focus_rect;
  bool focus_visible, non_color_error_drawn;
  bool reveal_tree_selection;
  bool show_perf_hud, perf_hud_drawn;
  float perf_frame_ms;
  bool rule_trace_enabled, rule_trace_drawn;
  struct {
    uint64_t step;
    int rule_index;
    char text[64];
  } rule_trace[8];
  int rule_trace_count, rule_trace_total;
  uint64_t rule_trace_step;
  /** @brief Çalışma anı kural değişkenleri. */
  StudioVarBank rule_vars;
  /** @brief Breakpoint ile duraklatan 1 tabanlı kural sırası (0=yok). */
  int rule_break_hit;
  MtRect browser_hint_rect;
  bool browser_hint_visible;
  uint64_t *multi_sel;
  size_t multi_sel_capacity;
  int multi_sel_count;
  bool box_selecting;
  bool box_additive;
  MtVec2 box_start;
  uint64_t drag_start_hash;
  uint64_t *locked_ids;
  size_t locked_ids_capacity;
  int locked_count;
  uint64_t *tree_collapsed;
  size_t tree_collapsed_capacity;
  int tree_collapsed_count;
  struct TreeWorkspace *tree_workspace;
  size_t tree_capacity;
  bool inspector_collapsed[5];
  float inspector_scroll;
  float inspector_max_scroll;
  StudioPrefabRef *prefab_refs;
  size_t prefab_refs_capacity;
  int prefab_ref_count;
  StudioLayer *layers;
  size_t layers_capacity;
  int layer_count;
  bool solo_active;
  /** @brief Etkin Outliner katman süzgeci (-1 tümü). */
  int active_layer_filter;
  /** @brief Son çizimde görüntü alanından geçen nesne sayısı. */
  uint32_t last_visible_nodes;
  /** @brief Son çizimde katman/görüş dışı elenen nesne sayısı. */
  uint32_t last_culled_nodes;
  StudioNodeMeta *node_meta;
  size_t node_meta_capacity;
  int node_meta_count;
  size_t overlap_cursor;
  int shell_menu;
  bool show_log, hide_gizmo, show_camera_bounds, mouse_down;
  StudioGizmoMode gizmo_mode;
  StudioGizmoDrag gizmo;
  int pan_speed;
  int ui_clipped_count;
  char log_lines[6][256];
  /** @brief Her konsol satırına bağlı nesne kimliği (0 ise yok). */
  uint64_t log_node_ids[6];
  int log_count;
  /** @brief Deterministik girdi kayıt ve regresyon oynatma oturumu. */
  StudioReplaySession replay;
} Studio;

bool studio_edit_init(Studio *s);
bool studio_reserve_scenes(Studio *s, size_t n);
void studio_edit_free(Studio *s);
void studio_backup_play_state(Studio *s);
void studio_restore_play_state(Studio *s);
uint64_t studio_scene_nodes_hash(const MtEditorScene *scene);
uint64_t studio_systems_combined_hash(const Studio *s);
void studio_sys_hist_reset(Studio *s);
void studio_sys_hist_push(Studio *s);
bool studio_sys_hist_undo(Studio *s);
bool studio_sys_hist_redo(Studio *s);
bool studio_sys_hist_matches_undo(const Studio *s, uint64_t before_scene_h);
bool studio_sys_hist_matches_redo(const Studio *s, uint64_t after_scene_h);
bool studio_reserve_layers(Studio *s, size_t count);
bool studio_reserve_meta(Studio *s, size_t count);
bool studio_reserve_prefabs(Studio *s, size_t count);
bool studio_load(Studio *s);
void studio_gamepad_start(Studio *s);
void studio_gamepad_stop(Studio *s);
bool studio_gamepad_select(Studio *s, SDL_JoystickID id);
bool studio_gamepad_event(Studio *s, const SDL_Event *event, bool allow_input);
void studio_reload_assets(Studio *s);
/**
 * @brief Content Drawer klasör ağacını yüklü varlıklar ve proje dizininden
 *        yeniler; önceki daraltma durumlarını korur.
 * @param s Aktif stüdyo durumu.
 */
void studio_refresh_folders(Studio *s);
void studio_fill_folders(Studio *s, StudioFolder *out, int max_out,
                         int *out_count);
bool studio_runtime_start_play(Studio *s);
void studio_runtime_shutdown(Studio *s);
/**
 * @brief Bir varlık göreli yolunun verilen klasör (veya alt klasörleri)
 *        içinde olup olmadığını sınar.
 * @param asset_path Varlık göreli yolu (örn. "assets/a/hero.png").
 * @param folder_path Klasör göreli yolu (boşsa tüm varlıklar eşleşir).
 * @return Varlık ilgili klasör altındaysa true, aksi halde false.
 */
bool studio_asset_in_folder(const char *asset_path, const char *folder_path);
/** @brief Sahne, animasyon, kural ve UI içindeki varlık yolunu yeniden bağlar.
 */
/** @brief Proje içi varlık yeniden adlandırma/taşıma isteği. */
typedef struct {
  const char *old_path; /**< Mevcut assets/... göreli yolu. */
  const char *new_path; /**< Yeni assets/... göreli yolu. */
} StudioAssetRename;

/** @brief Varlığı bozmadan yerine yeniden içe aktarma isteği. */
typedef struct {
  const char *rel_path; /**< Hedef assets/... göreli yolu. */
  const char *src_path; /**< Diskteki yeni kaynak dosya yolu. */
} StudioAssetReimport;

int studio_relink_asset_path(Studio *s, const char *old_path,
                             const char *new_path);
bool studio_rename_asset(Studio *s, StudioAssetRename spec);
bool studio_reimport_asset(Studio *s, StudioAssetReimport spec);
bool studio_delete_asset(Studio *s, const char *rel_path);
int studio_asset_prune_missing_cache(Studio *s);
bool studio_check_asset_adv(Studio *s, bool reopen, char **args);
/** @brief project.meta kayıtlarını içerik özetiyle eşitler ve taşınan yolları
 * yeniden bağlar. */
int studio_asset_sync_registry(Studio *s);
/** @brief Sahne, animasyon, kural ve UI varlık bağımlılıklarını özetler. */
StudioAssetDepSummary studio_asset_collect_deps(const Studio *s);
void studio_unload(Studio *s);
void studio_audio_stop_all(Studio *s);
int studio_glyph(Uint32 ch);
Media *studio_find(Studio *s, const char *path);
void studio_import(Studio *s, const char *path);
bool studio_listen(Studio *s, const Media *m);
bool studio_play_spatial_cue(Studio *s, const char *event_name, MtVec2 pos,
                             bool spatial);
bool studio_execute_ui_action(Studio *s, const char *action);
bool studio_quick_save_game(Studio *s);
bool studio_quick_load_game(Studio *s);
/** @brief Etkin sahne, puan, FSM, kural değişkeni ve düğüm durumunu yuvaya
 * yakalar. */
bool studio_save_slot_capture(const Studio *s, StudioSaveSlot *out);
/** @brief Kayıt yuvasındaki durumu çalışma anı sahnesi ve sistemlere uygular.
 */
bool studio_save_slot_apply(Studio *s, const StudioSaveSlot *slot);
/** @brief Alan 11 kayıt sürümü göçü ve C23 tekrar oynatma kabul testini
 * yürütür. */
bool studio_check_logic_adv(Studio *s, bool reopen, char **args);
void studio_sdk2d_bind_host(Studio *s);
bool studio_c23_init_project_script(Studio *s);
bool studio_c23_build_and_reload_project(Studio *s);
bool studio_draw(Studio *s);
bool studio_inside(MtRect r, MtVec2 p);
void studio_status(Studio *s, const char *text);
/** @brief Durum mesajını isteğe bağlı sahne nesnesi kimliğiyle konsola yazar.
 */
void studio_status_node(Studio *s, uint64_t node_id, const char *text);
/** @brief Stüdyo ve dinamik bankaların tahmini bellek kullanımını KB döndürür.
 */
uint32_t studio_estimate_memory_kb(const Studio *s);
uint64_t studio_edit_hash(const Studio *s);
bool studio_dirty(const Studio *s);
bool studio_new_project(Studio *s, const char *dir, const char *name);
bool studio_open_project(Studio *s, const char *path);
bool studio_check_placement(const Studio *s, int step);
bool studio_check_inspector(const Studio *s, int step, bool reload);
bool studio_check_history(const Studio *s, int step);
bool studio_check_project_flow(Studio *s, int step, char **args);
bool studio_check_project_reopen(Studio *s, int step, const char *bad_proj);
enum {
  STUDIO_GUARD_SCENE_STEPS = 42,
  STUDIO_GUARD_SETTINGS = 23,
  STUDIO_GUARD_BUNDLE = 11,
  STUDIO_GUARD_STEPS = 76
};
typedef enum {
  STUDIO_SAVE_OK = 0,
  STUDIO_SAVE_FAILED = 1,
  STUDIO_SAVE_ROLLBACK_FAILED = 2
} StudioSaveStatus;
StudioSaveStatus studio_save_bundle(const Studio *s, const char *scene_path);
/** Sahneyi ve bilinen eklerini geri alınabilir biçimde kaldırır. */
StudioSaveStatus studio_delete_bundle(Studio *s, const char *scene_path,
                                      const char *new_start, bool *leftovers);
/** Yüklenen proje sahnesinin editör seçimini kalıcı kimliklerle geri kurar. */
void studio_restore_selection(Studio *s, const char *scene_path);
bool studio_check_guard_reopen(Studio *s);
bool studio_check_guard(Studio *s, int step, char **args);
bool studio_check_preview(Studio *s, int step, const char *wav_path);
bool studio_check_diag(Studio *s, int step, const char *secret_token);
enum { STUDIO_ANIM_SAVE_STEPS = 22 };
/**
 * @brief Animasyon sekmesi düzenleme, silme ve yeniden açma akışını sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param reload Yeniden açma doğrulama kipinin etkin olup olmadığı.
 * @param before_png Silme öncesi ekran görüntüsü yolu; NULL ise yazılmaz.
 * @param after_png Silme sonrası ekran görüntüsü yolu; NULL ise yazılmaz.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_anim(Studio *s, int step, bool reload, const char *before_png,
                       const char *after_png);
enum { STUDIO_SPRITE_ANIM_SAVE_STEPS = 24 };
/**
 * @brief Nesneye bağlı sprite animasyon UI, kalıcılık, sahne geçişi,
 * eksik/boş klip, biçim/atomik kayıt ve oyuncu eşliği akışlarını sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param mode Çalıştırma kipi (0=save/UI, 1=reopen, 2=switch/restart,
 * 3=missing, 4=empty, 5=format/atomic, 6=parity).
 * @param args Komut satırı argümanları.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_sprite_anim(Studio *s, int step, int mode, char **args);
extern const SceneEffects studio_default_effects;
bool studio_anim_save(const MtEditorTimeline *tl, const char *scene_path);
int studio_anim_load(MtEditorTimeline *tl, const char *scene_path);
/**
 * @brief Animasyon kare kaynağı için göreli PNG yolunun güvenli olduğunu sınar.
 * @param path Denetlenecek proje içi göreli PNG yolu.
 * @return Yol güvenli bir göreli PNG yoluysa true, aksi halde false.
 */
bool studio_anim_path_valid(const char *path);
/**
 * @brief Animasyon kare kaynağı için göreli atlas yolunun güvenli olduğunu
 * sınar (.atlas veya .atlas.json).
 * @param path Denetlenecek proje içi göreli atlas yolu.
 * @return Yol güvenli bir göreli atlas yoluysa true, aksi halde false.
 */
bool studio_anim_atlas_path_valid(const char *path);
/**
 * @brief Atlas karesi kararlı kimliğinin biçimini ve uzunluğunu doğrular.
 * @param frame_id Denetlenecek kararlı kare kimliği.
 * @return Kimlik geçerliyse true, aksi halde false.
 */
bool studio_anim_frame_id_valid(const char *frame_id);
/**
 * @brief Sahnedeki nesneye bağlı animasyon klipleri koleksiyonunu temizler.
 * @param bank Temizlenecek klip koleksiyonu.
 */
void studio_anim_bank_clear(StudioAnimBank *bank);
void studio_anim_bank_free(StudioAnimBank *bank);
bool studio_anim_bank_copy(StudioAnimBank *dst, const StudioAnimBank *src);
void studio_anim_bank_move(StudioAnimBank *dst, StudioAnimBank *src);

/** @brief Verilen nesne için varsayılan kutu collider ayarlarını döndürür. */
StudioCollider studio_physics_collider_defaults(uint64_t node_id, MtVec2 scale);
/** @brief Eksik/geçersiz poligon köşelerini kutu boyutundan CCW dörtgene
 * başlatır. */
void studio_physics_collider_init_polygon(StudioCollider *c);
/** @brief Verilen köşe listesinin kesin dışbükey CCW poligon olup olmadığını
 * denetler. */
bool studio_polygon_is_convex(const MtVec2 *verts, int count);
/** @brief İki collider kaydını dolgu baytlarına dokunmadan alan bazında
 * karşılaştırır. */
bool studio_collider_equal(const StudioCollider *a, const StudioCollider *b);
/** @brief Fizik bankasının kararlı FNV-1a özetini üretir. */
uint64_t studio_physics_bank_hash(const StudioPhysicsBank *bank, uint64_t h);
/** @brief Çalışma anı düğüm ve fizik durumunu editör/oyuncu eşliği için
 * diske yazar (s->edit erişmez). */
bool studio_write_runtime_state(const Studio *s, int frames, const char *path);
/** @brief Fizik bankasındaki kayıtları bellek ayrımını koruyarak temizler. */
void studio_physics_bank_clear(StudioPhysicsBank *bank);
/** @brief Fizik bankasının dinamik belleğini serbest bırakır. */
void studio_physics_bank_free(StudioPhysicsBank *bank);
/** @brief Fizik bankasını derin kopyalar. */
bool studio_physics_bank_copy(StudioPhysicsBank *dst,
                              const StudioPhysicsBank *src);
/** @brief Fizik bankasını sahiplik devriyle taşır. */
void studio_physics_bank_move(StudioPhysicsBank *dst, StudioPhysicsBank *src);
/** @brief Nesne kimliğine göre collider kaydını bulur (yoksa NULL). */
StudioCollider *studio_physics_bank_find(StudioPhysicsBank *bank,
                                         uint64_t node_id);
/** @brief Salt okunur collider kaydı arar (yoksa NULL). */
const StudioCollider *
studio_physics_bank_find_const(const StudioPhysicsBank *bank, uint64_t node_id);
/** @brief Nesne için collider kaydını bulur veya varsayılanla oluşturur. */
StudioCollider *studio_physics_bank_get_or_add(StudioPhysicsBank *bank,
                                               uint64_t node_id, MtVec2 scale);
/** @brief Nesnenin collider kaydını bankadan kaldırır. */
bool studio_physics_bank_remove(StudioPhysicsBank *bank, uint64_t node_id);
/** @brief Fizik bankasını `<sahne>.physics` yan dosyasına atomik kaydeder. */
bool studio_physics_bank_save(const StudioPhysicsBank *bank,
                              const char *scene_path);
/** @brief `<sahne>.physics` yan dosyasını doğrular ve yükler (0 yok, 1
 * yüklendi, -1 hata). */
int studio_physics_bank_load(StudioPhysicsBank *bank, const char *scene_path);
/** @brief Oynatma önizlemesi veya oyuncu için fizik çalışma durumunu başlatır.
 */
void studio_physics_runtime_start(Studio *s);
/** @brief Fizik çalışma durumunu durdurur. */
void studio_physics_runtime_stop(Studio *s);
/** @brief Fizik çalışma durumu belleğini serbest bırakır. */
void studio_physics_runtime_free(Studio *s);
/** @brief Tek sabit adımda 2D fizik gövdelerini ilerletir ve çarpışmaları
 * çözer. */
void studio_physics_runtime_step(Studio *s, uint64_t step_ns);
/** @brief İki sahne nesnesinin collider veya sınır kutusu çakışmasını sınar. */
bool studio_physics_nodes_overlap(const Studio *s, const MtEditorNode *a,
                                  const MtEditorNode *b);
/** @brief Tuval üzerinde görünür collider sınırlarını ve tutamaçları çizer. */
void studio_colliders_draw(Studio *s, const MtEditorScene *scene);
/** @brief Tuval üzerinde seçili collider tutamaçlarını tıklama/sürükleme için
 * sınar. */
int studio_collider_hit_handle(const Studio *s, const MtEditorScene *scene,
                               MtVec2 mouse);
/** @brief Sürüklenen collider tutamacına göre boyut veya yarıçapı günceller. */
void studio_collider_drag_update(Studio *s, const MtEditorScene *scene,
                                 MtVec2 mouse, bool snap);
/** @brief Anahtar kare zaman çizelgesi bankasını temizler. */
void studio_timeline_bank_clear(StudioTimelineBank *bank);
/** @brief Anahtar kare zaman çizelgesi bankasını serbest bırakır. */
void studio_timeline_bank_free(StudioTimelineBank *bank);
/** @brief Anahtar kare zaman çizelgesi bankasını derin kopyalar. */
bool studio_timeline_bank_copy(StudioTimelineBank *dst,
                               const StudioTimelineBank *src);
/** @brief Anahtar kare zaman çizelgesi bankasını sahiplik devriyle taşır. */
void studio_timeline_bank_move(StudioTimelineBank *dst,
                               StudioTimelineBank *src);
/** @brief Nesne kimliğine göre zaman çizelgesini bulur (yoksa NULL). */
StudioNodeTimeline *studio_timeline_bank_find(StudioTimelineBank *bank,
                                              uint64_t node_id);
/** @brief Salt okunur nesne zaman çizelgesi arar (yoksa NULL). */
const StudioNodeTimeline *
studio_timeline_bank_find_const(const StudioTimelineBank *bank,
                                uint64_t node_id);
/** @brief Nesne için zaman çizelgesi bulur veya varsayılanla oluşturur. */
StudioNodeTimeline *studio_timeline_bank_get_or_add(StudioTimelineBank *bank,
                                                    uint64_t node_id);
/** @brief Nesnenin zaman çizelgesini bankadan kaldırır. */
bool studio_timeline_bank_remove(StudioTimelineBank *bank, uint64_t node_id);
/** @brief Kanalda verilen zaman damgasında anahtar kare ekler veya günceller.
 */
int studio_timeline_track_set_key(StudioKeyTrack *track, uint32_t time_ms,
                                  float value, StudioEaseKind ease);
/** @brief Kanaldan dizindeki anahtar kareyi siler. */
bool studio_timeline_track_remove_key(StudioKeyTrack *track, int index);
/** @brief Kanaldaki anahtar kareyi yeni zaman damgasına taşır. */
int studio_timeline_track_move_key(StudioKeyTrack *track, int index,
                                   uint32_t new_time_ms);
/** @brief Tek bir kanalın verilen zamandaki ara değerini hesaplar. */
bool studio_timeline_eval_track(const StudioKeyTrack *track,
                                StudioTrackProp prop, uint32_t time_ms,
                                float *out_value);
/** @brief Nesnenin anlık özellik değerini okur. */
float studio_timeline_read_node_prop(const MtEditorNode *node,
                                     StudioTrackProp prop);
/** @brief Nesne zaman çizelgesini verilen zamanda sahne nesnesine uygular. */
void studio_timeline_apply_node(const StudioNodeTimeline *nt, uint32_t time_ms,
                                MtEditorNode *node);
/** @brief Zaman çizelgesi bankasını `<sahne>.timeline` dosyasına atomik yazar.
 */
bool studio_timeline_bank_save(const StudioTimelineBank *bank,
                               const char *scene_path);
/** @brief Zaman çizelgesi ve olay işaretlerini `<sahne>.timeline` dosyasına
 * atomik yazar. */
bool studio_timeline_save_full(const StudioTimelineBank *bank,
                               const StudioAnimEventTrack *events,
                               const char *scene_path);
/** @brief `<sahne>.timeline` dosyasını doğrular ve yükler (0 yok, 1 yüklendi,
 * -1 hata). */
int studio_timeline_bank_load(StudioTimelineBank *bank, const char *scene_path);
/** @brief `<sahne>.timeline` dosyasından klipleri ve olay işaretlerini yükler
 * (0 yok, 1 yüklendi, -1 hata). */
int studio_timeline_load_full(StudioTimelineBank *bank,
                              StudioAnimEventTrack *events,
                              const char *scene_path);
/** @brief Oynatma önizlemesi veya oyuncu için zaman çizelgesi durumunu
 * başlatır. */
void studio_timeline_runtime_start(Studio *s);
/** @brief Zaman çizelgesi çalışma durumunu durdurur. */
void studio_timeline_runtime_stop(Studio *s);
/** @brief Zaman çizelgesi çalışma durumu belleğini serbest bırakır. */
void studio_timeline_runtime_free(Studio *s);
/** @brief Tek sabit adımda tüm zaman çizelgesi kliplerini ilerletir. */
void studio_timeline_runtime_step(Studio *s, uint64_t step_ns);
/** @brief Varsayılan ışıklandırma ve shader ayarlarını döndürür. */
StudioLightingState studio_lighting_defaults(void);
/** @brief Işıklandırma durumundaki ışıkları temizler ve varsayılana döner. */
void studio_lighting_clear(StudioLightingState *st);
/** @brief Işıklandırma durumunun dinamik belleğini serbest bırakır. */
void studio_lighting_free(StudioLightingState *st);
/** @brief Işıklandırma durumunu derin kopyalar. */
bool studio_lighting_copy(StudioLightingState *dst,
                          const StudioLightingState *src);
/** @brief Işıklandırma durumunu sahiplik devriyle taşır. */
void studio_lighting_move(StudioLightingState *dst, StudioLightingState *src);
/** @brief Yeni 2D ışık ekler ve dizinini döndürür (hata: -1). */
int studio_lighting_add(StudioLightingState *st, StudioLight light);
/** @brief Dizindeki 2D ışığı siler. */
bool studio_lighting_remove(StudioLightingState *st, int index);
/** @brief Işığın sahne üzerindeki güncel dünya konumunu çözer. */
MtVec2 studio_light_world_pos(const StudioLight *light,
                              const MtEditorScene *scene);
/** @brief Fizik collider'ları ve çarpışma karolarından gölge engelleri üretir.
 */
size_t studio_lighting_build_occluders(const Studio *s,
                                       const MtEditorScene *scene,
                                       MtOccluder2 *out, size_t cap);
/** @brief Dünya noktasındaki birleşik ışık, gölge ve shader rengini hesaplar.
 */
MtColor studio_lighting_sample_point(const Studio *s,
                                     const MtEditorScene *scene, MtVec2 point,
                                     const MtOccluder2 *occluders,
                                     size_t occ_count);
/** @brief Verilen RGB rengine aktif shader ön ayarını uygular. */
MtColor studio_shader_grade_color(MtColor in, StudioShaderPreset preset,
                                  float strength);
/** @brief Işıklandırma durumunu `<sahne>.lighting` dosyasına atomik yazar. */
bool studio_lighting_save(const StudioLightingState *st,
                          const char *scene_path);
/** @brief `<sahne>.lighting` dosyasını doğrular ve yükler (0 yok, 1 yüklendi,
 * -1 hata). */
int studio_lighting_load(StudioLightingState *st, const char *scene_path);
void studio_anim_runtime_free(Studio *s);
/**
 * @brief Verilen nesne kimliğine bağlı klibi değiştirilebilir olarak arar.
 * @param bank Aranacak klip koleksiyonu.
 * @param node_id Hedef nesne kimliği.
 * @return Bulunan klip işaretçisi; yoksa NULL.
 */
StudioAnimClip *studio_anim_bank_find(StudioAnimBank *bank, uint64_t node_id);
/**
 * @brief Verilen nesne kimliğine bağlı klibi salt okunur olarak arar.
 * @param bank Aranacak klip koleksiyonu.
 * @param node_id Hedef nesne kimliği.
 * @return Bulunan klip işaretçisi; yoksa NULL.
 */
const StudioAnimClip *studio_anim_bank_find_const(const StudioAnimBank *bank,
                                                  uint64_t node_id);
/**
 * @brief Nesne kimliği için mevcut klibi döndürür veya yeni boş klip açar.
 * @param bank Güncellenecek klip koleksiyonu.
 * @param node_id Sıfırdan farklı nesne kimliği.
 * @return Klip işaretçisi; geçersiz kimlik veya kapasite doluluğunda NULL.
 */
StudioAnimClip *studio_anim_bank_get_or_add(StudioAnimBank *bank,
                                            uint64_t node_id);
/**
 * @brief Klibin sonuna PNG kaynaklı yeni bir animasyon karesi ekler.
 * @param clip Güncellenecek klip.
 * @param png_path Güvenli göreli PNG dosya yolu.
 * @param duration_ns Pozitif kare süresi (nanosaniye).
 * @return Ekleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_add_png(StudioAnimClip *clip, const char *png_path,
                              uint64_t duration_ns);
/**
 * @brief Klipteki belirtilen karenin PNG kaynağını günceller.
 * @param clip Güncellenecek klip.
 * @param index Güncellenecek kare dizini.
 * @param png_path Güvenli göreli PNG dosya yolu.
 * @return Güncelleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_set_png(StudioAnimClip *clip, size_t index,
                              const char *png_path);
/**
 * @brief Klibin sonuna atlas kararlı kare kimliği kaynaklı yeni kare ekler.
 * @param clip Güncellenecek klip.
 * @param atlas_path Güvenli göreli atlas dosya yolu.
 * @param frame_id Kararlı kare kimliği.
 * @param duration_ns Pozitif kare süresi (nanosaniye).
 * @return Ekleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_add_atlas(StudioAnimClip *clip, const char *atlas_path,
                                const char *frame_id, uint64_t duration_ns);
/**
 * @brief Klipteki belirtilen karenin atlas kaynağını ve kare kimliğini
 * günceller.
 * @param clip Güncellenecek klip.
 * @param index Güncellenecek kare dizini.
 * @param atlas_path Güvenli göreli atlas dosya yolu.
 * @param frame_id Kararlı kare kimliği.
 * @return Güncelleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_set_atlas(StudioAnimClip *clip, size_t index,
                                const char *atlas_path, const char *frame_id);
/**
 * @brief Klipten belirtilen dizindeki kareyi siler; son kare silinirse klip boş
 * kalır.
 * @param clip Güncellenecek klip.
 * @param index Silinecek kare dizini.
 * @return Silme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_delete(StudioAnimClip *clip, size_t index);
/**
 * @brief Klipteki belirtilen kareyi komşu kareyle (-1 sol, +1 sağ) takas eder.
 * @param clip Güncellenecek klip.
 * @param index Taşınacak kare dizini.
 * @param delta Taşıma yönü (-1 veya +1).
 * @return Taşıma başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_move(StudioAnimClip *clip, size_t index, int delta);
/**
 * @brief Zaman çizelgesi ve nesneye bağlı klipleri atomik olarak kaydeder.
 * Nesneye bağlı klip yoksa geriye uyumlu mathot-anim-v1, varsa mathot-anim-v2
 * yazar.
 * @param tl Eski zaman çizelgesi verisi.
 * @param bank Nesneye bağlı klip koleksiyonu (NULL olabilir).
 * @param scene_path Temel sahne dosya yolu (.anim son eki eklenir).
 * @return Kayıt başarılıysa true, aksi halde false.
 */
bool studio_anim_bank_save(const MtEditorTimeline *tl,
                           const StudioAnimBank *bank, const char *scene_path);
/**
 * @brief mathot-anim-v1 veya mathot-anim-v2 yan dosyasını doğrular ve yükler.
 * Hatada hedef yapıları değiştirmez.
 * @param tl Zaman çizelgesi çıktısı.
 * @param bank Nesneye bağlı klip çıktısı (NULL olabilir).
 * @param scene_path Temel sahne dosya yolu (.anim son eki eklenir).
 * @return 1 = yüklendi, 0 = dosya yok, -1 = bozuk/desteklenmeyen/güvensiz.
 */
int studio_anim_bank_load(MtEditorTimeline *tl, StudioAnimBank *bank,
                          const char *scene_path);
/**
 * @brief Oynatma önizlemesi veya oyuncu için tüm geçerli kliplerin çalışma
 * durumunu başlatır.
 * @param s Aktif stüdyo durumu.
 */
void studio_anim_runtime_start(Studio *s);
/**
 * @brief Etkin çalışma zamanı kliplerini ilk kareye ve sıfır zamana döndürür.
 * @param s Aktif stüdyo durumu.
 */
void studio_anim_runtime_reset(Studio *s);
/**
 * @brief Etkin çalışma zamanı kliplerini sabit adım süresiyle ilerletir.
 * @param s Aktif stüdyo durumu.
 * @param step_ns Sabit adım süresi (nanosaniye).
 */
void studio_anim_runtime_step(Studio *s, uint64_t step_ns);
/**
 * @brief Oynatma çıkışı için tüm çalışma zamanı animasyon durumlarını temizler.
 * @param s Aktif stüdyo durumu.
 */
void studio_anim_runtime_stop(Studio *s);
/**
 * @brief Çizim anında nesne için gösterilecek etkin PNG varlık yolunu döndürür.
 * @param s Aktif stüdyo durumu.
 * @param node Çizilecek sahne nesnesi.
 * @return Etkin göreli PNG yolu (animasyon yoksa nesnenin kendi varlık yolu).
 */
const char *studio_anim_node_asset(const Studio *s, const MtEditorNode *node);
/**
 * @brief Nesnenin etkin animasyon karesini (PNG veya atlas kimliği) çözümler.
 * @param s Aktif stüdyo durumu.
 * @param node Çizilecek sahne nesnesi.
 * @param out Çözümlenmiş çizim ve kaynak dikdörtgeni bilgisi.
 * @return Geçerli çizilebilir doku bulunduysa true, aksi halde false.
 */
bool studio_anim_resolve_node(const Studio *s, const MtEditorNode *node,
                              StudioAnimResolved *out);
/**
 * @brief Çalışma zamanı animasyon adımının izleme satırını biçimlendirir.
 * PNG karelerinde Faz 1 biçimini, atlas karelerinde kaynak dikdörtgenini yazar.
 * @param s Aktif stüdyo durumu.
 * @param frame Kare numarası.
 * @param rt İlgili klip çalışma zamanı kaydı.
 * @param out Çıktı satır tamponu.
 * @param cap Tampon kapasitesi.
 */
void studio_anim_format_trace_line(const Studio *s, int frame,
                                   const StudioAnimRuntime *rt, char *out,
                                   size_t cap);
/**
 * @brief Animasyon kare bağlamada kullanılacak etkin geçerli PNG varlık
 * dizinini bulur.
 * @param s Aktif stüdyo durumu.
 * @return s->media dizini (0..count-1) veya geçerli PNG yoksa -1.
 */
int studio_active_png_index(const Studio *s);
/**
 * @brief Yüklü tüm atlas kare dokularını GPU'dan bırakır ve atlas listesini
 * temizler.
 * @param s Aktif stüdyo durumu.
 */
void studio_atlases_clear(Studio *s);
/**
 * @brief Proje assets dizinindeki mathot-atlas-v1 dosyalarını yeniden yükler
 * ve kare dikdörtgenlerini GPU'ya keser.
 * @param s Aktif stüdyo durumu.
 */
void studio_atlases_reload(Studio *s);
/**
 * @brief Harici bir mathot-atlas-v1 dosyasını doğrular ve projeye atomik
 * olarak içe/yeniden içe aktarır.
 * @param s Aktif stüdyo durumu.
 * @param src_atlas_path İçe aktarılacak atlas dosya yolu.
 * @return Aktarım başarılıysa true, aksi halde mevcut dosyalar korunur.
 */
bool studio_atlas_import(Studio *s, const char *src_atlas_path);
/**
 * @brief Verilen göreli yola sahip yüklü atlası arar.
 * @param s Aktif stüdyo durumu.
 * @param atlas_path Proje içi göreli atlas yolu.
 * @return Atlas kaydı işaretçisi veya yoksa NULL.
 */
const StudioAtlas *studio_atlas_find(const Studio *s, const char *atlas_path);
/**
 * @brief Verilen atlas yolu ve kararlı kare kimliği için çözümlenmiş kareyi
 * arar.
 * @param s Aktif stüdyo durumu.
 * @param atlas_path Proje içi göreli atlas yolu.
 * @param frame_id Kararlı kare kimliği.
 * @return Kare kaydı işaretçisi; eksik veya bozuk atlasta NULL.
 */
const StudioAtlasFrame *studio_atlas_find_frame(const Studio *s,
                                                const char *atlas_path,
                                                const char *frame_id);
/**
 * @brief Animasyon sekmesinde kullanılacak etkin geçerli atlas dizinini
 * döndürür.
 * @param s Aktif stüdyo durumu.
 * @return s->atlases dizini veya geçerli atlas yoksa -1.
 */
int studio_active_atlas_index(const Studio *s);
/**
 * @brief Verilen atlas için seçili kare dizinini geçerli aralığa çeker.
 * @param s Aktif stüdyo durumu.
 * @param atlas_index Hedef atlas dizini.
 * @return Kare dizini veya geçersiz atlasta -1.
 */
int studio_active_atlas_frame_index(const Studio *s, int atlas_index);
/**
 * @brief Bir mathot-atlas-v1 JSON dosyasını ve kaynak PNG dikdörtgenlerini
 * GPU'ya yüklemeden doğrular.
 * @param atlas_file_path Diskteki atlas dosya yolu.
 * @param err_buf İsteğe bağlı hata mesajı tamponu (NULL olabilir).
 * @param err_cap Hata tamponu kapasitesi.
 * @return Dosya ve tüm kare dikdörtgenleri geçerliyse true.
 */
bool studio_atlas_validate_file(const char *atlas_file_path, char *err_buf,
                                size_t err_cap);
/**
 * @brief Proje içi PNG görselini ızgara ayarlarıyla atomik dilimleyip
 * mathot-atlas-v1 üretir; mevcut kare kimliklerini indeks sırasıyla korur.
 */
bool studio_atlas_slice_png(Studio *s, const char *rel_png, int cell_w,
                            int cell_h, int margin, int spacing, char *err_buf,
                            size_t err_cap);
bool studio_tiles_save(const TileSnap *t, const char *scene_path);
int studio_tiles_load(TileSnap *t, const char *scene_path);
enum {
  STUDIO_TILE_PALETTE_COUNT = 8,
  STUDIO_TILE_MODE_BRUSH = 0,
  STUDIO_TILE_MODE_FILL = 1,
  STUDIO_TILE_MODE_RECT = 2,
  STUDIO_TILE_MODE_PICK = 3
};
uint32_t studio_tile_palette_color(uint8_t id);
const char *studio_tile_palette_name(uint8_t id);
void studio_tiles_sync(Studio *s);
bool studio_fx_save(const SceneEffects *fx, const char *scene_path);
int studio_fx_load(SceneEffects *fx, const char *scene_path);
bool studio_rules_save(const StudioRule *rules, int count,
                       const char *scene_path);
int studio_rules_load(StudioRule *rules, int cap, const char *scene_path,
                      int *out_count);
bool studio_resolve_scene_path(const Studio *s, const char *payload, char *out,
                               size_t cap);
bool studio_check_tiles(Studio *s, int step, bool reload);
bool studio_check_fx(Studio *s, int step, bool reload);
/* Editör testleri SDL olaylarını bir sonraki kareye gönderir. */
bool studio_test_key(SDL_Keycode code);
/** @brief Kabul testindeki güncel editör karesini PNG olarak yazar. */
bool studio_test_capture_png(Studio *s, const char *path);
bool studio_test_drag(MtVec2 start, MtVec2 end, Uint8 key);
bool studio_test_click_at(MtVec2 point);
bool studio_test_hit(const Studio *s, Action action, int index, MtVec2 *out);
bool studio_test_click(const Studio *s, Action action, int index);
bool studio_test_edit(const Studio *s, Action action, int index,
                      const char *text);
bool studio_test_world_point(const Studio *s, MtVec2 world, MtVec2 *out);
/**
 * @brief Kural sekmesi ekleme/düzenleme/sıralama/geri alma/tanı akışını,
 *        tüm kural satırı etiketlerinin kırpılmamasını (`ui_clipped_count ==
 * 0`) ve tıklama alanı çakışmasızlığını doğrular (#138, #154).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param wav_path İçe aktarılacak test WAV dosyası yolu.
 * @param compact Kompakt (`960x660`) pencere kipi bayrağı.
 * @param shot_png İsteğe bağlı Rules sekmesi ekran görüntüsü yolu (veya NULL).
 * @return Adım başarılıysa `true`.
 */
bool studio_check_rules(Studio *s, int step, const char *wav_path, bool compact,
                        const char *shot_png);
bool studio_check_persist(Studio *s, int step, char **args, bool reload);
enum { NOCODE_FRAMES = 60, NOCODE_PACED_FRAMES = 40 };
typedef struct {
  bool play_only, slow, paced;
  int first_frame, frame_count;
  float max_x;
} NocodeTest;

bool studio_check_nocode(Studio *s, int step, char **args, NocodeTest *test);
void studio_trace_frame(const Studio *s);
uint64_t studio_test_frame_duration(int frame);
bool studio_autosave_write(const Studio *s);
bool studio_autosave_exists(const char *scene_path);
bool studio_autosave_apply(Studio *s);
void studio_autosave_discard(Studio *s);
bool studio_check_recovery(Studio *s, int step, char **args, int mode);
bool studio_check_perf(Studio *s, int step, const char *proj_dir, int count);
void studio_apply_layout(Studio *s);
/**
 * @brief Content Drawer sol kategori ve klasör sütununun güvenli genişliğini
 *        döndürür.
 * @param bottom_w Alt panelin toplam genişliği (piksel).
 * @return Sabit etiketleri kırpmadan sığdıran sol sütun genişliği (piksel).
 */
float studio_drawer_nav_width(float bottom_w);
/**
 * @brief Aktif ayırıcı sürüklemesi için geçerli en küçük ve en büyük panel
 *        ölçü sınırlarını hesaplar.
 * @param s Aktif stüdyo durumu.
 * @param split Ayırıcı kimliği (1=Outliner, 2=Inspector, 3=Alt panel).
 * @param out_min Hesaplanan en küçük boyut çıktısı (NULL olabilir).
 * @param out_max Hesaplanan en büyük boyut çıktısı (NULL olabilir).
 */
void studio_layout_drag_bounds(const Studio *s, int split, float *out_min,
                               float *out_max);
/**
 * @brief Verilen ayırıcının görünür sınır çizgisini hesaplar.
 * @param s Aktif stüdyo durumu.
 * @param split Ayırıcı kimliği (1=Outliner, 2=Inspector, 3=Alt panel).
 * @param out Çıktı dikdörtgeni.
 * @return Ayırıcı görünürse true, gizli veya geçersizse false.
 */
bool studio_splitter_rect(const Studio *s, int split, MtRect *out);
int studio_splitter_hit(const Studio *s, MtVec2 pt);
void studio_layout_reset(Studio *s);
bool studio_layout_save(const Studio *s, const char *path);
int studio_layout_load(Studio *s, const char *path);
bool studio_check_layout(Studio *s, int step, const char *cfg_path, int mode);
/**
 * @brief #160 kapsamındaki gerçek SDL panel ayırıcısı, min/max, odak/geçmiş
 *        korunumu, Console, corrupt/NaN, küçültme/geri yükleme ve Content
 *        Drawer dahili/kullanıcı varlık filtresi regresyonlarını çalıştırır.
 * @param s Aktif stüdyo durumu.
 * @param step Çalıştırılacak kare adımı.
 * @param compact 960x660 kompakt kip ise true.
 * @param args Argüman dizisi: [cfg, proj_dir, png, wav, shot_png].
 * @return Adım başarıyla tamamlandıysa true.
 */
bool studio_check_panels_160(Studio *s, int step, bool compact, char **args);
/**
 * @brief #161 kapsamındaki Marquee/Shift+Click, grup Move gizmo,
 *        parent-child, kilitli/gizli, atomik undo/redo, 6 görünür ALIGN_NODES
 *        düğmesi, Inspector ZORDER_NODE, Outliner ZORDER_OUTLINER, min ayırıcı
 *        ve mathot-player Z-Order eşlik testlerini çalıştırır.
 * @param s Aktif stüdyo durumu.
 * @param step Çalıştırılacak kare adımı.
 * @param compact 960x660 kompakt kip ise true.
 * @param mode 0=tam test, 1=yeni süreç reopen, 2=oyuncu eşlik sahnesi kaydet.
 * @param args Argüman dizisi.
 * @return Adım başarıyla tamamlandıysa true.
 */
bool studio_check_zorder_align(Studio *s, int step, bool compact, int mode,
                               char **args);
int studio_keyboard_frames(void);
bool studio_check_keyboard(Studio *s, int frame, const char *project,
                           bool reopen);
bool studio_check_a11y(Studio *s, int step, const char *proj_dir, int scale);
bool studio_check_shelf(Studio *s, int step, int scale, char **args);
bool studio_is_selected(const Studio *s, uint64_t id);
bool studio_is_locked(const Studio *s, uint64_t id);
bool studio_reserve_ids(uint64_t **ids, size_t *capacity, size_t needed);
void studio_set_locked(Studio *s, uint64_t id, bool locked);
/**
 * @brief Outliner ağacında bir üst nesnenin daraltılmış olup olmadığını
 * döndürür.
 * @param s Aktif stüdyo durumu.
 * @param id Sorgulanan üst nesne kimliği.
 * @return Nesnenin alt dalları daraltılmışsa true, aksi halde false.
 */
bool studio_tree_is_collapsed(const Studio *s, uint64_t id);
/**
 * @brief Outliner ağacında bir üst nesnenin daraltma durumunu değiştirir.
 * @param s Aktif stüdyo durumu.
 * @param id Durumu değiştirilecek üst nesne kimliği.
 */
void studio_tree_toggle_collapse(Studio *s, uint64_t id);
void studio_sel_clear(Studio *s);
void studio_sel_toggle(Studio *s, uint64_t id);
int studio_sel_box(Studio *s, MtRect screen_box, bool additive);
/**
 * @brief Çoklu seçimdeki görünür ve kilitsiz (hizalanabilir/taşınabilir)
 *        nesne sayısını döndürür.
 * @param s Aktif stüdyo durumu.
 * @return Etkin çoklu seçimdeki taşınabilir nesne sayısı.
 */
int studio_selected_movable_count(const Studio *s);
bool studio_align_selected(Studio *s, int mode);
bool studio_move_selected(Studio *s, MtVec2 delta);
/**
 * @brief Seçili nesne veya çoklu seçim için verilen Z-Order işleminin gerçek
 *        sıra değişikliği üretip üretmeyeceğini denetler.
 * @param s Aktif stüdyo durumu.
 * @param op Z-Order işlem türü.
 * @return Sıra değiştirilebilirse true, oynatma/kilit/sınırda no-op ise false.
 */
bool studio_can_reorder_selected(const Studio *s, StudioZOrderOp op);
/**
 * @brief Seçili nesne veya çoklu seçimin gerçek sahne çizim dizisindeki
 *        sırasını atomik geçmiş kaydıyla değiştirir ve kimlik tabanlı seçimi
 *        korur.
 * @param s Aktif stüdyo durumu.
 * @param op Z-Order işlem türü.
 * @return Gerçek sıra değişikliği uygulanıp geçmişe yazıldıysa true.
 */
bool studio_reorder_selected(Studio *s, StudioZOrderOp op);
bool studio_check_multi(Studio *s, int step, const char *proj_dir, bool reload);
bool studio_prefab_save(const StudioPrefab *pf, const char *path);
bool studio_prefab_load(StudioPrefab *pf, const char *path);
bool studio_prefab_refs_save(const StudioPrefabRef *refs, int count,
                             const char *scene_path);
int studio_prefab_refs_load(Studio *s, const char *scene_path);
StudioPrefabRef *studio_prefab_ref_find(Studio *s, uint64_t node_id);
const StudioPrefabRef *studio_prefab_ref_find_const(const Studio *s,
                                                    uint64_t node_id);
typedef void (*StudioPrefabDiagFn)(Studio *s, uint64_t node_id,
                                   const char *message);
int studio_prefab_sync_scene_diag(Studio *s, MtEditorScene *scene,
                                  const StudioPrefabRef *refs, int ref_count,
                                  StudioPrefabDiagFn on_diag);
int studio_prefab_sync_scene(Studio *s, MtEditorScene *scene);
bool studio_prefab_sync_from_file(Studio *s, MtEditorScene *scene,
                                  const char *scene_path);
int studio_prefab_sync(Studio *s);
bool studio_prefab_instantiate(Studio *s, const char *rel_path,
                               MtVec2 world_pos, uint64_t *out_node_id);
bool studio_check_prefab(Studio *s, int step, const char *proj_dir,
                         bool verify);
bool studio_layers_save(const Studio *s, const char *scene_path);
int studio_layers_load(Studio *s, const char *scene_path);
bool studio_node_layer_locked(const Studio *s, uint64_t node_id);
/** @brief Nesne kimliği için katman/etiket meta kaydını O(1)/O(log N) bulur. */
const StudioNodeMeta *studio_node_meta_find_const(const Studio *s,
                                                  uint64_t node_id);
/** @brief Nesnenin bağlı katmanının görünür olup olmadığını döndürür. */
bool studio_node_layer_visible(const Studio *s, uint64_t node_id);
/** @brief Nesnenin ad/tag:/layer:/locked: sorgusu ve katman süzgecine uyup
 * uymadığını sınar. */
bool studio_node_matches_query(const Studio *s, const MtEditorNode *n,
                               const char *query, int layer_filter);
/** @brief Nesnenin katman ve etiket meta kaydını sıralı biçimde ekler veya
 * günceller. */
bool studio_node_meta_set(Studio *s, uint64_t node_id, int layer_index,
                          const char *tag);
void studio_layer_solo(Studio *s, int layer_index);
int studio_search_nodes(const Studio *s, const char *name_q, const char *tag_q,
                        uint64_t *out_ids, int cap);
uint64_t studio_pick_overlap_next(Studio *s, MtVec2 world_pos);
bool studio_check_layers(Studio *s, int step, const char *proj_dir,
                         bool reload);
bool studio_check_camera(Studio *s, int step);
bool studio_check_rule_debug(Studio *s, int step);
bool studio_check_audio_groups(Studio *s, int step, const char *wav_path);
bool studio_check_i18n_ui(Studio *s, int step);
bool studio_check_map_perf(Studio *s, int step);
bool studio_sim_step(MtEditorApp *a, uint64_t step_ns, int dx, int dy);
bool studio_project_step(Studio *s, uint64_t step_ns, int dx, int dy);
/** Geçen süreyi (ns) sabit adımlarla işler. Kalan süre sonraki kareye taşınır.
 */
bool studio_project_advance(Studio *s, uint64_t elapsed_ns, int dx, int dy);
void studio_step_rules(Studio *s, uint64_t step_ns, int dx, int dy);
/** @brief Çalışma anı kural değişkenini okur (yoksa 0). */
int64_t studio_var_get(const Studio *s, const char *name);
/** @brief Çalışma anı kural değişkenini atar veya oluşturur. */
bool studio_var_set(Studio *s, const char *name, int64_t value);
/** @brief Çalışma anı kural değişkenine delta ekler ve yeni değeri döndürür. */
int64_t studio_var_add(Studio *s, const char *name, int64_t delta);
bool studio_collides_solid(const MtEditorApp *a, MtVec2 center, MtVec2 scale);
bool studio_draw_scene_only(Studio *s, MtEditorScene *scene, MtRect area);
bool studio_export_game(Studio *s, const char *out_dir);
bool studio_pack_project_pak(const char *proj_dir, const char *pak_path);
bool studio_check_export_game(Studio *s, int step, char **args);
bool studio_check_tree_search(Studio *s, int step);
bool studio_check_multi_scene(Studio *s, int step, char **args, bool reload);
bool studio_check_asset_search(Studio *s, int step, char **args);
bool studio_check_duplicate(Studio *s, int step, char **args, bool reload);
bool studio_check_reorder(Studio *s, int step, char **args, bool reload);
bool studio_check_quick_keys(Studio *s, int step, char **args, bool reload);
bool studio_check_rebind(Studio *s, int step, char **args, bool reload);
bool studio_check_multi_ops(Studio *s, int step, char **args, bool reload);
bool studio_check_marquee_align(Studio *s, int step, char **args, bool reload);
bool studio_check_lock_node(Studio *s, int step, char **args, bool reload);
bool studio_check_perf_hud(Studio *s, int step);
bool studio_check_rule_trace_ui(Studio *s, int step);
bool studio_check_prefab_ui(Studio *s, int step, char **args, bool reload);
bool studio_check_overlap_pick(Studio *s, int step);
bool studio_check_grid_step(Studio *s, int step);
/**
 * @brief Kabuk menü, panel, günlük ve oynatma akışını sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_shell(Studio *s, int step, bool compact);
/**
 * @brief Merkezi Obsidian Dark tema tokenlarını, 5 üst menüyü, 2 alt sekmeyi,
 * 6 Content Drawer kategorisini, klasör ağacını, Console/Diagnostics görünümünü
 * ve taşmasız metin çizimini sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_theme(Studio *s, int step, bool compact);
/**
 * @brief Content Drawer kategori/klasör ağacı, arama, çok satırlı kart
 * sürükle-bırak, Animations/Atlas ve Console sekmesi ile ekran görüntüsü
 * üretimini sınar (#150 Adım 3).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Komut satırı argümanları (proje, png, wav ve opsiyonel PNG
 *             ekran görüntüsü yolları).
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_drawer(Studio *s, int step, bool compact, char **args);
/**
 * @brief Editör seçim, çoğaltma, silme, koruma, Snap/ızgara, çoklu göreli
 * taşıma, üst/çocuk, geri alma/yineleme ve yeniden açma akışını sınar (#151).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Test argümanları (proje dizini ve isteğe bağlı PNG yolu).
 * @param reload Yeniden açma doğrulama modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_ergonomy(Studio *s, int step, bool compact, char **args,
                           bool reload);
/**
 * @brief 2D dönüşüm gizmosu (W/E/R, Snap, eksen/köşe, undo/redo, iptal/no-op,
 * kilit/katman/araç/Shift/Alt öncelikleri, parent/prefab) ve Camera Bounds
 * kabul testini yürütür (#159).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Test argümanları (proje dizini ve isteğe bağlı PNG yolu).
 * @param reload Yeniden açma doğrulama modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_gizmo(Studio *s, int step, bool compact, char **args,
                        bool reload);
/**
 * @brief Tek boş projeden yeni sahne, PNG ve Atlas animasyonu, WAV/kural,
 * yeniden açma, File/Tools Package Game dışa aktarma, sabit adım eşliği ve
 * eksik kaynak/başarısız kayıt korumalarını uçtan uca sınar (#152).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param mode Test kipi (0=kurulum, 1=yeniden aç+paketle, 2=editör eşlik,
 *             3=eksik kaynak tanısı, 4=başarısız kayıt koruması).
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Kip argüman dizisi.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_delivery(Studio *s, int step, int mode, bool compact,
                           char **args);
/**
 * @brief #155 çok nesneli ve çok animasyonlu 2D performans test fixture
 *        projesini diske oluşturur (yalnız test-only kurulum).
 * @param s Aktif stüdyo durumu.
 * @param proj_dir Oluşturulacak geçici proje dizini.
 * @return Kurulum ve atomik kayıt başarılıysa true, aksi halde false.
 */
bool studio_build_frame_perf_fixture(Studio *s, const char *proj_dir);
/**
 * @brief Editör veya bağımsız oyuncuda ısınma sonrası 120 sabit kare boyunca
 *        aşama sürelerini, draw çağrısı sayısını ve tahsis dağılımını ölçer
 *        (#155).
 * @param s Yüklü proje içeren stüdyo durumu.
 * @param draw_editor Editör çizim işlevi, oyuncuda NULL.
 * @param play_mode Oynatma kipinde simülasyon/animasyon ilerletilecekse true.
 * @param shot_png İsteğe bağlı son kare PNG ekran görüntüsü yolu (NULL
 * olabilir).
 * @return Ölçüm ve kaynak kararlılığı başarılıysa true, aksi halde false.
 */
bool studio_run_frame_perf(Studio *s, bool (*draw_editor)(Studio *),
                           bool play_mode, const char *shot_png);
/**
 * @brief Stüdyo örneğinin sahip olduğu etkin GPU doku sayısını hesaplar.
 * @param s Aktif stüdyo durumu.
 * @return Canlı GPU doku sayısı.
 */
uint64_t studio_count_live_textures(const Studio *s);
/**
 * @brief studio_unload sonrası beklenen doku bırakma ömrünü doğrular ve yazar.
 * @param r Etkin çizici.
 * @param expected_released En az bırakılması gereken doku sayısı.
 * @return Tüm beklenen dokular serbest bırakıldıysa true, aksi halde false.
 */
bool studio_log_frame_perf_lifetime(MtRenderer *r, uint64_t expected_released);
/** @brief Çarpışma/prefab uçtan uca testinin toplam kare sayısını döndürür. */
int studio_collider_prefab_frames(int mode);
/** @brief Poligon collider, katman/maske eşliği ve prefab yeniden aktarım
 * testini yürütür. */
bool studio_check_collider_prefab(Studio *s, int frame, const char *project,
                                  int mode, const char *state_out);
/** @brief 2D çizim, tam piksel kamera titreşimi ve çizim bütçesi testini
 * yürütür. */
bool studio_check_render2d(Studio *s, const char *project_dir);
/** @brief Harita katman eşliği, engel silince A* yenileme, kamera sınır
 * geçişi ve büyük harita bellek/yükleme testini yürütür. */
bool studio_check_map_world(Studio *s, bool reopen, char **args);
/** @brief Büyük harita (32..512) bellek, kırpma ve disk yükleme süresini
 * ölçer. */
bool studio_measure_large_map(const char *tmp_dir);
/** @brief Animasyon tek-tetikleme olayları, eğri yeniden açma ve aynı kare
 * kamera/parçacık senkronizasyon testini yürütür. */
bool studio_check_anim_adv(Studio *s, bool reopen, char **args);
/** @brief Aygıtsız ses karışımı, solo susturma, hareketli stereo konum ve
 * sahne kapanınca ses bırakma testini yürütür. */
bool studio_check_audio_adv(Studio *s, bool reopen, char **args);
/** @brief Tuş yeniden atama kalıcılığı, fare-klavye odak geçişi, dar ekran
 * UTF-8 sarma ve renksiz menü erişilebilirliği testini yürütür. */
bool studio_check_input_ui_adv(Studio *s, bool reopen, char **args);
bool studio_check_gamepad(Studio *s, const char *prefix, const uint32_t ids[3]);
/** @brief Klavyeyle Diagnostics odaklama, seçme, atlama ve düzenlemeye dönüş
 * testinin toplam kare sayısını döndürür. */
int studio_diag_kb_frames(void);
/** @brief Hata konumundan düzenlemeye klavyeyle dönüş kabul testini yürütür
 * (12.08). */
bool studio_check_diag_kb(Studio *s, int frame, const char *project,
                          bool reopen, const char *shots);
#endif

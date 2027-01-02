#ifndef MATHOT_STUDIO_TYPES_H
#define MATHOT_STUDIO_TYPES_H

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
  STUDIO_TOOLBAR_HEIGHT = 44,
  STUDIO_STATUSBAR_HEIGHT = 24,
  STUDIO_VIEWPORT_MIN_W = 320,
  STUDIO_VIEWPORT_MIN_H = 180,
  STUDIO_BOTTOM_MIN_W = 608,
  STUDIO_HOT_FIELD_BASE = 100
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
  /** @brief Kenar genişletmeli GPU atlas genişliği (piksel). */
  int gpu_sheet_w;
  /** @brief Kenar genişletmeli GPU atlas yüksekliği (piksel). */
  int gpu_sheet_h;
  /** @brief Kare başına uygulanan kenar genişletme (piksel). */
  int pad_px;
  /** @brief Çözümlenmiş görsel içe aktarma üstverisi. */
  MtAssetImportMeta import_meta;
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
  /** @brief Çözümlenmiş görsel içe aktarma üstverisi. */
  MtAssetImportMeta import_meta;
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
  SR_TRIG_TIMER = 2,
  SR_TRIG_VAR_CHANGED = 3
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
  SR_ACT_FSM_TRIGGER = 7,
  /** @brief Kural yükünde belirtilen Script 2.0 fonksiyonunu çağırır. */
  SR_ACT_CALL_SCRIPT = 8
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
  /** @brief Unified v3 condition evaluated before applying the effect. */
  MtRuleCondition condition;
  char payload[MT_SCENE_ASSET_PATH_MAX];
} StudioRule;
typedef struct {
  uint64_t node_id;
  char message[128];
  uint32_t script_line;
  uint32_t script_col;
  char script_file[MT_SCENE_ASSET_PATH_MAX];
} DiagEntry;
typedef struct {
  char path[MT_SCENE_ASSET_PATH_MAX], name[MT_SCENE_ASSET_PATH_MAX];
  MtTexture texture;
  float aspect;
  bool audio, broken, stale_preview;
  MtAssetImportMeta import_meta;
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
  PROJECT_CLOSE,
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
  /** @brief Temas kuralı olarak Script 2.0 çağrısı ekler. */
  RULE_ADD_SCRIPT,
  /** @brief Görsel kuralları Mathot Script 2.0 kaynağına dönüştürür. */
  RULE_TO_SCRIPT,
  RULE_BREAKPOINT,
  RULE_CLEAR,
  /** @brief Single unified Add Rule flow shared with Inspector. */
  RULE_ADD_UNIFIED,
  /** @brief Select a rule row and open inline Event/Condition/Action editor. */
  RULE_SELECT,
  /** @brief Close the inline rule editor strip. */
  RULE_EDITOR_CLOSE,
  /** @brief Cycle the selected rule event trigger. */
  RULE_EDIT_TRIGGER,
  /** @brief Toggle the selected rule condition mode (Always / Var). */
  RULE_EDIT_COND_MODE,
  /** @brief Cycle the condition variable from MtVarStore. */
  RULE_EDIT_COND_VAR,
  /** @brief Cycle the condition comparison operator. */
  RULE_EDIT_COND_OP,
  /** @brief Step or toggle the condition operand value. */
  RULE_EDIT_COND_VAL,
  /** @brief Cycle the selected rule action/effect. */
  RULE_EDIT_EFFECT,
  /** @brief Cycle the selected rule effect payload/parameter. */
  RULE_EDIT_PAYLOAD,
  /** @brief One-click repair for an invalid/missing rule target. */
  RULE_FIX_TARGET,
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
  INSPECTOR_OPEN_RULES,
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
  HOT_FIELD,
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
  NODE_TAG_CYCLE,
  /** @brief Project Hub penceresini aç. */
  HUB_OPEN,
  /** @brief Project Hub penceresini kapatıp çalışma alanına dön. */
  HUB_CLOSE,
  /** @brief Örnek sahneyi açık kullanıcı seçimiyle yükle. */
  HUB_LOAD_SAMPLE,
  /** @brief Project Hub sekme seçimi (Templates / Recent / Showcases). */
  HUB_TAB,
  /** @brief Project Hub şablon kategori süzgeci. */
  HUB_CAT_FILTER,
  /** @brief Project Hub içinde şablon seçimi. */
  HUB_SELECT_TEMPLATE,
  /** @brief Seçili şablondan yeni proje oluştur ve aç. */
  HUB_CREATE_TEMPLATE,
  /** @brief Son açılan projeyi aç. */
  HUB_OPEN_RECENT,
  /** @brief Son açılan projeyi listeden kaldır. */
  HUB_REMOVE_RECENT,
  /** @brief Vitrin (showcase) projesini kopyalayıp aç. */
  HUB_COPY_SHOWCASE,
  /** @brief Project Hub şablon listesi sayfasını değiştir. */
  HUB_PAGE,
  /** @brief Script 2.0 düzenleyici sekmesini aç. */
  SCRIPT_OPEN,
  /** @brief Script 2.0 düzenleyici sekmesini kapat. */
  SCRIPT_CLOSE,
  /** @brief Betiği diske atomik kaydet. */
  SCRIPT_SAVE,
  /** @brief Betiği derleyip çalıştır. */
  SCRIPT_RUN,
  /** @brief Betik hata ayıklayıcıyı başlat / sürdür. */
  SCRIPT_DEBUG,
  /** @brief Hata ayıklayıcıyı durdur. */
  SCRIPT_DEBUG_STOP,
  /** @brief Adım üstünden geç (F10). */
  SCRIPT_STEP_OVER,
  /** @brief Adım içine gir (F11). */
  SCRIPT_STEP_INTO,
  /** @brief İşlevden çık (Shift+F11). */
  SCRIPT_STEP_OUT,
  /** @brief Satır kesme noktasını aç/kapat. */
  SCRIPT_BP_TOGGLE,
  /** @brief Geri al (Ctrl+Z). */
  SCRIPT_UNDO,
  /** @brief Yinele (Ctrl+Y). */
  SCRIPT_REDO,
  /** @brief Bul / Değiştir çubuğunu aç/kapat. */
  SCRIPT_FIND_TOGGLE,
  /** @brief Sonraki eşleşmeyi bul. */
  SCRIPT_FIND_NEXT,
  /** @brief Etkin eşleşmeyi değiştir. */
  SCRIPT_REPLACE_ONE,
  /** @brief Tüm eşleşmeleri tek adımda değiştir. */
  SCRIPT_REPLACE_ALL,
  /** @brief Satır tıklamasıyla imleci taşı. */
  SCRIPT_LINE_CLICK,
  /** @brief Hata ayıklayıcı yığın çerçevesi seç. */
  SCRIPT_STACK_SELECT,
  /** @brief Evrensel Ctrl+K Komut Paletini aç. */
  PALETTE_OPEN,
  /** @brief Komut Paletini kapat. */
  PALETTE_CLOSE,
  /** @brief Komut Paletinden bir satırı çalıştır. */
  PALETTE_SELECT,
  /** @brief Cycle new variable draft type (Bool/Int/Float/String). */
  VAR_DRAFT_TYPE,
  /** @brief Cycle new variable draft scope (Project/Scene/Node). */
  VAR_DRAFT_SCOPE,
  /** @brief Toggle new variable draft persistence flag. */
  VAR_DRAFT_PERSIST,
  /** @brief Create a new variable in MtVarStore. */
  VAR_ADD,
  /** @brief Select a variable row in the Variables panel. */
  VAR_SELECT,
  /** @brief Scroll the variable list. */
  VAR_SCROLL,
  /** @brief Decrement or toggle selected variable value. */
  VAR_VAL_DEC,
  /** @brief Increment or toggle selected variable value. */
  VAR_VAL_INC,
  /** @brief Toggle selected variable persistence flag. */
  VAR_TOGGLE_PERSIST,
  /** @brief Migrate selected variable scope (Project/Scene/Node). */
  VAR_CHANGE_SCOPE,
  /** @brief Rename selected variable while preserving its stable ID. */
  VAR_RENAME,
  /** @brief Delete selected variable from MtVarStore. */
  VAR_DELETE,
  /** @brief Cycle HUD binding kind (Text / Bar / Visible). */
  HUD_BIND_KIND,
  /** @brief Bind or cycle target MtVarStore variable for selected widget. */
  HUD_BIND_VAR,
  /** @brief Cycle `{value}` format template for Text binding. */
  HUD_BIND_FORMAT,
  /** @brief Cycle numeric range for Bar binding. */
  HUD_BIND_RANGE,
  /** @brief Cycle visibility evaluation mode for Visible binding. */
  HUD_BIND_VIS_MODE,
  /** @brief Remove active HUD binding from selected widget. */
  HUD_BIND_REMOVE,
  /** @brief One-click repair for broken/type-mismatched HUD bindings. */
  HUD_BIND_REPAIR
} Action;

/** @brief Top-level independent bottom drawer tabs (D17.6). */
typedef enum {
  STUDIO_BOTTOM_TAB_ASSETS = 0,    /**< Project assets & folder tree. */
  STUDIO_BOTTOM_TAB_CONSOLE = 1,   /**< Output log & preview diagnostics. */
  STUDIO_BOTTOM_TAB_RULES = 2,     /**< Visual rules editor. */
  STUDIO_BOTTOM_TAB_ANIMATION = 3, /**< Sprite frames & keyframe timeline. */
  STUDIO_BOTTOM_TAB_SYSTEMS = 4,   /**< Effects, lighting, particles, systems.
                                    */
  STUDIO_BOTTOM_TAB_COUNT = 5
} StudioBottomTab;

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
  PENDING_DELETE_SCENE = 9,
  PENDING_CLOSE_PROJECT = 10
} PendingAction;
typedef struct {
  StudioRule items[STUDIO_RULES_MAX];
  int count;
} RuleSnap;

typedef struct {
  MtRect area;      /**< Canonical hit-test rectangle in surface pixels. */
  MtRect draw_area; /**< Canonical drawn rectangle matching area. */
  Action action;
  int index;
  bool disabled; /**< Non-interactive control kept for hover tooltips. */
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
  MtVarStore var_store;
  uint64_t score_var_id;
  MtCamera2 edit_camera;
} StudioSysSnap;

typedef struct StudioMap StudioMap;
typedef struct StudioEditData StudioEditData;
#ifdef MATHOT_STUDIO_EDITOR
struct StudioEditData {
  StudioMap *previous_map, *play_backup_map;
  uint64_t next_map_poll;
  bool map_paused, map_history, map_failed;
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
  /* A one-based slot plus identity guards against stale hits after redraw. */
  int focus_slot;
  Action focus_action;
  int focus_index;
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
  MtVarStore play_backup_var_store;
  uint64_t play_backup_score_var_id;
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
  MtHubRecentList hub_recent;
  char hub_recent_path[1024];
  char hub_target_dir[1024];
  char hub_showcase_root[1024];
  int hub_tab;
  int hub_cat_filter;
  int hub_selected_template;
  int hub_scroll;
  bool hub_drawn;
  bool hub_warning_badge_drawn;
  bool hub_status_error;
  bool workspace_drawn;
  MtScriptDoc script_doc;
  MtScriptSession script_sess;
  bool script_inited;
  bool script_drawn;
  int script_scroll_line;
  bool script_find_open;
  int script_focus_input; /* 0=code, 1=find, 2=replace */
  char script_find_buf[MT_SCRIPT_QUERY_MAX];
  char script_replace_buf[MT_SCRIPT_QUERY_MAX];
  int script_last_match_count;
  uint8_t script_selected_frame;
  char script_output[160];
  MtPaletteItem palette_items[MT_PALETTE_MAX_ITEMS];
  size_t palette_item_count;
  MtPaletteMatch palette_matches[MT_PALETTE_MAX_ITEMS];
  size_t palette_match_count;
  char palette_query[96];
  int palette_selected;
  int palette_scroll;
  bool palette_drawn;
  /** Resolved horizontal positions and widths of the 5 top shell menus. */
  float menu_x[5];
  float menu_w[5];
  /** Last hovered Outliner row tooltip text (empty when none). */
  char outliner_hover_tooltip[160];
  /** Screen rect of the hovered truncated Outliner row (width > 0 if active).
   */
  MtRect outliner_hover_rect;
  /** Last resolved Inspector scope mode (0=Project/Scene, 1=Single, 2=Multi).
   */
  int inspector_scope_mode;
  /** Valid selected object count observed by Inspector during last draw. */
  int inspector_selected_count;
  /** Rules bound to the active Inspector scope during last draw. */
  int inspector_bound_rule_count;
  /** Inline bound rule rows rendered in Inspector during last draw. */
  int inspector_rendered_rule_rows;
  /** True when Inspector rendered Project / Scene scope (no object selected).
   */
  bool inspector_project_scope_drawn;
  /** True when Inspector rendered object component cards. */
  bool inspector_object_cards_drawn;
  /** Remembered Assets type filter (0=All, 1=Sprites, 2=Audio) across tabs. */
  int asset_type_filter;
  /** Last drawn Assets tab regions for layout/separation verification. */
  MtRect assets_folder_rect;
  MtRect assets_type_filter_rect;
  MtRect assets_search_rect;
  MtRect assets_file_area_rect;
  bool assets_layout_drawn;
  /** Selected rule index for inline Event/Condition/Action authoring (-1=none).
   */
  int selected_rule;
  /** True when the inline unified Rule Editor bar is open in the Rules tab. */
  bool rule_editor_open;
  /** True if the inline Rule Editor bar drew during the last frame. */
  bool rule_editor_drawn;
  /** Number of invalid/broken rules flagged during the last Rules draw. */
  int rule_invalid_count;
  /** Draft variable creation type (`MtVarType`), scope (`MtVarScope`), save. */
  int var_draft_type;
  int var_draft_scope;
  bool var_draft_persist;
  /** Selected variable index and list scroll offset in Variables panel. */
  int selected_var_idx;
  int var_scroll;
  /** Active HUD binding kind (`MtHudBindKind`) in HUD Bindings panel. */
  int hud_bind_kind;
  /** Draw telemetry for Variables and HUD Bindings panels. */
  bool vars_panel_drawn;
  bool hud_panel_drawn;
  int hud_broken_diag_count;
  char hud_live_preview_text[128];
  /** Last resolved Transform card draw-order badge text (D17.11). */
  char inspector_zorder_badge[48];
  /** Last resolved hover tooltip shown in the status bar (D17.11). */
  char last_hover_tooltip[160];
};
#endif

#endif

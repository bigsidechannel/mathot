#ifndef MATHOT_WORLD2D_H
#define MATHOT_WORLD2D_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/physics2.h>
#include <mathot/tilemap.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file world2d.h
 * @brief Veri katmanları, çok katmanlı paralaks ve kamera bölgesi
 * tetikleyicileri.
 */

/** @brief Veri katmanı ve dünya yardımcılarının üst sınırları. */
enum {
  /** Bir veri katmanının eksen başına azami hücre sayısı. */
  MT_DATA_LAYER_MAX_SIDE = 65536,
  /** Isı damgasının azami yarıçapı (hücre). */
  MT_DATA_LAYER_MAX_HEAT_RADIUS = 4096,
  /** Paralaks sıralamasında desteklenen azami katman sayısı. */
  MT_WORLD_MAX_PARALLAX = 16,
  /** Kamera bölgesi sorgusunda desteklenen azami bölge sayısı. */
  MT_WORLD_MAX_CAM_ZONES = 64
};

/** @brief Veri katmanının sakladığı değer türü. */
typedef enum {
  MT_DATA_LAYER_INTGRID = 0, /**< Genel amaçlı tamsayı ızgarası. */
  MT_DATA_LAYER_HEATMAP = 1, /**< Isı/tehlike haritası. */
  MT_DATA_LAYER_BIOME = 2,   /**< Biyom kimliği. */
  MT_DATA_LAYER_SURFACE = 3, /**< Yüzey malzemesi. */
  MT_DATA_LAYER_FLOW = 4     /**< Akış yönü kodu. */
} MtDataLayerKind;

/** @brief Hücre yüzey malzemesi. Değerler 8 bit hücreye sığar. */
typedef enum : uint8_t {
  MT_SURFACE_NONE = 0U,  /**< Tanımsız yüzey. */
  MT_SURFACE_STONE = 1U, /**< Taş. */
  MT_SURFACE_GRASS = 2U, /**< Çimen. */
  MT_SURFACE_METAL = 3U, /**< Metal. */
  MT_SURFACE_WATER = 4U, /**< Su. */
  MT_SURFACE_WOOD = 5U,  /**< Ahşap. */
  MT_SURFACE_SAND = 6U,  /**< Kum. */
  MT_SURFACE_ICE = 7U,   /**< Buz. */
  MT_SURFACE_MUD = 8U    /**< Çamur. */
} MtSurfaceMaterial;

/** @brief Sekiz yönlü akış kodu. Değerler 4 bit hücreye sığar. */
typedef enum : uint8_t {
  MT_FLOW_NONE = 0U, /**< Akış yok. */
  MT_FLOW_N = 1U,    /**< Kuzey (+Y). */
  MT_FLOW_NE = 2U,   /**< Kuzeydoğu. */
  MT_FLOW_E = 3U,    /**< Doğu (+X). */
  MT_FLOW_SE = 4U,   /**< Güneydoğu. */
  MT_FLOW_S = 5U,    /**< Güney (-Y). */
  MT_FLOW_SW = 6U,   /**< Güneybatı. */
  MT_FLOW_W = 7U,    /**< Batı (-X). */
  MT_FLOW_NW = 8U    /**< Kuzeybatı. */
} MtFlowDir;

/** @brief Veri katmanının boyut, yerleşim ve hücre genişliği tanımı. */
typedef struct {
  MtDataLayerKind kind;  /**< Değer türü. */
  uint32_t columns;      /**< 1..MT_DATA_LAYER_MAX_SIDE sütun sayısı. */
  uint32_t rows;         /**< 1..MT_DATA_LAYER_MAX_SIDE satır sayısı. */
  MtVec2 origin;         /**< (0, 0) hücresinin alt-sol dünya konumu. */
  MtVec2 tile_size;      /**< Sonlu ve pozitif hücre genişlik/yüksekliği. */
  uint8_t bits_per_cell; /**< Hücre genişliği: 1, 2, 4, 8 veya 16 bit. */
} MtDataLayerSpec;

/** @brief Çağıranın sağladığı belleği kullanan veri katmanı görünümü. */
typedef struct {
  MtDataLayerSpec spec; /**< Doğrulanmış katman tanımı. */
  uint8_t *bytes;       /**< Çağıranın sahip olduğu bit paketli bellek. */
  size_t byte_capacity; /**< bytes uzunluğu (bayt). */
} MtDataLayer2;

/** @brief Tek hücreye yazılacak değer. */
typedef struct {
  MtTileCoord cell; /**< Hedef hücre koordinatı. */
  uint16_t value;   /**< Hücre genişliğine sığan değer. */
} MtDataCellWrite;

/** @brief Radyal azalan ısı damgası tanımı. */
typedef struct {
  MtTileCoord center; /**< Damga merkezi (harita dışı olabilir). */
  uint32_t radius;    /**< 0..MT_DATA_LAYER_MAX_HEAT_RADIUS yarıçap. */
  uint16_t peak;      /**< Merkezdeki tepe değeri. */
} MtHeatStamp;

/**
 * @brief Bir katman tanımının bayt cinsinden gerektirdiği bellek miktarını
 * verir.
 * @param spec Doğrulanacak katman tanımı.
 * @return Gereken bayt sayısı; geçersiz tanımda veya taşmada 0.
 */
size_t mt_data_layer_required_bytes(MtDataLayerSpec spec);

/**
 * @brief Katman görünümünün tanım, bellek ve kapasite tutarlılığını denetler.
 * @param layer Denetlenecek katman görünümü.
 * @return MT_SUCCESS veya geçersiz tanım, NULL bellek ya da yetersiz
 * kapasitede MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_validate(const MtDataLayer2 *layer);

/**
 * @brief Katmanı çağıranın belleği üzerinde sıfırlayarak başlatır.
 * Hata durumunda layer ve storage değişmez.
 * @param layer Başlatılacak katman görünümü.
 * @param spec Geçerli katman tanımı.
 * @param storage Çağıranın sağladığı en az required baytlık bellek.
 * @param storage_bytes storage uzunluğu (bayt).
 * @return MT_SUCCESS, yetersiz bellekte MT_ERROR_OUT_OF_MEMORY veya geçersiz
 * girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_init(MtDataLayer2 *layer, MtDataLayerSpec spec,
                            uint8_t *storage, size_t storage_bytes);

/**
 * @brief Tek hücreye bit paketli değer yazar.
 * @param layer Geçerli katman görünümü.
 * @param write Hücre koordinatı ve hücre genişliğine sığan değer.
 * @return MT_SUCCESS veya geçersiz katman, sınır dışı hücre ya da taşan
 * değerde MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_set(MtDataLayer2 *layer, MtDataCellWrite write);

/**
 * @brief Hücredeki bit paketli değeri okur. Harita dışı hücre 0 döndürür.
 * @param layer Geçerli katman görünümü.
 * @param cell Okunacak hücre koordinatı.
 * @param out_value Başarıda değeri alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz katman ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_get(const MtDataLayer2 *layer, MtTileCoord cell,
                           uint16_t *out_value);

/**
 * @brief Dünya koordinatını kapsayan hücrenin değerini okur (floor tabanlı).
 * @param layer Geçerli katman görünümü.
 * @param world Sonlu dünya koordinatı.
 * @param out_value Başarıda değeri alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da int32 taşmasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_sample_world(const MtDataLayer2 *layer, MtVec2 world,
                                    uint16_t *out_value);

/**
 * @brief Yarım açık [min, max) bölgeyi harita sınırlarına kırparak doldurur.
 * @param layer Geçerli katman görünümü.
 * @param region Doldurulacak hücre aralığı.
 * @param value Hücre genişliğine sığan değer.
 * @return MT_SUCCESS veya geçersiz katman, ters aralık ya da taşan değerde
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_fill(MtDataLayer2 *layer, MtTileBounds region,
                            uint16_t value);

/**
 * @brief Radyal azalan ısı damgasını doygun toplamayla uygular.
 * Merkez harita dışındaysa hiçbir hücre değişmez ve MT_SUCCESS döner.
 * @param layer Geçerli katman görünümü.
 * @param stamp Merkez, yarıçap ve tepe değeri.
 * @return MT_SUCCESS veya geçersiz katman, aşırı yarıçap ya da taşan tepe
 * değerinde MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_stamp_heat(MtDataLayer2 *layer, MtHeatStamp stamp);

/**
 * @brief Akış kodunu birim yön vektörüne çevirir.
 * @param flow_code 0..MT_FLOW_NW aralığındaki akış kodu.
 * @param out_dir Başarıda birim yönü alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya NULL çıktı ya da aralık dışı kodda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_flow_vector(uint16_t flow_code, MtVec2 *out_dir);

/**
 * @brief Katman tanımı ve bit paketli içerik için 64 bit FNV-1a özeti üretir.
 * Kullanılmayan yüksek bitler özete katılmaz.
 * @param layer Geçerli katman görünümü.
 * @param out_hash Başarıda özeti alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz katman ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_data_layer_hash(const MtDataLayer2 *layer, uint64_t *out_hash);

/** @brief Paralaks katmanının kamera arkasında mı önünde mi çizileceği. */
typedef enum {
  MT_PARALLAX_BACKGROUND = 0, /**< Kamera arkasında çizilir. */
  MT_PARALLAX_FOREGROUND = 1  /**< Kamera önünde çizilir. */
} MtParallaxPlane;

/** @brief Tek paralaks katmanının kaydırma, döşeme ve çizim ayarları. */
typedef struct {
  MtVec2 scroll_factor;  /**< Sonlu kaydırma çarpanı (0 = kilitli). */
  MtVec2 auto_velocity;  /**< Sonlu otomatik kayma hızı (birim/saniye). */
  MtVec2 tile_size;      /**< Sonlu ve pozitif döşeme boyutu. */
  MtVec2 offset;         /**< Sonlu başlangıç ötelemesi. */
  float opacity;         /**< [0, 1] aralığında sonlu saydamlık. */
  int32_t z_order;       /**< Aynı düzlemde artan çizim sırası. */
  MtParallaxPlane plane; /**< Arka ya da ön düzlem. */
  bool repeat_x;         /**< Yatayda sonsuz döşe. */
  bool repeat_y;         /**< Dikeyde sonsuz döşe. */
} MtParallaxLayer2;

/** @brief Paralaks hesabı için kamera ve zaman bağlamı. */
typedef struct {
  MtVec2 camera_pos; /**< Sonlu kamera merkezi (dünya birimi). */
  MtVec2 view_size;  /**< Sonlu ve pozitif görünüm boyutu (dünya birimi). */
  float elapsed_sec; /**< Sonlu geçen süre (saniye). */
} MtParallaxView2;

/** @brief Görünümü kaplayan döşeme aralığı. */
typedef struct {
  MtVec2 origin;        /**< İlk döşemenin alt-sol dünya konumu. */
  MtVec2 tile_size;     /**< Döşeme boyutu (dünya birimi). */
  uint32_t count_x;     /**< Yatay döşeme sayısı (en az 1). */
  uint32_t count_y;     /**< Dikey döşeme sayısı (en az 1). */
  MtVec2 scroll_offset; /**< Katman ötelemesine göre kayma miktarı. */
} MtParallaxTileSpan2;

/**
 * @brief Paralaks katmanı ayarlarının geçerliliğini denetler.
 * @param layer Denetlenecek katman.
 * @return MT_SUCCESS veya MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_parallax_validate(MtParallaxLayer2 layer);

/**
 * @brief Görünümü tam kaplayan döşeme aralığını çift duyarlıkla hesaplar.
 * @param layer Geçerli paralaks katmanı.
 * @param view Sonlu kamera, pozitif görünüm boyutu ve sonlu süre.
 * @param out Başarıda aralığı alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da taşmada
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_parallax_compute_span(MtParallaxLayer2 layer, MtParallaxView2 view,
                                  MtParallaxTileSpan2 *out);

/**
 * @brief Katmanları arkadan öne kararlı biçimde sıralar.
 * Arka düzlem önce gelir, eşit düzlemde artan z_order; eşitlikte girdi sırası
 * korunur.
 * @param layers Katman dizisi. count == 0 ise NULL olabilir.
 * @param count Katman sayısı.
 * @param out_indices Başarıda 0..count-1 permütasyonunu alan bellek. Hatada
 * değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_parallax_sort_order(const MtParallaxLayer2 *layers, size_t count,
                                size_t *out_indices);

/** @brief Metroidvania kamera bölgesi tetikleyicisi. */
typedef struct {
  uint32_t id;          /**< Sıfırdan farklı bölge kimliği. */
  MtAabb2 trigger;      /**< Hedefi yakalayan tetik alanı (min <= max). */
  MtAabb2 bounds;       /**< Kameranın kırpıldığı dünya sınırları. */
  float transition_sec; /**< Negatif olmayan geçiş süresi (saniye). */
  float target_zoom;    /**< Negatif olmayan hedef yakınlık (0 = koru). */
  int32_t priority;     /**< Büyük değer önce seçilir. */
} MtCameraZone2;

/** @brief Kamera bölgesi adımının girdi kümesi. */
typedef struct {
  MtVec2 target_pos; /**< Sonlu izlenecek hedef noktası. */
  MtVec2 view_world; /**< Negatif olmayan görünüm boyutu (dünya birimi). */
  MtVec2 deadzone;   /**< Negatif olmayan ölü bölge yarı boyutu. */
  float damping;     /**< Negatif olmayan sönümleme (0 = anında). */
  float dt;          /**< Pozitif ve sonlu adım süresi (saniye). */
} MtCameraZoneStep2;

/** @brief Kamera bölgesi takip durumu. */
typedef struct {
  MtVec2 pos;                /**< Geçerli kamera merkezi. */
  float zoom;                /**< Pozitif geçerli yakınlık. */
  uint32_t active_zone_id;   /**< Etkin bölge kimliği (0 = kilit yok). */
  uint32_t previous_zone_id; /**< Önceki bölge kimliği (0 = yok). */
  bool transitioning;        /**< Geçiş sürüyor mu? */
  float transition_elapsed;  /**< Geçen geçiş süresi (saniye). */
  float transition_duration; /**< Toplam geçiş süresi (saniye). */
  MtVec2 blend_from_pos;     /**< Geçişin başladığı kamera merkezi. */
  float blend_from_zoom;     /**< Geçişin başladığı yakınlık. */
  MtAabb2 active_bounds;     /**< Etkin bölgenin sınırları. */
  bool has_active_bounds;    /**< active_bounds geçerli mi? */
} MtCameraZoneRig2;

/**
 * @brief Kamera bölgesi tanımının geçerliliğini denetler.
 * @param zone Denetlenecek bölge.
 * @return MT_SUCCESS veya MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_zone_validate(MtCameraZone2 zone);

/**
 * @brief Noktayı kapsayan en yüksek öncelikli bölgeyi seçer.
 * Eşit öncelikte en küçük dizin kazanır; eşleşme yoksa SIZE_MAX döner.
 * @param zones Bölge dizisi. count == 0 ise NULL olabilir.
 * @param count Bölge sayısı.
 * @param point Sonlu dünya noktası.
 * @param out_index Başarıda dizini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_zone_pick(const MtCameraZone2 *zones, size_t count,
                             MtVec2 point, size_t *out_index);

/**
 * @brief Kamera takip durumunu başlangıç konumu ve yakınlığıyla sıfırlar.
 * @param rig Başlatılacak durum.
 * @param initial_pos Sonlu başlangıç merkezi.
 * @param initial_zoom Sonlu ve pozitif başlangıç yakınlığı.
 * @return MT_SUCCESS veya MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_zone_rig_init(MtCameraZoneRig2 *rig, MtVec2 initial_pos,
                                 float initial_zoom);

/**
 * @brief Kamera takip durumunu tek adım ilerletir.
 * Hata durumunda *rig değişmez.
 * @param rig Geçerli takip durumu.
 * @param zones Bölge dizisi. zone_count == 0 ise NULL olabilir.
 * @param zone_count Bölge sayısı.
 * @param step Hedef, görünüm, ölü bölge, sönümleme ve adım süresi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_camera_zone_rig_step(MtCameraZoneRig2 *rig,
                                 const MtCameraZone2 *zones, size_t zone_count,
                                 MtCameraZoneStep2 step);

#endif

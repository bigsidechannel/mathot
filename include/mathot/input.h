#ifndef MATHOT_INPUT_H
#define MATHOT_INPUT_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file input.h
 * @brief Zaman damgalı tuşları sabit fizik adımlarına dağıtır.
 */

/** @brief Bir eşleyicideki eylem, tuş ve bekleyen olay sınırları. */
enum {
  MT_ACTIONS = 32,
  MT_BINDINGS = 64,
  MT_INPUT_EVENTS = 256,
  MT_GAMEPADS = 8
};

/** @brief Standart oyun kumandası düğme kimlikleri. */
typedef enum {
  MT_PAD_SOUTH = 1,          /**< Alt yüz düğmesi (A / Cross). */
  MT_PAD_EAST = 2,           /**< Sağ yüz düğmesi (B / Circle). */
  MT_PAD_WEST = 3,           /**< Sol yüz düğmesi (X / Square). */
  MT_PAD_NORTH = 4,          /**< Üst yüz düğmesi (Y / Triangle). */
  MT_PAD_LEFT_SHOULDER = 5,  /**< Sol omuz düğmesi (LB / L1). */
  MT_PAD_RIGHT_SHOULDER = 6, /**< Sağ omuz düğmesi (RB / R1). */
  MT_PAD_START = 7,          /**< Başlat / menü düğmesi. */
  MT_PAD_BACK = 8,           /**< Geri / seçim düğmesi. */
  MT_PAD_DPAD_UP = 9,        /**< Yön tuşu yukarı. */
  MT_PAD_DPAD_DOWN = 10,     /**< Yön tuşu aşağı. */
  MT_PAD_DPAD_LEFT = 11,     /**< Yön tuşu sol. */
  MT_PAD_DPAD_RIGHT = 12,    /**< Yön tuşu sağ. */
} MtGamepadButton;

/** @brief Oyun kumandası ayrılma olayı. */
typedef struct {
  uint32_t device_id; /**< Ayrılan kumanda kimliği. */
  uint64_t time_ns;   /**< Ayrılma zaman damgası (ns). */
} MtGamepadDisconnect;

/** @brief Oyun kumandası düğmesinin zaman damgalı değişimi. */
typedef struct {
  uint64_t time_ns;       /**< Başlangıca göre zaman (ns). */
  uint32_t device_id;     /**< Pozitif kumanda kimliği. */
  MtGamepadButton button; /**< Geçerli kumanda düğmesi. */
  bool down;              /**< Basışta doğru, bırakmada yanlış. */
} MtGamepadEvent;

/** @brief Tek iş parçacığında kullanılan, uygulamaya ait eşleyici. */
typedef struct MtInput MtInput;

/** @brief Fiziksel tuşun başlangıca göre nanosaniye cinsinden değişimi. */
typedef struct {
  uint64_t time_ns; /**< Başlangıca göre zaman (ns). */
  uint32_t key;     /**< Fiziksel tuş kodu. */
  bool down;        /**< Basışta doğru, bırakmada yanlış. */
} MtKeyEvent;

/** @brief Bir adımda oluşan basış sayısı ve adım sonundaki durum. */
typedef struct {
  unsigned presses; /**< Adımdaki basış sayısı. */
  bool held;        /**< Adım sonunda basılı mı? */
} MtAction;

/** @brief Tamamlanan adımın bitiş zamanı ve bağımsız eylem kopyaları. */
typedef struct {
  uint64_t end_ns;              /**< Adım sonu (ns). */
  MtAction actions[MT_ACTIONS]; /**< Eylem dizinine göre durumlar. */
} MtStep;

/**
 * @brief Sıfırdan başlayan bir zaman çizelgesi oluşturur.
 * @param interval_ns Pozitif adım süresi, nanosaniye.
 * @param out Başarıda yeni eşleyiciyi alan geçerli adres.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 * Hata çıktıyı değiştirmez. Sahibi mt_input_destroy çağırır.
 */
MtResult mt_input_create(uint64_t interval_ns, MtInput **out);

/** @brief Sahip olunan eşleyiciyi ve olaylarını bırakır. NULL etkisizdir. */
void mt_input_destroy(MtInput *input);

/**
 * @brief Fiziksel tuşu uygulamanın seçtiği eyleme bağlar.
 * @param input Yaşayan eşleyici. İlk olaydan önce bağla.
 * @param key Sıfırdan farklı fiziksel tuş kodu.
 * @param action [0, MT_ACTIONS) aralığında uygulama dizini.
 * @return Aynı bağ için de MT_SUCCESS. Çakışma veya geçersiz girdide
 * MT_ERROR_INVALID_ARGUMENT, kapasite doluysa MT_ERROR_OUT_OF_MEMORY.
 * Hata mevcut bağları korur.
 */
MtResult mt_input_bind(MtInput *input, uint32_t key, unsigned action);

/**
 * @brief Bağlı tuş değişimini kopyalar. Bağsız tuşu yok sayar.
 * @param input Yaşayan eşleyici.
 * @param event Azalmayan zamanlı olay. Geç gelen olay ilk bekleyen adıma gider.
 * @return MT_SUCCESS veya geçersiz tuş, sıra ya da eşleyicide
 * MT_ERROR_INVALID_ARGUMENT. Dolu kuyrukta MT_ERROR_OUT_OF_MEMORY.
 * Hata halinde kuyruk korunur.
 */
MtResult mt_input_push(MtInput *input, MtKeyEvent event);

/**
 * @brief Hazırsa bir fizik adımı tüketir. Her görüntü karesinde false
 * alınana dek çağır. Önce karedeki tüm olayları zaman sırasıyla ilet.
 * @param input Yaşayan eşleyici.
 * @param elapsed_ns Başlangıçtan beri geçen toplam nanosaniye.
 * @param out Başarıda çağıranın aldığı değer kopyası.
 * @return Bir adım üretildiyse true. NULL veya yetersiz süre durumunda
 * false döner, durumu ve çıktıyı korur. Sınır anındaki olay adıma dahildir.
 */
bool mt_input_step(MtInput *input, uint64_t elapsed_ns, MtStep *out);

/**
 * @brief Kumanda düğmesini seçilen eyleme bağlar. Klavye tuşlarıyla aynı
 * eylemi paylaşabilir.
 * @param input Yaşayan eşleyici.
 * @param button Geçerli kumanda düğmesi.
 * @param action [0, MT_ACTIONS) aralığında eylem dizini.
 * @return MT_SUCCESS, çakışma/geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya
 * tablo doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_input_bind_gamepad(MtInput *input, MtGamepadButton button,
                               unsigned action);

/**
 * @brief Pozitif kimlikli oyun kumandasını bağlı olarak kaydeder.
 * @param input Yaşayan eşleyici.
 * @param device_id Sıfırdan farklı kumanda kimliği.
 * @return MT_SUCCESS (zaten bağlıysa da), geçersiz girdide
 * MT_ERROR_INVALID_ARGUMENT veya kapasite doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_input_gamepad_connect(MtInput *input, uint32_t device_id);

/**
 * @brief Bağlı oyun kumandasını ayırır ve basılı bıraktığı düğmeler için
 * verilen zamanda bırakma olayları üretir.
 * @param input Yaşayan eşleyici.
 * @param event Ayrılan kumanda kimliği ve azalmayan zaman damgası.
 * @return MT_SUCCESS veya geçersiz girdi/sıra hatasında
 * MT_ERROR_INVALID_ARGUMENT ya da kuyruk doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_input_gamepad_disconnect(MtInput *input, MtGamepadDisconnect event);

/** @brief Verilen kumanda kimliğinin bağlı olup olmadığını döndürür. */
bool mt_input_gamepad_connected(const MtInput *input, uint32_t device_id);

/**
 * @brief Bağlı kumandadan gelen düğme olayını zaman sırasıyla kuyruğa ekler.
 * @param input Yaşayan eşleyici.
 * @param event Bağlı kumandaya ait geçerli düğme olayı.
 * @return MT_SUCCESS, geçersiz/bağlı olmayan kumanda veya sıra hatasında
 * MT_ERROR_INVALID_ARGUMENT, kuyruk doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_input_push_gamepad(MtInput *input, MtGamepadEvent event);

/** @brief Klavye tuşu ile eylem dizini arasındaki bağ kaydı. */
typedef struct {
  uint32_t key;    /**< Fiziksel tuş kodu (MT_GAMEPAD_KEY_BASE altında). */
  unsigned action; /**< [0, MT_ACTIONS) aralığında eylem dizini. */
} MtKeyBinding;

/** @brief Bir klavye bağını güvenli biçimde değiştirme tanımı. */
typedef struct {
  uint32_t old_key; /**< Kaldırılacak eski tuş kodu (0 ise yalnız ekler). */
  uint32_t new_key; /**< Atanacak yeni tuş kodu (sıfırdan farklı). */
  unsigned action;  /**< [0, MT_ACTIONS) aralığında hedef eylem dizini. */
} MtKeyRebind;

/**
 * @brief Klavye tuşu bağını kaldırır; tuş basılıysa eylem sayacını dengeler.
 * Bağlı olmayan geçerli bir tuş kodu etkisiz biçimde MT_SUCCESS döndürür.
 * @param input Yaşayan eşleyici.
 * @param key Kaldırılacak sıfırdan farklı klavye tuş kodu.
 * @return MT_SUCCESS veya geçersiz girdi / oyun kumandası kodunda
 * MT_ERROR_INVALID_ARGUMENT. Hata mevcut bağları korur.
 */
MtResult mt_input_unbind(MtInput *input, uint32_t key);

/**
 * @brief Bir eylemin klavye bağını çakışmadan ve takılı tuş bırakmadan
 * değiştirir. Yeni tuş başka bir eyleme bağlıysa o eylemden devralınır.
 * @param input Yaşayan eşleyici.
 * @param spec Eski tuş, yeni tuş ve hedef eylem tanımı.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya tablo
 * doluysa MT_ERROR_OUT_OF_MEMORY. Hata mevcut bağları korur.
 */
MtResult mt_input_rebind(MtInput *input, MtKeyRebind spec);

/**
 * @brief Eşleyicideki tüm klavye bağlarını listeler.
 * @param input Salt okunur eşleyici (NULL ise 0 döner).
 * @param out Bağların yazılacağı çağıran tamponu (yalnız sayım için NULL).
 * @param capacity out dizisinin eleman kapasitesi.
 * @return Toplam klavye bağı sayısı (out doluysa en çok capacity yazılır).
 */
size_t mt_input_get_bindings(const MtInput *input, MtKeyBinding *out,
                             size_t capacity);

#endif

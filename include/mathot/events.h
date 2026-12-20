#ifndef MATHOT_EVENTS_H
#define MATHOT_EVENTS_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file events.h
 * @brief Sabit kapasiteli, dinamik bellek ayırmayan tür güvenli olay veri yolu
 * (pub/sub FIFO kuyruğu) ve deterministik sonlu durum makinesi (FSM).
 */

/** @brief Olay veri yolundaki en fazla abone sayısı. */
#define MT_EVENT_BUS_MAX_SUBS 32U

/** @brief Olay veri yolu FIFO kuyruğu kapasitesi. */
#define MT_EVENT_BUS_QUEUE_CAP 64U

/** @brief Sonlu durum makinesindeki en fazla geçiş kuralı sayısı. */
#define MT_FSM_MAX_TRANSITIONS 64U

/** @brief Tüm olay türlerini dinleyen joker filtre değeri. */
#define MT_EVENT_TYPE_ANY 0U

/** @brief Taşınabilir sabit boyutlu olay yükü. */
typedef struct {
  uint32_t type;      /**< Olay türü kimliği (> 0). */
  uint32_t sender_id; /**< Gönderen varlık veya alt sistem kimliği. */
  int32_t i32_arg;    /**< Tam sayı yük alanı. */
  float f32_arg;      /**< Kayan noktalı yük alanı. */
} MtBusEvent;

/** @brief Olay işleyici geri çağrı işlevi. */
typedef void (*MtBusEventHandler)(MtBusEvent event, void *user_data);

/** @brief Yeni olay aboneliği tanımı. */
typedef struct {
  uint32_t event_type;       /**< Dinlenecek tür veya MT_EVENT_TYPE_ANY. */
  MtBusEventHandler handler; /**< Çağrılacak işleyici (NULL olamaz). */
  void *user_data;           /**< İşleyiciye iletilen çağıran bağlamı. */
} MtEventSubSpec;

/** @brief Sabit kapasiteli pub/sub olay veri yolu. */
typedef struct {
  /** Kayıtlı abonelikler. */
  MtEventSubSpec subs[MT_EVENT_BUS_MAX_SUBS];
  /** Bekleyen FIFO olay kuyruğu. */
  MtBusEvent queue[MT_EVENT_BUS_QUEUE_CAP];
  uint32_t sub_count;   /**< Kayıtlı abone sayısı. */
  uint32_t queue_count; /**< Kuyruktaki bekleyen olay sayısı. */
} MtEventBus;

/** @brief Sonlu durum makinesi tekil geçiş kuralı. */
typedef struct {
  uint32_t from_state; /**< Kaynak durum kimliği. */
  uint32_t trigger;    /**< Geçişi tetikleyen olay/komut kimliği. */
  uint32_t to_state;   /**< Hedef durum kimliği. */
} MtFsmTransition;

/** @brief Deterministik sonlu durum makinesi (FSM). */
typedef struct {
  uint32_t current_state;    /**< Güncel durum kimliği. */
  uint32_t previous_state;   /**< Önceki durum kimliği. */
  uint32_t transition_count; /**< Kayıtlı geçiş kuralı sayısı. */
  uint32_t change_count;     /**< Gerçekleşen toplam durum değişimi. */
  /** Kayıtlı geçiş kuralları tablosu. */
  MtFsmTransition transitions[MT_FSM_MAX_TRANSITIONS];
} MtFsm;

/**
 * @brief Olay veri yolunu boş durumda başlatır.
 * @param bus Başlatılacak veri yolu. NULL ise etkisizdir.
 */
void mt_event_bus_init(MtEventBus *bus);

/**
 * @brief Olay veri yoluna yeni bir abone ekler.
 * @param bus Etkin olay veri yolu.
 * @param spec Olay türü filtresi, işleyici ve kullanıcı verisi.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya
 * abone kapasitesi doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_event_bus_subscribe(MtEventBus *bus, MtEventSubSpec spec);

/**
 * @brief Olayı FIFO kuyruğunun sonuna ekler.
 * @param bus Etkin olay veri yolu.
 * @param event Yayınlanacak olay (type > 0).
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya
 * kuyruk doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_event_bus_publish(MtEventBus *bus, MtBusEvent event);

/**
 * @brief Kuyruktaki bekleyen tüm olayları FIFO sırayla abonelere dağıtır.
 * Dağıtım sırasında yeni yayınlanan olaylar bir sonraki dispatch çağrısına
 * bırakılır.
 * @param bus Etkin olay veri yolu.
 * @param out_dispatched İsteğe bağlı dağıtılan olay sayısı. NULL olabilir.
 * @return MT_SUCCESS veya NULL veri yolunda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_event_bus_dispatch(MtEventBus *bus, size_t *out_dispatched);

/**
 * @brief Sonlu durum makinesini başlangıç durumuyla kurar.
 * @param initial_state Başlangıç durum kimliği.
 * @param out Kurulacak durum makinesi.
 * @return MT_SUCCESS veya NULL çıktıda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_fsm_init(uint32_t initial_state, MtFsm *out);

/**
 * @brief Durum makinesine deterministik bir geçiş kuralı ekler.
 * @param fsm Etkin durum makinesi.
 * @param transition Kaynak durum, tetikleyici ve hedef durum.
 * @return MT_SUCCESS, NULL girdide MT_ERROR_INVALID_ARGUMENT veya tablo
 * doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_fsm_add_transition(MtFsm *fsm, MtFsmTransition transition);

/**
 * @brief Verilen tetikleyiciyi güncel duruma uygular.
 * @param fsm Etkin durum makinesi.
 * @param trigger Tetikleyici kimliği.
 * @param out_changed İsteğe bağlı durum değişti bayrağı. NULL olabilir.
 * @return MT_SUCCESS veya NULL girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_fsm_trigger(MtFsm *fsm, uint32_t trigger, bool *out_changed);

#endif

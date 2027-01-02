#ifndef MATHOT_EVENTS_H
#define MATHOT_EVENTS_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file events.h
 * @brief Fixed-capacity, allocation-free type-safe event bus (pub/sub FIFO
 * queue) and deterministic finite state machine (FSM).
 */

/** @brief Maximum number of subscribers on the event bus. */
#define MT_EVENT_BUS_MAX_SUBS 32U

/** @brief Event bus FIFO queue capacity. */
#define MT_EVENT_BUS_QUEUE_CAP 64U

/** @brief Maximum number of transition rules in the finite state machine. */
#define MT_FSM_MAX_TRANSITIONS 64U

/** @brief Wildcard filter value listening to all event types. */
#define MT_EVENT_TYPE_ANY 0U

/** @brief Portable fixed-size event payload. */
typedef struct {
  uint32_t type;      /**< Event type identifier (> 0). */
  uint32_t sender_id; /**< Sender entity or subsystem identifier. */
  int32_t i32_arg;    /**< Integer payload field. */
  float f32_arg;      /**< Floating-point payload field. */
} MtBusEvent;

/** @brief Event handler callback function. */
typedef void (*MtBusEventHandler)(MtBusEvent event, void *user_data);

/** @brief New event subscription definition. */
typedef struct {
  uint32_t event_type;       /**< Type to listen to or MT_EVENT_TYPE_ANY. */
  MtBusEventHandler handler; /**< Handler to call (must not be NULL). */
  void *user_data;           /**< Caller context passed to the handler. */
} MtEventSubSpec;

/** @brief Fixed-capacity pub/sub event bus. */
typedef struct {
  /** Registered subscriptions. */
  MtEventSubSpec subs[MT_EVENT_BUS_MAX_SUBS];
  /** Pending FIFO event queue. */
  MtBusEvent queue[MT_EVENT_BUS_QUEUE_CAP];
  uint32_t sub_count;   /**< Number of registered subscribers. */
  uint32_t queue_count; /**< Number of pending events in the queue. */
} MtEventBus;

/** @brief Single transition rule of the finite state machine. */
typedef struct {
  uint32_t from_state; /**< Source state identifier. */
  uint32_t trigger;    /**< Event/command identifier triggering the
                          transition. */
  uint32_t to_state;   /**< Target state identifier. */
} MtFsmTransition;

/** @brief Deterministic finite state machine (FSM). */
typedef struct {
  uint32_t current_state;    /**< Current state identifier. */
  uint32_t previous_state;   /**< Previous state identifier. */
  uint32_t transition_count; /**< Number of registered transition rules. */
  uint32_t change_count;     /**< Total state changes performed. */
  /** Table of registered transition rules. */
  MtFsmTransition transitions[MT_FSM_MAX_TRANSITIONS];
} MtFsm;

/**
 * @brief Initializes the event bus in an empty state.
 * @param bus Bus to initialize. NULL is a no-op.
 */
void mt_event_bus_init(MtEventBus *bus);

/**
 * @brief Adds a new subscriber to the event bus.
 * @param bus Active event bus.
 * @param spec Event type filter, handler, and user data.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if the subscriber capacity is full.
 */
MtResult mt_event_bus_subscribe(MtEventBus *bus, MtEventSubSpec spec);

/**
 * @brief Appends the event to the end of the FIFO queue.
 * @param bus Active event bus.
 * @param event Event to publish (type > 0).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if the queue is full.
 */
MtResult mt_event_bus_publish(MtEventBus *bus, MtBusEvent event);

/**
 * @brief Dispatches all pending events in the queue to subscribers in FIFO
 * order.
 * Events published during dispatch are deferred to the next dispatch call.
 * @param bus Active event bus.
 * @param out_dispatched Optional number of dispatched events. May be NULL.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a NULL bus.
 */
MtResult mt_event_bus_dispatch(MtEventBus *bus, size_t *out_dispatched);

/**
 * @brief Sets up the finite state machine with an initial state.
 * @param initial_state Initial state identifier.
 * @param out State machine to set up.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on NULL output.
 */
MtResult mt_fsm_init(uint32_t initial_state, MtFsm *out);

/**
 * @brief Adds a deterministic transition rule to the state machine.
 * @param fsm Active state machine.
 * @param transition Source state, trigger, and target state.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on NULL input, or
 * MT_ERROR_OUT_OF_MEMORY if the table is full.
 */
MtResult mt_fsm_add_transition(MtFsm *fsm, MtFsmTransition transition);

/**
 * @brief Applies the given trigger to the current state.
 * @param fsm Active state machine.
 * @param trigger Trigger identifier.
 * @param out_changed Optional state-changed flag. May be NULL.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on NULL input.
 */
MtResult mt_fsm_trigger(MtFsm *fsm, uint32_t trigger, bool *out_changed);

#endif

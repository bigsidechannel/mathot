#ifndef MATHOT_EDITOR_EVENTS_H
#define MATHOT_EDITOR_EVENTS_H

#include <mathot/editor_vars.h>
#include <mathot/events.h>
#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_events.h
 * @brief Allocation-free, deterministic fixed-step ordered event queue with
 * cycle, chain-depth, quota, and overflow diagnostics.
 *
 * The module performs zero heap allocation and has no SDL3 or Vulkan
 * dependencies so the same core serves Studio, the player runtime, rules,
 * scripts, C23 modules, and headless unit tests.
 */

/** @brief Fixed capacity and default safety limits for the event queue. */
enum : uint32_t {
  MT_EVENT_QUEUE_MAX_CAPACITY = 64U, /**< Maximum pending events per queue. */
  MT_EVENT_MAX_STEP_QUOTA = 256U,    /**< Maximum per-step dispatch quota. */
  MT_EVENT_DEFAULT_STEP_QUOTA = 64U, /**< Default per-step dispatch quota. */
  MT_EVENT_MAX_CHAIN_DEPTH = 16U,    /**< Maximum re-trigger chain depth. */
  MT_EVENT_DEFAULT_CHAIN_DEPTH = 8U, /**< Default re-trigger chain depth. */
  MT_EVENT_DIAG_MAX = 32U,           /**< Stored diagnostics capacity. */
  MT_EVENT_TYPE_VAR_CHANGED = 1U     /**< Default event_type for VAR_CHANGED. */
};

/** @brief Event source categories in canonical fixed-step dispatch order. */
typedef enum : uint32_t {
  MT_EVENT_SRC_INPUT = 0U,      /**< Input action/key/pointer events. */
  MT_EVENT_SRC_CONTACT = 1U,    /**< Physics collision/trigger contacts. */
  MT_EVENT_SRC_TIMER = 2U,      /**< Fixed-step timer expirations. */
  MT_EVENT_SRC_SCRIPT = 3U,     /**< Script 2.0 / visual rule events. */
  MT_EVENT_SRC_C23 = 4U,        /**< C23 game module events. */
  MT_EVENT_SRC_VAR_CHANGED = 5U /**< MtVarStore variable mutation events. */
} MtEventSource;

/** @brief Named priority tiers (higher numeric value dispatches earlier). */
typedef enum : int32_t {
  MT_EVENT_PRIO_LOW = -10,     /**< Dispatches after normal events. */
  MT_EVENT_PRIO_NORMAL = 0,    /**< Default priority tier. */
  MT_EVENT_PRIO_HIGH = 10,     /**< Dispatches ahead of normal events. */
  MT_EVENT_PRIO_CRITICAL = 100 /**< Highest named priority tier. */
} MtEventPriority;

/** @brief Diagnostic kinds emitted when a safety guard halts a step. */
typedef enum : uint32_t {
  MT_EVENT_DIAG_NONE = 0U,       /**< No diagnostic / healthy step. */
  MT_EVENT_DIAG_OVERFLOW = 1U,   /**< Queue capacity exceeded. */
  MT_EVENT_DIAG_LOOP = 2U,       /**< Direct (A->A) or indirect cycle. */
  MT_EVENT_DIAG_QUOTA = 3U,      /**< Per-step dispatch quota exceeded. */
  MT_EVENT_DIAG_CHAIN_DEPTH = 4U /**< Re-trigger chain depth limit exceeded. */
} MtEventDiagKind;

/** @brief Canonical identity key used to detect re-trigger cycles. */
typedef struct {
  uint64_t target_id;   /**< Target node or variable ID (0 for global). */
  MtEventSource source; /**< Event source category. */
  uint32_t event_type;  /**< Non-zero event type ID within source. */
} MtEventKey;

/** @brief One ancestor link tracked along a causal re-trigger chain. */
typedef struct {
  uint64_t seq;   /**< Monotonic sequence number of ancestor event. */
  MtEventKey key; /**< Identity key of ancestor event. */
} MtEventChainLink;

/** @brief Input event specification passed to mt_event_queue_push. */
typedef struct {
  uint64_t sender_id;   /**< Emitter entity, node, or subsystem ID. */
  uint64_t target_id;   /**< Target node or variable ID (0 if global). */
  int64_t i64_arg;      /**< Signed 64-bit integer payload. */
  MtEventSource source; /**< Event source category. */
  uint32_t event_type;  /**< Non-zero event type identifier. */
  int32_t priority;     /**< Priority (0 = normal; higher runs earlier). */
  float f32_arg;        /**< Finite 32-bit IEEE-754 float payload. */
  uint32_t flags;       /**< Caller-defined event flags. */
} MtEventSpec;

/** @brief Enqueued and dispatched fixed-step event record. */
typedef struct {
  uint64_t step_index;         /**< Fixed-step index this event belongs to. */
  uint64_t seq;                /**< Monotonic sequence number (>= 1). */
  uint64_t parent_seq;         /**< Triggering event seq (0 for top-level). */
  uint64_t sender_id;          /**< Emitter entity, node, or subsystem ID. */
  uint64_t target_id;          /**< Target node or variable ID (0 if global). */
  uint64_t var_change_counter; /**< Variable change_counter (VAR_CHANGED). */
  int64_t i64_arg;             /**< Signed 64-bit integer payload. */
  MtEventSource source;        /**< Event source category. */
  uint32_t event_type;         /**< Non-zero event type identifier. */
  int32_t priority;            /**< Priority (higher dispatches earlier). */
  float f32_arg;               /**< Finite 32-bit IEEE-754 float payload. */
  uint32_t flags;              /**< Caller-defined event flags. */
  uint32_t depth;              /**< Causal re-trigger depth (0 = top-level). */
  MtVarScope var_scope;        /**< Variable scope (VAR_CHANGED). */
  MtVarType var_type;          /**< Variable type (VAR_CHANGED). */
} MtEventRecord;

/** @brief Internal queue slot pairing an event record with its causal chain. */
typedef struct {
  MtEventRecord record;                                 /**< Event payload. */
  MtEventChainLink ancestors[MT_EVENT_MAX_CHAIN_DEPTH]; /**< Causal chain. */
} MtEventSlot;

/** @brief Diagnostic record produced on overflow, cycle, quota, or depth hit.
 */
typedef struct {
  uint64_t step_index;       /**< Step index where the diagnostic occurred. */
  uint64_t trigger_seq;      /**< Active event seq (0 outside dispatch). */
  uint64_t cycle_origin_seq; /**< Matching ancestor seq for LOOP (0 else). */
  uint64_t sender_id;        /**< Offending event sender_id. */
  uint64_t target_id;        /**< Offending event target_id. */
  MtEventDiagKind kind;      /**< Diagnostic category. */
  MtEventSource source;      /**< Offending event source. */
  uint32_t event_type;       /**< Offending event type. */
  uint32_t depth;            /**< Chain depth at failure. */
  uint32_t queue_count;      /**< Queue occupancy at failure. */
  uint32_t limit;            /**< Capacity, quota, or depth limit hit. */
} MtEventDiag;

/** @brief Bounded configuration for an ordered event queue. */
typedef struct {
  uint32_t capacity; /**< Queue cap (1..MT_EVENT_QUEUE_MAX_CAPACITY). */
  uint32_t max_events_per_step; /**< Step quota (1..MT_EVENT_MAX_STEP_QUOTA). */
  uint32_t max_chain_depth;     /**< Depth cap (1..MT_EVENT_MAX_CHAIN_DEPTH). */
} MtEventQueueConfig;

/** @brief Summary returned for one fixed-step dispatch call. */
typedef struct {
  uint64_t step_index;         /**< Step index that ran or halted. */
  uint64_t step_trace_hash;    /**< FNV-1a digest of events in this step. */
  uint64_t queue_hash;         /**< FNV-1a digest of queue state after step. */
  uint32_t dispatched;         /**< Events dispatched during this step. */
  uint32_t pending_remaining;  /**< Events remaining unprocessed in queue. */
  uint32_t diag_count;         /**< Diagnostics emitted during this step. */
  MtEventDiagKind halt_reason; /**< MT_EVENT_DIAG_NONE or halt cause. */
  bool halted;                 /**< true if a guard halted this step early. */
} MtEventStepReport;

/** @brief Combined variable write + VAR_CHANGED emission request. */
typedef struct {
  uint64_t var_id;  /**< Stable variable ID in MtVarStore. */
  MtVarValue value; /**< New value matching variable type. */
  int32_t priority; /**< Priority for emitted VAR_CHANGED event. */
  uint32_t
      event_type; /**< Event type (0 defaults to MT_EVENT_TYPE_VAR_CHANGED). */
  uint32_t flags; /**< Caller-defined event flags. */
} MtEventVarWrite;

/** @brief Explicit VAR_CHANGED emission request for an existing variable. */
typedef struct {
  uint64_t var_id;  /**< Stable variable ID in MtVarStore. */
  int32_t priority; /**< Priority for emitted VAR_CHANGED event. */
  uint32_t
      event_type; /**< Event type (0 defaults to MT_EVENT_TYPE_VAR_CHANGED). */
  uint32_t flags; /**< Caller-defined event flags. */
} MtEventVarEmitSpec;

/** @brief Source/priority mapping used when bridging MtEventBus events. */
typedef struct {
  MtEventSource source; /**< Source assigned to bridged bus events. */
  int32_t priority;     /**< Priority assigned to bridged bus events. */
  uint32_t flags;       /**< Flags assigned to bridged bus events. */
} MtEventBusIngestSpec;

typedef struct MtEventQueue MtEventQueue;

/** @brief Subscriber context forwarding MtEventBus dispatches into
 * MtEventQueue.
 */
typedef struct {
  MtEventQueue *queue;  /**< Target ordered event queue. */
  uint64_t accepted;    /**< Bus events successfully enqueued. */
  uint64_t rejected;    /**< Bus events rejected (invalid/overflow/loop). */
  MtEventSource source; /**< Source assigned to bridged events. */
  int32_t priority;     /**< Priority assigned to bridged events. */
  uint32_t flags;       /**< Flags assigned to bridged events. */
  MtResult last_result; /**< Result of most recent bridge enqueue attempt. */
} MtEventBusBridge;

/** @brief Fixed-capacity, allocation-free deterministic ordered event queue. */
struct MtEventQueue {
  MtEventSlot pending[MT_EVENT_QUEUE_MAX_CAPACITY]; /**< Pending slots. */
  MtEventSlot active_slot;              /**< Currently dispatching. */
  MtEventDiag diags[MT_EVENT_DIAG_MAX]; /**< Stored diagnostics. */
  uint64_t step_index;       /**< Current fixed-step index (starts at 0). */
  uint64_t next_seq;         /**< Next monotonic sequence number (>= 1). */
  uint64_t total_dispatched; /**< Total events dispatched across all steps. */
  uint64_t trace_hash;       /**< Cumulative FNV-1a dispatch/diag trace hash. */
  uint64_t diag_total;       /**< Cumulative diagnostics emitted. */
  uint64_t diag_dropped;     /**< Oldest diagnostics evicted when full. */
  size_t pending_count;      /**< Live pending event count. */
  size_t diag_count;         /**< Stored diagnostics count (<= DIAG_MAX). */
  MtEventQueueConfig config; /**< Validated capacity/quota/depth limits. */
  MtEventDiagKind
      halt_reason;          /**< Active step halt reason (NONE when healthy). */
  uint32_t step_diag_count; /**< Diagnostics emitted during current step. */
  bool step_halted;         /**< true when current step halted on a guard. */
  bool dispatching;         /**< true while mt_event_queue_step is active. */
};

/** @brief Callback invoked in deterministic order for each dispatched event. */
typedef void (*MtEventQueueHandler)(MtEventQueue *queue,
                                    const MtEventRecord *event,
                                    void *user_data);

/** @brief Returns default safe queue limits. */
MtEventQueueConfig mt_event_queue_config_default(void);

/**
 * @brief Initializes an ordered event queue with validated bounded limits.
 * @param queue Queue storage to initialize.
 * @param config Capacity, per-step quota, and chain depth limits.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT (queue untouched on error).
 */
[[nodiscard]] MtResult mt_event_queue_init(MtEventQueue *queue,
                                           MtEventQueueConfig config);

/** @brief Returns true if source is a valid MtEventSource enumerator. */
bool mt_event_source_valid(MtEventSource source);

/** @brief Returns a stable English name for an MtEventSource value. */
const char *mt_event_source_name(MtEventSource source);

/** @brief Returns a stable English name for an MtEventDiagKind value. */
const char *mt_event_diag_name(MtEventDiagKind kind);

/**
 * @brief Enqueues an event into the current fixed step.
 *
 * Rejects NULL pointers, invalid sources, zero event_type, and non-finite
 * f32_arg with MT_ERROR_INVALID_ARGUMENT without modifying queue state.
 *
 * On queue capacity overflow, records MT_EVENT_DIAG_OVERFLOW, preserves all
 * previously queued events intact, marks the current step halted, and returns
 * MT_ERROR_OUT_OF_MEMORY.
 *
 * When called while dispatching inside mt_event_queue_step, detects direct
 * (A -> A) and indirect (A -> B -> A) causal cycles as MT_EVENT_DIAG_LOOP and
 * excessive re-trigger depth as MT_EVENT_DIAG_CHAIN_DEPTH, marks the current
 * step halted immediately, and returns MT_ERROR_INTERNAL.
 *
 * @param queue Initialized event queue.
 * @param spec Event specification.
 * @param out_seq Optional monotonic sequence number written on success only.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_INTERNAL.
 */
[[nodiscard]] MtResult mt_event_queue_push(MtEventQueue *queue,
                                           const MtEventSpec *spec,
                                           uint64_t *out_seq);

/**
 * @brief Atomically updates an MtVarStore entry and enqueues VAR_CHANGED when
 * the canonical value changes.
 *
 * If the new value equals the current value, returns MT_SUCCESS with
 * *out_changed = false and enqueues no event. If enqueue fails due to
 * overflow, loop, or chain-depth halt, the variable store mutation is rolled
 * back so store state remains consistent while the queue records the
 * diagnostic and halts the current step.
 *
 * @param queue Initialized event queue.
 * @param store Initialized variable store.
 * @param write Variable ID, new value, and event metadata.
 * @param out_changed Optional flag set on success.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_INTERNAL.
 */
[[nodiscard]] MtResult mt_event_queue_var_set(MtEventQueue *queue,
                                              MtVarStore *store,
                                              const MtEventVarWrite *write,
                                              bool *out_changed);

/**
 * @brief Enqueues a VAR_CHANGED event for an existing MtVarStore variable.
 * @param queue Initialized event queue.
 * @param store Initialized variable store.
 * @param spec Variable ID and event metadata.
 * @param out_seq Optional monotonic sequence number written on success only.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_INTERNAL.
 */
[[nodiscard]] MtResult
mt_event_queue_push_var_changed(MtEventQueue *queue, const MtVarStore *store,
                                const MtEventVarEmitSpec *spec,
                                uint64_t *out_seq);

/**
 * @brief Processes pending (and re-triggered) events for the current fixed step
 * in deterministic (priority DESC, source ASC, seq ASC) order under quota.
 *
 * Advances step_index by 1 when the step completes cleanly. If the step was
 * already halted (e.g., pre-step overflow) or halts mid-step on overflow,
 * cycle, chain depth, or quota, dispatching stops immediately within the same
 * step, step_index stays on the halted step for inspection, and
 * MT_ERROR_OUT_OF_MEMORY (overflow) or MT_ERROR_INTERNAL (loop/quota/depth) is
 * returned. Call mt_event_queue_recover_step to discard leftover events and
 * resume on the next step.
 *
 * @param queue Initialized event queue (not already inside step dispatch).
 * @param handler Non-NULL callback invoked per dispatched event.
 * @param user_data Borrowed context forwarded to handler.
 * @param out_report Optional per-step summary populated when arguments valid.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_INTERNAL.
 */
[[nodiscard]] MtResult mt_event_queue_step(MtEventQueue *queue,
                                           MtEventQueueHandler handler,
                                           void *user_data,
                                           MtEventStepReport *out_report);

/**
 * @brief Recovers a halted queue so the next fixed step can run cleanly.
 *
 * Discards leftover pending events from the halted step, clears step_halted
 * and halt_reason, and advances step_index by 1 while preserving monotonic
 * sequence numbers, cumulative trace_hash, and diagnostic history. When the
 * queue is not halted, succeeds without mutating state.
 *
 * @param queue Initialized event queue (not currently dispatching).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_event_queue_recover_step(MtEventQueue *queue);

/**
 * @brief Clears stored diagnostic entries from the ring buffer while keeping
 * cumulative diag_total intact.
 * @param queue Queue to clear diagnostics on (NULL or invalid is ignored).
 */
void mt_event_queue_clear_diagnostics(MtEventQueue *queue);

/** @brief Returns the pending event at 0-based slot index or NULL. */
const MtEventRecord *mt_event_queue_pending_at(const MtEventQueue *queue,
                                               size_t index);

/** @brief Returns the stored diagnostic at 0-based index or NULL. */
const MtEventDiag *mt_event_queue_diag_at(const MtEventQueue *queue,
                                          size_t index);

/** @brief Returns the most recent stored diagnostic or NULL when none. */
const MtEventDiag *mt_event_queue_last_diag(const MtEventQueue *queue);

/**
 * @brief Computes a deterministic FNV-1a 64-bit state digest of the queue.
 *
 * Covers config, step_index, next_seq, total_dispatched, trace_hash, halt
 * state, pending events, and stored diagnostics in canonical little-endian
 * order. Returns the FNV-1a offset basis when queue is NULL.
 */
uint64_t mt_event_queue_hash(const MtEventQueue *queue);

/**
 * @brief Initializes a subscriber bridge that forwards MtEventBus dispatches
 * into an MtEventQueue without modifying the public MtEventBus API.
 * @param bridge Bridge storage to initialize.
 * @param queue Target initialized MtEventQueue.
 * @param spec Source, priority, and flags assigned to forwarded events.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
[[nodiscard]] MtResult mt_event_queue_bridge_init(MtEventBusBridge *bridge,
                                                  MtEventQueue *queue,
                                                  MtEventBusIngestSpec spec);

/**
 * @brief Subscribes an initialized bridge onto an existing MtEventBus.
 * @param bus Target MtEventBus.
 * @param bridge Initialized bridge whose lifetime outlives bus dispatches.
 * @param event_type_filter Specific MtBusEvent type or MT_EVENT_TYPE_ANY.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult
mt_event_queue_bridge_subscribe(MtEventBus *bus, MtEventBusBridge *bridge,
                                uint32_t event_type_filter);

/**
 * @brief Drains pending MtBusEvent entries directly from MtEventBus into
 * MtEventQueue.
 *
 * Rejects any invalid event in the bus (type == 0 or non-finite f32_arg)
 * before mutating either queue or bus. If an overflow or loop halts the queue
 * partway through draining, un-ingested bus events remain intact at the front
 * of bus->queue and *out_ingested reports how many were moved.
 *
 * @param queue Target initialized MtEventQueue.
 * @param bus Source MtEventBus.
 * @param spec Source, priority, and flags assigned to ingested events.
 * @param out_ingested Optional count of events moved into queue.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, MT_ERROR_OUT_OF_MEMORY, or
 * MT_ERROR_INTERNAL.
 */
[[nodiscard]] MtResult mt_event_queue_ingest_bus(MtEventQueue *queue,
                                                 MtEventBus *bus,
                                                 MtEventBusIngestSpec spec,
                                                 size_t *out_ingested);

/**
 * @brief Publishes a validated MtEventRecord onto an existing MtEventBus.
 *
 * Rejects lossy conversions (sender_id > UINT32_MAX or i64_arg outside
 * int32_t range), zero event_type, and non-finite f32_arg without modifying
 * the bus.
 *
 * @param bus Target MtEventBus.
 * @param record Event record to forward.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 */
[[nodiscard]] MtResult mt_event_queue_publish_bus(MtEventBus *bus,
                                                  const MtEventRecord *record);

#endif

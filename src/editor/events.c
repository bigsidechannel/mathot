#include <mathot/editor_events.h>
#include <limits.h>
#include <math.h>

static_assert(sizeof(float) == sizeof(uint32_t),
              "MtEventQueue requires 32-bit IEEE-754 float");

enum : uint64_t {
  EVT_FNV_OFFSET_BASIS = 14695981039346656037ULL,
  EVT_FNV_PRIME = 1099511628211ULL
};

typedef struct {
  MtEventKey lhs;
  MtEventKey rhs;
} EventKeyPair;

typedef struct {
  const MtEventRecord *lhs;
  const MtEventRecord *rhs;
} EventRecordPair;

typedef struct {
  MtEventSpec spec;
  uint64_t var_change_counter;
  MtVarScope var_scope;
  MtVarType var_type;
} EventPushPayload;

static void evt_zero_bytes(void *dst, size_t len) {
  unsigned char *p = (unsigned char *)dst;
  for (size_t i = 0U; i < len; ++i)
    p[i] = 0U;
}

static uint32_t evt_float_bits(float value) {
  union {
    float f;
    uint32_t u;
  } bits;
  bits.f = value == 0.0f ? 0.0f : value;
  return bits.u;
}

static float evt_canonical_float(float value) {
  return value == 0.0f ? 0.0f : value;
}

static void evt_fnv_byte(uint64_t *hash, unsigned char byte) {
  *hash ^= (uint64_t)byte;
  *hash *= (uint64_t)EVT_FNV_PRIME;
}

static void evt_fnv_bytes(uint64_t *hash, const unsigned char *data,
                          size_t len) {
  for (size_t i = 0U; i < len; ++i)
    evt_fnv_byte(hash, data[i]);
}

static void evt_fnv_u32(uint64_t *hash, uint32_t val) {
  for (unsigned shift = 0U; shift < 32U; shift += 8U)
    evt_fnv_byte(hash, (unsigned char)((val >> shift) & 0xFFU));
}

static void evt_fnv_u64(uint64_t *hash, uint64_t val) {
  for (unsigned shift = 0U; shift < 64U; shift += 8U)
    evt_fnv_byte(hash, (unsigned char)((val >> shift) & 0xFFULL));
}

static void evt_fnv_record(uint64_t *hash, const MtEventRecord *rec) {
  evt_fnv_u64(hash, rec->step_index);
  evt_fnv_u64(hash, rec->seq);
  evt_fnv_u64(hash, rec->parent_seq);
  evt_fnv_u32(hash, (uint32_t)rec->source);
  evt_fnv_u32(hash, rec->event_type);
  evt_fnv_u32(hash, (uint32_t)rec->priority);
  evt_fnv_u64(hash, rec->sender_id);
  evt_fnv_u64(hash, rec->target_id);
  evt_fnv_u64(hash, (uint64_t)rec->i64_arg);
  evt_fnv_u32(hash, evt_float_bits(rec->f32_arg));
  evt_fnv_u32(hash, rec->flags);
  evt_fnv_u32(hash, rec->depth);
  evt_fnv_u32(hash, (uint32_t)rec->var_scope);
  evt_fnv_u32(hash, (uint32_t)rec->var_type);
  evt_fnv_u64(hash, rec->var_change_counter);
}

static void evt_fnv_diag(uint64_t *hash, const MtEventDiag *diag) {
  evt_fnv_u64(hash, diag->step_index);
  evt_fnv_u32(hash, (uint32_t)diag->kind);
  evt_fnv_u64(hash, diag->trigger_seq);
  evt_fnv_u64(hash, diag->cycle_origin_seq);
  evt_fnv_u32(hash, (uint32_t)diag->source);
  evt_fnv_u32(hash, diag->event_type);
  evt_fnv_u64(hash, diag->sender_id);
  evt_fnv_u64(hash, diag->target_id);
  evt_fnv_u32(hash, diag->depth);
  evt_fnv_u32(hash, diag->queue_count);
  evt_fnv_u32(hash, diag->limit);
}

static bool evt_config_valid(MtEventQueueConfig config) {
  return config.capacity >= 1U &&
         config.capacity <= (uint32_t)MT_EVENT_QUEUE_MAX_CAPACITY &&
         config.max_events_per_step >= 1U &&
         config.max_events_per_step <= (uint32_t)MT_EVENT_MAX_STEP_QUOTA &&
         config.max_chain_depth >= 1U &&
         config.max_chain_depth <= (uint32_t)MT_EVENT_MAX_CHAIN_DEPTH;
}

static bool evt_diag_kind_valid(MtEventDiagKind kind) {
  return kind == MT_EVENT_DIAG_NONE || kind == MT_EVENT_DIAG_OVERFLOW ||
         kind == MT_EVENT_DIAG_LOOP || kind == MT_EVENT_DIAG_QUOTA ||
         kind == MT_EVENT_DIAG_CHAIN_DEPTH;
}

static bool evt_queue_valid(const MtEventQueue *queue) {
  if (!queue)
    return false;
  if (!evt_config_valid(queue->config))
    return false;
  if (queue->next_seq == 0U)
    return false;
  if (queue->pending_count > (size_t)queue->config.capacity)
    return false;
  if (queue->diag_count > (size_t)MT_EVENT_DIAG_MAX)
    return false;
  if (!evt_diag_kind_valid(queue->halt_reason))
    return false;
  return true;
}

static bool evt_spec_valid(const MtEventSpec *spec) {
  if (!spec)
    return false;
  if (!mt_event_source_valid(spec->source))
    return false;
  if (spec->event_type == 0U)
    return false;
  if (isfinite(spec->f32_arg) == 0)
    return false;
  return true;
}

static bool evt_key_equal(EventKeyPair pair) {
  return pair.lhs.target_id == pair.rhs.target_id &&
         pair.lhs.source == pair.rhs.source &&
         pair.lhs.event_type == pair.rhs.event_type;
}

static MtEventKey evt_record_key(const MtEventRecord *rec) {
  return (MtEventKey){.target_id = rec->target_id,
                      .source = rec->source,
                      .event_type = rec->event_type};
}

static bool evt_precedes(EventRecordPair pair) {
  if (pair.lhs->priority != pair.rhs->priority)
    return pair.lhs->priority > pair.rhs->priority;
  if (pair.lhs->source != pair.rhs->source)
    return (uint32_t)pair.lhs->source < (uint32_t)pair.rhs->source;
  return pair.lhs->seq < pair.rhs->seq;
}

static MtResult evt_halt_result(MtEventDiagKind reason) {
  return reason == MT_EVENT_DIAG_OVERFLOW ? MT_ERROR_OUT_OF_MEMORY
                                          : MT_ERROR_INTERNAL;
}

static void evt_record_diag(MtEventQueue *queue, const MtEventDiag *diag) {
  if (queue->diag_count >= (size_t)MT_EVENT_DIAG_MAX) {
    for (size_t i = 0U; i + 1U < (size_t)MT_EVENT_DIAG_MAX; ++i)
      queue->diags[i] = queue->diags[i + 1U];
    queue->diags[(size_t)MT_EVENT_DIAG_MAX - 1U] = *diag;
    ++queue->diag_dropped;
  } else {
    queue->diags[queue->diag_count] = *diag;
    ++queue->diag_count;
  }
  ++queue->diag_total;
  if (queue->step_diag_count < UINT32_MAX)
    ++queue->step_diag_count;
  evt_fnv_byte(&queue->trace_hash, (unsigned char)'X');
  evt_fnv_diag(&queue->trace_hash, diag);
}

static size_t evt_select_next_pending(const MtEventQueue *queue) {
  size_t best = 0U;
  for (size_t i = 1U; i < queue->pending_count; ++i) {
    if (evt_precedes((EventRecordPair){.lhs = &queue->pending[i].record,
                                       .rhs = &queue->pending[best].record})) {
      best = i;
    }
  }
  return best;
}

static MtEventSlot evt_pop_pending_at(MtEventQueue *queue, size_t index) {
  MtEventSlot picked = queue->pending[index];
  for (size_t i = index; i + 1U < queue->pending_count; ++i)
    queue->pending[i] = queue->pending[i + 1U];
  --queue->pending_count;
  evt_zero_bytes(&queue->pending[queue->pending_count],
                 sizeof(queue->pending[0]));
  return picked;
}

static bool evt_detect_cycle(const MtEventSlot *active, MtEventKey candidate,
                             uint64_t *out_origin_seq) {
  if (evt_key_equal((EventKeyPair){.lhs = evt_record_key(&active->record),
                                   .rhs = candidate})) {
    *out_origin_seq = active->record.seq;
    return true;
  }
  const uint32_t limit =
      active->record.depth <= (uint32_t)MT_EVENT_MAX_CHAIN_DEPTH
          ? active->record.depth
          : (uint32_t)MT_EVENT_MAX_CHAIN_DEPTH;
  for (uint32_t i = 0U; i < limit; ++i) {
    if (evt_key_equal((EventKeyPair){.lhs = active->ancestors[i].key,
                                     .rhs = candidate})) {
      *out_origin_seq = active->ancestors[i].seq;
      return true;
    }
  }
  return false;
}

static MtResult evt_push_internal(MtEventQueue *queue,
                                  const EventPushPayload *payload,
                                  uint64_t *out_seq) {
  if (!evt_queue_valid(queue) || !payload || !evt_spec_valid(&payload->spec))
    return MT_ERROR_INVALID_ARGUMENT;

  if (queue->step_halted)
    return evt_halt_result(queue->halt_reason);

  const MtEventSpec *spec = &payload->spec;
  const MtEventKey cand_key = {.target_id = spec->target_id,
                               .source = spec->source,
                               .event_type = spec->event_type};
  uint32_t next_depth = 0U;
  uint64_t parent_seq = 0U;

  if (queue->dispatching) {
    uint64_t origin_seq = 0U;
    if (evt_detect_cycle(&queue->active_slot, cand_key, &origin_seq)) {
      const MtEventDiag diag = {.step_index = queue->step_index,
                                .trigger_seq = queue->active_slot.record.seq,
                                .cycle_origin_seq = origin_seq,
                                .sender_id = spec->sender_id,
                                .target_id = spec->target_id,
                                .kind = MT_EVENT_DIAG_LOOP,
                                .source = spec->source,
                                .event_type = spec->event_type,
                                .depth = queue->active_slot.record.depth + 1U,
                                .queue_count = (uint32_t)queue->pending_count,
                                .limit = queue->config.max_chain_depth};
      evt_record_diag(queue, &diag);
      queue->step_halted = true;
      queue->halt_reason = MT_EVENT_DIAG_LOOP;
      return MT_ERROR_INTERNAL;
    }

    next_depth = queue->active_slot.record.depth + 1U;
    if (next_depth > queue->config.max_chain_depth) {
      const MtEventDiag diag = {.step_index = queue->step_index,
                                .trigger_seq = queue->active_slot.record.seq,
                                .cycle_origin_seq = 0U,
                                .sender_id = spec->sender_id,
                                .target_id = spec->target_id,
                                .kind = MT_EVENT_DIAG_CHAIN_DEPTH,
                                .source = spec->source,
                                .event_type = spec->event_type,
                                .depth = next_depth,
                                .queue_count = (uint32_t)queue->pending_count,
                                .limit = queue->config.max_chain_depth};
      evt_record_diag(queue, &diag);
      queue->step_halted = true;
      queue->halt_reason = MT_EVENT_DIAG_CHAIN_DEPTH;
      return MT_ERROR_INTERNAL;
    }
    parent_seq = queue->active_slot.record.seq;
  }

  if (queue->pending_count >= (size_t)queue->config.capacity ||
      queue->next_seq == UINT64_MAX) {
    const MtEventDiag diag = {
        .step_index = queue->step_index,
        .trigger_seq = queue->dispatching ? queue->active_slot.record.seq : 0U,
        .cycle_origin_seq = 0U,
        .sender_id = spec->sender_id,
        .target_id = spec->target_id,
        .kind = MT_EVENT_DIAG_OVERFLOW,
        .source = spec->source,
        .event_type = spec->event_type,
        .depth = next_depth,
        .queue_count = (uint32_t)queue->pending_count,
        .limit = queue->config.capacity};
    evt_record_diag(queue, &diag);
    queue->step_halted = true;
    queue->halt_reason = MT_EVENT_DIAG_OVERFLOW;
    return MT_ERROR_OUT_OF_MEMORY;
  }

  MtEventSlot *slot = &queue->pending[queue->pending_count];
  evt_zero_bytes(slot, sizeof(*slot));

  const uint64_t assigned_seq = queue->next_seq;
  queue->next_seq = assigned_seq + 1U;

  slot->record.step_index = queue->step_index;
  slot->record.seq = assigned_seq;
  slot->record.parent_seq = parent_seq;
  slot->record.sender_id = spec->sender_id;
  slot->record.target_id = spec->target_id;
  slot->record.var_change_counter = payload->var_change_counter;
  slot->record.i64_arg = spec->i64_arg;
  slot->record.source = spec->source;
  slot->record.event_type = spec->event_type;
  slot->record.priority = spec->priority;
  slot->record.f32_arg = evt_canonical_float(spec->f32_arg);
  slot->record.flags = spec->flags;
  slot->record.depth = next_depth;
  slot->record.var_scope = payload->var_scope;
  slot->record.var_type = payload->var_type;

  if (queue->dispatching) {
    const uint32_t prev_depth = queue->active_slot.record.depth;
    for (uint32_t i = 0U; i < prev_depth; ++i)
      slot->ancestors[i] = queue->active_slot.ancestors[i];
    slot->ancestors[prev_depth] =
        (MtEventChainLink){.seq = queue->active_slot.record.seq,
                           .key = evt_record_key(&queue->active_slot.record)};
  }

  ++queue->pending_count;
  if (out_seq)
    *out_seq = assigned_seq;
  return MT_SUCCESS;
}

static void evt_build_var_payload(const MtVarEntry *entry,
                                  const MtEventVarEmitSpec *spec,
                                  EventPushPayload *out_payload) {
  evt_zero_bytes(out_payload, sizeof(*out_payload));
  const uint32_t ev_type = spec->event_type == 0U
                               ? (uint32_t)MT_EVENT_TYPE_VAR_CHANGED
                               : spec->event_type;
  out_payload->spec.source = MT_EVENT_SRC_VAR_CHANGED;
  out_payload->spec.event_type = ev_type;
  out_payload->spec.priority = spec->priority;
  out_payload->spec.flags = spec->flags;
  out_payload->spec.sender_id = entry->owner_node_id;
  out_payload->spec.target_id = entry->id;
  out_payload->var_scope = entry->scope;
  out_payload->var_type = entry->type;
  out_payload->var_change_counter = entry->change_counter;
  switch (entry->type) {
  case MT_VAR_BOOL:
    out_payload->spec.i64_arg = entry->current_value.as_bool ? 1 : 0;
    break;
  case MT_VAR_INT64:
    out_payload->spec.i64_arg = entry->current_value.as_int64;
    break;
  case MT_VAR_FLOAT:
    out_payload->spec.f32_arg =
        evt_canonical_float(entry->current_value.as_float);
    break;
  case MT_VAR_STRING:
    out_payload->spec.i64_arg = 0;
    break;
  }
}

static void evt_bus_bridge_handler(MtBusEvent event, void *user_data) {
  MtEventBusBridge *bridge = (MtEventBusBridge *)user_data;
  if (!bridge || !bridge->queue)
    return;
  const MtEventSpec spec = {.sender_id = (uint64_t)event.sender_id,
                            .target_id = 0U,
                            .i64_arg = (int64_t)event.i32_arg,
                            .source = bridge->source,
                            .event_type = event.type,
                            .priority = bridge->priority,
                            .f32_arg = event.f32_arg,
                            .flags = bridge->flags};
  const MtResult res = mt_event_queue_push(bridge->queue, &spec, nullptr);
  bridge->last_result = res;
  if (res == MT_SUCCESS)
    ++bridge->accepted;
  else
    ++bridge->rejected;
}

MtEventQueueConfig mt_event_queue_config_default(void) {
  return (MtEventQueueConfig){
      .capacity = (uint32_t)MT_EVENT_QUEUE_MAX_CAPACITY,
      .max_events_per_step = (uint32_t)MT_EVENT_DEFAULT_STEP_QUOTA,
      .max_chain_depth = (uint32_t)MT_EVENT_DEFAULT_CHAIN_DEPTH};
}

MtResult mt_event_queue_init(MtEventQueue *queue, MtEventQueueConfig config) {
  if (!queue || !evt_config_valid(config))
    return MT_ERROR_INVALID_ARGUMENT;
  evt_zero_bytes(queue, sizeof(*queue));
  queue->config = config;
  queue->next_seq = 1U;
  queue->trace_hash = (uint64_t)EVT_FNV_OFFSET_BASIS;
  static const unsigned char kTag[6] = {'M', 'T', 'E', 'V', 'T', '1'};
  evt_fnv_bytes(&queue->trace_hash, kTag, sizeof(kTag));
  return MT_SUCCESS;
}

bool mt_event_source_valid(MtEventSource source) {
  return source == MT_EVENT_SRC_INPUT || source == MT_EVENT_SRC_CONTACT ||
         source == MT_EVENT_SRC_TIMER || source == MT_EVENT_SRC_SCRIPT ||
         source == MT_EVENT_SRC_C23 || source == MT_EVENT_SRC_VAR_CHANGED;
}

const char *mt_event_source_name(MtEventSource source) {
  switch (source) {
  case MT_EVENT_SRC_INPUT:
    return "INPUT";
  case MT_EVENT_SRC_CONTACT:
    return "CONTACT";
  case MT_EVENT_SRC_TIMER:
    return "TIMER";
  case MT_EVENT_SRC_SCRIPT:
    return "SCRIPT";
  case MT_EVENT_SRC_C23:
    return "C23";
  case MT_EVENT_SRC_VAR_CHANGED:
    return "VAR_CHANGED";
  }
  return "UNKNOWN";
}

const char *mt_event_diag_name(MtEventDiagKind kind) {
  switch (kind) {
  case MT_EVENT_DIAG_NONE:
    return "NONE";
  case MT_EVENT_DIAG_OVERFLOW:
    return "OVERFLOW";
  case MT_EVENT_DIAG_LOOP:
    return "LOOP";
  case MT_EVENT_DIAG_QUOTA:
    return "QUOTA";
  case MT_EVENT_DIAG_CHAIN_DEPTH:
    return "CHAIN_DEPTH";
  }
  return "UNKNOWN";
}

MtResult mt_event_queue_push(MtEventQueue *queue, const MtEventSpec *spec,
                             uint64_t *out_seq) {
  if (!spec)
    return MT_ERROR_INVALID_ARGUMENT;
  EventPushPayload payload;
  evt_zero_bytes(&payload, sizeof(payload));
  payload.spec = *spec;
  return evt_push_internal(queue, &payload, out_seq);
}

MtResult mt_event_queue_push_var_changed(MtEventQueue *queue,
                                         const MtVarStore *store,
                                         const MtEventVarEmitSpec *spec,
                                         uint64_t *out_seq) {
  if (!evt_queue_valid(queue) || !store || !spec)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVarEntry *entry = mt_var_get(store, spec->var_id);
  if (!entry)
    return MT_ERROR_INVALID_ARGUMENT;
  EventPushPayload payload;
  evt_build_var_payload(entry, spec, &payload);
  return evt_push_internal(queue, &payload, out_seq);
}

MtResult mt_event_queue_var_set(MtEventQueue *queue, MtVarStore *store,
                                const MtEventVarWrite *write,
                                bool *out_changed) {
  if (!evt_queue_valid(queue) || !store || !write)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVarEntry *before = mt_var_get(store, write->var_id);
  if (!before)
    return MT_ERROR_INVALID_ARGUMENT;

  const MtVarValue prev_value = before->current_value;
  const uint64_t prev_entry_changes = before->change_counter;
  const uint64_t prev_store_changes = store->change_counter;

  const MtResult set_res = mt_var_set(store, write->var_id, write->value);
  if (set_res != MT_SUCCESS)
    return set_res;

  const MtVarEntry *after = mt_var_get(store, write->var_id);
  if (!after || after->change_counter == prev_entry_changes) {
    if (out_changed)
      *out_changed = false;
    return MT_SUCCESS;
  }

  const MtEventVarEmitSpec emit_spec = {.var_id = write->var_id,
                                        .priority = write->priority,
                                        .event_type = write->event_type,
                                        .flags = write->flags};
  EventPushPayload payload;
  evt_build_var_payload(after, &emit_spec, &payload);

  const MtResult push_res = evt_push_internal(queue, &payload, nullptr);
  if (push_res != MT_SUCCESS) {
    /* Roll back the variable write so MtVarStore stays consistent on halt. */
    for (size_t i = 0U; i < store->count && i < (size_t)MT_VAR_STORE_MAX; ++i) {
      if (store->entries[i].id == write->var_id) {
        store->entries[i].current_value = prev_value;
        store->entries[i].change_counter = prev_entry_changes;
        store->change_counter = prev_store_changes;
        break;
      }
    }
    return push_res;
  }

  if (out_changed)
    *out_changed = true;
  return MT_SUCCESS;
}

MtResult mt_event_queue_step(MtEventQueue *queue, MtEventQueueHandler handler,
                             void *user_data, MtEventStepReport *out_report) {
  if (!evt_queue_valid(queue) || !handler || queue->dispatching)
    return MT_ERROR_INVALID_ARGUMENT;

  const uint64_t cur_step = queue->step_index;
  uint64_t step_hash = (uint64_t)EVT_FNV_OFFSET_BASIS;
  static const unsigned char kStepTag[6] = {'M', 'T', 'S', 'T', 'P', '1'};
  evt_fnv_bytes(&step_hash, kStepTag, sizeof(kStepTag));
  evt_fnv_u64(&step_hash, cur_step);

  uint32_t dispatched = 0U;
  uint64_t last_seq = 0U;

  if (!queue->step_halted) {
    while (queue->pending_count > 0U) {
      if (dispatched >= queue->config.max_events_per_step) {
        const size_t next_idx = evt_select_next_pending(queue);
        const MtEventRecord *blocked = &queue->pending[next_idx].record;
        const MtEventDiag diag = {.step_index = cur_step,
                                  .trigger_seq = last_seq,
                                  .cycle_origin_seq = 0U,
                                  .sender_id = blocked->sender_id,
                                  .target_id = blocked->target_id,
                                  .kind = MT_EVENT_DIAG_QUOTA,
                                  .source = blocked->source,
                                  .event_type = blocked->event_type,
                                  .depth = blocked->depth,
                                  .queue_count = (uint32_t)queue->pending_count,
                                  .limit = queue->config.max_events_per_step};
        evt_record_diag(queue, &diag);
        queue->step_halted = true;
        queue->halt_reason = MT_EVENT_DIAG_QUOTA;
        break;
      }

      const size_t pick_idx = evt_select_next_pending(queue);
      queue->active_slot = evt_pop_pending_at(queue, pick_idx);
      const MtEventRecord active_copy = queue->active_slot.record;

      evt_fnv_byte(&step_hash, (unsigned char)'D');
      evt_fnv_record(&step_hash, &active_copy);
      evt_fnv_byte(&queue->trace_hash, (unsigned char)'D');
      evt_fnv_record(&queue->trace_hash, &active_copy);

      ++dispatched;
      ++queue->total_dispatched;
      last_seq = active_copy.seq;

      queue->dispatching = true;
      handler(queue, &active_copy, user_data);
      queue->dispatching = false;
      evt_zero_bytes(&queue->active_slot, sizeof(queue->active_slot));

      if (queue->step_halted)
        break;
    }
  }

  const uint32_t step_diags = queue->step_diag_count;
  MtResult result = MT_SUCCESS;
  if (queue->step_halted) {
    result = evt_halt_result(queue->halt_reason);
  } else if (queue->step_index < UINT64_MAX) {
    ++queue->step_index;
    queue->step_diag_count = 0U;
  } else {
    result = MT_ERROR_OUT_OF_MEMORY;
  }

  if (out_report) {
    *out_report =
        (MtEventStepReport){.step_index = cur_step,
                            .step_trace_hash = step_hash,
                            .queue_hash = mt_event_queue_hash(queue),
                            .dispatched = dispatched,
                            .pending_remaining = (uint32_t)queue->pending_count,
                            .diag_count = step_diags,
                            .halt_reason = queue->halt_reason,
                            .halted = queue->step_halted};
  }
  return result;
}

MtResult mt_event_queue_recover_step(MtEventQueue *queue) {
  if (!evt_queue_valid(queue) || queue->dispatching)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!queue->step_halted)
    return MT_SUCCESS;
  if (queue->step_index == UINT64_MAX)
    return MT_ERROR_OUT_OF_MEMORY;
  evt_zero_bytes(queue->pending, sizeof(queue->pending));
  queue->pending_count = 0U;
  queue->step_halted = false;
  queue->halt_reason = MT_EVENT_DIAG_NONE;
  queue->step_diag_count = 0U;
  ++queue->step_index;
  return MT_SUCCESS;
}

void mt_event_queue_clear_diagnostics(MtEventQueue *queue) {
  if (!evt_queue_valid(queue))
    return;
  evt_zero_bytes(queue->diags, sizeof(queue->diags));
  queue->diag_count = 0U;
  queue->diag_dropped = 0U;
}

const MtEventRecord *mt_event_queue_pending_at(const MtEventQueue *queue,
                                               size_t index) {
  if (!evt_queue_valid(queue) || index >= queue->pending_count)
    return nullptr;
  return &queue->pending[index].record;
}

const MtEventDiag *mt_event_queue_diag_at(const MtEventQueue *queue,
                                          size_t index) {
  if (!evt_queue_valid(queue) || index >= queue->diag_count)
    return nullptr;
  return &queue->diags[index];
}

const MtEventDiag *mt_event_queue_last_diag(const MtEventQueue *queue) {
  if (!evt_queue_valid(queue) || queue->diag_count == 0U)
    return nullptr;
  return &queue->diags[queue->diag_count - 1U];
}

uint64_t mt_event_queue_hash(const MtEventQueue *queue) {
  uint64_t hash = (uint64_t)EVT_FNV_OFFSET_BASIS;
  if (!queue)
    return hash;
  static const unsigned char kTag[6] = {'M', 'T', 'E', 'V', 'Q', '1'};
  evt_fnv_bytes(&hash, kTag, sizeof(kTag));
  evt_fnv_u32(&hash, queue->config.capacity);
  evt_fnv_u32(&hash, queue->config.max_events_per_step);
  evt_fnv_u32(&hash, queue->config.max_chain_depth);
  evt_fnv_u64(&hash, queue->step_index);
  evt_fnv_u64(&hash, queue->next_seq);
  evt_fnv_u64(&hash, queue->total_dispatched);
  evt_fnv_u64(&hash, queue->trace_hash);
  evt_fnv_byte(&hash, queue->step_halted ? 1U : 0U);
  evt_fnv_u32(&hash, (uint32_t)queue->halt_reason);
  evt_fnv_u32(&hash, queue->step_diag_count);
  evt_fnv_u64(&hash, (uint64_t)queue->pending_count);
  const size_t pend_limit =
      queue->pending_count <= (size_t)MT_EVENT_QUEUE_MAX_CAPACITY
          ? queue->pending_count
          : (size_t)MT_EVENT_QUEUE_MAX_CAPACITY;
  for (size_t i = 0U; i < pend_limit; ++i)
    evt_fnv_record(&hash, &queue->pending[i].record);
  evt_fnv_u64(&hash, queue->diag_total);
  evt_fnv_u64(&hash, queue->diag_dropped);
  evt_fnv_u64(&hash, (uint64_t)queue->diag_count);
  const size_t diag_limit = queue->diag_count <= (size_t)MT_EVENT_DIAG_MAX
                                ? queue->diag_count
                                : (size_t)MT_EVENT_DIAG_MAX;
  for (size_t i = 0U; i < diag_limit; ++i)
    evt_fnv_diag(&hash, &queue->diags[i]);
  return hash;
}

MtResult mt_event_queue_bridge_init(MtEventBusBridge *bridge,
                                    MtEventQueue *queue,
                                    MtEventBusIngestSpec spec) {
  if (!bridge || !evt_queue_valid(queue) || !mt_event_source_valid(spec.source))
    return MT_ERROR_INVALID_ARGUMENT;
  evt_zero_bytes(bridge, sizeof(*bridge));
  bridge->queue = queue;
  bridge->source = spec.source;
  bridge->priority = spec.priority;
  bridge->flags = spec.flags;
  bridge->last_result = MT_SUCCESS;
  return MT_SUCCESS;
}

MtResult mt_event_queue_bridge_subscribe(MtEventBus *bus,
                                         MtEventBusBridge *bridge,
                                         uint32_t event_type_filter) {
  if (!bus || !bridge || !evt_queue_valid(bridge->queue) ||
      !mt_event_source_valid(bridge->source)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtEventSubSpec sub = {.event_type = event_type_filter,
                              .handler = evt_bus_bridge_handler,
                              .user_data = bridge};
  return mt_event_bus_subscribe(bus, sub);
}

MtResult mt_event_queue_ingest_bus(MtEventQueue *queue, MtEventBus *bus,
                                   MtEventBusIngestSpec spec,
                                   size_t *out_ingested) {
  if (!evt_queue_valid(queue) || !bus || !mt_event_source_valid(spec.source) ||
      bus->queue_count > (uint32_t)MT_EVENT_BUS_QUEUE_CAP) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  for (uint32_t i = 0U; i < bus->queue_count; ++i) {
    const MtBusEvent *ev = &bus->queue[i];
    if (ev->type == MT_EVENT_TYPE_ANY || isfinite(ev->f32_arg) == 0)
      return MT_ERROR_INVALID_ARGUMENT;
  }

  if (queue->step_halted)
    return evt_halt_result(queue->halt_reason);

  uint32_t moved = 0U;
  MtResult fail_res = MT_SUCCESS;
  for (uint32_t i = 0U; i < bus->queue_count; ++i) {
    const MtBusEvent ev = bus->queue[i];
    const MtEventSpec ev_spec = {.sender_id = (uint64_t)ev.sender_id,
                                 .target_id = 0U,
                                 .i64_arg = (int64_t)ev.i32_arg,
                                 .source = spec.source,
                                 .event_type = ev.type,
                                 .priority = spec.priority,
                                 .f32_arg = ev.f32_arg,
                                 .flags = spec.flags};
    const MtResult res = mt_event_queue_push(queue, &ev_spec, nullptr);
    if (res != MT_SUCCESS) {
      fail_res = res;
      break;
    }
    ++moved;
  }

  if (moved > 0U) {
    const uint32_t remaining = bus->queue_count - moved;
    for (uint32_t i = 0U; i < remaining; ++i)
      bus->queue[i] = bus->queue[i + moved];
    bus->queue_count = remaining;
  }

  if (out_ingested)
    *out_ingested = (size_t)moved;
  return fail_res;
}

MtResult mt_event_queue_publish_bus(MtEventBus *bus,
                                    const MtEventRecord *record) {
  if (!bus || !record || record->event_type == MT_EVENT_TYPE_ANY ||
      isfinite(record->f32_arg) == 0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (record->sender_id > (uint64_t)UINT32_MAX ||
      record->i64_arg < (int64_t)INT32_MIN ||
      record->i64_arg > (int64_t)INT32_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtBusEvent ev = {.type = record->event_type,
                         .sender_id = (uint32_t)record->sender_id,
                         .i32_arg = (int32_t)record->i64_arg,
                         .f32_arg = evt_canonical_float(record->f32_arg)};
  return mt_event_bus_publish(bus, ev);
}

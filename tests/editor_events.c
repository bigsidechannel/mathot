#include "check.h"
#include <limits.h>
#include <math.h>
#include <mathot/editor.h>
#include <stdio.h>

typedef struct {
  const void *lhs;
  const void *rhs;
  size_t len;
} ByteSpanPair;

static bool bytes_equal(ByteSpanPair pair) {
  const unsigned char *a = (const unsigned char *)pair.lhs;
  const unsigned char *b = (const unsigned char *)pair.rhs;
  for (size_t i = 0U; i < pair.len; ++i) {
    if (a[i] != b[i])
      return false;
  }
  return true;
}

typedef struct {
  const char *lhs;
  const char *rhs;
} CstrPair;

static bool cstr_eq(CstrPair pair) {
  if (!pair.lhs || !pair.rhs)
    return false;
  size_t i = 0U;
  while (pair.lhs[i] != '\0' && pair.rhs[i] != '\0') {
    if (pair.lhs[i] != pair.rhs[i])
      return false;
    ++i;
  }
  return pair.lhs[i] == pair.rhs[i];
}

static uint32_t float_bits(float v) {
  union {
    float f;
    uint32_t u;
  } bits;
  bits.f = v;
  return bits.u;
}

typedef struct {
  MtEventRecord log[128];
  size_t count;
} TraceCollector;

static void collect_handler(MtEventQueue *queue, const MtEventRecord *event,
                            void *user_data) {
  (void)queue;
  TraceCollector *col = (TraceCollector *)user_data;
  if (col && col->count < 128U)
    col->log[col->count++] = *event;
}

static void noop_handler(MtEventQueue *queue, const MtEventRecord *event,
                         void *user_data) {
  (void)queue;
  (void)event;
  (void)user_data;
}

static void test_init_and_invalid_args(void) {
  const MtEventQueueConfig def = mt_event_queue_config_default();
  CHECK(def.capacity == (uint32_t)MT_EVENT_QUEUE_MAX_CAPACITY);
  CHECK(def.max_events_per_step == (uint32_t)MT_EVENT_DEFAULT_STEP_QUOTA);
  CHECK(def.max_chain_depth == (uint32_t)MT_EVENT_DEFAULT_CHAIN_DEPTH);

  CHECK(mt_event_queue_init(nullptr, def) == MT_ERROR_INVALID_ARGUMENT);

  MtEventQueue q;
  MtEventQueue snap;
  CHECK(mt_event_queue_init(&q, def) == MT_SUCCESS);
  snap = q;
  const uint64_t snap_hash = mt_event_queue_hash(&q);

  /* Invalid configs leave existing queue untouched. */
  const MtEventQueueConfig bad_cfgs[] = {
      {.capacity = 0U, .max_events_per_step = 8U, .max_chain_depth = 4U},
      {.capacity = (uint32_t)MT_EVENT_QUEUE_MAX_CAPACITY + 1U,
       .max_events_per_step = 8U,
       .max_chain_depth = 4U},
      {.capacity = 8U, .max_events_per_step = 0U, .max_chain_depth = 4U},
      {.capacity = 8U,
       .max_events_per_step = (uint32_t)MT_EVENT_MAX_STEP_QUOTA + 1U,
       .max_chain_depth = 4U},
      {.capacity = 8U, .max_events_per_step = 8U, .max_chain_depth = 0U},
      {.capacity = 8U,
       .max_events_per_step = 8U,
       .max_chain_depth = (uint32_t)MT_EVENT_MAX_CHAIN_DEPTH + 1U},
  };
  for (size_t i = 0U; i < sizeof(bad_cfgs) / sizeof(bad_cfgs[0]); ++i) {
    CHECK(mt_event_queue_init(&q, bad_cfgs[i]) == MT_ERROR_INVALID_ARGUMENT);
    CHECK(
        bytes_equal((ByteSpanPair){.lhs = &q, .rhs = &snap, .len = sizeof(q)}));
    CHECK(mt_event_queue_hash(&q) == snap_hash);
  }

  /* Enum validation and stable names. */
  CHECK(mt_event_source_valid(MT_EVENT_SRC_INPUT));
  CHECK(mt_event_source_valid(MT_EVENT_SRC_CONTACT));
  CHECK(mt_event_source_valid(MT_EVENT_SRC_TIMER));
  CHECK(mt_event_source_valid(MT_EVENT_SRC_SCRIPT));
  CHECK(mt_event_source_valid(MT_EVENT_SRC_C23));
  CHECK(mt_event_source_valid(MT_EVENT_SRC_VAR_CHANGED));
  CHECK(!mt_event_source_valid((MtEventSource)6U));
  CHECK(!mt_event_source_valid((MtEventSource)99U));

  CHECK(cstr_eq((CstrPair){mt_event_source_name(MT_EVENT_SRC_INPUT), "INPUT"}));
  CHECK(cstr_eq(
      (CstrPair){mt_event_source_name(MT_EVENT_SRC_CONTACT), "CONTACT"}));
  CHECK(cstr_eq((CstrPair){mt_event_source_name(MT_EVENT_SRC_TIMER), "TIMER"}));
  CHECK(
      cstr_eq((CstrPair){mt_event_source_name(MT_EVENT_SRC_SCRIPT), "SCRIPT"}));
  CHECK(cstr_eq((CstrPair){mt_event_source_name(MT_EVENT_SRC_C23), "C23"}));
  CHECK(cstr_eq((CstrPair){mt_event_source_name(MT_EVENT_SRC_VAR_CHANGED),
                           "VAR_CHANGED"}));
  CHECK(
      cstr_eq((CstrPair){mt_event_source_name((MtEventSource)99U), "UNKNOWN"}));

  CHECK(cstr_eq((CstrPair){mt_event_diag_name(MT_EVENT_DIAG_NONE), "NONE"}));
  CHECK(cstr_eq(
      (CstrPair){mt_event_diag_name(MT_EVENT_DIAG_OVERFLOW), "OVERFLOW"}));
  CHECK(cstr_eq((CstrPair){mt_event_diag_name(MT_EVENT_DIAG_LOOP), "LOOP"}));
  CHECK(cstr_eq((CstrPair){mt_event_diag_name(MT_EVENT_DIAG_QUOTA), "QUOTA"}));
  CHECK(cstr_eq((CstrPair){mt_event_diag_name(MT_EVENT_DIAG_CHAIN_DEPTH),
                           "CHAIN_DEPTH"}));
  CHECK(
      cstr_eq((CstrPair){mt_event_diag_name((MtEventDiagKind)77U), "UNKNOWN"}));

  /* Uninitialized zeroed queue rejected safely. */
  MtEventQueue uninit = {0};
  const MtEventSpec ok_spec = {.sender_id = 1U,
                               .target_id = 2U,
                               .i64_arg = 42,
                               .source = MT_EVENT_SRC_INPUT,
                               .event_type = 1U,
                               .priority = MT_EVENT_PRIO_NORMAL,
                               .f32_arg = 1.0f,
                               .flags = 0U};
  CHECK(mt_event_queue_push(&uninit, &ok_spec, nullptr) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_step(&uninit, noop_handler, nullptr, nullptr) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_recover_step(&uninit) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_pending_at(&uninit, 0U) == nullptr);
  CHECK(mt_event_queue_diag_at(&uninit, 0U) == nullptr);
  CHECK(mt_event_queue_last_diag(&uninit) == nullptr);

  /* Invalid push arguments leave queue byte-for-byte unchanged. */
  uint64_t seq = 999U;
  CHECK(mt_event_queue_push(nullptr, &ok_spec, &seq) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_push(&q, nullptr, &seq) == MT_ERROR_INVALID_ARGUMENT);

  MtEventSpec bad_src = ok_spec;
  bad_src.source = (MtEventSource)42U;
  CHECK(mt_event_queue_push(&q, &bad_src, &seq) == MT_ERROR_INVALID_ARGUMENT);

  MtEventSpec zero_type = ok_spec;
  zero_type.event_type = 0U;
  CHECK(mt_event_queue_push(&q, &zero_type, &seq) == MT_ERROR_INVALID_ARGUMENT);

  MtEventSpec nan_ev = ok_spec;
  nan_ev.f32_arg = NAN;
  CHECK(mt_event_queue_push(&q, &nan_ev, &seq) == MT_ERROR_INVALID_ARGUMENT);

  MtEventSpec inf_ev = ok_spec;
  inf_ev.f32_arg = INFINITY;
  CHECK(mt_event_queue_push(&q, &inf_ev, &seq) == MT_ERROR_INVALID_ARGUMENT);

  MtEventSpec ninf_ev = ok_spec;
  ninf_ev.f32_arg = -INFINITY;
  CHECK(mt_event_queue_push(&q, &ninf_ev, &seq) == MT_ERROR_INVALID_ARGUMENT);

  CHECK(seq == 999U);
  CHECK(bytes_equal((ByteSpanPair){.lhs = &q, .rhs = &snap, .len = sizeof(q)}));
  CHECK(mt_event_queue_hash(&q) == snap_hash);
  CHECK(mt_event_queue_hash(nullptr) != snap_hash);

  /* NULL handler / queue on step. */
  MtEventStepReport rep = {.step_index = 77U};
  CHECK(mt_event_queue_step(nullptr, noop_handler, nullptr, &rep) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_step(&q, nullptr, nullptr, &rep) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rep.step_index == 77U);
  CHECK(bytes_equal((ByteSpanPair){.lhs = &q, .rhs = &snap, .len = sizeof(q)}));

  /* Bounds queries on empty valid queue. */
  CHECK(mt_event_queue_pending_at(&q, 0U) == nullptr);
  CHECK(mt_event_queue_diag_at(&q, 0U) == nullptr);
  CHECK(mt_event_queue_last_diag(&q) == nullptr);
  mt_event_queue_clear_diagnostics(nullptr);
}

static void push_ordered_fixture(MtEventQueue *q) {
  /* Deliberately enqueue out of canonical source/priority order. */
  const MtEventSpec specs[] = {
      {.source = MT_EVENT_SRC_VAR_CHANGED,
       .event_type = 10U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 1U,
       .target_id = 100U,
       .i64_arg = 1,
       .f32_arg = -0.0f},
      {.source = MT_EVENT_SRC_C23,
       .event_type = 20U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 2U,
       .target_id = 200U,
       .i64_arg = 2,
       .f32_arg = 2.5f},
      {.source = MT_EVENT_SRC_INPUT,
       .event_type = 30U,
       .priority = MT_EVENT_PRIO_LOW,
       .sender_id = 3U,
       .target_id = 300U,
       .i64_arg = 3,
       .f32_arg = 0.0f},
      {.source = MT_EVENT_SRC_SCRIPT,
       .event_type = 40U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 4U,
       .target_id = 400U,
       .i64_arg = 4,
       .f32_arg = 1.25f},
      {.source = MT_EVENT_SRC_TIMER,
       .event_type = 50U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 5U,
       .target_id = 500U,
       .i64_arg = 5,
       .f32_arg = 0.5f},
      {.source = MT_EVENT_SRC_CONTACT,
       .event_type = 60U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 6U,
       .target_id = 600U,
       .i64_arg = 6,
       .f32_arg = 0.25f},
      {.source = MT_EVENT_SRC_INPUT,
       .event_type = 70U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 7U,
       .target_id = 700U,
       .i64_arg = 7,
       .f32_arg = 0.0f},
      {.source = MT_EVENT_SRC_INPUT,
       .event_type = 71U,
       .priority = MT_EVENT_PRIO_NORMAL,
       .sender_id = 8U,
       .target_id = 701U,
       .i64_arg = 8,
       .f32_arg = 0.0f},
      {.source = MT_EVENT_SRC_C23,
       .event_type = 80U,
       .priority = MT_EVENT_PRIO_HIGH,
       .sender_id = 9U,
       .target_id = 800U,
       .i64_arg = 9,
       .f32_arg = 9.0f},
      {.source = MT_EVENT_SRC_TIMER,
       .event_type = 90U,
       .priority = MT_EVENT_PRIO_CRITICAL,
       .sender_id = 10U,
       .target_id = 900U,
       .i64_arg = 10,
       .f32_arg = 10.0f},
  };
  for (size_t i = 0U; i < sizeof(specs) / sizeof(specs[0]); ++i) {
    uint64_t seq = 0U;
    CHECK(mt_event_queue_push(q, &specs[i], &seq) == MT_SUCCESS);
    CHECK(seq == (uint64_t)(i + 1U));
  }
}

static void test_deterministic_ordering_and_hash(void) {
  MtEventQueue qa;
  MtEventQueue qb;
  CHECK(mt_event_queue_init(&qa, mt_event_queue_config_default()) ==
        MT_SUCCESS);
  CHECK(mt_event_queue_init(&qb, mt_event_queue_config_default()) ==
        MT_SUCCESS);

  push_ordered_fixture(&qa);
  push_ordered_fixture(&qb);
  CHECK(mt_event_queue_hash(&qa) == mt_event_queue_hash(&qb));

  TraceCollector ca = {0};
  TraceCollector cb = {0};
  MtEventStepReport ra = {0};
  MtEventStepReport rb = {0};
  CHECK(mt_event_queue_step(&qa, collect_handler, &ca, &ra) == MT_SUCCESS);
  CHECK(mt_event_queue_step(&qb, collect_handler, &cb, &rb) == MT_SUCCESS);

  CHECK(ra.step_index == 0U);
  CHECK(!ra.halted);
  CHECK(ra.halt_reason == MT_EVENT_DIAG_NONE);
  CHECK(ra.dispatched == 10U);
  CHECK(ra.pending_remaining == 0U);
  CHECK(ra.diag_count == 0U);
  CHECK(qa.step_index == 1U);
  CHECK(ca.count == 10U);

  /* Expected order: CRITICAL(90), HIGH(80), NORMAL[INPUT(70), INPUT(71),
   * CONTACT(60), TIMER(50), SCRIPT(40), C23(20), VAR_CHANGED(10)], LOW(30). */
  const uint32_t expected_types[10] = {90U, 80U, 70U, 71U, 60U,
                                       50U, 40U, 20U, 10U, 30U};
  for (size_t i = 0U; i < 10U; ++i)
    CHECK(ca.log[i].event_type == expected_types[i]);

  /* -0.0f was canonicalized to +0.0f. */
  CHECK(float_bits(ca.log[8].f32_arg) == float_bits(0.0f));

  /* Determinism across independent runs. */
  CHECK(ra.step_trace_hash == rb.step_trace_hash);
  CHECK(ra.queue_hash == rb.queue_hash);
  CHECK(qa.trace_hash == qb.trace_hash);
  CHECK(mt_event_queue_hash(&qa) == mt_event_queue_hash(&qb));

  /* Distinct input produces distinct digest. */
  MtEventQueue qc;
  CHECK(mt_event_queue_init(&qc, mt_event_queue_config_default()) ==
        MT_SUCCESS);
  const MtEventSpec diff_ev = {.source = MT_EVENT_SRC_INPUT,
                               .event_type = 70U,
                               .priority = MT_EVENT_PRIO_NORMAL,
                               .i64_arg = 777};
  CHECK(mt_event_queue_push(&qc, &diff_ev, nullptr) == MT_SUCCESS);
  MtEventStepReport rc = {0};
  CHECK(mt_event_queue_step(&qc, noop_handler, nullptr, &rc) == MT_SUCCESS);
  CHECK(rc.step_trace_hash != ra.step_trace_hash);
  CHECK(qc.trace_hash != qa.trace_hash);
}

static void test_var_store_integration(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t id_score = 0U;
  uint64_t id_alive = 0U;
  uint64_t id_speed = 0U;
  uint64_t id_label = 0U;
  MtVarValue str_init;
  CHECK(mt_var_value_string("Ready", &str_init) == MT_SUCCESS);

  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .owner_node_id = 0U,
                                   .name = "score",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(0),
                                   .persistent = true},
                      &id_score) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .owner_node_id = 0U,
                                   .name = "alive",
                                   .type = MT_VAR_BOOL,
                                   .initial_value = mt_var_value_bool(true),
                                   .persistent = false},
                      &id_alive) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_NODE,
                                   .owner_node_id = 42U,
                                   .name = "speed",
                                   .type = MT_VAR_FLOAT,
                                   .initial_value = mt_var_value_float(0.0f),
                                   .persistent = false},
                      &id_speed) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_NODE,
                                   .owner_node_id = 42U,
                                   .name = "label",
                                   .type = MT_VAR_STRING,
                                   .initial_value = str_init,
                                   .persistent = false},
                      &id_label) == MT_SUCCESS);

  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, mt_event_queue_config_default()) == MT_SUCCESS);

  /* No-op writes emit no VAR_CHANGED event (including -0.0f == +0.0f). */
  bool changed = true;
  CHECK(
      mt_event_queue_var_set(&q, &store,
                             &(MtEventVarWrite){.var_id = id_score,
                                                .value = mt_var_value_int64(0)},
                             &changed) == MT_SUCCESS);
  CHECK(!changed);
  CHECK(q.pending_count == 0U);

  changed = true;
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = id_speed,
                               .value = mt_var_value_float(-0.0f)},
            &changed) == MT_SUCCESS);
  CHECK(!changed);
  CHECK(q.pending_count == 0U);

  /* Invalid writes leave both store and queue unchanged. */
  MtVarStore store_snap = store;
  MtEventQueue q_snap = q;
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = 999U, .value = mt_var_value_int64(5)},
            &changed) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = id_score,
                               .value = mt_var_value_bool(false)},
            &changed) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = id_speed,
                               .value = mt_var_value_float(NAN)},
            &changed) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(
      mt_event_queue_var_set(nullptr, &store,
                             &(MtEventVarWrite){.var_id = id_score,
                                                .value = mt_var_value_int64(1)},
                             nullptr) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(
      mt_event_queue_var_set(&q, nullptr,
                             &(MtEventVarWrite){.var_id = id_score,
                                                .value = mt_var_value_int64(1)},
                             nullptr) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_var_set(&q, &store, nullptr, nullptr) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(
      (ByteSpanPair){.lhs = &store, .rhs = &store_snap, .len = sizeof(store)}));
  CHECK(
      bytes_equal((ByteSpanPair){.lhs = &q, .rhs = &q_snap, .len = sizeof(q)}));

  /* Real mutations across all 4 types emit VAR_CHANGED events. */
  MtVarValue str_go;
  CHECK(mt_var_value_string("Go!", &str_go) == MT_SUCCESS);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = id_score,
                               .value = mt_var_value_int64(150),
                               .priority = MT_EVENT_PRIO_HIGH,
                               .flags = 7U},
            &changed) == MT_SUCCESS);
  CHECK(changed);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = id_alive,
                               .value = mt_var_value_bool(false)},
            &changed) == MT_SUCCESS);
  CHECK(changed);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = id_speed,
                               .value = mt_var_value_float(4.5f)},
            &changed) == MT_SUCCESS);
  CHECK(changed);
  CHECK(mt_event_queue_var_set(&q, &store,
                               &(MtEventVarWrite){.var_id = id_label,
                                                  .value = str_go,
                                                  .event_type = 55U},
                               &changed) == MT_SUCCESS);
  CHECK(changed);

  /* Explicit emit helper + invalid ID rejection. */
  uint64_t explicit_seq = 0U;
  CHECK(mt_event_queue_push_var_changed(
            &q, &store, &(MtEventVarEmitSpec){.var_id = 777U}, &explicit_seq) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_push_var_changed(
            &q, &store,
            &(MtEventVarEmitSpec){.var_id = id_score,
                                  .priority = MT_EVENT_PRIO_LOW,
                                  .event_type = 99U},
            &explicit_seq) == MT_SUCCESS);
  CHECK(explicit_seq == 5U);

  TraceCollector col = {0};
  MtEventStepReport rep = {0};
  CHECK(mt_event_queue_step(&q, collect_handler, &col, &rep) == MT_SUCCESS);
  CHECK(rep.dispatched == 5U);
  CHECK(col.count == 5U);

  /* score (HIGH) runs first. */
  CHECK(col.log[0].source == MT_EVENT_SRC_VAR_CHANGED);
  CHECK(col.log[0].event_type == (uint32_t)MT_EVENT_TYPE_VAR_CHANGED);
  CHECK(col.log[0].target_id == id_score);
  CHECK(col.log[0].sender_id == 0U);
  CHECK(col.log[0].i64_arg == 150);
  CHECK(col.log[0].var_scope == MT_VAR_SCOPE_PROJECT);
  CHECK(col.log[0].var_type == MT_VAR_INT64);
  CHECK(col.log[0].var_change_counter == 1U);
  CHECK(col.log[0].flags == 7U);

  /* alive (NORMAL). */
  CHECK(col.log[1].target_id == id_alive);
  CHECK(col.log[1].i64_arg == 0);
  CHECK(col.log[1].var_scope == MT_VAR_SCOPE_SCENE);
  CHECK(col.log[1].var_type == MT_VAR_BOOL);

  /* speed (NORMAL, NODE 42). */
  CHECK(col.log[2].target_id == id_speed);
  CHECK(col.log[2].sender_id == 42U);
  CHECK(col.log[2].f32_arg == 4.5f);
  CHECK(col.log[2].var_scope == MT_VAR_SCOPE_NODE);
  CHECK(col.log[2].var_type == MT_VAR_FLOAT);

  /* label (NORMAL, custom type 55). */
  CHECK(col.log[3].target_id == id_label);
  CHECK(col.log[3].event_type == 55U);
  CHECK(col.log[3].var_type == MT_VAR_STRING);

  /* explicit emit (LOW, type 99). */
  CHECK(col.log[4].target_id == id_score);
  CHECK(col.log[4].event_type == 99U);
  CHECK(col.log[4].seq == explicit_seq);
}

typedef struct {
  MtVarStore *store;
  uint64_t score_id;
  TraceCollector trace;
  MtResult reentrant_step_res;
  MtResult reentrant_recover_res;
} ChainCtx;

static void chain_handler(MtEventQueue *queue, const MtEventRecord *ev,
                          void *user_data) {
  ChainCtx *ctx = (ChainCtx *)user_data;
  if (ctx->trace.count < 128U)
    ctx->trace.log[ctx->trace.count++] = *ev;

  /* Verify re-entrant step/recover calls are cleanly rejected. */
  if (ev->seq == 1U) {
    ctx->reentrant_step_res =
        mt_event_queue_step(queue, noop_handler, nullptr, nullptr);
    ctx->reentrant_recover_res = mt_event_queue_recover_step(queue);
  }

  /* Acyclic chain: INPUT(1) -> SCRIPT(2) -> VAR_CHANGED(score) -> C23(3). */
  if (ev->source == MT_EVENT_SRC_INPUT && ev->event_type == 1U) {
    CHECK(mt_event_queue_push(queue,
                              &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                             .event_type = 2U,
                                             .target_id = ev->target_id,
                                             .priority = MT_EVENT_PRIO_NORMAL},
                              nullptr) == MT_SUCCESS);
  } else if (ev->source == MT_EVENT_SRC_SCRIPT && ev->event_type == 2U) {
    const MtVarEntry *cur = mt_var_get(ctx->store, ctx->score_id);
    CHECK(cur != nullptr);
    bool changed = false;
    CHECK(mt_event_queue_var_set(
              queue, ctx->store,
              &(MtEventVarWrite){.var_id = ctx->score_id,
                                 .value = mt_var_value_int64(
                                     cur->current_value.as_int64 + 10)},
              &changed) == MT_SUCCESS);
    CHECK(changed);
  } else if (ev->source == MT_EVENT_SRC_VAR_CHANGED &&
             ev->target_id == ctx->score_id) {
    CHECK(mt_event_queue_push(queue,
                              &(MtEventSpec){.source = MT_EVENT_SRC_C23,
                                             .event_type = 3U,
                                             .target_id = 7U,
                                             .i64_arg = ev->i64_arg},
                              nullptr) == MT_SUCCESS);
  }
}

static void test_multistep_and_acyclic_chains(void) {
  MtVarStore store;
  mt_var_store_init(&store);
  uint64_t score_id = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .owner_node_id = 0U,
                                   .name = "score",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(0)},
                      &score_id) == MT_SUCCESS);

  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, mt_event_queue_config_default()) == MT_SUCCESS);

  /* Step 0: empty step advances cleanly. */
  MtEventStepReport r0 = {0};
  CHECK(mt_event_queue_step(&q, noop_handler, nullptr, &r0) == MT_SUCCESS);
  CHECK(r0.step_index == 0U);
  CHECK(r0.dispatched == 0U);
  CHECK(!r0.halted);
  CHECK(q.step_index == 1U);

  /* Step 1: two independent top-level INPUT(1) events must NOT false-trigger
   * cycle detection. */
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_INPUT,
                                           .event_type = 1U,
                                           .target_id = 10U},
                            nullptr) == MT_SUCCESS);
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_INPUT,
                                           .event_type = 1U,
                                           .target_id = 10U},
                            nullptr) == MT_SUCCESS);

  ChainCtx ctx = {.store = &store,
                  .score_id = score_id,
                  .reentrant_step_res = MT_SUCCESS,
                  .reentrant_recover_res = MT_SUCCESS};
  MtEventStepReport r1 = {0};
  CHECK(mt_event_queue_step(&q, chain_handler, &ctx, &r1) == MT_SUCCESS);
  CHECK(ctx.reentrant_step_res == MT_ERROR_INVALID_ARGUMENT);
  CHECK(ctx.reentrant_recover_res == MT_ERROR_INVALID_ARGUMENT);
  CHECK(r1.step_index == 1U);
  CHECK(!r1.halted);
  CHECK(r1.dispatched == 8U); /* 2x (INPUT -> SCRIPT -> VAR_CHANGED -> C23) */
  CHECK(ctx.trace.count == 8U);
  CHECK(q.step_index == 2U);

  /* Verify causal depths 0 -> 1 -> 2 -> 3 and parent_seq linkage. */
  CHECK(ctx.trace.log[0].source == MT_EVENT_SRC_INPUT);
  CHECK(ctx.trace.log[0].depth == 0U);
  CHECK(ctx.trace.log[0].parent_seq == 0U);
  CHECK(ctx.trace.log[1].source == MT_EVENT_SRC_INPUT);
  CHECK(ctx.trace.log[1].depth == 0U);
  CHECK(ctx.trace.log[2].source == MT_EVENT_SRC_SCRIPT);
  CHECK(ctx.trace.log[2].depth == 1U);
  CHECK(ctx.trace.log[2].parent_seq == ctx.trace.log[0].seq);

  const MtVarEntry *final_score = mt_var_get(&store, score_id);
  CHECK(final_score != nullptr);
  CHECK(final_score->current_value.as_int64 == 20);
}

typedef struct {
  MtBusEvent received[16];
  size_t count;
} BusCollector;

static void bus_collect_handler(MtBusEvent ev, void *user_data) {
  BusCollector *col = (BusCollector *)user_data;
  if (col && col->count < 16U)
    col->received[col->count++] = ev;
}

static void test_event_bus_bridge_and_ingest(void) {
  MtEventBus bus;
  mt_event_bus_init(&bus);

  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, (MtEventQueueConfig){.capacity = 4U,
                                                     .max_events_per_step = 16U,
                                                     .max_chain_depth = 4U}) ==
        MT_SUCCESS);

  /* Bridge subscribe path (MtEventBus -> MtEventQueue). */
  MtEventBusBridge bridge;
  CHECK(mt_event_queue_bridge_init(
            nullptr, &q, (MtEventBusIngestSpec){.source = MT_EVENT_SRC_C23}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_bridge_init(
            &bridge, nullptr,
            (MtEventBusIngestSpec){.source = MT_EVENT_SRC_C23}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(
      mt_event_queue_bridge_init(
          &bridge, &q, (MtEventBusIngestSpec){.source = (MtEventSource)99U}) ==
      MT_ERROR_INVALID_ARGUMENT);

  CHECK(mt_event_queue_bridge_init(
            &bridge, &q,
            (MtEventBusIngestSpec){.source = MT_EVENT_SRC_CONTACT,
                                   .priority = MT_EVENT_PRIO_HIGH,
                                   .flags = 3U}) == MT_SUCCESS);
  CHECK(mt_event_queue_bridge_subscribe(nullptr, &bridge, MT_EVENT_TYPE_ANY) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_bridge_subscribe(&bus, nullptr, MT_EVENT_TYPE_ANY) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_event_queue_bridge_subscribe(&bus, &bridge, 10U) == MT_SUCCESS);

  CHECK(mt_event_bus_publish(&bus, (MtBusEvent){.type = 10U,
                                                .sender_id = 5U,
                                                .i32_arg = -12,
                                                .f32_arg = 3.5f}) ==
        MT_SUCCESS);
  CHECK(mt_event_bus_publish(&bus, (MtBusEvent){.type = 20U,
                                                .sender_id = 6U,
                                                .i32_arg = 99,
                                                .f32_arg = 1.0f}) ==
        MT_SUCCESS);
  size_t bus_dispatched = 0U;
  CHECK(mt_event_bus_dispatch(&bus, &bus_dispatched) == MT_SUCCESS);
  CHECK(bus_dispatched == 2U);
  CHECK(bridge.accepted == 1U);
  CHECK(bridge.rejected == 0U);
  CHECK(bridge.last_result == MT_SUCCESS);
  CHECK(q.pending_count == 1U);

  TraceCollector col = {0};
  MtEventStepReport rep = {0};
  CHECK(mt_event_queue_step(&q, collect_handler, &col, &rep) == MT_SUCCESS);
  CHECK(col.count == 1U);
  CHECK(col.log[0].source == MT_EVENT_SRC_CONTACT);
  CHECK(col.log[0].event_type == 10U);
  CHECK(col.log[0].sender_id == 5U);
  CHECK(col.log[0].i64_arg == -12);
  CHECK(col.log[0].f32_arg == 3.5f);
  CHECK(col.log[0].flags == 3U);

  /* Ordered Queue -> MtEventBus publish path + lossy conversion rejection. */
  MtEventBus out_bus;
  mt_event_bus_init(&out_bus);
  BusCollector bcol = {0};
  CHECK(mt_event_bus_subscribe(
            &out_bus, (MtEventSubSpec){.event_type = MT_EVENT_TYPE_ANY,
                                       .handler = bus_collect_handler,
                                       .user_data = &bcol}) == MT_SUCCESS);

  CHECK(mt_event_queue_publish_bus(&out_bus, &col.log[0]) == MT_SUCCESS);
  CHECK(mt_event_bus_dispatch(&out_bus, nullptr) == MT_SUCCESS);
  CHECK(bcol.count == 1U);
  CHECK(bcol.received[0].type == 10U);
  CHECK(bcol.received[0].sender_id == 5U);
  CHECK(bcol.received[0].i32_arg == -12);
  CHECK(bcol.received[0].f32_arg == 3.5f);

  MtEventRecord bad_rec = col.log[0];
  bad_rec.sender_id = (uint64_t)UINT32_MAX + 1ULL;
  CHECK(mt_event_queue_publish_bus(&out_bus, &bad_rec) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad_rec = col.log[0];
  bad_rec.i64_arg = (int64_t)INT32_MAX + 1LL;
  CHECK(mt_event_queue_publish_bus(&out_bus, &bad_rec) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad_rec = col.log[0];
  bad_rec.i64_arg = (int64_t)INT32_MIN - 1LL;
  CHECK(mt_event_queue_publish_bus(&out_bus, &bad_rec) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad_rec = col.log[0];
  bad_rec.f32_arg = NAN;
  CHECK(mt_event_queue_publish_bus(&out_bus, &bad_rec) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(out_bus.queue_count == 0U);

  /* Direct ingest: NaN in bus rejected atomically before modifying bus/queue.
   */
  MtEventBus bad_bus;
  mt_event_bus_init(&bad_bus);
  CHECK(mt_event_bus_publish(
            &bad_bus, (MtBusEvent){.type = 1U, .f32_arg = 1.0f}) == MT_SUCCESS);
  CHECK(mt_event_bus_publish(
            &bad_bus, (MtBusEvent){.type = 2U, .f32_arg = NAN}) == MT_SUCCESS);
  MtEventQueue q_snap = q;
  CHECK(mt_event_queue_ingest_bus(
            &q, &bad_bus, (MtEventBusIngestSpec){.source = MT_EVENT_SRC_INPUT},
            nullptr) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bad_bus.queue_count == 2U);
  CHECK(
      bytes_equal((ByteSpanPair){.lhs = &q, .rhs = &q_snap, .len = sizeof(q)}));

  /* Direct ingest hitting queue capacity overflow preserves un-ingested bus
   * events at front of bus->queue and records OVERFLOW diagnostic. */
  MtEventBus big_bus;
  mt_event_bus_init(&big_bus);
  for (uint32_t i = 1U; i <= 6U; ++i) {
    CHECK(mt_event_bus_publish(&big_bus, (MtBusEvent){.type = i,
                                                      .sender_id = i,
                                                      .i32_arg = (int32_t)i,
                                                      .f32_arg = 0.0f}) ==
          MT_SUCCESS);
  }
  size_t ingested = 0U;
  CHECK(mt_event_queue_ingest_bus(
            &q, &big_bus, (MtEventBusIngestSpec){.source = MT_EVENT_SRC_TIMER},
            &ingested) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(ingested == 4U);
  CHECK(q.pending_count == 4U);
  CHECK(q.step_halted);
  CHECK(q.halt_reason == MT_EVENT_DIAG_OVERFLOW);
  CHECK(big_bus.queue_count == 2U);
  CHECK(big_bus.queue[0].type == 5U);
  CHECK(big_bus.queue[1].type == 6U);
}

static void overflow_retrigger_handler(MtEventQueue *queue,
                                       const MtEventRecord *ev,
                                       void *user_data) {
  size_t *dispatched = (size_t *)user_data;
  ++(*dispatched);
  if (ev->event_type == 1U) {
    /* Capacity is 3; pushing 4 distinct events triggers mid-step OVERFLOW. */
    for (uint32_t t = 10U; t < 14U; ++t) {
      const MtResult r = mt_event_queue_push(
          queue, &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT, .event_type = t},
          nullptr);
      if (t < 13U)
        CHECK(r == MT_SUCCESS);
      else
        CHECK(r == MT_ERROR_OUT_OF_MEMORY);
    }
  }
}

static void test_overflow_halt_preservation_and_recovery(void) {
  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, (MtEventQueueConfig){.capacity = 3U,
                                                     .max_events_per_step = 16U,
                                                     .max_chain_depth = 4U}) ==
        MT_SUCCESS);

  /* Fill to capacity = 3. */
  for (uint32_t i = 1U; i <= 3U; ++i) {
    CHECK(mt_event_queue_push(&q,
                              &(MtEventSpec){.source = MT_EVENT_SRC_INPUT,
                                             .event_type = i,
                                             .i64_arg = (int64_t)i * 10},
                              nullptr) == MT_SUCCESS);
  }
  const uint64_t next_seq_before = q.next_seq;
  MtEventRecord saved[3];
  for (size_t i = 0U; i < 3U; ++i)
    saved[i] = *mt_event_queue_pending_at(&q, i);

  /* 4th push overflows cleanly without corrupting existing 3 events. */
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_TIMER,
                                           .event_type = 99U,
                                           .sender_id = 77U,
                                           .target_id = 88U},
                            nullptr) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(q.step_halted);
  CHECK(q.halt_reason == MT_EVENT_DIAG_OVERFLOW);
  CHECK(q.pending_count == 3U);
  CHECK(q.next_seq == next_seq_before);
  for (size_t i = 0U; i < 3U; ++i) {
    const MtEventRecord *cur = mt_event_queue_pending_at(&q, i);
    CHECK(cur != nullptr);
    CHECK(bytes_equal(
        (ByteSpanPair){.lhs = cur, .rhs = &saved[i], .len = sizeof(saved[i])}));
  }

  const MtEventDiag *d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->kind == MT_EVENT_DIAG_OVERFLOW);
  CHECK(d->step_index == 0U);
  CHECK(d->trigger_seq == 0U);
  CHECK(d->source == MT_EVENT_SRC_TIMER);
  CHECK(d->event_type == 99U);
  CHECK(d->sender_id == 77U);
  CHECK(d->target_id == 88U);
  CHECK(d->queue_count == 3U);
  CHECK(d->limit == 3U);

  /* Stepping the overflowed step halts immediately with 0 dispatches. */
  size_t ran = 0U;
  MtEventStepReport rep = {0};
  CHECK(mt_event_queue_step(&q, overflow_retrigger_handler, &ran, &rep) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(ran == 0U);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_OVERFLOW);
  CHECK(rep.dispatched == 0U);
  CHECK(rep.pending_remaining == 3U);
  CHECK(rep.diag_count == 1U);
  CHECK(q.step_index == 0U);

  /* Recover advances to step 1 and clears halted state while keeping diag log.
   */
  CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  CHECK(!q.step_halted);
  CHECK(q.halt_reason == MT_EVENT_DIAG_NONE);
  CHECK(q.pending_count == 0U);
  CHECK(q.step_index == 1U);
  CHECK(q.diag_total == 1U);

  /* Mid-step overflow during re-trigger stops in the same step. */
  CHECK(mt_event_queue_push(
            &q, &(MtEventSpec){.source = MT_EVENT_SRC_INPUT, .event_type = 1U},
            nullptr) == MT_SUCCESS);
  ran = 0U;
  CHECK(mt_event_queue_step(&q, overflow_retrigger_handler, &ran, &rep) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(ran == 1U);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_OVERFLOW);
  CHECK(rep.pending_remaining == 3U);
  CHECK(q.step_index == 1U);
  d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->kind == MT_EVENT_DIAG_OVERFLOW);
  CHECK(d->trigger_seq == 4U);
  CHECK(d->event_type == 13U);

  /* mt_event_queue_var_set rolls back MtVarStore on overflow. */
  CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  MtVarStore store;
  mt_var_store_init(&store);
  uint64_t vid = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .owner_node_id = 0U,
                                   .name = "hp",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(100)},
                      &vid) == MT_SUCCESS);
  for (uint32_t i = 1U; i <= 3U; ++i) {
    CHECK(mt_event_queue_push(
              &q, &(MtEventSpec){.source = MT_EVENT_SRC_INPUT, .event_type = i},
              nullptr) == MT_SUCCESS);
  }
  const MtVarStore store_before = store;
  const uint64_t store_hash_before = mt_var_store_hash(&store);
  bool changed = true;
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = vid, .value = mt_var_value_int64(50)},
            &changed) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(q.step_halted);
  CHECK(q.halt_reason == MT_EVENT_DIAG_OVERFLOW);
  CHECK(bytes_equal((ByteSpanPair){
      .lhs = &store, .rhs = &store_before, .len = sizeof(store)}));
  CHECK(mt_var_store_hash(&store) == store_hash_before);
}

typedef struct {
  int mode; /* 0 = A->A, 1 = A->B->A, 2 = A->B->C->A */
  size_t calls;
  uint64_t a_seq;
  uint64_t b_seq;
  uint64_t c_seq;
  MtResult last_push;
} LoopCtx;

static void loop_handler(MtEventQueue *queue, const MtEventRecord *ev,
                         void *user_data) {
  LoopCtx *ctx = (LoopCtx *)user_data;
  ++ctx->calls;

  if (ctx->mode == 0 && ev->event_type == 1U) {
    ctx->a_seq = ev->seq;
    ctx->last_push = mt_event_queue_push(
        queue,
        &(MtEventSpec){
            .source = MT_EVENT_SRC_SCRIPT, .event_type = 1U, .target_id = 10U},
        nullptr);
  } else if (ctx->mode == 1) {
    if (ev->event_type == 1U) {
      ctx->a_seq = ev->seq;
      ctx->last_push = mt_event_queue_push(
          queue,
          &(MtEventSpec){
              .source = MT_EVENT_SRC_C23, .event_type = 2U, .target_id = 20U},
          nullptr);
    } else if (ev->event_type == 2U) {
      ctx->b_seq = ev->seq;
      ctx->last_push =
          mt_event_queue_push(queue,
                              &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                             .event_type = 1U,
                                             .target_id = 10U},
                              nullptr);
    }
  } else if (ctx->mode == 2) {
    if (ev->source == MT_EVENT_SRC_INPUT && ev->event_type == 1U) {
      ctx->a_seq = ev->seq;
      ctx->last_push =
          mt_event_queue_push(queue,
                              &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                             .event_type = 2U,
                                             .target_id = 10U},
                              nullptr);
    } else if (ev->source == MT_EVENT_SRC_SCRIPT && ev->event_type == 2U) {
      ctx->b_seq = ev->seq;
      ctx->last_push = mt_event_queue_push(
          queue,
          &(MtEventSpec){
              .source = MT_EVENT_SRC_C23, .event_type = 3U, .target_id = 10U},
          nullptr);
    } else if (ev->source == MT_EVENT_SRC_C23 && ev->event_type == 3U) {
      ctx->c_seq = ev->seq;
      ctx->last_push = mt_event_queue_push(
          queue,
          &(MtEventSpec){
              .source = MT_EVENT_SRC_INPUT, .event_type = 1U, .target_id = 10U},
          nullptr);
    }
  }
}

typedef struct {
  MtVarStore *store;
  uint64_t var_a;
  uint64_t var_b;
  bool mutual;
  MtResult last_res;
  size_t calls;
} VarLoopCtx;

static void var_loop_handler(MtEventQueue *queue, const MtEventRecord *ev,
                             void *user_data) {
  VarLoopCtx *ctx = (VarLoopCtx *)user_data;
  ++ctx->calls;
  if (ev->source != MT_EVENT_SRC_VAR_CHANGED)
    return;
  if (!ctx->mutual && ev->target_id == ctx->var_a) {
    const MtVarEntry *e = mt_var_get(ctx->store, ctx->var_a);
    CHECK(e != nullptr);
    ctx->last_res = mt_event_queue_var_set(
        queue, ctx->store,
        &(MtEventVarWrite){
            .var_id = ctx->var_a,
            .value = mt_var_value_int64(e->current_value.as_int64 + 1)},
        nullptr);
  } else if (ctx->mutual) {
    const uint64_t next_id =
        ev->target_id == ctx->var_a ? ctx->var_b : ctx->var_a;
    const MtVarEntry *e = mt_var_get(ctx->store, next_id);
    CHECK(e != nullptr);
    ctx->last_res = mt_event_queue_var_set(
        queue, ctx->store,
        &(MtEventVarWrite){
            .var_id = next_id,
            .value = mt_var_value_int64(e->current_value.as_int64 + 1)},
        nullptr);
  }
}

static void test_direct_and_indirect_loops(void) {
  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, mt_event_queue_config_default()) == MT_SUCCESS);

  /* Direct A -> A self-loop halts immediately before trailing bystander event.
   */
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                           .event_type = 1U,
                                           .target_id = 10U},
                            nullptr) == MT_SUCCESS);
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_C23,
                                           .event_type = 99U,
                                           .priority = MT_EVENT_PRIO_LOW},
                            nullptr) == MT_SUCCESS);

  LoopCtx ctx0 = {.mode = 0};
  MtEventStepReport rep = {0};
  CHECK(mt_event_queue_step(&q, loop_handler, &ctx0, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(ctx0.calls == 1U);
  CHECK(ctx0.last_push == MT_ERROR_INTERNAL);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_LOOP);
  CHECK(rep.pending_remaining == 1U); /* Bystander event NOT executed. */
  const MtEventDiag *d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->kind == MT_EVENT_DIAG_LOOP);
  CHECK(d->trigger_seq == ctx0.a_seq);
  CHECK(d->cycle_origin_seq == ctx0.a_seq);
  CHECK(d->depth == 1U);

  /* Indirect A -> B -> A loop. */
  CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                           .event_type = 1U,
                                           .target_id = 10U},
                            nullptr) == MT_SUCCESS);
  LoopCtx ctx1 = {.mode = 1};
  CHECK(mt_event_queue_step(&q, loop_handler, &ctx1, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(ctx1.calls == 2U);
  CHECK(ctx1.last_push == MT_ERROR_INTERNAL);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_LOOP);
  d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->kind == MT_EVENT_DIAG_LOOP);
  CHECK(d->trigger_seq == ctx1.b_seq);
  CHECK(d->cycle_origin_seq == ctx1.a_seq);
  CHECK(d->depth == 2U);

  /* Indirect 3-hop A -> B -> C -> A loop across sources. */
  CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_INPUT,
                                           .event_type = 1U,
                                           .target_id = 10U},
                            nullptr) == MT_SUCCESS);
  LoopCtx ctx2 = {.mode = 2};
  CHECK(mt_event_queue_step(&q, loop_handler, &ctx2, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(ctx2.calls == 3U);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_LOOP);
  d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->trigger_seq == ctx2.c_seq);
  CHECK(d->cycle_origin_seq == ctx2.a_seq);
  CHECK(d->depth == 3U);

  /* Variable self-loop and mutual loop roll back cyclic store write. */
  MtVarStore store;
  mt_var_store_init(&store);
  uint64_t va = 0U;
  uint64_t vb = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .owner_node_id = 0U,
                                   .name = "var_a",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(0)},
                      &va) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .owner_node_id = 0U,
                                   .name = "var_b",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(0)},
                      &vb) == MT_SUCCESS);

  CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = va, .value = mt_var_value_int64(1)},
            nullptr) == MT_SUCCESS);
  VarLoopCtx vl0 = {.store = &store, .var_a = va, .var_b = vb, .mutual = false};
  CHECK(mt_event_queue_step(&q, var_loop_handler, &vl0, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(vl0.calls == 1U);
  CHECK(vl0.last_res == MT_ERROR_INTERNAL);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_LOOP);
  /* Cyclic increment from 1 -> 2 was rolled back! */
  CHECK(mt_var_get(&store, va)->current_value.as_int64 == 1);
  CHECK(mt_var_get(&store, va)->change_counter == 1U);

  /* Mutual loop: var_a(2) -> var_b(1) -> var_a(3 rolled back). */
  CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  CHECK(mt_event_queue_var_set(
            &q, &store,
            &(MtEventVarWrite){.var_id = va, .value = mt_var_value_int64(2)},
            nullptr) == MT_SUCCESS);
  VarLoopCtx vl1 = {.store = &store, .var_a = va, .var_b = vb, .mutual = true};
  CHECK(mt_event_queue_step(&q, var_loop_handler, &vl1, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(vl1.calls == 2U);
  CHECK(vl1.last_res == MT_ERROR_INTERNAL);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_LOOP);
  CHECK(mt_var_get(&store, va)->current_value.as_int64 == 2);
  CHECK(mt_var_get(&store, vb)->current_value.as_int64 == 1);
}

static void depth_chain_handler(MtEventQueue *queue, const MtEventRecord *ev,
                                void *user_data) {
  MtResult *last = (MtResult *)user_data;
  *last = mt_event_queue_push(queue,
                              &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                             .event_type = ev->event_type + 1U,
                                             .target_id = ev->target_id + 1U},
                              nullptr);
}

static void test_quota_depth_and_diag_ring(void) {
  /* Per-step quota guard. */
  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, (MtEventQueueConfig){.capacity = 16U,
                                                     .max_events_per_step = 4U,
                                                     .max_chain_depth = 8U}) ==
        MT_SUCCESS);
  for (uint32_t i = 1U; i <= 6U; ++i) {
    CHECK(mt_event_queue_push(
              &q, &(MtEventSpec){.source = MT_EVENT_SRC_TIMER, .event_type = i},
              nullptr) == MT_SUCCESS);
  }
  TraceCollector col = {0};
  MtEventStepReport rep = {0};
  CHECK(mt_event_queue_step(&q, collect_handler, &col, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_QUOTA);
  CHECK(rep.dispatched == 4U);
  CHECK(rep.pending_remaining == 2U);
  CHECK(col.count == 4U);
  const MtEventDiag *d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->kind == MT_EVENT_DIAG_QUOTA);
  CHECK(d->limit == 4U);
  CHECK(d->event_type == 5U);

  /* Chain depth guard (max_chain_depth = 3; depth 4 halts cleanly). */
  CHECK(mt_event_queue_init(&q, (MtEventQueueConfig){.capacity = 16U,
                                                     .max_events_per_step = 32U,
                                                     .max_chain_depth = 3U}) ==
        MT_SUCCESS);
  CHECK(mt_event_queue_push(&q,
                            &(MtEventSpec){.source = MT_EVENT_SRC_SCRIPT,
                                           .event_type = 1U,
                                           .target_id = 1U},
                            nullptr) == MT_SUCCESS);
  MtResult last_push = MT_SUCCESS;
  CHECK(mt_event_queue_step(&q, depth_chain_handler, &last_push, &rep) ==
        MT_ERROR_INTERNAL);
  CHECK(last_push == MT_ERROR_INTERNAL);
  CHECK(rep.halted);
  CHECK(rep.halt_reason == MT_EVENT_DIAG_CHAIN_DEPTH);
  CHECK(rep.dispatched ==
        4U); /* Depths 0, 1, 2, 3 dispatched; depth 4 denied. */
  d = mt_event_queue_last_diag(&q);
  CHECK(d != nullptr);
  CHECK(d->kind == MT_EVENT_DIAG_CHAIN_DEPTH);
  CHECK(d->depth == 4U);
  CHECK(d->limit == 3U);

  /* Diagnostic ring rollover past MT_EVENT_DIAG_MAX (32). */
  CHECK(mt_event_queue_init(&q, (MtEventQueueConfig){.capacity = 1U,
                                                     .max_events_per_step = 4U,
                                                     .max_chain_depth = 2U}) ==
        MT_SUCCESS);
  for (uint32_t step = 0U; step < 36U; ++step) {
    CHECK(mt_event_queue_push(
              &q,
              &(MtEventSpec){.source = MT_EVENT_SRC_INPUT, .event_type = 1U},
              nullptr) == MT_SUCCESS);
    CHECK(mt_event_queue_push(&q,
                              &(MtEventSpec){.source = MT_EVENT_SRC_INPUT,
                                             .event_type = step + 2U},
                              nullptr) == MT_ERROR_OUT_OF_MEMORY);
    CHECK(mt_event_queue_recover_step(&q) == MT_SUCCESS);
  }
  CHECK(q.step_index == 36U);
  CHECK(q.diag_total == 36U);
  CHECK(q.diag_count == (size_t)MT_EVENT_DIAG_MAX);
  CHECK(q.diag_dropped == 4U);
  const MtEventDiag *oldest = mt_event_queue_diag_at(&q, 0U);
  const MtEventDiag *newest = mt_event_queue_last_diag(&q);
  CHECK(oldest != nullptr && newest != nullptr);
  CHECK(oldest->step_index == 4U);
  CHECK(newest->step_index == 35U);
  CHECK(newest->event_type == 37U);

  mt_event_queue_clear_diagnostics(&q);
  CHECK(q.diag_count == 0U);
  CHECK(q.diag_dropped == 0U);
  CHECK(q.diag_total == 36U);
  CHECK(mt_event_queue_last_diag(&q) == nullptr);
}

int main(void) {
  test_init_and_invalid_args();
  test_deterministic_ordering_and_hash();
  test_var_store_integration();
  test_multistep_and_acyclic_chains();
  test_event_bus_bridge_and_ingest();
  test_overflow_halt_preservation_and_recovery();
  test_direct_and_indirect_loops();
  test_quota_depth_and_diag_ring();
  printf("EDITOR_EVENTS_OK cap=%u quota=%u depth=%u\n",
         (unsigned)MT_EVENT_QUEUE_MAX_CAPACITY,
         (unsigned)MT_EVENT_MAX_STEP_QUOTA, (unsigned)MT_EVENT_MAX_CHAIN_DEPTH);
  return 0;
}

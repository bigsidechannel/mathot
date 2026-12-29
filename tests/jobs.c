#include <mathot/mathot.h>
#include "check.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sched.h>
#endif

static void yield_cpu(void) {
#ifdef _WIN32
  SwitchToThread();
#else
  sched_yield();
#endif
}

static void increment(void *context) { ++*(unsigned *)context; }

static void invalid_and_empty(void) {
  MtJobQueue *queue = NULL;
  CHECK(mt_job_queue_create(1, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_job_queue_close(NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_job_queue_submit(NULL, increment, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_job_queue_destroy(NULL) == MT_SUCCESS);
  CHECK(mt_job_queue_create(1, &queue) == MT_SUCCESS);
  MtJobQueue *saved = queue;
  CHECK(mt_job_queue_create(0, &queue) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(queue == saved);
  CHECK(mt_job_queue_create(SIZE_MAX, &queue) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(queue == saved);
  CHECK(mt_job_queue_submit(queue, NULL, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_job_queue_destroy(queue) == MT_SUCCESS);
}

typedef struct {
  atomic_bool entered;
  atomic_bool release;
} Gate;

static void pause_worker(void *context) {
  Gate *gate = context;
  atomic_store(&gate->entered, true);
  while (!atomic_load(&gate->release))
    yield_cpu();
}

static void close_full(void) {
  Gate gate = {0};
  MtJobQueue *queue = NULL;
  unsigned accepted = 0, rejected = 0;
  CHECK(mt_job_queue_create(1, &queue) == MT_SUCCESS);
  CHECK(mt_job_queue_submit(queue, pause_worker, &gate) == MT_SUCCESS);
  while (!atomic_load(&gate.entered))
    yield_cpu();
  CHECK(mt_job_queue_submit(queue, increment, &accepted) == MT_SUCCESS);
  CHECK(mt_job_queue_submit(queue, increment, &rejected) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(mt_job_queue_close(queue) == MT_SUCCESS);
  CHECK(mt_job_queue_close(queue) == MT_SUCCESS);
  CHECK(mt_job_queue_submit(queue, increment, &rejected) ==
        MT_ERROR_INVALID_ARGUMENT);
  atomic_store(&gate.release, true);
  CHECK(mt_job_queue_destroy(queue) == MT_SUCCESS);
  CHECK(accepted == 1 && rejected == 0);
}

typedef struct {
  MtJobQueue *queue;
  unsigned count;
  atomic_bool closed;
} Nested;

static void submit_and_close(void *context) {
  Nested *n = context;
  CHECK(mt_job_queue_destroy(n->queue) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_job_queue_submit(n->queue, increment, &n->count) == MT_SUCCESS);
  CHECK(mt_job_queue_close(n->queue) == MT_SUCCESS);
  atomic_store(&n->closed, true);
}

static void close_from_callback(void) {
  Nested n = {0};
  CHECK(mt_job_queue_create(1, &n.queue) == MT_SUCCESS);
  CHECK(mt_job_queue_submit(n.queue, submit_and_close, &n) == MT_SUCCESS);
  while (!atomic_load(&n.closed))
    yield_cpu();
  CHECK(mt_job_queue_destroy(n.queue) == MT_SUCCESS);
  CHECK(n.count == 1);
}

enum { producer_count = 4, steady = 4096, attempts = steady + 128 };

typedef struct {
  unsigned *next;
  unsigned id;
  unsigned hits;
  bool accepted;
} Entry;

typedef struct {
  MtJobQueue *target;
  atomic_uint ready;
  atomic_bool start_close;
} Shared;

typedef struct {
  Shared *shared;
  unsigned next;
  Entry entries[attempts];
} Producer;

static void record(void *context) {
  Entry *entry = context;
  CHECK(*entry->next == entry->id);
  ++*entry->next;
  ++entry->hits;
}

static void produce(void *context) {
  Producer *producer = context;
  Shared *s = producer->shared;
  for (unsigned i = 0; i < attempts; ++i) {
    if (i == steady) {
      atomic_fetch_add(&s->ready, 1);
      while (!atomic_load(&s->start_close))
        yield_cpu();
    }
    Entry *entry = &producer->entries[i];
    entry->id = i;
    entry->next = &producer->next;
    MtResult result;
    do {
      result = mt_job_queue_submit(s->target, record, entry);
      if (result == MT_ERROR_OUT_OF_MEMORY)
        yield_cpu();
    } while (result == MT_ERROR_OUT_OF_MEMORY);
    if (result == MT_ERROR_INVALID_ARGUMENT) {
      CHECK(i >= steady);
      break;
    }
    CHECK(result == MT_SUCCESS);
    entry->accepted = true;
  }
}

static void concurrent_close(void) {
  Shared shared = {0};
  MtJobQueue *writers[producer_count] = {0};
  Producer *producers = calloc(producer_count, sizeof(*producers));
  CHECK(producers != NULL);
  CHECK(mt_job_queue_create(31, &shared.target) == MT_SUCCESS);
  for (unsigned i = 0; i < producer_count; ++i) {
    producers[i].shared = &shared;
    CHECK(mt_job_queue_create(1, &writers[i]) == MT_SUCCESS);
    CHECK(mt_job_queue_submit(writers[i], produce, &producers[i]) ==
          MT_SUCCESS);
  }
  while (atomic_load(&shared.ready) != producer_count)
    yield_cpu();
  atomic_store(&shared.start_close, true);
  CHECK(mt_job_queue_close(shared.target) == MT_SUCCESS);
  for (unsigned i = 0; i < producer_count; ++i)
    CHECK(mt_job_queue_destroy(writers[i]) == MT_SUCCESS);
  CHECK(mt_job_queue_destroy(shared.target) == MT_SUCCESS);
  unsigned accepted = 0;
  for (unsigned i = 0; i < producer_count; ++i) {
    CHECK(producers[i].next >= steady);
    for (unsigned k = 0; k < attempts; ++k) {
      const Entry *entry = &producers[i].entries[k];
      CHECK(entry->hits == (entry->accepted ? 1U : 0U));
      accepted += entry->accepted;
    }
  }
  printf("producers=%u accepted=%u duplicates=0 lost=0\n",
         (unsigned)producer_count, accepted);
  free(producers);
}

int main(void) {
  invalid_and_empty();
  close_full();
  close_from_callback();
  concurrent_close();
  return 0;
}

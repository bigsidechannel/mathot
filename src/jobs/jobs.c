#include <mathot/jobs.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef __EMSCRIPTEN__
struct MtJobQueue {
  bool closed;
};

MtResult mt_job_queue_create(size_t capacity, MtJobQueue **out) {
  if (!out || capacity == 0)
    return MT_ERROR_INVALID_ARGUMENT;
  MtJobQueue *q = calloc(1, sizeof *q);
  if (!q)
    return MT_ERROR_OUT_OF_MEMORY;
  *out = q;
  return MT_SUCCESS;
}

MtResult mt_job_queue_submit(MtJobQueue *q, MtJobFn run, void *context) {
  if (!q || !run)
    return MT_ERROR_INVALID_ARGUMENT;
  if (q->closed)
    return MT_ERROR_INVALID_ARGUMENT;
  run(context);
  return MT_SUCCESS;
}

MtResult mt_job_queue_close(MtJobQueue *q) {
  if (!q)
    return MT_ERROR_INVALID_ARGUMENT;
  q->closed = true;
  return MT_SUCCESS;
}

MtResult mt_job_queue_destroy(MtJobQueue *q) {
  free(q);
  return MT_SUCCESS;
}
#else

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#else
#include <pthread.h>
#endif

typedef struct {
  MtJobFn run;
  void *context;
} Job;

struct MtJobQueue {
#ifdef _WIN32
  SRWLOCK lock;
  CONDITION_VARIABLE ready;
  HANDLE worker;
#else
  pthread_mutex_t lock;
  pthread_cond_t ready;
  pthread_t worker;
#endif
  bool closed;
  size_t capacity;
  size_t head;
  size_t count;
  Job jobs[];
};

static _Thread_local MtJobQueue *current_queue;

static void lock_queue(MtJobQueue *q) {
#ifdef _WIN32
  AcquireSRWLockExclusive(&q->lock);
#else
  pthread_mutex_lock(&q->lock);
#endif
}

static void unlock_queue(MtJobQueue *q) {
#ifdef _WIN32
  ReleaseSRWLockExclusive(&q->lock);
#else
  pthread_mutex_unlock(&q->lock);
#endif
}

static void wake_worker(MtJobQueue *q) {
#ifdef _WIN32
  WakeConditionVariable(&q->ready);
#else
  pthread_cond_signal(&q->ready);
#endif
}

#ifdef _WIN32
static unsigned __stdcall consume(void *arg) {
#else
static void *consume(void *arg) {
#endif
  MtJobQueue *q = arg;
  current_queue = q;
  lock_queue(q);
  for (;;) {
    while (!q->count && !q->closed) {
#ifdef _WIN32
      SleepConditionVariableSRW(&q->ready, &q->lock, INFINITE, 0);
#else
      pthread_cond_wait(&q->ready, &q->lock);
#endif
    }
    // Kapanış tek başına yeterli değil. Kabul edilen son işi de tüket.
    if (!q->count)
      break;
    const Job job = q->jobs[q->head];
    q->head = (q->head + 1) % q->capacity;
    --q->count;
    unlock_queue(q);
    job.run(job.context);
    lock_queue(q);
  }
  unlock_queue(q);
  current_queue = NULL;
  return 0;
}

static bool start_worker(MtJobQueue *q) {
#ifdef _WIN32
  InitializeSRWLock(&q->lock);
  InitializeConditionVariable(&q->ready);
  q->worker = (HANDLE)_beginthreadex(NULL, 0, consume, q, 0, NULL);
  return q->worker != NULL;
#else
  if (pthread_mutex_init(&q->lock, NULL) != 0)
    return false;
  if (pthread_cond_init(&q->ready, NULL) != 0) {
    pthread_mutex_destroy(&q->lock);
    return false;
  }
  if (pthread_create(&q->worker, NULL, consume, q) != 0) {
    pthread_cond_destroy(&q->ready);
    pthread_mutex_destroy(&q->lock);
    return false;
  }
  return true;
#endif
}

MtResult mt_job_queue_create(size_t capacity, MtJobQueue **out) {
  if (!out || !capacity ||
      capacity > (SIZE_MAX - sizeof(MtJobQueue)) / sizeof(Job))
    return MT_ERROR_INVALID_ARGUMENT;
  MtJobQueue *q = calloc(1, sizeof(*q) + capacity * sizeof(Job));
  if (!q)
    return MT_ERROR_OUT_OF_MEMORY;
  q->capacity = capacity;
  if (!start_worker(q)) {
    free(q);
    return MT_ERROR_INTERNAL;
  }
  *out = q;
  return MT_SUCCESS;
}

MtResult mt_job_queue_submit(MtJobQueue *q, MtJobFn run, void *context) {
  if (!q || !run)
    return MT_ERROR_INVALID_ARGUMENT;
  lock_queue(q);
  MtResult result = MT_SUCCESS;
  if (q->closed) {
    result = MT_ERROR_INVALID_ARGUMENT;
  } else if (q->count == q->capacity) {
    result = MT_ERROR_OUT_OF_MEMORY;
  } else {
    q->jobs[(q->head + q->count) % q->capacity] = (Job){run, context};
    if (++q->count == 1)
      wake_worker(q);
  }
  unlock_queue(q);
  return result;
}

MtResult mt_job_queue_close(MtJobQueue *q) {
  if (!q)
    return MT_ERROR_INVALID_ARGUMENT;
  lock_queue(q);
  q->closed = true;
  wake_worker(q);
  unlock_queue(q);
  return MT_SUCCESS;
}

MtResult mt_job_queue_destroy(MtJobQueue *q) {
  if (!q)
    return MT_SUCCESS;
  if (current_queue == q)
    return MT_ERROR_INVALID_ARGUMENT;
  mt_job_queue_close(q);
#ifdef _WIN32
  if (WaitForSingleObject(q->worker, INFINITE) != WAIT_OBJECT_0)
    return MT_ERROR_INTERNAL;
  CloseHandle(q->worker);
#else
  if (pthread_join(q->worker, NULL) != 0)
    return MT_ERROR_INTERNAL;
  pthread_cond_destroy(&q->ready);
  pthread_mutex_destroy(&q->lock);
#endif
  free(q);
  return MT_SUCCESS;
}
#endif

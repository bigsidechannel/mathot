#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if !defined(__linux__) || !defined(__GLIBC__)
#error "tests/alloc_probe.c requires Linux with glibc"
#endif

/** @brief Kare içi dinamik bellek tahsis ölçüm anlık görüntüsü (yalnız test).
 */
typedef struct {
  uint64_t malloc_calls; /**< Ana iş parçacığı malloc çağrı sayısı. */
  uint64_t calloc_calls; /**< Ana iş parçacığı calloc çağrı sayısı. */
  uint64_t realloc_calls; /**< Ana iş parçacığı realloc çağrı sayısı. */
  uint64_t free_calls;    /**< Ana iş parçacığı free çağrı sayısı. */
  uint64_t alloc_bytes;   /**< Ana iş parçacığı istenen toplam bayt. */
  uint64_t proc_allocs; /**< Tüm iş parçacıkları toplam tahsis sayısı. */
  uint64_t proc_reallocs; /**< Tüm iş parçacıkları realloc çağrı sayısı. */
} MtAllocProbeSnapshot;

/* glibc iç tahsis sembolleri; dlsym olmadan özyinelemesiz ölçüm için gerekli.
 */
// NOLINTNEXTLINE(bugprone-reserved-identifier)
extern void *__libc_malloc(size_t size);
// NOLINTNEXTLINE(bugprone-reserved-identifier)
extern void *__libc_calloc(size_t nmemb, size_t size);
// NOLINTNEXTLINE(bugprone-reserved-identifier)
extern void *__libc_realloc(void *ptr, size_t size);
// NOLINTNEXTLINE(bugprone-reserved-identifier)
extern void __libc_free(void *ptr);

static _Thread_local bool probe_main_thread = false;

static _Atomic uint64_t g_malloc_calls = 0;
static _Atomic uint64_t g_calloc_calls = 0;
static _Atomic uint64_t g_realloc_calls = 0;
static _Atomic uint64_t g_free_calls = 0;
static _Atomic uint64_t g_alloc_bytes = 0;
static _Atomic uint64_t g_proc_allocs = 0;
static _Atomic uint64_t g_proc_reallocs = 0;

/**
 * @brief Ölçüm sayaçlarını sıfırlar ve çağıran iş parçacığını ana iş parçacığı
 * olarak işaretler.
 */
void mt_alloc_probe_reset(void) {
  probe_main_thread = true;
  atomic_store_explicit(&g_malloc_calls, 0, memory_order_relaxed);
  atomic_store_explicit(&g_calloc_calls, 0, memory_order_relaxed);
  atomic_store_explicit(&g_realloc_calls, 0, memory_order_relaxed);
  atomic_store_explicit(&g_free_calls, 0, memory_order_relaxed);
  atomic_store_explicit(&g_alloc_bytes, 0, memory_order_relaxed);
  atomic_store_explicit(&g_proc_allocs, 0, memory_order_relaxed);
  atomic_store_explicit(&g_proc_reallocs, 0, memory_order_relaxed);
}

/**
 * @brief Güncel tahsis sayaçlarının anlık görüntüsünü döndürür.
 * @param out Sayaç çıktısının yazılacağı yapı.
 */
void mt_alloc_probe_read(MtAllocProbeSnapshot *out) {
  if (!out)
    return;
  out->malloc_calls =
      atomic_load_explicit(&g_malloc_calls, memory_order_relaxed);
  out->calloc_calls =
      atomic_load_explicit(&g_calloc_calls, memory_order_relaxed);
  out->realloc_calls =
      atomic_load_explicit(&g_realloc_calls, memory_order_relaxed);
  out->free_calls = atomic_load_explicit(&g_free_calls, memory_order_relaxed);
  out->alloc_bytes = atomic_load_explicit(&g_alloc_bytes, memory_order_relaxed);
  out->proc_allocs = atomic_load_explicit(&g_proc_allocs, memory_order_relaxed);
  out->proc_reallocs =
      atomic_load_explicit(&g_proc_reallocs, memory_order_relaxed);
}

void *malloc(size_t size) {
  atomic_fetch_add_explicit(&g_proc_allocs, 1, memory_order_relaxed);
  if (probe_main_thread) {
    atomic_fetch_add_explicit(&g_malloc_calls, 1, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_alloc_bytes, (uint64_t)size,
                              memory_order_relaxed);
  }
  return __libc_malloc(size);
}

void *calloc(size_t nmemb, size_t size) {
  const bool overflow = size != 0 && nmemb > SIZE_MAX / size;
  atomic_fetch_add_explicit(&g_proc_allocs, 1, memory_order_relaxed);
  if (probe_main_thread) {
    atomic_fetch_add_explicit(&g_calloc_calls, 1, memory_order_relaxed);
    if (!overflow) {
      atomic_fetch_add_explicit(&g_alloc_bytes, (uint64_t)(nmemb * size),
                                memory_order_relaxed);
    }
  }
  return __libc_calloc(nmemb, size);
}

void *realloc(void *ptr, size_t size) {
  atomic_fetch_add_explicit(&g_proc_allocs, 1, memory_order_relaxed);
  atomic_fetch_add_explicit(&g_proc_reallocs, 1, memory_order_relaxed);
  if (probe_main_thread) {
    atomic_fetch_add_explicit(&g_realloc_calls, 1, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_alloc_bytes, (uint64_t)size,
                              memory_order_relaxed);
  }
  return __libc_realloc(ptr, size);
}

void free(void *ptr) {
  if (!ptr)
    return;
  if (probe_main_thread)
    atomic_fetch_add_explicit(&g_free_calls, 1, memory_order_relaxed);
  __libc_free(ptr);
}

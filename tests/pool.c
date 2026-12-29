#include <mathot/mathot.h>
#include <stdio.h>
#include "check.h"

static void long_session(void) {
  enum { frames = 216000, slots = 64, persistent = 8 };
  MtHandlePool pool = {0};
  MtHandle handles[slots] = {0};
  alignas(16) uint8_t storage[1024] = {0};
  MtArena arena = {0};
  CHECK(mt_handle_pool_init(slots, &pool) == MT_SUCCESS);
  CHECK(mt_arena_init((MtArenaSpec){storage, sizeof(storage)}, &arena) ==
        MT_SUCCESS);
  for (unsigned i = 0; i < persistent; ++i)
    CHECK(mt_handle_pool_alloc(&pool, &handles[i]) == MT_SUCCESS);
  unsigned peak = 0;
  size_t bytes = 0;
  unsigned full = 0;
  for (unsigned frame = 0; frame < frames; ++frame) {
    const unsigned count =
        frame % 1024 == 0 ? slots : persistent + 1 + frame % 24;
    CHECK(arena.offset == 0 && pool.alive_count == persistent);
    for (unsigned i = persistent; i < count; ++i) {
      const MtHandle old = handles[i];
      CHECK(mt_handle_pool_alloc(&pool, &handles[i]) == MT_SUCCESS);
      CHECK(!mt_handle_pool_valid(&pool, old));
      uint8_t *ptr = mt_arena_alloc(&arena, (MtArenaAllocSpec){16, 16});
      CHECK(ptr == storage + (size_t)16 * (size_t)(i - persistent));
      ptr[15] = (uint8_t)i;
    }
    CHECK(pool.alive_count == count && pool.free_top == slots - count);
    if (count > peak)
      peak = count;
    if (arena.offset > bytes)
      bytes = arena.offset;
    if (count == slots) {
      MtHandle sentinel = {123, 456};
      CHECK(mt_handle_pool_alloc(&pool, &sentinel) == MT_ERROR_OUT_OF_MEMORY);
      CHECK(sentinel.index == 123 && sentinel.generation == 456);
      CHECK(mt_arena_alloc(&arena, (MtArenaAllocSpec){129, 16}) == NULL);
      CHECK(arena.offset == 896);
      ++full;
    }
    for (unsigned i = 0; i < count; ++i)
      CHECK(mt_handle_pool_valid(&pool, handles[i]));
    for (unsigned i = count; i > persistent; --i) {
      CHECK(storage[16 * (i - persistent) - 1] == i - 1);
      CHECK(mt_handle_pool_free(&pool, handles[i - 1]) == MT_SUCCESS);
      CHECK(!mt_handle_pool_valid(&pool, handles[i - 1]));
    }
    mt_arena_reset(&arena);
  }
  for (unsigned i = 0; i < persistent; ++i)
    CHECK(mt_handle_pool_free(&pool, handles[i]) == MT_SUCCESS);
  CHECK(pool.alive_count == 0 && pool.free_top == slots && arena.offset == 0);
  CHECK(peak == slots && bytes == 896 && full == 211);
  printf("frames=%u peak=%u bytes=%zu full=%u live=%u offset=%zu\n",
         (unsigned)frames, peak, bytes, full, (unsigned)pool.alive_count,
         arena.offset);
}

static void invalid_state(void) {
  MtHandlePool pool = {0};
  MtHandle h = {7, 7};
  CHECK(mt_handle_pool_init(1, &pool) == MT_SUCCESS);
  pool.free_top = UINT16_MAX;
  CHECK(mt_handle_pool_alloc(&pool, &h) == MT_ERROR_INVALID_ARGUMENT);
  pool.free_top = 1;
  pool.free_stack[0] = UINT16_MAX;
  CHECK(mt_handle_pool_alloc(&pool, &h) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(pool.free_top == 1 && pool.alive_count == 0 && h.index == 7 &&
        h.generation == 7);
  pool.free_stack[0] = 0;
  CHECK(mt_handle_pool_alloc(&pool, &h) == MT_SUCCESS);
  pool.free_top = 1;
  CHECK(mt_handle_pool_free(&pool, h) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(pool.occupied[0] && pool.alive_count == 1);
  uint8_t buf[8];
  MtArena arena = {buf, sizeof(buf), SIZE_MAX};
  CHECK(mt_arena_alloc(&arena, (MtArenaAllocSpec){1, 1}) == NULL);
  CHECK(arena.offset == SIZE_MAX);
}

int main(void) {
  long_session();
  invalid_state();
  /* Kusakli tutamac havuzu */
  MtHandlePool pool = {0};
  if (mt_handle_pool_init(4U, &pool) != MT_SUCCESS) {
    return 1;
  }
  MtHandle h1 = {0};
  MtHandle h2 = {0};
  if (mt_handle_pool_alloc(&pool, &h1) != MT_SUCCESS ||
      mt_handle_pool_alloc(&pool, &h2) != MT_SUCCESS ||
      pool.alive_count != 2U) {
    return 2;
  }
  if (!mt_handle_pool_valid(&pool, h1) || !mt_handle_pool_valid(&pool, h2)) {
    return 3;
  }
  if (mt_handle_pool_free(&pool, h1) != MT_SUCCESS ||
      mt_handle_pool_valid(&pool, h1)) {
    fputs("pool: serbest tutamac gecersizlesmedi\n", stderr);
    return 4;
  }
  /* Ayni yuva yeni kusakla tekrar tahsis edilmeli, eski h1 hala gecersiz */
  MtHandle h3 = {0};
  if (mt_handle_pool_alloc(&pool, &h3) != MT_SUCCESS || h3.index != h1.index ||
      h3.generation == h1.generation || mt_handle_pool_valid(&pool, h1) ||
      !mt_handle_pool_valid(&pool, h3)) {
    fputs("pool: kusak artisi hatali\n", stderr);
    return 5;
  }

  /* Dogrusal hizali arena */
  alignas(16) uint8_t storage[64] = {0};
  MtArena arena = {0};
  if (mt_arena_init((MtArenaSpec){storage, sizeof(storage)}, &arena) !=
      MT_SUCCESS) {
    return 6;
  }
  void *p1 = mt_arena_alloc(&arena, (MtArenaAllocSpec){3U, 1U});
  void *p2 = mt_arena_alloc(&arena, (MtArenaAllocSpec){16U, 16U});
  if (!p1 || !p2 || (((uintptr_t)p2 & 15U) != 0U)) {
    fputs("pool: arena hizalama hatasi\n", stderr);
    return 7;
  }
  if (mt_arena_alloc(&arena, (MtArenaAllocSpec){128U, 8U}) != NULL) {
    return 8;
  }
  mt_arena_reset(&arena);
  if (arena.offset != 0U ||
      mt_arena_alloc(&arena, (MtArenaAllocSpec){64U, 16U}) == NULL) {
    return 9;
  }
  return 0;
}

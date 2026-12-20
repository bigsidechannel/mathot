#include <mathot/mathot.h>
#include <stdio.h>

int main(void) {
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

# pool modülü

`pool` modülü, oyun varlıklarında sarkan referansları engelleyen kuşaklı
tutamaç havuzunu (`MtHandlePool`) ve kare-içi geçici veriler için hizalı
doğrusal bellek arenası (`MtArena`) sağlar.

## Kapsam

- `mt_handle_pool_init` / `mt_handle_pool_alloc` / `mt_handle_pool_valid` /
  `mt_handle_pool_free` — O(1) kuşak korumalı tutamaç tahsisi ve iadesi.
- `mt_arena_init` / `mt_arena_alloc` / `mt_arena_reset` — 2'nin kuvveti
  hizalamalı doğrusal tampon tahsisi ve tek adımda sıfırlama.

## Doğrulama

- Birim testleri [tests/pool.c](../../tests/pool.c) içinde `pool.pool` olarak
  koşar.

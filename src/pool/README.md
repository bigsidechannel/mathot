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

## Uzun oturum ölçümü

`tests/pool.c` 60 Hz'de bir saatlik yükü 216.000 kareyle simüle eder.
64 yuvanın sekizi kalıcıdır. Her karede 1–24 geçici nesne oluşturulur.
Her 1.024 karede tüm yuvalar doldurulur ve bir fazla tahsis denenir.
Her geçici nesne 16 bayt kullanır. Ölçüm, canlı yuva sayısı ile arena
konumunu izler. Süreç belleğini veya kare süresini ölçmez.

Kuşak sıfırı geçersizdir. Aynı yuvanın 65.535 kez iadesinden sonra
16 bitlik kuşak tekrar edebilir. Eski tutamaçları süresiz saklama.
Sayaçlar tutarsızsa veya sıradaki boş yuva geçersizse tahsis reddedilir.
Arena konumu kapasiteyi aştığında yeni dilim verilmez.

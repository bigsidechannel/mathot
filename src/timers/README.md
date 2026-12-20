# timers modülü

`timers` modülü, oyun akışında gecikmeli/yinelemeli olaylar için sabit
kapasiteli deterministik zamanlayıcı çizelgeleyici (`MtTimerScheduler`) ve
yetenek/eylem bekleme süresi sayacı (`MtCooldown`) sağlar.

## Kapsam

- `mt_timer_scheduler_init` / `mt_timer_scheduler_add` /
  `mt_timer_scheduler_cancel` / `mt_timer_scheduler_step` — Tek seferlik ve
  yinelemeli zamanlayıcılar.
- `mt_cooldown_init` / `mt_cooldown_ready` / `mt_cooldown_trigger` /
  `mt_cooldown_step` — Bekleme süresi kontrolü.

## Doğrulama

- Birim testleri [tests/timers.c](../../tests/timers.c) içinde `timers.timers`
  olarak koşar.

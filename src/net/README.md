# net · Deterministik tekrar oynatma ve ağ eşitleme

[Genel arayüz](../../include/mathot/net_replay.h) deterministik girdi
kaydı/tekrar oynatma (`MtReplayLog`, `mt_replay_save`, `mt_replay_load`),
anlık görüntü ara değerleme (`mt_net_interpolate`) ve gecikme/kayıp
simülasyonlu deterministik ağ kanalını (`MtNetSim`) sağlar.

## Tekrar oynatıcı ve doğrulama (1.44.0 adayı)

- `mt_replay_load` fazladan kuyruk baytlarını, `key == 0` olaylarını ve
  geriye giden zaman damgalarını mevcut günlüğü bozmadan reddeder.
- `mt_replay_hash` alan bazlı 64 bit FNV-1a özeti üretir.
- `MtReplayPlayer` (`mt_replay_player_init`, `mt_replay_player_feed`,
  `mt_replay_player_done`) olayları zaman sırasıyla `MtInput` kuyruğuna
  besler ve geriye giden `up_to_ns` değerlerini reddeder.
- [CTest](../../tests/script_net.c) 60 Hz ve düzensiz kare hızında
  deterministik C23 oyun tekrar oynatmasını (`C23_REPLAY_CORE_OK`) doğrular.

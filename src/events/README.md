# events modülü

`events` modülü, oyun sistemleri arasında gevşek bağlı iletişim için sabit
kapasiteli pub/sub olay veri yolunu (`MtEventBus`) ve yapay zekâ / oyun
akışı için deterministik sonlu durum makinesini (`MtFsm`) sağlar.

## Kapsam

- `mt_event_bus_init` / `mt_event_bus_subscribe` / `mt_event_bus_publish` /
  `mt_event_bus_dispatch` — FIFO sırayla olay dağıtımı ve `MT_EVENT_TYPE_ANY`
  joker aboneliği.
- `mt_fsm_init` / `mt_fsm_add_transition` / `mt_fsm_trigger` — Sabit
  kapasiteli geçiş tablosuyla deterministik durum makinesi.

## Doğrulama

- Birim testleri [tests/events.c](../../tests/events.c) içinde `events.events`
  olarak koşar.

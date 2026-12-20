# behavior modülü

`behavior` modülü, yapay zekâ karakterleri ve oyun ajanları için sabit
kapasiteli, dinamik bellek ayırmayan davranış ağacı (`MtBtTree`) sunar.

## Kapsam

- Düğüm türleri: `MT_BT_LEAF`, `MT_BT_SEQUENCE`, `MT_BT_SELECTOR`,
  `MT_BT_INVERTER`.
- İşlevler: `mt_bt_init`, `mt_bt_add_leaf`, `mt_bt_add_composite`,
  `mt_bt_attach`, `mt_bt_set_root`, `mt_bt_tick`.
- Derinlik korumalı deterministik yürütme; dinamik bellek ayrılmaz.

## Doğrulama

- Birim testleri [tests/behavior.c](../../tests/behavior.c) içinde
  `behavior.behavior` olarak koşar.

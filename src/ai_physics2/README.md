# ai_physics2 · 2D ışın izleme, OBB (SAT), A* ve davranış ağacı

[Genel arayüz](../../include/mathot/ai_physics2.h) eksen hizalı kutulara
2D ışın izleme (`mt_raycast_aabb2`), karşılıklı katman/maske filtreli çoklu
kutu ışın sorgusu (`mt_raycast_aabb2_filtered`, `MtRayTarget2`,
`MtRayLayerHit2`; `mt_layers_match` sözleşmesiyle), döndürülmüş kutular için
SAT çarpışma (`mt_collide_obb2`), karo haritası üzerinde 4-komşulu A* yol bulma
(`mt_astar_tilemap`) ve davranış ağacı birleştiricilerini (`mt_bt_sequence`,
`mt_bt_selector`) sağlar.

Katman filtreli ışın sorgusu çıktı belleğini değiştirmeden önce ışını ve
eşleşmeyen katmandakiler dahil tüm hedef kutularını doğrular. Eşit uzaklıktaki
eşleşmelerde daha düşük dizi dizinli hedef seçilir.

## Ağırlıklı A* yol bulma · D12.1

`mt_astar_tilemap_weighted` ve `MtPathCostOptions`, mevcut `mt_astar_tilemap`
davranışını koruyarak isteğe bağlı bir [`MtDataLayer2`](../../include/mathot/world2d.h)
tehlike/maliyet katmanını okur. `impassable_threshold > 0` olduğunda bu eşik ve
üzerindeki hücreler geçilmez sayılır; diğer hücrelerde adım maliyeti
`1 + değer * danger_weight` biçiminde taşma korumalı (`int64_t`) hesaplanır.

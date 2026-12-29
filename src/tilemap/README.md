# tilemap · Dünya koordinatlı 2D karo haritası

[Genel arayüz](../../include/mathot/tilemap.h) satır-öncelikli 2D karo
haritasında hücre-dünya dönüşümlerini, sınır kutusu hesaplamasını ve
kamera görünürlük kırpmasını (`mt_tilemap_visible_bounds`) sağlar.
Grafik açık derlemelerde `mt_renderer_tilemap` görünen boş olmayan karoları
`mt_renderer_sprites` üzerinden çizim kuyruğuna ekler. `mt_tilemap_clamp_camera`
kamerayı dönüş açısını da kapsayan görünür köşe boyutlarıyla harita dünya
sınırları içinde tutar; görünüm haritadan büyükse kamerayı harita merkezine
sabitler.

## Koordinat kuralları

- Sütun sağa (`+X`), satır yukarı (`+Y`) artar.
- `origin`, `(0, 0)` hücresinin alt-sol köşesidir.
- `mt_tilemap_world_to_cell` alt ve sol sınırları hücreye dahil eder
  (`floor` tabanlı); harita dışındaki koordinatlar negatif veya üst sınır
  dışı hücre dizini verebilir.
- `mt_tilemap_get` harita dışındaki hücreler için `0` (boş karo) döndürür.

```c
static const uint32_t tiles[4] = {1, 2, 0, 1};
const MtTilemap2 map = {
    .tiles = tiles,
    .columns = 2,
    .rows = 2,
    .origin = {-2, -2},
    .tile_size = {2, 2},
};
MtTileCoord cell;
if (mt_tilemap_world_to_cell(map, (MtVec2){-0.1f, 0.0f}, &cell) == MT_SUCCESS) {
  /* cell = {0, 1} */
}
```

## Testler

[CTest](../../tests/tilemap.c) için `ctest --test-dir build-debug -R tilemap
--output-on-failure` çalıştır. Hücre-dünya sınır koordinatlarını, farklı
kamera konum/yakınlık/dönüşlerinde görünen karoların referans görüntüyle
piksel eşleşmesini ve geçersiz girdileri doğrular.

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

## Yeni dönem dünya inşası (`D10.1` · `GH-04.01`–`GH-04.03`)

`src/tilemap/tilemap_world.c` yığın tahsisi (malloc/calloc/realloc) yapmadan
üç yeni yetenek ekler:

- **16/47-bit Blob Auto-Tiling (`GH-04.01`):**
  `mt_tilemap_autotile_mask4`, `mt_tilemap_autotile_mask8`,
  `mt_tilemap_autotile_blob47_index` ve `mt_tilemap_autotile_apply` ile 4
  yönlü veya köşe kapılı 8 komşulu (47 kanonik durumlu) otomatik karo
  seçimi, sınır dışı ilke (`MT_AUTOTILE_EDGE_EMPTY`/`SOLID`), alt bölge
  yenileme ve deterministik ağırlıklı iç varyant seçimi.
- **Genelleştirilmiş 2D Izgara (`GH-04.02`):**
  `MtGrid2` üzerinde dikdörtgen (`MT_GRID_ORTHOGONAL`), eşkenar dörtgen
  izometrik (`MT_GRID_ISOMETRIC_DIAMOND`), kademeli izometrik
  (`MT_GRID_ISOMETRIC_STAGGERED`), sivri üstlü tek satır altıgen
  (`MT_GRID_HEX_POINTY_ODD_R`) ve düz üstlü tek sütun altıgen
  (`MT_GRID_HEX_FLAT_ODD_Q`) dönüşümleri (`mt_grid2_cell_to_world`,
  `mt_grid2_world_to_cell`, `mt_grid2_neighbors`, `mt_grid2_cell_distance`,
  `mt_grid2_sort_key`).
- **Açgözlü Çarpışma Birleştirme (`GH-04.03`):**
  `mt_tilemap_merge_scratch_bytes` ve `mt_tilemap_merge_colliders` bitişik
  dolu (veya `match_tile` ile filtrelenen) karoları iç kenar takılması
  olmadan en az sayıda `MtAabb2` dikdörtgenine indirger.

## Testler

[CTest](../../tests/tilemap.c) için `ctest --test-dir build-debug -R tilemap
--output-on-failure` çalıştır. Hücre-dünya sınır koordinatlarını, farklı
kamera konum/yakınlık/dönüşlerinde görünen karoların referans görüntüyle
piksel eşleşmesini, 256 blob47 maskesinin tümünü, beş ızgara topolojisinin
gidiş-dönüş ve komşuluk simetrisini, açgözlü çarpışma kapsama eşliğini ve
geçersiz/sınır girdilerini doğrular.

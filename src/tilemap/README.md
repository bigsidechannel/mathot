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

## Tohumlu dünya üretimi · D10.5

[`MtProcGen2D`](../../include/mathot/procgen2d.h) girdisinde her kenar
1–8192 hücredir. PCG32 başlangıç değeri ve akış numarası her çağrıda
yeniden uygulanır. Boyutlar, tohum ve kurallar sabitken sonuç
tekrarlanabilir. Tamponlar çağırana aittir ve çakışmamalıdır.
Kapasiteler öğe sayısıdır. Hata durumunda yalnız çalışma alanı değişebilir.

```c
#include <mathot/procgen2d.h>

enum { WIDTH = 48, HEIGHT = 32 };
static uint32_t tiles[WIDTH * HEIGHT];
static MtDungeon rooms;

MtResult make_world(void) {
  const MtProcGen2D gen = {
      .seed = {.initstate = 42, .initseq = 7},
      .columns = WIDTH, .rows = HEIGHT,
  };
  return mt_procgen2d_dungeon(gen, (MtDungeonSpec){.min_room = 4, .max_rooms = 9},
                              (MtProcGrid){tiles, WIDTH * HEIGHT}, &rooms);
}
```

| İşlev | Seçim ve tamponlar |
|---|---|
| `mt_procgen2d_wfc` | En az adayı olan hücreden başlar. 1–32 kuralın ağırlıkları 1–65535 aralığındadır. Komşular karşılıklı izin vermelidir. `allowed` dizisinde tek bit, hücreyi bir kurala sabitler. Hücre başına bir `MtWfcCell` gerekir. En çok 64 ek denemeden sonra çözülemeyen kısıtlar `MT_ERROR_UNSUPPORTED` döndürür. |
| `mt_procgen2d_cave` | En küçük alan 3×3'tür. Kenarlar duvardır. Sekiz komşudan en az beşi duvarsa hücre duvar olur, dördü duvarsa önceki değer korunur. Bir geçici ızgara gerekir. |
| `mt_procgen2d_dungeon` | BSP ile en çok 128 oda oluşturur. Odaların en küçük kenarı en az iki hücredir. Her yanda bir duvar hücresi kalır. Ağaç boyunca L biçimli geçitler açar. Mağarada ve zindanda duvar 1, açık alan 0'dır. |
| `mt_procgen2d_connect` | 1–128 ayrı merkezin boş çember koşulunu tam sayılarla denetler. Eş çemberdeki geçerli köşegenleri de aday sayar. Prim algoritmasıyla en kısa bağlantı ağacını seçer. Eşitlikleri girdi sırası çözer. |
| `mt_procgen2d_poisson` | Bridson yöntemiyle tam sayı noktaları seçer. `radius` en küçük uzaklıktır. Hücre başına bir arama indisi ve istenen nokta başına bir etkin indis yeterlidir. Etkin liste tükenirse sonuç kapasiteden az olabilir. |

[Üretim testi](../../tests/procgen2d.c) için `ctest --test-dir build-debug
-R '^tilemap\.procgen2d$' --no-tests=error --output-on-failure` çalıştır.
Sabit tohum özetlerine ek olarak komşulukları, çıkmaz sonrası yeniden
denemeyi, erişilebilirliği ve kısa tamponda önceki çıktının korunduğunu sınar.

## Veri katmanları, paralaks ve kamera bölgeleri · D12.1

[`world2d.h`](../../include/mathot/world2d.h) sıfır yığın tahsisiyle
(`malloc`/`calloc`/`realloc`/`free` yok) üç yeni yapı bloğu ekler:

- **Bit-paketlenmiş veri katmanları (`GH-04.09` · `world_layers.c`):**
  `MtDataLayer2` (`1`, `2`, `4`, `8` veya `16` bit/hücre) IntGrid, tehlike
  ısı haritası, biyom, ayak sesi yüzey malzemesi (`MT_SURFACE_NONE`–`MUD`) ve
  akış/rüzgâr yönü (`MT_FLOW_NONE`–`NW`) verilerini tutar. `mt_data_layer_init`,
  `set`, `get`, `sample_world`, `fill`, deterministik tam sayılı radyal
  `mt_data_layer_stamp_heat`, `mt_data_layer_flow_vector` ve dolgudan bağımsız
  FNV-1a `mt_data_layer_hash` işlevlerini sağlar.
- **Çok katmanlı sonsuz paralaks (`GH-04.06` · `camera_zones.c`):**
  `MtParallaxLayer2` arka plan ve ön plan silüet düzlemlerinde çift hassasiyetli
  döşeme aralığı (`mt_parallax_compute_span`) ve kararlı sıralama
  (`mt_parallax_sort_order`) hesaplar.
- **Metroidvania kamera bölgeleri (`GH-04.06` · `camera_zones.c`):**
  `MtCameraZoneRig2` öncelikli tetikleyici seçimi (`mt_camera_zone_pick`),
  oda içi sınır kırpma, dar odada merkezleme ve C1 smoothstep yumuşak geçiş
  (`mt_camera_zone_rig_step`) uygular.

## Testler

[CTest](../../tests/tilemap.c) için `ctest --test-dir build-debug -R tilemap
--output-on-failure` çalıştır (`tilemap.world2d` için
`ctest --test-dir build-debug -R '^tilemap\.world2d$' --output-on-failure`).
Hücre-dünya sınır koordinatlarını, farklı kamera konum/yakınlık/dönüşlerinde
görünen karoların referans görüntüyle piksel eşleşmesini, 256 blob47 maskesinin
tümünü, beş ızgara topolojisinin gidiş-dönüş ve komşuluk simetrisini, açgözlü
çarpışma kapsama eşliğini, bit-paketlenmiş veri katmanlarını, paralaks
döşemesini, kamera bölge geçişlerini ve geçersiz/sınır girdilerini doğrular.

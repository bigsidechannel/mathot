# mathot performans ölçümleri

Bu belge, [#36](https://github.com/bigsidechannel/mathot/issues/36)
kapsamında tekrarlanabilir karma 2D oyun iş yüküyle yapılan CPU ve bellek
ölçümlerini kaydeder. Ölçüm programı [tests/benchmark.c](../tests/benchmark.c)
içindedir ve `ctest --test-dir build-release -R perf.benchmark -V` ile
tekrarlanabilir.

## Senaryo

- 300 kare, her kare 16,666667 ms (`16666667 ns`), sabit fizik adımı 10 ms.
- 48 hareketli AABB gövde × 256 statik engel (`mt_body2_advance`).
- 1024 kapasiteli parçacık havuzu (`mt_particles2_step`, 256 başlangıç patlaması + sürekli yayım).
- 16 döngüsel sprite animasyonu (`mt_anim_step`).
- 64 × 64 karo haritasında kayan kamera görünürlük kırpması (`mt_tilemap_visible_bounds`).
- Ortam: Fedora 45 Linux x86_64, GCC Release (`-O3`), üçer bağımsız koşu.

## Önce / Sonra karşılaştırması

Darboğaz: `mt_body2_advance` her sabit adımda engel dizisinin tamamını
yeniden doğruluyor ve ayrık engeller için tam `mt_collide_aabb2` çağrısı
yapıyordu. İyileştirmeyle engeller `mt_body2_advance` başında tek kez
doğrulanır ve ayrık engeller hızlı AABB sınır testiyle elenir.

| Ölçüt | Önce (1.7.0) | Sonra (1.8.0) | Değişim |
|---|---:|---:|---|
| p50 kare süresi (medyan, 3 tur) | 173,31 µs | 27,54 µs | **%84,1 azalma (~6,3×)** |
| p95 kare süresi (medyan, 3 tur) | 182,24 µs | 40,59 µs | **%77,7 azalma (~4,5×)** |
| p99 kare süresi (medyan, 3 tur) | 361,34 µs | 42,31 µs | **%88,3 azalma (~8,5×)** |
| Parçacık havuzu belleği | 49.224 bayt | 49.224 bayt | Sabit (kapanışta 0) |
| Deterministik durum özeti | `3d838767a889d2f2` | `3d838767a889d2f2` | Bit düzeyinde eşit |

## Sınırlar

Bu ölçüm CPU simülasyon ve görünürlük yolunu kapsar. Vulkan GPU kare
süresi ve sunum karşılaştırması [GRAFIK.md](GRAFIK.md) ve Yörünge Lab
[PERFORMANS.md](https://github.com/bigsidechannel/yorunge-lab/blob/main/docs/PERFORMANS.md)
belgelerinde ayrı tutulur.

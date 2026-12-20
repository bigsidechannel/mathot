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

## Editör performans ölçümleri (#56)

[#56](https://github.com/bigsidechannel/mathot/issues/56) kapsamında
[perf_test.c](../examples/studio/perf_test.c) ve
[studyo-performans.py](../scripts/studyo-performans.py) ile küçük (`8`
nesne) ve büyük (`256` nesne) sahnelerde proje açılış, 100 seçim
ortalaması, atomik kaydetme, 60 gerçek Vulkan çizim+sunum karesi
(`p50`/`p95`) ve süreç belleği (`RSS` / `WorkingSet`) ölçülür.

### Eşikler

| Profil | Nesne | Açılış | Seçim (ort.) | Kaydetme | Kare p95 | Bellek |
|---|---:|---:|---:|---:|---:|---:|
| Donanım GPU | 8 | `<= 50 ms` | `<= 2 ms` | `<= 20 ms` | `<= 20 ms` | `<= 256 MB` |
| Donanım GPU | 256 | `<= 100 ms` | `<= 5 ms` | `<= 50 ms` | `<= 20 ms` | `<= 384 MB` |
| Yazılım (llvmpipe) | 8 | `<= 150 ms` | `<= 10 ms` | `<= 80 ms` | `<= 250 ms` | `<= 512 MB` |
| Yazılım (llvmpipe) | 256 | `<= 250 ms` | `<= 15 ms` | `<= 120 ms` | `<= 300 ms` | `<= 512 MB` |

### Fedora 45 X11 sonuçları · 20 Aralık 2026

| Aygıt / Sürücü | Nesne | Açılış | Seçim | Kaydetme | Kare p50 | Kare p95 | Bellek | Sonuç |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| NVIDIA GeForce RTX 5070 Laptop GPU (Vulkan 1.4.357) | 8 | 0,10 ms | 0,0003 ms | 0,05 ms | 7,05 ms | 10,71 ms | 191,9 MB | Geçti |
| NVIDIA GeForce RTX 5070 Laptop GPU (Vulkan 1.4.357) | 256 | 0,34 ms | 0,0026 ms | 0,19 ms | 7,05 ms | 12,57 ms | 193,3 MB | Geçti |
| Mesa llvmpipe (Vulkan 1.4.354) | 8 | 0,10 ms | 0,0003 ms | 0,07 ms | 6,71 ms | 8,79 ms | 178,6 MB | Geçti |
| Mesa llvmpipe (Vulkan 1.4.354) | 256 | 0,32 ms | 0,0026 ms | 0,23 ms | 9,34 ms | 11,57 ms | 191,4 MB | Geçti |

### Windows Server 2022 sonuçları · 20 Aralık 2026 (CI `50662681239`)

| Aygıt / Sürücü | Nesne | Açılış | Seçim | Kaydetme | Kare p50 | Kare p95 | Bellek | Sonuç |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| Mesa llvmpipe 26.3.2 / LLVM 23.1.7 (Vulkan 1.4.363, CPU) | 8 | 0,71 ms | 0,0003 ms | 12,01 ms | 34,69 ms | 35,86 ms | 114,1 MB | Geçti |
| Mesa llvmpipe 26.3.2 / LLVM 23.1.7 (Vulkan 1.4.363, CPU) | 256 | 0,75 ms | 0,0020 ms | 13,41 ms | 40,85 ms | 44,17 ms | 128,2 MB | Geçti |

Fiziksel Windows GPU makinesi yerel ortamda bulunmadığı için Windows
ölçümü `.github/workflows/windows-gpu.yml` (`windows-2022`, Mesa
llvmpipe) üzerinde doğrulandı; fiziksel Windows GPU ayrıca sınanmadı.

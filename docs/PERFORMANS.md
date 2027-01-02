# mathot performans ölçümleri

## Sahne işlemleri · 27 Aralık 2026

[Yerel ölçek deneyi](../tests/editor_scale.c) Linux, cc, C23 ve -O2 ile
aynı makinede önceki ve yeni kodu dönüşümlü çalıştırdı. Her çalıştırma
beş yinelemenin ortalamasını verir. Tabloda beş çalıştırmanın ortanca
CPU süresi milisaniye cinsindendir. Tek köklü, kalan düğümleri doğrudan
köke bağlı sahnede doğrulama, önizleme kopyası, iki geçmiş kaydı, geri
alma ve yineleme ölçüldü. Bu sürelerden oyun FPS değeri çıkarılamaz.

| Nesne | Önce | Sonra |
|---:|---:|---:|
| 100 | 0,046 | 0,017 |
| 1.000 | 1,207 | 0,220 |
| 10.000 | 142,621 | 1,736 |

Derin ağaç deneyi ayrı bir doğruluk testidir. 10.000 düğümde sıra,
9.999 seviye derinlik, çoklu seçim ve 513 kilit denetlendi.
Kare testinde editör ve player durum özeti `0e4f1bc69e970917` oldu.
[Kabul yöntemi](KABUL_KRITERLERI.md)

Bu belge, [#36](https://github.com/melihbaha/mathot/issues/36)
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

[#56](https://github.com/melihbaha/mathot/issues/56) kapsamında
[perf_test.c](../tests/studio/perf_test.c) ve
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

## Çok nesneli ve çok animasyonlu 2D sahne kare maliyeti (#155)

[#155](https://github.com/melihbaha/mathot/issues/155) kapsamında
editör (`mathot-editor`) ve bağımsız oyuncuda (`mathot-player`) aynı
test-only çok nesneli/çok animasyonlu 2D sahne için kare başına dinamik
bellek tahsisi (`malloc`/`calloc`/`realloc`/`free`), draw çağrısı sayısı,
aşama bazlı süre dağılımı (`step`, `draw`, `present`) ve doku kaynak ömrü
ölçüldü.

### Test-only fixture ve ölçüm protokolü

- **Fixture** ([perf_test.c](../tests/studio/perf_test.c)
  `studio_build_frame_perf_fixture`): `128` sahne nesnesi (`8` PNG
  animasyon klibi × 4 kare + `8` `mathot-atlas-v1` kararlı kimlikli klip ×
  4 kare + `112` yerleşik sprite nesnesi), `32` boyalı karo (`24` arka
  plan + `8` çarpışma), `2` atlas (`assets/atlas_a.atlas.json`,
  `assets/atlas_b.atlas.json`) ve `3` deterministik kural (girdi hareketi,
  temas puanı, zamanlayıcı puanı).
- **Koşu** ([frame_metrics.c](../src/game_runtime/frame_metrics.c),
  [alloc_probe.c](../tests/alloc_probe.c),
  [studyo-kare-olcum.py](../scripts/studyo-kare-olcum.py)): `15` ısınma
  karesi sonrası `120` sabit adımlı (`16.666667 ms`) kare ölçülür; her
  karede `step`, `draw` ve `present` fazları için hem süre (`p50`/`p95`,
  µs) hem `LD_PRELOAD` `libmathot_alloc_probe.so` ile gerçek
  `malloc`/`calloc`/`realloc`/`free` sayıları toplanır.
- **Tekrar komutu**:

```sh
SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy python3 scripts/studyo-kare-olcum.py \
  build-gfx-release/mathot-editor build-gfx-release/mathot-player \
  --shots-dir /tmp/mathot-155-shots
```

### Uygulanan düşük riskli iyileştirmeler

1. **Kalıcı doku tanımlayıcı kümesi** ([sprites.c](../src/renderer/vulkan/sprites.c),
   [texture.c](../src/renderer/vulkan/texture.c),
   [internal.h](../src/renderer/vulkan/internal.h),
   [device.c](../src/renderer/vulkan/device.c)): Kare başına
   `vkResetDescriptorPool` + draw başına
   `vkAllocateDescriptorSets`/`vkUpdateDescriptorSets` kaldırılarak her
   `MtGpuTexture` için `256`'lık serbest bırakılabilir havuz parçalarından
   kalıcı `VkDescriptorSet` önbelleğine geçildi (`destroy_texture` slotu
   geri iade eder).
2. **O(1) açık adresli doku arama tablosu** ([texture.c](../src/renderer/vulkan/texture.c)):
   `mt_vk_texture` içindeki doğrusal bağlı liste taraması (~375 doku)
   geri kaydırmalı silmeli güç-iki hash tablosuyla değiştirildi.
3. **Sürekli eşlenmiş örnek arabelleği + eksen hizalı hızlı yol**
   ([texture.c](../src/renderer/vulkan/texture.c),
   [sprites.c](../src/renderer/vulkan/sprites.c)): `VMA_ALLOCATION_CREATE_MAPPED_BIT`
   ile kare başına `vmaMapMemory`/`vmaUnmapMemory` kaldırıldı, 2× kapasite
   büyümesi ve `angle == 0` / yatay dikdörtgen trigonometri atlaması eklendi.
4. **Toplu çizim gönderimi ve O(1) klip erişimi**
   ([view.c](../apps/studio/view.c), [sim.c](../src/game_runtime/sim.c),
   [studio.h](../apps/studio/studio.h)): Sahne sprite'ları, karolar,
   ızgara, yuvarlatılmış kutular, kenarlıklar ve metin glifleri birebir
   aynı çizim sırasıyla yığın tamponlarında toplu gönderildi; `top()`
   içindeki çift `studio_dirty` hesabı teke indirildi; `StudioAnimRuntime`
   içine `clip_index` ve kimlik aralığı hızlı elemesi eklendi.

### Önce / Sonra karşılaştırması (27 Aralık 2026, Fedora 45 X11)

#### NVIDIA GeForce RTX 5070 Laptop GPU (`620.85.02`, Vulkan `1.4.357`, Release)

| Kip / Boyut | Draw (p50/p95) | CPU p50/p95 Önce | CPU p50/p95 Sonra | Hızlanma (p50) | Tahsis p50/p95 (m+c+r / realloc) | RSS (Sonra) | Önce/Sonra PAE |
|---|---:|---:|---:|---:|---:|---:|---:|
| `editor_edit` `1360×824` | 1093 / 1093 | 1005.5 / 2065.2 µs | **181.0 / 315.3 µs** | **5.56× (-%82.0)** | 23/29 (r=1/2, motor=0) | 196.48 → 200.23 MB | **0** |
| `editor_edit` `960×660` | 918 / 918 | 1055.1 / 1853.9 µs | **144.8 / 257.8 µs** | **7.29× (-%86.3)** | 23/29 (r=1/2, motor=0) | 196.50 → 200.25 MB | **0** |
| `editor_play` `1360×824` | 1059 / 1060 | 1356.6 / 2175.8 µs | **158.7 / 248.4 µs** | **8.55× (-%88.3)** | 23/30 (r=1/2, motor=0) | 196.60 → 200.35 MB | **0** |
| `player_play` `960×600` | 138 / 138 | 66.7 / 101.1 µs | **38.6 / 60.9 µs** | **1.73× (-%42.1)** | 23/31 (r=1/2, motor=0) | 196.18 → 199.93 MB | **0** |

#### NVIDIA GeForce RTX 5070 Laptop GPU (`620.85.02`, Vulkan `1.4.357`, Debug `build-gpu`)

| Kip / Boyut | Draw (p50/p95) | CPU p50/p95 Önce | CPU p50/p95 Sonra | Hızlanma (p50) | Tahsis p50/p95 (motor=0) | Önce/Sonra PAE |
|---|---:|---:|---:|---:|---:|---:|
| `editor_edit` `1360×824` | 1093 / 1093 | 1344.7 / 2801.2 µs | **385.1 / 515.4 µs** | **3.49× (-%71.4)** | 23/28 (r=1/2) | **0** |
| `editor_edit` `960×660` | 918 / 918 | 858.3 / 1579.9 µs | **265.6 / 433.8 µs** | **3.23× (-%69.1)** | 23/29 (r=1/2) | **0** |
| `editor_play` `1360×824` | 1059 / 1060 | 1063.5 / 1804.8 µs | **195.0 / 408.2 µs** | **5.45× (-%81.7)** | 23/29 (r=1/2) | **0** |
| `player_play` `960×600` | 138 / 138 | 103.2 / 194.1 µs | **54.7 / 97.1 µs** | **1.89× (-%47.0)** | 25/31 (r=1/2) | **0** |

#### Mesa `llvmpipe` X11 (Release — yazılımsal CPU Vulkan)

| Kip / Boyut | Draw | Tahsis/kare (p50/p95) Önce → Sonra | 120 kare tahsis toplamı | CPU p50/p95 Önce → Sonra | Present p50/p95 Önce → Sonra | Önce/Sonra PAE |
|---|---:|---:|---:|---:|---:|---:|
| `editor_edit` `1360×824` | 1093 | **3298/3298 → 18/18** (**-%99.5**) | 395.760 → **2.160** | 457.9/666.3 → **138.2/252.4 µs** | 10.44/11.79 → **7.07/7.93 ms** | **0** |
| `editor_edit` `960×660` | 918 | **2772/2772 → 17/17** (**-%99.4**) | 332.640 → **2.040** | 383.5/548.8 → **117.5/178.0 µs** | 8.23/8.97 → **6.77/7.78 ms** | **0** |
| `editor_play` `1360×824` | 1059 | **3196/3199 → 18/21** (**-%99.4**) | 383.502 → **2.181** | 448.4/648.0 → **133.3/201.5 µs** | 10.25/11.31 → **6.45/9.14 ms** | **0** |
| `player_play` `960×600` | 138 | **428/428 → 13/16** (**-%97.0**) | 51.033 → **1.584** | 38.7/55.8 → **29.1/38.3 µs** | 7.03/8.92 → **6.90/8.33 ms** | **0** |

### Davranış, kaynak ömrü ve sınırlar

- **Tahsis probu sınırı**: `libmathot_alloc_probe.so` yalnız grafik örneği
  ölçüm profilinde (`BUILD_TESTING=ON`, `MATHOT_GRAPHICS=ON`,
  `MATHOT_BUILD_EXAMPLES=ON`) ve Linux/glibc üzerinde (`check_c_source_compiles`
  ile `__GLIBC__` doğrulanarak) derlenir; glibc olmayan Linux ortamlarında
  yalnız ölçüm probu atlanır ve normal derleme bozulmaz. Prob,
  `__libc_malloc`/`__libc_calloc`/`__libc_realloc`/`__libc_free`
  sembolleriyle `dlsym` özyinelemesi olmadan ölçüm yapar.
- **Doğrulama ve X11/Wayland ayrımı**: X11 (`SDL_VIDEO_DRIVER=x11`) ile
  `build-gfx-release` üzerinde `73/73` CTest şef doğrulaması geçti
  (`renderer.present` X11 ile `0.47 s`). Wayland oturumunda
  (`SDL_VIDEO_DRIVER` atanmadığında) `renderer.present` testinde
  `window-minimize` sonrası zaman aşımı (`Timed out at stage 4`) görülebilir;
  bu fark masaüstü/pencere yöneticisi davranışına bağlıdır ve X11 doğrulama
  sonucundan ayrı değerlendirilir.
- **Tahsis ayrımı**: Tüm kiplerde `step_alloc_sum = 0`, `draw_alloc_sum = 0`,
  `step_realloc_sum = 0`, `draw_realloc_sum = 0` olarak ölçüldü; sabit
  durumda motor (`libmathot.a`) ve stüdyo döngüsü kare başına `0` dinamik
  tahsis yapar. Sunum (`present`) fazında kalan tahsisler (NVIDIA ~23
  tahsis / 1 realloc; Mesa `llvmpipe` ~13–18 tahsis / 6–9 realloc) Vulkan
  ICD komut tamponu ve X11 WSI sürücü iç tahsisleridir.
- **Eşlik ve kaynak ömrü**: `editor_play` ile `player_play` birebir aynı
  durum özetini (`state_hash=0e4f1bc69e970917`, `score=110`) üretir; 4
  kipte önce/sonra piksel farkı `PAE=0`, kare döngüsünde
  `tex_destroyed_delta=0`, kapanışta `375/375` doku ve tüm kalıcı
  tanımlayıcı kümeleri serbest bırakılır.
- **Korunan geçmiş ölçümler**: `#36` `perf.benchmark` (`27.69 µs`,
  `checksum=3d838767a889d2f2`), `#56` `studyo-performans.py`
  (`256` nesne `p50=6.97 ms`, `p95=7.87 ms`), `#81`
  `studyo-harita-olcum.py` (`large_p95=0.0001 ms`) ve `#124`
  `studyo-perf-hud.py` (`perf_hud_ok`) korundu ve tekrar geçti. Fiziksel
  Windows GPU sınanmadı.

## Büyük harita disk yükleme ve bellek ölçümü (D8.17 · 05.07)

30 Aralık 2026 tarihinde `c0a5cdd` üzerinde Google Colab Linux (Mesa
`llvmpipe`, Xvfb, `SDL_AUDIO_DRIVER=dummy`) ortamında
`studio_measure_large_map` ([map_perf_test.c](../tests/studio/map_perf_test.c))
ile 3 katmanlı (`bg`, `fg`, `col`) ve FNV-1a sağlama toplamlı `.mtmap`
dosyaları için 3 turlu ortanca yükleme süresi, tepe yığın belleği, görünür
alan kırpma süresi (`p50`/`p95`, 60 kayan kamera karesi), kırpılan hücre
oranı ve süreç RSS/HWM değerleri ölçüldü (`missing=0`, `dup=0`,
`bad_rejected=1`, `after_free=0`).

| Harita | Hücre | Dosya (B) | Tepe yığın (B) | Yükleme (ms) | Kırpma p50 / p95 (ms) | Görünür (%) | RSS / HWM (KB) |
|---|---:|---:|---:|---:|---:|---:|---:|
| `32×32` | 1.024 | 3.104 | 7.168 | 0,024 | 0,0002 / 0,0003 | 16,602 | 146.480 / 146.480 |
| `128×128` | 16.384 | 49.186 | 114.688 | 0,261 | 0,0002 / 0,0002 | 1,038 | 146.480 / 146.480 |
| `256×256` | 65.536 | 196.642 | 458.752 | 1,007 | 0,0002 / 0,0003 | 0,244 | 146.480 / 146.480 |
| `512×512` | 262.144 | 786.466 | 1.835.008 | 4,214 | 0,0002 / 0,0004 | 0,065 | 146.480 / 146.480 |

Tekrar komutu: `python3 scripts/studyo-harita-dunya.py build-gpu/mathot-editor build-gpu/mathot-player`.
Kesik ve sağlama toplamı bozuk dosyalar sızıntısız reddedilir.

## Faz 2 · Mipmap, kenar genişletmeli atlas VRAM ve kare süresi farkı (D16.7)

2 Ocak 2027 tarihinde `96bdc16` üzerinde `mathot_texture_test --d167-report`
([texture_mipmaps.c](../tests/texture_mipmaps.c)) ile `256×256` RGBA8 sRGB
dokularında kuramsal mip zinciri baytları (`mt_mipmap_chain_bytes`), gerçek
Vulkan `VkDeviceMemory` tahsisi (`MtTextureMipInfo.vram_bytes`) ve `%58`
küçültmede 32 sprite'lık kare süresi (`12` ısınma + `48` ölçüm karesi,
doğrulama katmanı kapalı) ölçüldü.

### VRAM farkı (`256×256` RGBA8 sRGB, Mesa `llvmpipe` Vulkan `1.4.318`)

| Profil / düzen | Mip seviyesi | Sayfa boyutu | Kuramsal RGBA8 (B) | Vulkan `VkDeviceMemory` (B) | Fark (`Single`'a göre) |
|---|---:|---|---:|---:|---:|
| `Pixel Art` / `Legacy` (`mips=OFF`) | 1 | `256×256` | 262.144 | 262.144 | Referans (`1,00×`) |
| `Smooth 2D` (`mips=ON`) | 9 | `256×256` | 349.524 | 350.464 | **+%33,69** (`+88.320` B) |
| `Smooth 2D` genişletmeli atlas (`4×4` `64×64`, `pad=4`, `align=8`, `mips=ON`) | 9 | `288×288` | 442.344 | 448.768 | **+%71,19** (`+186.624` B) |

### Kare süresi farkı (`32` sprite @ `%58` küçültme, doğrulama katmanı kapalı)

| Çizim katmanı / aygıt | Profil | Tek seviye (`p50 / p95`) | Trilinear mip (`p50 / p95`) | Karma sahne (`p50 / p95`) | Trilinear farkı (`p50`) |
|---|---|---:|---:|---:|---:|
| **Vulkan yazılım (`llvmpipe`, LLVM 20.1.2)** | Clang 18 Release | 1.087,5 / 1.449,2 µs | 1.588,0 / 1.719,8 µs | 1.408,9 / 1.592,7 µs | +%46,0% (yazılım örnekleme) |
| **Vulkan yazılım (`llvmpipe`, LLVM 20.1.2)** | Clang 18 Debug | 1.214,8 / 1.408,0 µs | 1.739,9 / 1.928,1 µs | 1.394,1 / 1.603,5 µs | +%43,2% (yazılım örnekleme) |
| **CPU yazılım çizicisi (`soft2d`)** | 4 CPU profili | `soft2d.soft2d` + `renderer.mipmap` `<= 0,01 s` | — (yalnız CPU mip/padding doğrulaması) | — | Ayrı CPU katmanı |
| **Fiziksel GPU (NVIDIA / AMD / Intel)** | Release | *Bu oturumda ölçülmedi* | *Bu oturumda ölçülmedi* | *Bu oturumda ölçülmedi* | Fiziksel donanım koşusu gerekli |

- **Sınır ve yorum:** `llvmpipe` CPU üzerinde trilinear örnekleme iki mip
  seviyesini yazılımda harmanladığı için `%43–%46` CPU maliyeti görülür;
  donanım doku birimleri olan fiziksel GPU'larda trilinear mip önbellek
  yerelliğini artırdığından bu fark fiziksel GPU'yu temsil etmez. Fiziksel
  GPU sonuçları ayrı ölçülmeden yazılım sonuçlarıyla birleştirilmez.
- **Tekrar komutu (doğrulama katmanı kapalı):**
  `SDL_VIDEO_DRIVER=x11 ./build-gpu-rel/mathot_texture_test --d167-report /tmp/d167-out`

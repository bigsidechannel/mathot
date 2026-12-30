# Mathot 2D Motor Dalga Kuyruğu

Bu belge [vizyon](VIZYON.md), [2D motor yol haritası](2D_MOTOR_YOL_HARITASI.md),
[ana plan](MASTER_PLAN.md) ve [güncel devir](DURUM.md) temel alınarak
otonom geliştirme paketlerini (`Dalga 1 -> 8`) ve insan/dış donanım
gerektiren maddeleri (`BLOCKED_HUMAN`) izler.

## Durum İşaretleri

- `[ ]` Planlandı
- `[~]` Uygulanıyor
- `[?]` Uygulandı, doğrulama bekliyor
- `[x]` Tamamlandı ve doğrulama kapısından geçti

## Dalga 1 · Görsel Çizim, Kamera ve Efekt Stüdyosu

| Paket | Durum | Kapsam | Commit | Kanıt |
|---|---|---|---|---|
| D1.1 | `[x]` | Vulkan 2D `MtRenderTarget`, `MT_BLEND_MULTIPLY`/`PREMULTIPLIED`, `MtPostProcess2` + özel SPIR-V | `4dded75` | debug 48/48, gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2 |
| D1.2 | `[x]` | Stüdyo/oyuncu gerçek GPU 2D ışık haritası (`MtRenderTarget`) ve GPU Post-Process (`Bloom`/`CRT`) | `521633a` | gpu 48/48, night 71/71, ASan/LSan 71/71, `--test-lighting-gpu`, gorsel 2/2, teslim |
| D1.3 | `[x]` | Etkileşimli sprite atlas ızgara dilimleyici ve tek-sayfa GPU UV alt-bölge çizimi (#76) | `51da5db` | gpu 48/48, night 71/71, ASan/LSan 71/71, sprite-anim OK, gorsel 2/2 |
| D1.4 | `[x]` | Görsel parçacık editörü canlı önizleme ve 2D kamera ölü bölge / paralaks düzenleme (#77) | `72b7920` | debug 45/45, gpu 48/48, night 71/71, ASan/LSan 71/71, kamera OK, teslim OK, gorsel 2/2 |

## Dalga 2 · Dünya, Harita ve Oyun Fiziği

| Paket | Durum | Kapsam | Commit | Kanıt |
|---|---|---|---|---|
| D2.1 | `[x]` | Tilemap boyama stüdyosu: katmanlı fırça/silgi/doldurma, auto-tile, çarpışma ve A* ızgarası (#81) | `47abe7c` | gpu 48/48, night 71/71, ASan/LSan 71/71, harita OK, map_perf OK, gorsel 2/2 |
| D2.2 | `[x]` | Tam 2D fizik gövdeleri, trigger, CCD ve platformer/top-down denetçisi | `4317486` | gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2 |
| D2.3 | `[x]` | Play kipinde canlı fizik hata çizimi (şekiller, temas noktaları, hız vektörleri) | `8e4a20f` | debug 45/45, gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2, harita/teslim OK |

## Dalga 3 · Animasyon, Ses Mikseri ve Oyun İçi UI

| Paket | Durum | Kapsam | Commit | Kanıt |
|---|---|---|---|---|
| D3.1 | `[x]` | Görsel keyframe zaman çizelgesi ve `mathot-player` milisaniye eşliği | `8572059` | gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2 |
| D3.2 | `[x]` | Görsel ses mikseri, geçiş/döngü ve olay bağlantıları (#79) | `28ed10e` | gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2 |
| D3.3 | `[x]` | Çapa tabanlı HUD/menü, `i18n` çoklu dil ve tuş yeniden atama editörü (#80) | `e48642a` | debug 45/45, gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2, teslim OK |

## Dalga 4 · Gelişmiş Oyun Mantığı ve Canlı Betik Köprüsü

| Paket | Durum | Kapsam | Commit | Kanıt |
|---|---|---|---|---|
| D4.1 | `[x]` | Zengin kodsuz kural motoru: değişkenler, zamanlayıcılar, `MtFsm`, adım adım izleme (#78) | `049fa22` | gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2, teslim OK |
| D4.2 | `[x]` | C23 + `script_vm` canlı hot-reload ve AI/pathfinding bileşeni bağlama | `423bca8` | debug 45/45, gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2, teslim OK |

## Dalga 5 · Profesyonel Editör Üretkenliği ve Tanı

| Paket | Durum | Kapsam | Commit | Kanıt |
|---|---|---|---|---|
| D5.1 | `[x]` | Varlık kimliği, bağımlılık grafiği, eksik varlık tanısı ve tek tıkla onarım | `cb7b2b8` | gpu 48/48, night 71/71 (0 uyarı), ASan/LSan 71/71, gorsel 2/2, teslim OK |
| D5.2 | `[x]` | Canlı Profiler (p50/p95, çizim çağrısı, bellek), hatadan nesneye gitme ve `MtReplayLog` hata tekrarı (#83) | `63a6fa2` | gpu 48/48, night 71/71 (0 uyarı), ASan/LSan 71/71, gorsel 2/2, teslim OK |
| D5.3 | `[x]` | Büyük sahne ölçeklenebilirliği: etiket/katman arama ve kilitler (#75) | `8ced25a` | debug 45/45, gpu 48/48, night 71/71 (0 uyarı), ASan/LSan 71/71, gorsel 2/2, teslim OK |

## Dalga 6 · Çok Türlü Gerçek Oyun Kanıtı ve Teslim

| Paket | Durum | Kapsam | Commit | Kanıt |
|---|---|---|---|---|
| D6.1 | `[x]` | İkinci ve üçüncü tür kanıt oyunları (2D platformer, üstten görünüş aksiyon; [kanıt oyunları](KANIT_OYUNLARI.md)) | `25b5e8d` | `PROOF_GAMES_D61_OK` (2/2 GPU+ASan+paket), gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2, teslim OK |
| D6.2 | `[x]` | Temiz Linux/Windows paket + C23 SDK ve eski kayıt geriye uyumluluk matrisi (#82; [paket ve uyumluluk](PAKET_UYUMLULUK.md)) | `c918222` | `47/47` SDK göçü, Linux/Windows paket OK (15 GPU testi), `STUDIO_LEGACY_COMPAT_D62_OK`, `legacy_player=1`, gpu 48/48, night 71/71, ASan/LSan 71/71, gorsel 2/2, teslim OK |

## Dalga 7 · Derleme ve regresyon güvenilirliği

- [x] D7.1 Geçici HTTP hatalarında üç denemeyi koru. SHA-256 doğrulanmadan dosyayı önbelleğe alma. İlk hatadan dönüşü, bozuk içeriği, kalıcı hatayı ve çevrimdışı kullanımı yerel HTTP sınamasıyla doğrula. X11 normal ve ASan/UBSan 72/72. İlk varsayılan koşuda renderer.present aşama 2 zaman aşımı D7.4 kapsamında.
- [x] D7.2 Geçersiz test komutları pencere açmadan reddediliyor. X11 normal ve ASan/UBSan 73/73, ızgara, üst üste seçim, kamera ve iki görsel referans geçti.
- [x] D7.3 Linux CTest ve Windows paketlemesi aynı 15 GPU testini denetliyor. Eksik ve fazla ad senaryosu yakalandı. X11 normal ve ASan/UBSan 74/74.
- [x] D7.4 Varsayılan SDL Wayland sürücüsünde uçuşta kalan ACTIVATED configure olayının küçültme bayrağını sıfırlaması (renderer.present aşama 2 zaman aşımı) SDL_SyncWindow senkronizasyonu ve gecikmiş ilk etkinleştirme korumasıyla giderildi. Varsayılan Wayland sürücüsünde ardışık 20 normal ve 10 ASan/UBSan tekrarı, X11 tam küçültme/geri açma döngüsü ve X11 normal/ASan/UBSan 74/74 geçti.
- [x] D7.5 mathot-player geçersiz argümanları, boş/eksik değerleri, --smoke-frames olmadan verilen test seçeneklerini, bozuk pencere boyutlarını ve eksik/bozuk proje, paket, sahne, girdi veya çıktı yollarını pencere açmadan reddediyor (`player.invalid_args`). Varsayılan sürücüde `player.invalid_args`, X11 normal ve ASan/UBSan 75/75, çoklu sahne, eski kayıt uyumluluğu, editör-oyuncu eşliği ve 2/2 görsel referans geçti.
- [x] D7.6 oyun-paketle.py ve varlik-denetle.py geçersiz yol, sağlama toplamı, eksik/harf uyumsuz varlık ve geçersiz `--remap` girdilerini kaynak ve önceki çıktıyı koruyarak reddediyor; Linux CTest `tools.packager_audit` eklendi. X11 normal ve ASan/UBSan 76/76, `studyo-paket.py`, `studyo-varlik-denetimi.py`, `studyo-iki-sahne.py` ve `studyo-coklu-sahne.py` geçti.
- [x] D7.7 sahne-birlestir.py ve atlas-aktar.py sıkı FNV-1a/graf doğrulaması, `src/editor/scene.c` uyumlu büyük uçlu IEEE-754 hex float (`>f`, `1.0f=3f800000`, `NaN`/`Inf` reddi), birleşik ebeveyn döngüsü/eksik ebeveyn reddi, tam PNG bütünlük doğrulaması ve `.bak` yedeğini koruyan atomik geri alma ile güçlendirildi; Linux CTest `tools.merge_atlas` eklendi.
- [x] D7.8 hata-tekrar.py sıkı boolean onay, izin listesi tabanlı kişisel veri ayıklaması, `NaN`/kesik kare/fazladan düğüm sapma tespiti, kod enjeksiyonuna karşı korumalı atomik gerileme testi üretimi ve CLI doğrulaması ile güçlendirildi; Linux CTest `tools.crash_repro` eklendi.
- [x] D7.9 paketle-windows-editor.py, paketle-uygulamalar.sh ve tracy-kontrol.py boş/geçersiz yol, ikili biçim (PE/ELF), sembolik bağlantı, bozuk CSV (eksik sütun, `NaN`/`Inf`, tutarsız örnek, sıfır/çoklu sınırlı bölge) reddi ve önceki çıktıyı koruyan atomik arşiv/SHA-256 yazımıyla güçlendirildi; Linux CTest `tools.packaging_tracy` eklendi.
- [x] D7.10 gpu-paketi.py, windows-test-diski.sh ve api-belgesi.py boş/aygıt/sanal sistem yolu, PE ikili biçimi, sembolik bağlantı ve Doxyfile enjeksiyonu reddi ile önceki çıktıyı koruyan atomik arşiv, disk görüntüsü ve `html/` değişimiyle güçlendirildi; Linux CTest `tools.gpu_disk_api` eklendi.
- [x] D7.11 tuketici-kontrol.py, colab_cpu.py ve colab.sh sıkı girdi/derleyici/depo kaynağı doğrulaması, güvenli arşiv açma, genişletilmiş yerel yol sızıntısı ve kirli çalışma ağacı reddi ile önceki çıktıyı koruyan atomik arşiv/günlük yazımıyla güçlendirildi; Linux CTest `tools.consumer_colab` eklendi.
- [x] D7.12 windows-gpu.sh, senkron-kontrol.sh ve test-verisi.sh ön araç/argüman doğrulaması, arşiv üyesi ve SHA-256/sembolik bağlantı reddi, Git kilit/çok satırlı `ls-remote` denetimi ve önceki çıktıyı koruyan atomik yazımla güçlendirildi; Linux CTest `tools.build_sync_fixtures` eklendi.
- [x] D7.13 belge-kontrol.py, kalite-kontrol.py ve tools/pack.py girdi/bağlantı/sürüm/başlık çapası doğrulaması, aygıt/FIFO/sembolik bağlantı reddi ve fsync destekli üzerine yazmayan atomik .pak üretimiyle güçlendirildi; Linux CTest `tools.docs_quality_pack` eklendi.
- [x] D7.14 gorev.py, tools/editor_art.py ve studyo-zorder-hizala.py girdi/bağlantı/çizim ve tam PNG (IHDR/CRC32/IDAT) doğrulaması, aygıt/FIFO/sembolik bağlantı reddi ve fsync/yedek geri almalı atomik PNG üretimiyle güçlendirildi; Linux CTest `tools.task_art_zorder` eklendi.
- [x] D7.15 studyo-kare-olcum.py, studyo-olcek.py ve studyo-guncelleme.py girdi/yürütülebilir/ELF-prob/ölçüm ve tam PNG bütünlük doğrulaması, aygıt/FIFO/sembolik bağlantı reddi ve önceki çıktıyı koruyan fsync destekli atomik JSON/PNG/referans üretimiyle güçlendirildi; `examples/studio/frame_metrics.c` içindeki `studio_count_live_textures` tek yaprak atlas (`sheet_texture`) ve ışık (`light_radial_tex`, `lightmap_rt`) ömrüyle hizalandı; Linux CTest `tools.frame_scale_update` eklendi.
- [x] D7.16 studyo-paket.py, studyo-paketle-editor.py ve studyo-varlik-denetimi.py girdi/yürütülebilir/PE64/fikstür ve güvenli tar/zip arşiv (CRC32, `.sha256`, üye türü ve dizin geçişi) doğrulaması, aygıt/FIFO/sembolik bağlantı reddi, `windows-gpu.yml` `$studio/fixtures` düzeni uyumu ve önceki çıktıyı koruyan `fsync` destekli atomik JSON üretimiyle güçlendirildi; Linux CTest `tools.studio_pack_audit` eklendi.
- [x] D7.17 studyo-teslim.py, studyo-coklu-sahne.py ve studyo-iki-sahne.py girdi/yürütülebilir/ELF64/PE64/PNG/WAV/FNV-1a ve güvenli tar/zip arşiv (`.sha256`, CRC32, üye türü ve dizin geçişi) doğrulaması, aygıt/FIFO/sembolik bağlantı reddi, `windows-gpu.yml` `$studio` çapraz platform paketleme uyumu ve önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir`/`--json-out` üretimiyle güçlendirildi; Linux CTest `tools.studio_delivery_scenes` eklendi.
- [x] D7.18 studyo-sprite-anim.py, studyo-atlas-anim.py ve studyo-kurtarma.py girdi/yürütülebilir/ELF64/PNG/FNV-1a doğrulaması, aygıt/FIFO/sembolik bağlantı reddi ve önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir`/`--json-out` üretimiyle güçlendirildi; Linux CTest `tools.studio_anim_recovery` eklendi.
- [x] D7.19 studyo-birlestir.py, studyo-anim.py ve studyo-performans.py girdi/yürütülebilir/ELF64/PE64/PNG/FNV-1a/ölçüm doğrulaması, aygıt/FIFO/sembolik bağlantı reddi, `windows-gpu.yml` `$studio` düzeni uyumu ve önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir`/`--json-out` üretimiyle güçlendirildi; Linux CTest `tools.studio_merge_anim_perf` eklendi.
- [x] D7.20 studyo-ayirici.py, studyo-eslik.py ve studyo-atlas.py girdi/yürütülebilir/ELF64/PE64/WAV/PNG/FNV-1a/piksel eşliği doğrulaması, aygıt/FIFO/sembolik bağlantı reddi, `$studio/fixtures` uyumu ve önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir`/`--json-out` üretimiyle güçlendirildi; Linux CTest `tools.studio_splitter_parity_atlas` eklendi.
- [x] D7.21 studyo-kalici.py, studyo-kurallar.py ve studyo-hata-tekrar.py girdi/yürütülebilir/ELF64/PE64/WAV/PNG/FNV-1a/geri-üretim paketi doğrulaması, aygıt/FIFO/sembolik bağlantı reddi, `studyo-kurallar.py` için `$studio/fixtures` uyumu ile atomik `--shots-dir` ve üç araçta önceki çıktıyı koruyan `fsync` destekli atomik `--json-out` üretimiyle güçlendirildi; Linux CTest `tools.studio_persist_rules_repro` eklendi.
- [x] D7.22 Gizmo, ergonomi ve çekmece araçlarında yürütülebilir dosya, PNG, WAV ve FNV-1a denetimi, aygıt ve bağlantı reddi, hata halinde önceki PNG ve JSON çıktılarının geri yüklenmesi tamamlandı. Linux CTest `tools.studio_gizmo_ergonomy_drawer` ve Colab'da iki boyutlu editör deneyi geçti.
- [x] D7.23 Editör, animasyon ve sahne araçlarında PNG piksel akışını sınırlı aç, kesik veya ek akışı reddet ve eski çıktıları koru.
- [x] D7.24 Teslim ve animasyon regresyonlarını adım adım ölç, yapay editör başlangıcını ve görüntü üretimini hızlandır.
- [x] D7.25 PNG parça sırası bozuksa (yinelenen başlık veya kesintili IDAT) önceki çıktıları koruyarak reddet.
- [x] D7.26 PNG filtre çözümünü ortaklaştır ve beş filtrenin aynı görüntü için aynı sonucu verdiğini doğrula.
- [x] D7.27 İndeksli PNG dosyalarında palet indeks sınırları, eksik/geçersiz `PLTE` ve `tRNS` hataları ile geçerli düşük bit derinlikleri (1/2/4/8 bit, satır sonu dolgu bitleri, beş PNG filtresi ve Adam7 geçişi) ortak `studio_png.py` ve `tests/studio_png_stream.py` ile doğrulandı; Colab'da Debug/ASan/UBSan 73/73 ve 21 depo PNG'si geçti.
  - [x] RGB8 saydam rengini teslim, kurallar ve animasyon kontrollerinde koru.
  - [x] Saydam kareyi animasyon aracında uçtan uca reddet ve eski ekran görüntüsüyle raporun değişmediğini doğrula.
- [x] D7.28 Gizmo, ergonomi, çekmece, ayırıcı, eşlik ve atlas denetimlerinde ortak PNG okuyucusunu doğrula. RGB ve RGBA dönüşüm boyutunu sınırla, hata durumunda mevcut çıktıları koru.
- [x] D7.29 Eşlik aracında (`studyo-eslik.py`) ve ortak `studio_png.py` modülünde yalnız karşılaştırılan alan RGB8 satırlarına dönüştürülerek kırpma PNG kodlaması ile PAE/MAE hesabı satır akışına taşındı; mevcut piksel farkı ölçüleri ve hata durumunda önceki çıktılar korundu.
- [x] D7.30 Kalan beş araçtaki (`studyo-anim`, `studyo-kare-olcum`, `studyo-guncelleme`, `studyo-zorder-hizala`, `studyo-paketle-editor`) satır içi PNG okuyucuları ortak `studio_png` modülüne (`read_png(..., expected_size=...)` ve `read_rgb_rows`) taşındı, bu beş araçta sınırsız `zlib.decompress` kullanımı kaldırıldı ve `windows-gpu.yml` paketine `scripts/studio_png.py` eklendi.
- [x] D7.31 Kalan son üç araçtaki (`studyo-paket`, `studyo-varlik-denetimi`, `atlas-aktar`) satır içi PNG okuyucuları ortak `studio_png` modülüne (`read_png(..., max_dim=...)`) taşındı, `scripts/` altındaki sınırsız `zlib.decompress` kullanımı tamamen kaldırıldı ve tüm stüdyo/atlas betiklerinde tek PNG doğrulama yolu tamamlandı.
- [x] D7.32 Depo genelinde kalan son iki PNG doğrulayıcısı (`tools/editor_art.py` içindeki sınırsız `zlib.decompress` okuyucusu ve `scripts/kalite-kontrol.py` içindeki yalnız imza kontrol eden `_validate_png_bytes`) ortak `studio_png` modülüne (`read_png(..., rgb8=True, allow_interlace=True, expected_size=...)`) taşındı; `scripts/` ve `tools/` altında sınırsız `zlib.decompress` kullanımı kalmadı.
- [x] D7.33 `scripts/test-verisi.sh` içindeki satır içi PNG başlık kontrolü ortak `studio_png` modülüne (`read_png(..., expected_size=(16, 12))`) taşındı ve eksik/sembolik bağlantılı `studio_png.py` reddi eklendi; `tests/build_sync_fixtures.py` gerçek PNG üretimi ile 11 bozuk akış/parça/biçim/boyut ve sentinel koruma testiyle, `tests/studio_png_stream.py` ise `test-verisi.sh` ortak okuyucu ve depo fikstür PNG denetimiyle güncellendi.

## Dalga 8 · 2D Motor Kabul Kanıtları

- [x] D8.1 2D fizik kabul ölçütleri C23 API ve testleriyle kanıtlandı: `06.04` (`tests/physics2.c` içinde `MtInput`+`MtStepper2` ile 30/60/120 Hz ve düzensiz kare aralıklarında bit düzeyinde eşitlik), `06.05` (geriye uyumlu `mt_raycast_aabb2_filtered` API'si, `tests/adv2d.c` katman/maske/eşit uzaklık/sentinel testleri) ve `06.08` (`tests/physics2_ext.c` ileri/geri çoklu bölge `ENTER`/`STAY`/`EXIT` sırası, katman geçişi, üç kare hızı eşliği ve geçersiz girdi testleri); atlas ölçütleri güncellendi.
- [x] D8.2 `5e88281` üzerinde Colab GCC 13.3.0 ile `tests/physics2.c` Debug, Release, ASan ve UBSan koşuları geçti. 06.06 için yön değiştiren yatay platformda 30 adım boyunca sürtünmeli ve sürtünmesiz gövdeler karşılaştırıldı. 06.07 için eşit kütleli iki gövdenin konum ve hızları yeniden başlatmadan sonra 120 adımın her birinde eşleşti.

- [x] D8.3 01.08 · `8ba84ce` Colab GCC 13.3.0 üzerinde 216.000 karede 64 canlı yuva ve 896 bayt tepe kullanımı ölçüldü. 211 dolu havuz denemesi güvenli biçimde reddedildi. Dört profilde de kapanışta canlı yuva sayısı ve arena konumu sıfırdı.
- [x] D8.4 01.09 · `a44f111` üzerinde dört üreticiyle 30 Colab koşusunda 491.590 kabul edilen iş tam bir kez tamamlandı. Dolu ve kapalı kuyruk, geri çağrıdan kapatma ve en küçük kurulu paket geçerli.

- [x] D8.5 01.10 · Colab Linux Debug `d3c8cee` üzerinde 1.0.0 ile güncel paket 19 sonuçta eşleşti. Özgün günlük testi ve 47 tüketici geçti. `419f80b` üzerinde eksik geçmiş, yanlış hata kodu ve çift boş çıktı reddedildi.
- [x] D8.6 02.10 · `54316be` Colab Linux Xvfb llvmpipe: `editor.keyboard` (4,83 sn) ve `studyo-klavye.py` geçti (`keyboard_ok focus=26 align=2 undo=2 redo=1 branch=1 reopen=2`). `build-debug` 76/76 geçti.
- [x] D8.7 02.11 · `54316be` Colab Linux Xvfb llvmpipe: `1360x824` ve `960x660` pencerelerinde aynı 26 adımlı odak sırası doğrulandı; `studyo-{agac,coklu,hizala,ergonomi}.py` geçti.
- [x] D8.8 03.07 · `b5afbd5` Colab Linux Xvfb llvmpipe: dışbükey poligon collider (`STUDIO_COLLIDER_POLYGON`), köşe sürükleme, içbükey/eksik `poly|` reddi, `Escape` iptali ve tek adım Ctrl+Z/Ctrl+Y geri alma doğrulandı (`STUDIO_PHYSICS_OK ... poly_sat=1`, `editor.collider_prefab` 9,73 sn, dar `<236 px` Inspector 2×2 sarma).
- [x] D8.9 03.08 · `b5afbd5` Colab Linux Xvfb llvmpipe: `mathot-editor`, `mathot-player --project` ve `mathot-player --pak` 90 sabit karede poligon/kutu/daire/tetikleyici ve asimetrik katman-maske durumunda bayt bayt eşleşti (`editor.collider_prefab` 9,73 sn, `PLAYER_EDITOR_SYMS=0`).
- [x] D8.10 03.09 · `b5afbd5` Colab Linux Xvfb llvmpipe: yeniden aktarılan `mathot-prefab-v1` kaynağında yerel ad/ölçek/dönüş/poligon değişiklikleri korundu, `PREFAB_SYNC` tek adımda geri alınıp yinelendi, `mathot-prefab-v2` reddedildi; `studyo-{prefab,prefab-ui,gizmo,ayirici,klavye}.py` 5/5, `build-debug` 76/76 ve `build-asan` 76/76 geçti.
- [x] D8.11 04.08 · `eae7850` Colab Linux Xvfb llvmpipe: dört pencere oranında (`320x180`/`320x240`/`240x240`/`180x320` çekirdek; `640x360`/`640x480`/`480x480`/`360x640` `mathot-player`) saydam alfa/toplamsal/önceden çarpılmış katman karışımı birebir eşleşti ve `--project` == `--pak` piksel eşliği doğrulandı (`renderer.sprites` 0,97 sn, `editor.render2d` 3,94 sn, `render2d_ok aspects=4 pixel_jitter=0 draw_budget=1 pak_parity=1`).
- [x] D8.12 04.09 · `eae7850` Colab Linux Xvfb llvmpipe: `world.c` tam piksel kamera çift yuvarlaması ve tek boyutlu sprite kenar kayması giderildi; `studio_camera2d_measure_jitter` ve gerçek GPU kare yakalamada 24 karede `114 px` hareket boyunca hem çift (`48x48`) hem tek (`35x35`) nesnede `0 px` boyut titreşimi ve `0,000 px` göreli kayma doğrulandı (`RENDER2D_PIXELCAM_OK frames=24 w_jitter=0 h_jitter=0 rel_drift=0.000 reversals=0 move_px=114`, `renderer.sprites` 2×2 doğrusal negatif kontrolü geçti).
- [x] D8.13 04.10 · `eae7850` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_renderer_draw_budget*` API'si, `studio_debug_set_draw_budget`, Perf HUD bütçe uyarısı ve `mathot-player --draw-budget` eklendi; 64 sprite `1` çizim çağrısında bütçe içi kaldı (`crowd_draws=1 within_exceeded=0`), 6 çok dokulu sprite sıkı bütçede yakalandı (`tight_draws=6 tight_exceeded=2`, negatif oyuncu `limit=1 exceeded=5`), `PLAYER_EDITOR_SYMS=0`, `studyo-perf-hud.py`, `build-debug` 76/76 ve `build-asan` 76/76 geçti.
- [x] D8.14 05.04 · `c0a5cdd` Colab Linux Xvfb llvmpipe: çok katmanlı karo (`bg`/`fg`/`col`) kaydı ve iki süreç yeniden açma doğrulandı; bozuk/v2 `.tiles` reddedildi, 60 sabit karede `mathot-editor`, `mathot-player --project` ve `mathot-player --pak` durumları bayt bayt eşleşti (`MAP_WORLD_REOPEN_OK bg=4 fg=3 col=3 hero_x=0.5500 bad_rejected=1`, `ed_pae=1`, `PLAYER_EDITOR_SYMS=0`).
- [x] D8.15 05.05 · `c0a5cdd` Colab Linux Xvfb llvmpipe: `tile_col_rev` tabanlı anında A* yenilemesi (`sim.c`, `workspace.c`, `commands.c`, `input_events.c`) ve `tests/adv2d.c` engel silme testleri eklendi; silme/Undo/Redo, dolambaç->kestirme (`16 -> 8`) ve canlı Play'de 1 adımda yol yenileme geçti (`MAP_WORLD_NAV_OK blocked=0 opened=8 undo=0 redo=8 detour=16 shortcut=8 live_replan_ticks=1 crossed_x=3.500`).
- [x] D8.16 05.06 · `c0a5cdd` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_tilemap_clamp_camera` API'si ile `studio_camera2d_step_clamped` ve `studio_camera2d_measure_boundary` eklendi; 4 pencere oranında sarsıntı kırpması ve oda geçişi sıfır taşma ve sıfır sekmeyle geçti (`MAP_WORLD_CAM_OK aspects=4 overshoot=0.0000 reversals=0 clamped_frames=254 max_step=0.4049 shake_clamped=1 zone_settle=0.0000`).
- [x] D8.17 05.07 · `c0a5cdd` Colab Linux Xvfb llvmpipe: `studio_measure_large_map` (`32x32`..`512x512`, 3 katman disk I/O + FNV-1a + görünür kırpma) eklendi; `512x512` haritada `peak_bytes=1835008`, `load_ms=4.214`, `p50=0.0002ms`, `p95=0.0004ms`, `vis_pct=0.065`, `rss_kb=146480`, `missing=0 dup=0`, `bad_rejected=1 after_free=0`, `build-debug` 76/76 ve `build-asan` 76/76 geçti.
- [x] D8.18 07.06 · `d02610f` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_anim_transition_begin`/`mt_anim_transition_step` (`MtAnimEvent`, `MtAnimTransition`) ve stüdyo döngü tek-tetikleme toplayıcısı `studio_anim_events_collect_cycle` (`event_fired_mask` + aynı an ad tekilleştirmesi) eklendi; çıkan/giren klipte çakışan olay 5 adım örüntüsünde (1 ms..200 ms) ve anlık geçişte tam bir kez tetiklendi (`trans_once=1`, `animation.animation` 0,00 sn, `CI_TIDY_RC=0 DIAGS=0`).
- [x] D8.19 07.07 · `d02610f` Colab Linux Xvfb llvmpipe: 6 kanal / 17 anahtar kare / 5 `StudioEaseKind` eğrisi (102 yoğun örnek) iki ayrı editör sürecinde yeniden açılışta karşılaştırıldı ve bozuk/v2/yinelenen `.timeline` kayıtları reddedildi (`ANIM_ADV_CURVES_OK samples=102 eases=5 max_err=0.000001 bad_rejected=1`, `tween.tween` 0,00 sn).
- [x] D8.20 07.08 · `d02610f` Colab Linux Xvfb llvmpipe: `.timeline` olay yükleri (`shake=`, `burst=`) ile kamera sarsıntısı ve parçacık patlaması aynı karede başlatıldı; `mathot-editor`, `mathot-player --project` ve `mathot-player --pak` f11/f12/f48 durum ve piksel eşliğinde geçti (`ANIM_ADV_SYNC_OK fired=2 ev_frame=12 cam_frame=12 pt_frame=12 frame_delta=0 particles=12 shake_px=9.94 fsm_final=Done trans_once=1`, `anim_adv_ok ... pak_parity=1 ed_pae=1`, `PLAYER_EDITOR_SYMS=0`, `build-debug` 76/76, `build-asan` 76/76).
- [x] D8.21 08.03 · `9917859` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_audio_play_bus` (`MtVoiceSpec`) ve stüdyo `studio_audio_mix_add_stereo`/`studio_audio_mix_stats` ile aygıtsız PCM karışımı doğrulandı; iki bağımsız motorda bit düzeyinde eşitlik, blok bölme (`1x4800`/`4x1200`), 0,5× ölçekleme ve doğrusal süperpozisyon geçti (`AUDIO_CORE_OK offline_hash=524a81a3e34afa75 ...`, `AUDIO_ADV_OFFLINE_OK hash=1c9f5451d4084d55 frames=12000 diff=0.000000 scale_ratio=0.5000 superpose_diff=0.000000`, `CI_TIDY_RC=0`).
- [x] D8.22 08.04 · `9917859` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `MtAudioBusMixer`, `mt_audio_bus_mixer_default`, `mt_audio_bus_mixer_gain` ve `mt_audio_set_mixer` eklendi; `.audio` ayrıştırıcısı sıkılaştırıldı; `SFX`/`MUSIC` solo, solo+mute, master mute ve bozuk mikser reddi hem gerçek PCM karışımında hem stüdyoda doğrulandı (`solo_diff=0.000000 others_rms=0.0000 bad_rejected=1`, `studyo-ses-grup.py` silent+dummy geçti).
- [x] D8.23 08.05 · `9917859` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_audio_pan` ve `mt_audio_set_spatial` (`ma_pan_mode_balance`) ile zaman çizelgesi uzamsal olay yönlendirmesi ve `audio_rt` telemetrisi eklendi; hareketli kaynakta monoton sol-merkez-sağ denge, ayna simetrisi ve menzil dışı sessizlik doğrulandı (`pan_bal=0.9420`, `AUDIO_ADV_SPATIAL_OK bal_left=-0.7143 bal_center=0.0000 bal_right=0.7143 out_of_range=0`, `editor.audio_adv` f6/f24/f42 `mathot-editor`/`--project`/`--pak` bayt eşliği).
- [x] D8.24 08.06 · `9917859` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_audio_stop_bus`, `mt_audio_stop_all`, `mt_audio_voice_count` ve `studio_audio_stop_all` eklendi; `studio_unload` içindeki `s->sound` sıfırlama eksiği giderildi; `MtScenes` geçişinde/kapanışında (`scene_voices=0 scene_bytes=0`), editör sahne değişiminde, çalışma anı `scene2.mtscene` geçişinde ve Play durdurmada ses akışı kapatıldı (`AUDIO_ADV_SCENE_RELEASE_OK editor_switch_closed=1 runtime_switch_closed=1 stop_play_closed=1`, `audio_adv_ok offline=1 solo=1 spatial=1 scene_release=1 pak_parity=1`, `build-gpu` 11/11, `build-debug` 76/76, `build-asan` 76/76, `build-ubsan` 3/3).
- [x] D8.25 09.03 · `6f9e546` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `MtKeyBinding`, `MtKeyRebind`, `mt_input_unbind`, `mt_input_rebind` ve `mt_input_get_bindings` ile stüdyoda `key_prim_down`/`key_sec_down`, `SDL_SCANCODE_COUNT` doğrulaması, sıkı `.input` ayrıştırıcısı ve `studio_input_map_axis2d_kb` eklendi; `MoveRight` `D -> L` ataması, Undo/Redo, 30 kare `mathot-editor`/`--project`/`--pak` durum eşliği ve bozuk `.input`/`.ui` reddi geçti (`INPUT_UI_REBIND_OK key=L old_d_dx=0.000 new_l_dx=2.333 bad_rejected=5`, `PLAYER_EDITOR_SYMS=0`).
- [x] D8.26 09.04 · `6f9e546` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `mt_ui_pointer_hover` (boş/devre dışı hedefte odak koruma), editörde `Tab`/`Shift+Tab`/`↓`/`↑` devri ve `mathot-player --test-input-script` (`key_down`/`key_up`/`mouse_move`/`mouse_click`) ile 10 karelik fare→boş alan→klavye→FSM geçişi ve üçlü durum eşliği doğrulandı (`INPUT_UI_FOCUS_OK hover_b2=3 empty_kept=3 down_b3=4 shift_tab_b2=3 act=fsm:OpenSettings fsm=Settings b2_xy=320,141`).
- [x] D8.27 09.05 · `6f9e546` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `MtUiTextWrapSpec`, `MtUiTextLayout`, `mt_ui_text_wrap` ve `mt_ui_text_wrapped` (UTF-8 kod noktası/kelime sarma, `max_lines` üç nokta kısaltması) ile stüdyo dar kapsayıcı/metin kırpması, sıkı `.ui` ayrıştırıcısı ve `input_ui_rt` (`ui_overflow=0`) telemetrisi eklendi; `320x480`/`360x640` editör ve `320x480` `mathot-player --project`/`--pak` sıfır taşma ve RGB8 piksel eşliğinde geçti (`INPUT_UI_UTF8_NARROW_OK overflow=0 w320_lit=1970 w360_lit=1970 out_lit=0`, `ui.ui_text` 0,16 sn).
- [x] D8.28 09.06 · `6f9e546` Colab Linux Xvfb llvmpipe: geriye uyumlu 1.x C23 `MtColorPair`, `mt_color_luminance`, `mt_color_contrast_ratio` ve `mt_color_grayscale` ile renk dışı üçlü geometrik odak çerçevesi (dış halka, iç çerçeve, sol çubuk `0xF5FAFF` ve `>` öneki) eklendi; saf gri tonlamada 3 odak hedefi ayrıştı (`INPUT_UI_NOCOLOR_OK classified=3/3 min_margin=0.783`, `input_ui_adv_ok ... pak_parity=1`, `CI_TIDY_RC=0`, `api-belgesi.py` 360 işlev, `build-gpu` hedefli 8/8 + `ui.*` 4/4, `build-debug` 76/76, `build-asan` 76/76, `build-ubsan` 5/5, `tuketici-kontrol.py` 47/47 göç).

## BLOCKED_HUMAN

Otomatik testlerle kapatılamayan, gerçek insan katılımcı veya fiziksel
donanım gerektiren maddeler aşağıda ayrı izlenir:

- **[#96](https://github.com/bigsidechannel/mathot/issues/96) İlk kullanıcıyla iki sahneli oyun akışını ölç:** Temiz kurulumdan başlayarak gerçek dış katılımcıyla iki sahne oluşturma, kaydetme, yeniden açma ve taşınan paketi çalıştırma gözlemi.
- **Fiziksel Windows GPU ve hoparlör doğrulaması:** Aynı Git commit'i üzerinde gerçek Windows makinesinde GPU çizimi ve hoparlör ses çıkışı doğrulaması.

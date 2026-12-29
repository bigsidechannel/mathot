# mathot

[Ana plan](docs/MASTER_PLAN.md) · [Yeni sohbet komutları](komutlar/README.md) · [Kabul listesi](docs/KABUL_KRITERLERI.md)

[Ürün vizyonu](docs/VIZYON.md) · [Mimari](docs/MIMARI.md) · [Yol haritası](docs/YOL_HARITASI.md) · [Editör hedefleri](docs/EDITOR_HEDEFLERI.md) · [Kilometre taşları](https://github.com/bigsidechannel/mathot/milestones)

[Belge rehberi](docs/README.md) · [Sürüm geçmişi](CHANGELOG.md) · [Sürüm politikası](docs/SURUMLER.md)

## 2D motor hedefleri

[![Mathot Progress Atlas — Vulkan ve C23 ile 2D motor hedefleri](docs/atlas/progress.svg)](docs/atlas/kriterler.tsv)

Her kare bir [kabul ölçütüne](docs/atlas/kriterler.tsv) karşılık gelir.
Örneğin **06.05**, Fizik alanındaki katman filtreli ışın sorgusudur.
Her ölçüt eşit ağırlıktadır. Yüzde, [2D yol haritasında](docs/2D_MOTOR_YOL_HARITASI.md)
tamamlandı olarak kaydedilen payı gösterir. Diğer motorlarla kalite karşılaştırması yapmaz.

[Gösterge rehberi](docs/atlas/README.md) · [İndirip tarayıcıda açılabilen etkileşimli harita](docs/atlas/index.html) · [Geliştirme paketleri](docs/DALGA_KUYRUGU.md)

<details>
<summary>İlerleme nasıl kaydedilir?</summary>

Ölçütün durumunu, kanıt kaynağını ve tamamlanma tarihini
`docs/atlas/kriterler.tsv` içinde kaydet. Paket bağlantılı satırlarda
durumu dalga kuyruğu belirler. Rapor gününü `docs/atlas/tarih.txt`
içinde güncelle. `python3 scripts/progress_atlas.py` ile SVG ve HTML
çıktılarını birlikte üret. Yeni paketler tek başına ürün yüzdesini artırmaz.

</details>

## Mathot

Linux ve Windows için C23 ile profesyonel, hızlı ve eksiksiz bir
**2D oyun üretim ortamı** olmayı hedefleyen motor; temiz projeden
bağımsız oynanabilir 2D oyuna giden akış önceliklidir (26 Aralık 2026
[vizyon kararı](docs/VIZYON.md)). İsteğe bağlı Vulkan 1.3 çizicisi 2D
sahneler çizer; mevcut 3B modülleri ve geçmiş kanıtlar 1.x C23
uyumluluğu kapsamında korunur, 3D/Unreal klonu hedefi yoktur.
[2D editör](examples/studio/README.md) sahne düzenleme ve oynatma
sunar. [Eksik iş akışları](docs/EDITOR_PLANI.md) ayrı izlenir.

[![mathot editörü](docs/editor.png)](examples/studio/README.md)

[Linux ve Windows uygulamalarını indir](https://github.com/bigsidechannel/mathot/releases/tag/v1.43.0) · [İlk sahnen](examples/studio/README.md) · [2D kod örneği](examples/sprites.c)

**Statik kütüphane** · Sürüm, günlük, [eylem eşleme ve sabit adım](src/input/README.md)
ile [2D dönüşümler](src/math/README.md) statik kütüphanededir.
[SDL3 örnekleri](src/platform/README.md) ve [Vulkan 1.3](src/renderer/README.md) isteğe bağlıdır.

[Dosya, görsel ve ses](docs/VARLIKLAR.md) için `MATHOT_FILES=ON`
ve `MATHOT_AUDIO=ON` seç. [Paketleme aracı](tools/README.md) klasörle
aynı yolları içeren tek bir dağıtım dosyası üretir.

[Sahne örneğinde](src/scene/README.md) oklarla manzarayı seçip Enter ile
geçiş yapabilirsin. [Menü](src/ui/README.md) kamera hareketinden bağımsızdır.

Debug ve Profile derlemelerinde F1 ile [konsolu](src/debug/README.md)
açabilirsin. `fps` komutu kare süresi, FPS ve çizim sayısını gösterir.

## Sürüm ve platform doğrulaması

1.0.0 ile [C23 kaynak uyumluluğu taahhüdü](docs/API.md) başlar.
1.1.0 ile [dünya ve ekran dönüşümleri](src/math/README.md) grafik kapalıyken de kullanılabilir.
Hazır Linux ve Windows arşivleri çekirdek, dosya, sahne ve ses desteği sunar.
Grafik için kaynak derlemesi gerekir. Linux'ta NVIDIA ve llvmpipe,
Windows'ta llvmpipe ve Intel Graphics ile [grafik testleri](docs/GRAFIK.md)
yapıldı. [Windows x64 test paketinin](docs/WINDOWS_GPU.md) 1.0.0 sürümü
fiziksel Intel GPU üzerinde 13/13 geçti.

[Kurulum ve geçiş](docs/DAGITIM.md) · [Bağımsız C23 örneği](examples/consumer/README.md) · [Sürüm dosyaları](https://github.com/bigsidechannel/mathot/releases/latest)

## Derleme ve doğrulama

[Linux ve Windows profilleri](docs/KALITE.md) ile doğrulama adımları belgelenmiştir.
Linux'ta C23 destekli C derleyicisi, CMake 3.25 veya üstü ve Ninja ile

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/mathot_version
./build/mathot_log
```

Günlük örneği bilerek geçersiz bir ses düzeyi dener. Beklenen hata kodunu
alınca başarıyla kapanır. [Günlük kullanımı](src/core/README.md)

Sürüm örneği [VERSION](VERSION) içindeki tam sürümü yazıp kapanır. Arşiv
`build/libmathot.a` olarak üretilir. Bir üst CMake projesi mathot dizinini
`add_subdirectory` ile ekleyip `mathot::mathot` hedefine bağlanabilir.
[core belgeleri](src/core/README.md) · [Örnek kaynak](examples/version.c)


[Kararlar ve modüller](docs/TASLAK.md) · [Proje durumu](docs/DURUM.md)

İlk kullanıcı [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab)
ayrı bir depoda geliştiriliyor. Bu depoyu tek başına açabilirsin.
Motorun oyunun dosyalarına veya kurallarına bağımlılığı olmayacak.

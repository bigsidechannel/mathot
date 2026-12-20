# mathot 1.36.0 dağıtımı ve geçiş

## Hazır arşiv

[Sürüm sayfasından](https://github.com/bigsidechannel/mathot/releases/tag/v1.36.0)
hedef sistemin arşivini al. Linux x86-64 için GCC ile üretilen tar.gz,
Windows x64 için Clang ile üretilen zip kullanılır. İki Release paketi de
çekirdek, matematik, girdi, menü, dosya, sahne, görsel ve ses içerir.
Grafik, geliştirici araçları ve oyun dosyaları bu paketlere girmez.
[Ayrı tüketici](../examples/consumer/README.md) paketin içinde de bulunur.
Arşivi açarken dizin yapısını ve `share/mathot/licenses` bildirimlerini koru.
İndirdiğin dosyaların SHA-256 özetlerini sürümdeki `SHA256SUMS` ile
karşılaştır. 1.36.0 sürümünde Linux Apps arşivi üç hazır uygulama
içerir. SDL3 3.4.22 ve Vulkan 1.3 kurulu sistemde arşivi açıp
`./editor.sh` çalıştır. [Kayıt ve kullanım](../examples/studio/README.md).

[Windows GPU denemesi](WINDOWS_GPU.md) için 1.0.0 sürümüne ait
test paketi veya ilgili commit için başarılı Windows GPU iş akışı gerekir.

## Kaynaktan doğrulama

Yeni bir dizinde etiketin işaret ettiği commit'i kaydet. Özel depoya
okuma yetkisi gerekir. Linux için aşağıdaki adımları uygula.

```sh
git clone --branch v1.36.0 --depth 1 https://github.com/bigsidechannel/mathot.git
cd mathot
git rev-parse HEAD
cmake --preset release -DCMAKE_C_COMPILER=gcc -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-release
ctest --test-dir build-release --output-on-failure
python3 scripts/tuketici-kontrol.py build-release --cc gcc
cmake --install build-release --prefix "$PWD/build-sdk"
python3 scripts/api-belgesi.py
```

Windows PowerShell'de iki `gcc` değerini `clang` ile, `python3` komutunu
`python` ile değiştir. CMake 3.25+, Ninja, Python 3.9+ ve HTML için
Doxygen gerekir. Grafik istenirse [grafik gereksinimlerini](../src/renderer/README.md)
kur ve yapılandırmaya `-DMATHOT_GRAPHICS=ON` ekle. Tüketicinin C23
kaynağı aynı kalır. VMA nedeniyle C++17 bağlayıcısı, SDL3 ve Vulkan
geliştirme paketleri de gerekir. SDL3 çalışma zamanı sistemden sağlanır.
Her derleme profili için ayrı kurulum kökü kullan.

[Dağıtım denetimi](../scripts/tuketici-kontrol.py) CPack ile üretilen
arşivi geçici bir konuma açar, örneği ayrıca kopyalar ve yalnız kurulu
CMake hedefiyle bağlar. PNG ve FLAC içeren test paketini dağıtılan
araçla üretir. Yanlış sürüm isteği (99.0.0) reddedilmelidir.
[HTML denetimi](../scripts/api-belgesi.py) her genel başlığı ve işlevi
arar. Başlangıç dosyası `build-api/html/index.html` olur. Doxygen'in
Türkçe çevirisi bazı yerleşik menüleri İngilizce bırakabilir.

## Tüketiciye geçiş

[1.x kaynak uyumluluğu ve eski sürüm testleri](API.md) pakette `share/mathot/API.md` altında da bulunur.

1. Kurulu motor için [CMake örneğindeki](../examples/consumer/CMakeLists.txt)
   gibi `find_package(mathot 1.36.0 EXACT CONFIG REQUIRED)` kullan.
   Hedefi `mathot::mathot` ile bağla. Dahili başlık dizinlerini ekleme.
2. Kaynağı alt modülle yöneten projede alt modülün işaret ettiği commit'i
   `v1.36.0` etiketinin çözümlenen commit'iyle karşılaştır. Aynı hedefi
   `add_subdirectory` üzerinden bağla. İki yöntemi birlikte kullanma.
3. Başlangıçta `mt_version()` sonucunu denetle. İsteğe bağlı özellikleri
   hedefin sağladığı `MATHOT_HAS_*` tanımlarından oku. Önceki çekirdek
   çağrıları korunur. Yeni sahne ve menü API'leri isteğe bağlıdır.
4. Motoru değiştirmeden önce ve sonra aynı tüketici testlerini çalıştır.
   Sorunda önceki kurulum köküne veya kayıtlı alt modül commit'ine dön.

Bu adımlar bağımsız örnek içindir. Yörünge Lab v0.5.0 ile [alt modül geçişini](YOL_HARITASI.md#uyum) tamamladı.

## Dosya modülü ve iş parçacıkları

Asenkron yükleme kullanan UNIX paketlerinde `MATHOT_FILES=ON` ile
`Threads::Threads` gerekir. Paket bunu ses kapalıyken de bulur.
Uygulama `mathot::mathot` hedefine bağlanır. [#28](https://github.com/bigsidechannel/mathot/issues/28)
regresyonunu güncel kaynakta sınamak için ayrı bir dizin kullan.

```sh
cmake --fresh --preset release -B build-files-only -DCMAKE_C_COMPILER=gcc -DMATHOT_FILES=ON -DMATHOT_AUDIO=OFF
cmake --build build-files-only
ctest --test-dir build-files-only --output-on-failure --no-tests=error
python3 scripts/tuketici-kontrol.py build-files-only --cc gcc
```

Fedora 45 x86-64, GCC 16.2.1 Release üzerinde çekirdek 8/8, dosya
15/15, dosya ve ses 16/16 geçti. Her üç arşiv ayrı bir konuma
çıkarıldı. C23 tüketicisi her biriyle 1/1 geçti, hatalı sürüm reddedildi.

## 0.9.0 doğrulama sonuçları

Fedora 45 GCC Release üzerinde çekirdek 8/8, dosya 15/15, dosya ve ses
16/16 geçti. Üç arşivde de bağımsız C23 tüketicisi 1/1 geçti. SDL,
dosya ve ses ile Clang ASan ve UBSan ayrı ayrı 25/25 geçti. Doxygen
1.18.0 ile 13 genel başlık ve 94 işlev doğrulandı. [Grafik matrisi](GRAFIK.md)
NVIDIA, llvmpipe ve Windows donanım sınırını kapsar.

## 0.5.0 doğrulama sonuçları

[Etiket](https://github.com/bigsidechannel/mathot/releases/tag/v0.5.0)
`0db8e70` commit'ini gösterir. [CI](https://github.com/bigsidechannel/mathot/actions/runs/50545291433)
20 Aralık 2026'da sekiz kontrolü tamamladı.

| Platform | Debug | Release | Arşivden C23 tüketicisi |
|---|---:|---:|---:|
| Ubuntu 24.04 x86-64 GCC | 14/14 | 13/13 | 1/1 |
| Windows Server 2022 x64 Clang | 21/21 | 20/20 | 1/1 |

Her iki tüketici 0.5.0 ile bağlandı, PNG okudu, FLAC karıştırdı ve 99.0.0
isteğini reddetti. Windows SDL testleri ekransızdı. Linux Clang ASan ve
UBSan 14/14 geçti. Fedora 45 üzerinde etiketin temiz kaynak ağacından
GCC Release, kurulum ve tüketici yeniden doğrulandı. Doxygen HTML'de
13 genel başlık ve 82 işlev bulundu. GitHub'daki dört sürüm dosyasının
SHA-256 özetleri yayımlanan kopyalarla karşılaştırıldı.

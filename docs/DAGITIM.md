# mathot 0.5.0 dağıtımı ve geçiş

## Hazır arşiv

[Sürüm sayfasından](https://github.com/bigsidechannel/mathot/releases/tag/v0.5.0)
hedef sistemin arşivini al. Linux x86-64 için GCC ile üretilen tar.gz,
Windows x64 için Clang ile üretilen zip kullanılır. İki Release paketi de
çekirdek, matematik, girdi, menü, dosya, sahne, görsel ve ses içerir.
Grafik, geliştirici araçları ve oyun dosyaları bu paketlere girmez.
[Ayrı tüketici](../examples/consumer/README.md) paketin içinde de bulunur.
Arşivi açarken dizin yapısını ve `share/mathot/licenses` bildirimlerini koru.

## Kaynaktan doğrulama

Yeni bir dizinde etiketin işaret ettiği commit'i kaydet. Özel depoya
okuma yetkisi gerekir. Linux için aşağıdaki adımları uygula.

```sh
git clone --branch v0.5.0 --depth 1 https://github.com/bigsidechannel/mathot.git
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

1. Kurulu motor için [CMake örneğindeki](../examples/consumer/CMakeLists.txt)
   gibi `find_package(mathot 0.5.0 EXACT CONFIG REQUIRED)` kullan.
   Hedefi `mathot::mathot` ile bağla. Dahili başlık dizinlerini ekleme.
2. Kaynağı alt modülle yöneten projede alt modülün işaret ettiği commit'i
   `v0.5.0` etiketinin çözümlenen commit'iyle karşılaştır. Aynı hedefi
   `add_subdirectory` üzerinden bağla. İki yöntemi birlikte kullanma.
3. Başlangıçta `mt_version()` sonucunu denetle. İsteğe bağlı özellikleri
   hedefin sağladığı `MATHOT_HAS_*` tanımlarından oku. Önceki çekirdek
   çağrıları korunur. Yeni sahne ve menü API'leri isteğe bağlıdır.
4. Motoru değiştirmeden önce ve sonra aynı tüketici testlerini çalıştır.
   Sorunda önceki kurulum köküne veya kayıtlı alt modül commit'ine dön.

Bu adımlar bağımsız örnek içindir. Yörünge Lab geçişi ayrı bir karardır.

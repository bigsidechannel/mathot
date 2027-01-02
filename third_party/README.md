# Third-party notices

This file covers only the external components Mathot uses or redistributes
and their licenses. The Mathot engine itself is licensed under the MIT
License in [`LICENSE`](../LICENSE) and is not described here.

## SDL 3.4.22

[#4](https://github.com/melihbaha/mathot/issues/4) için
[resmî sürümün](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22)
kaynak arşivini seçtik. Linux'ta kurulu geliştirme paketi de aynı sürümde.
CMake en az 3.4.0 ister (`find_package(SDL3 3.4.0 CONFIG REQUIRED)`). CI ve sürüm
paketleri 3.4.22 ile doğrulanır. Başka 3.4.x sürümleri CI'da sınanmaz.
Platform modülü SDL3'ü pencere ve olay yönetimi için özel
bağımlılık olarak kullanıyor. Çekirdek SDL3 gerektirmiyor. CMake yalnızca
[platform örnekleri](../src/platform/README.md) veya grafik modülü açıldığında kurulu paketi arar.

### Kaynağı edinme ve doğrulama

Linux'ta depo dışında boş bir dizinde çalıştır. GitHub sürüm kaydındaki
SHA-256 değeri eşleşmezse arşivi kullanma.

```sh
curl -fsSLO https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz &&
echo '60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427  SDL3-3.4.22.tar.gz' | sha256sum -c - &&
tar -xOf SDL3-3.4.22.tar.gz SDL3-3.4.22/LICENSE.txt
```

19 Aralık 2026'da Linux'ta arşiv özeti ve lisans metni doğrulandı.
`pkg-config --modversion sdl3` çıktısı `3.4.22` oldu. SDL kaynaktan derlenmedi.

### Lisans ve atıf

[Zlib lisansı](https://github.com/libsdl-org/SDL/blob/release-3.4.22/LICENSE.txt)
([yerel kopya: Zlib bildirimi](licenses/SDL3.txt))
ticari kullanıma izin verir. Kaynağın kökenini doğru belirt, değiştirilmiş
kaynakları açıkça işaretle ve kaynak dağıtımlarında lisans bildirimini
aynen koru. Ürün belgelerinde atıf isteğe bağlıdır.

### Windows geliştirme paketi

CI, aynı sürümün [VC arşivini](https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip)
indirir. SHA-256 değeri
`8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`.
Çıkarılan `SDL3-3.4.22` altında `cmake` dizinini SDL3_DIR, `lib/x64`
dizinini PATH içinde kullan. Çalıştırma sırasında SDL3.dll gerekir.

## Vulkan

[Başlıklar](https://github.com/KhronosGroup/Vulkan-Headers/tree/v1.4.363)
ve [yükleyici](https://github.com/KhronosGroup/Vulkan-Loader) sistemden
`find_package(Vulkan 1.3)` ile alınır. Uygulama 1.3 API ister.
Fedora 45 geliştirme ortamı ve Khronos doğrulama katmanı 1.4.363.
Üçü de sistemde kalır. Başlık ve yükleyici Apache-2.0 lisanslıdır.
Dağıtıma katılırsa telif, lisans ve varsa NOTICE bildirimlerini koru,
değişiklikleri belirt. Sürücü işletim sistemine aittir.

## glslc

[Shaderc](https://github.com/google/shaderc) aracının Fedora 45'te
doğrulanan sürümü 2026.4, lisansı Apache-2.0. Vulkan SDK veya sistem
paketinden CMake Vulkan::glslc hedefiyle bulunur. Yalnızca grafik
derlemesi ve geliştirmede canlı yenileme için kullanılır. Araç
dağıtılmaz. Dağıtılırsa Apache-2.0 lisansını ve bildirimleri koru.

## tomlc17 R261116

[CK Tan, R261116](https://github.com/cktan/tomlc17/releases/tag/R261116)
TOML ayrıştırmasını C ile yapar. [MIT bildirimi](licenses/tomlc17.txt)
kopyalarla birlikte korunur. MATHOT_FILES açıkken tomlc17.c ve tomlc17.h
[CMake içindeki SHA-256 değerleriyle](../CMakeLists.txt) doğrulanır.
Çevrimdışı dizin `MATHOT_DEPS_DIR/toml`. Linux ve Windows dosya
testleri aynı [ayar belgesini](../tests/fixtures/config/app.toml) okur.

## stb_image 2.34

[1da9ade1](https://github.com/nothings/stb/blob/1da9ade1e66195252114f5da497f244704a6c58d/stb_image.h)
sabitlendi. İki lisans seçeneğinden [MIT](licenses/stb_image.txt) kullanılır.
Bildirimi kopyalarda koru. CMake `MATHOT_DEPS_DIR/stb/stb_image.h` içeriğini
SHA-256 ile doğrular. Yalnız PNG ve JPEG bellekten çözülür. Linux ve
Windows'ta aynı küçük [test verileri](../tests/fixtures/README.md) kullanılır.

## stb_truetype 1.28

[1da9ade1](https://github.com/nothings/stb/blob/1da9ade1e66195252114f5da497f244704a6c58d/stb_truetype.h)
sabitlendi (`stb_image.h` ile aynı commit). İki lisans seçeneğinden
[MIT](licenses/stb_truetype.txt) kullanılır. Bildirimi kopyalarda koru.
`MATHOT_GRAPHICS` açıkken CMake `MATHOT_DEPS_DIR/stb/stb_truetype.h`
içeriğini `428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f`
SHA-256 özetiyle doğrular. Grafiksiz (`MATHOT_GRAPHICS=OFF`) derleme bu
dosyayı indirmez ve gerektirmez. `stb_truetype.h` güvenilmeyen dosyalarda
sınır denetimi yapmadığından, Mathot yükleme öncesi tüm SFNT/TrueType tablo
ve glif ofsetlerini sıkı sınır doğrulayıcısından geçirir.

## miniaudio 0.11.26

[David Reid, 0.11.26](https://github.com/mackron/miniaudio/releases/tag/0.11.26)
WAV, FLAC ve MP3 çözme, karıştırma ve sistem ses çıkışı için kullanılır.
[MIT-0](licenses/miniaudio.txt) seçildi. Atıf zorunlu değildir.
MATHOT_AUDIO açıkken `MATHOT_DEPS_DIR/miniaudio/miniaudio.h` dosyası
SHA-256 ile doğrulanır. Kaynak yöneticisi olarak mathot kullanılır.
Linux ve Windows CI ses aygıtı açmaz. [Örnek dosyalar](../tests/fixtures/README.md)

## Tracy 0.15.1

[Kaynak](https://github.com/wolfpld/tracy/tree/v0.15.1) ve
[resmî araçlar](https://github.com/wolfpld/tracy/releases/tag/v0.15.1)
aynı sürümdedir. [BSD-3-Clause bildirimi](licenses/Tracy.txt) kaynakta
korunur. İstemci içeren ikili dağıtımda bildirimi ve sorumluluk reddini
belgelerle ilet. İsimleri tanıtım onayı gibi kullanma.

[Debug yapılandırması](../cmake/Debug.cmake) isteğe bağlı C++17 istemcisini
yalnız Debug ve RelWithDebInfo için derler. C API'ye Tracy türü çıkmaz.
Kayıt yalnız yerel makineden istekle etkinleşir. Ağ duyurusu, sistem izleme,
çağrı yığını, örnekleme ve kare görüntüsü kapalıdır. Release arşivine girmez.
Linux x86-64 Clang Profile ile [kayıt ve CSV denetimi](../src/debug/README.md)
yapıldı. Windows Tracy oturumu sınanmadı.

| Dosya | SHA-256 |
|---|---|
| [Kaynak arşivi](https://codeload.github.com/wolfpld/tracy/tar.gz/refs/tags/v0.15.1) | `a76f40ad734dcbf1f0fcb9b010b20be7aa61799ccd1f0cfd9204d741055625a4` |
| [Linux araçları](https://github.com/wolfpld/tracy/releases/download/v0.15.1/linux-0.15.1.zip) | `c12aee5fef5ccdd0fa5f63e972e9d27a914854214b3fe6b357c1acbc814735fb` |

Çevrimdışı yapılandırmada kaynak arşivini `MATHOT_DEPS_DIR/tracy-0.15.1.tar.gz`
olarak yerleştir. Komut satırı araçlarını ayrıca doğrula ve PATH üzerinden
`tracy-capture` ile `tracy-csvexport` çalıştır. Ham kayıtlar yerel derleme
dizininde kalır.

## Windows x64 GPU test paketine özgü araçlar

[Özetler ve kaynak adresleri](../scripts/windows-gpu.sh) sabittir.
Bunlar yalnız [test paketi](../docs/WINDOWS_GPU.md) içindir.

- LLVM-MinGW 20261215 UCRT (Apache-2.0, LLVM istisnaları) Linux x86-64
  üzerinde Windows programlarını üretir. Araç zinciri dağıtılmaz.
  Bildirim `licenses/LLVM.txt` içinde bulunur.
- Khronos Vulkan-Headers ve Vulkan-Loader `vulkan-sdk-1.4.370.0`
  (Apache-2.0) başlıkları ve `vulkan-1.def` bağlama sırasında kullanılır.
  Bildirimler `licenses` altındadır. Yükleyici ve üretici sürücüsü hedef
  sisteme aittir. SDL3.dll yukarıda sabitlenen VC arşivinden alınır.
- Kitware CMake 4.2.3 Windows x86-64 paketinin CTest aracı (BSD-3-Clause)
  test süresini ve hata desenlerini denetler. `bin/ctest.exe` ile
  `doc/cmake` altındaki lisanslar ve bildirimler birlikte taşınır.
- GitHub'daki Windows yazılım denemesi MSYS2 UCRT64 paket deposundaki
  Mesa llvmpipe sürücüsünü yalnız koşucuda kullanır. Sürümü test
  çıktısında kaydedilir. Bu sürücü test ZIP'ine eklenmez.

## Editör yazısı

[Atölye çizimleri](../tools/editor_art.py) yalnız yeniden üretimde
Python 3, pycairo 1.28.0 ve [Liberation Sans 2.1.5](https://github.com/liberationfonts/liberation-fonts/releases/tag/2.1.5)
kullanır. `python3 tools/editor_art.py` hazır PNG dosyalarını günceller.
Yazı levhasıyla birlikte [SIL OFL 1.1](../assets/editor/OFL.txt) bildirimi
dağıtılır. Çalıştırmak için yazı tipini ayrıca kurmak gerekmez.

# Test, hata ayıklama ve performans

[GitHub Actions](../.github/workflows/check.yml) çekirdeği Linux ve Windows
üzerinde Debug ve Release olarak derler. Grafik katmanı yerel GPU ile
ve ayrı [Windows iş akışında](../.github/workflows/windows-gpu.yml)
llvmpipe ile sınanır. [Konsol ve Tracy](../src/debug/README.md) Linux
üzerinde doğrulandı.

## 1 · Test altyapısı

Birim testleri C ile yazılacak ve CTest üzerinden çalışacak. Salt hesaplama
testleri pencere veya GPU gerektirmeyecek. Her test başlangıç koşulunu,
uygulanan işlemi ve beklenen sonucu açıkça gösterecek.

Örnek regresyon senaryosu: bir tuşa tek basıştan sonra aynı karede üç
fizik adımı çalıştır. Tek basış eylemi yalnız bir kez oluşmalı. Hata
düzeltmelerinde mümkünse önce hatayı tekrarlayan bir test ekle.

## 2 · Hata ayıklama

Desteklenen derleyici ve platformlarda bellek erişimleri için
AddressSanitizer, tanımsız davranışlar için UndefinedBehaviorSanitizer
kullanılacak. Vulkan çağrıları doğrulama katmanlarıyla ayrıca sınanacak.
Her raporda işletim sistemi, derleyici, profil ve varsa Vulkan aygıtını
kaydet. Desteklenmeyen kontrolü gerekçesiyle atlandı olarak bildir.

## 3 · Performans ölçümü

Tracy Profiler 0.15.1 ile CPU kareleri ve üç uygulama sayacı kaydedilir.
Önce kare süresi (ms), FPS ve kare başına çizim çağrısı sayısını izle.
CPU ile GPU sürelerini ayrı etiketle. Aynı sahne, çözünürlük, aygıt ve
profilde karşılaştırma yap. Örneğin toplu çizimden önce ve sonra çizim
çağrılarını sayarken aynı görüntünün üretildiğini de kontrol et.

## 4 · Geliştirici konsolu

Uygulama içinden FPS görünümünü açıp kapatma, sahne değiştirme,
varlıkları yeniden yükleme ve günlükleri görüntüleme desteklenir.
Komutlar kayıtlı işlemlerle sınırlıdır. Geçersiz bir sahne
isteği etkin sahneyi koruyup anlaşılır bir açıklama göstermeli.

## 5 · Derleme profilleri

[CMake profilleri](../CMakePresets.json) için CMake 3.25 veya üzeri ve
Ninja gerekir. Aşağıdaki komutlar depo kökünde çalıştırılır. Linux üzerinde
GCC için `gcc`, Windows üzerinde LLVM Clang için `clang` kullan. Windows
ortamında Windows SDK ve Visual Studio C++ derleme araçları bulunmalıdır.

```sh
cmake --preset debug -DCMAKE_C_COMPILER=clang
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure --no-tests=error
```

Başka profile geçerken üç komutta da debug yerine aynı profil adını yaz.
Derleyici değiştirirken ilk yapılandırmada `cmake --fresh --preset debug`
kullanarak eski önbelleği yenile.

| Profil | CMake ayarı | Amaç |
|---|---|---|
| debug | Debug | Semboller ve TRACE günlük eşiği |
| development | Debug, -O1 ve -g | Günlük geliştirme, sınırlı optimizasyon |
| profile | RelWithDebInfo, -O2 ve çerçeve işaretçisi | Performans incelemesi için sembollü derleme |
| release | Release | Optimize edilmiş sürüm ve WARN günlük eşiği |

Development ve Profile, GCC ve Clang seçeneklerini kullanır. Bunlar Ninja
için hazır ayarlardır. Özel profillerin Windows doğrulaması henüz yapılmadı.

## 6 · GitHub kalite kontrolleri

| İş | Çalıştığı ortam | Ölçüt |
|---|---|---|
| Belgeler, sürüm ve biçim | Ubuntu | Bağlantılar, VERSION ve clang-format |
| Debug ve Release | Ubuntu GCC, Windows Clang | Çekirdek testleri ve Windows üzerinde SDL3 testleri |
| Bağımsız tüketici | Ubuntu GCC ve Windows Clang | [Release paketini aç, ayrı C23 örneğini bağla, tam sürüm, PNG ve FLAC denetle](DAGITIM.md) |
| API belgeleri | Ubuntu | Doxygen HTML üret, genel başlık ve işlevleri doğrula |
| Statik analiz | Ubuntu Clang | clang-tidy ile clang-analyzer ve bugprone kontrolleri |
| asan | Ubuntu Clang | Adres denetimiyle CTest |
| ubsan | Ubuntu Clang | Tanımsız davranışta durarak CTest |

Sanitizer testlerini yerelde çalıştırmak için debug yerine asan veya ubsan
profilini Clang ile kullan. Windows'ta sanitizer çalıştırılmıyor. Bu profiller
Linux Clang çalışma zamanı için yapılandırıldı. Statik analiz için Clang ile
debug profilini oluşturduktan sonra Bash içinde aşağıdaki komutu kullan.

```sh
run-clang-tidy -p build-debug "^$PWD/(examples|src|tests)/"
run-clang-tidy -p build-sdl  # SDL3 denemesi yapılandırıldıysa
```

CI varsayılan Debug derlemesinin kaynaklarını inceler. İsteğe bağlı
[SDL3 denemesi](../src/platform/README.md) Linux’ta yerel, Windows x64
üzerinde CI ile sınanır. CI pencere testleri ekransız çalışır.

[Analiz ayarları](../.clang-tidy) etkin uyarıları hata sayar. Günlükte ve
test yardımcısında sabit biçimle stderr'e yazan iki fprintf çağrısında
yalnızca DeprecatedOrUnsafeBufferHandling uyarısı yerel olarak hariç tutuldu.
Bu çağrılar hedef olarak sabit boyutlu bir bellek tamponu kullanmıyor.

## Dosya testleri

CI derlemelerinde `MATHOT_FILES=ON` ve `MATHOT_AUDIO=ON`. Linux ve Windows aynı mantıksal
yol, tür ve [tanı testlerini](../tests/file_diagnostics.cmake) çalıştırır.
Statik analiz derleme veritabanındaki proje kaynaklarıyla sınırlandırılır.
Üçüncü taraf kaynakları SHA-256 ile doğrulanır. Ayar tanısındaki tek
snprintf çağrısı için sabit biçim, 255 bayt anahtar sınırı ve 320 bayt
hedef nedeniyle DeprecatedOrUnsafeBufferHandling yerel olarak hariçtir.

## Windows Vulkan test paketini üretme

[Elle başlatılan iş akışı](../.github/workflows/windows-gpu.yml)
Windows x64 Release paketini üretir. Normal CI'dan bağımsızdır.
[Çalıştırma ve kabul ölçütleri](WINDOWS_GPU.md) ZIP içinde de bulunur.
Linux x86-64 üzerinde CMake 3.25+, Ninja, Python 3.9+, glslc, curl,
tar, xz, unzip ve sha256sum ile depo kökünde çalıştır.

```sh
bash scripts/windows-gpu.sh
(cd build-windows-gpu && sha256sum -c SHA256SUMS)
```

[Derleme betiği](../scripts/windows-gpu.sh) araçların özetlerini
denetler. [Paketleyici](../scripts/gpu-paketi.py) CTest'in GPU
etiketli komutlarını, hata desenlerini ve süre sınırlarını aktarır.
Liste değişirse eksik paket üretmek yerine durur. `example.media`
için Python paketleyici önce derleme makinesinde çalışır. Windows'ta
oynatım ve piksel karşılaştırması aynı verilerle yapılır. `renderer.device`
pakette donanım koşuluyla çağrılır. İzlenen commit'ten farklı yerel
değişiklikler varsa raporda `-dirty` görünür.

İş akışının ikinci işi Windows Server 2022'de MSYS2 UCRT64 Mesa
llvmpipe kullanır. İş, geçici GitHub makinesine Mesa sürücüsünü tanıtır
ve sonunda eklediği kaydı kaldırır. İndirilen ZIP bu ayarı yapmaz.
Önce normal aygıt testi bir kare sunmalı. Ardından paketteki 12 işlev
testi geçmeli ve yalnız donanım koşulu CPU türünü reddetmelidir.
Bu işin başarısı fiziksel GPU kanıtı sağlamaz.


## Birleşik sanitizer koşusu · #153

27 Aralık 2026 Clang 23.1.8 ile normal ve birleşik ASan/UBSan/LSan
profilleri sınandı. Hazır bağımlılık dizini `build-gfx/_deps`
sağlanmalıdır. Linux üzerinde ASan/LSan etkinleştirildiğinde
[cmake/Sanitizer.cmake](../cmake/Sanitizer.cmake) yalnızca GPU test
hedeflerine [tests/lsan_nodelete.c](../tests/lsan_nodelete.c) ekler
(`libmathot.a`, normal derleme ve Windows GPU paketi değişmez) ve
13 GPU CTest testine dar, bağımsız SDL3+Vulkan denemesiyle kanıtlı
[cmake/lsan.supp](../cmake/lsan.supp) bastırmasını bağlar.

```sh
cmake -S . -B build-night-normal -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON -DMATHOT_FILES=ON \
  -DMATHOT_AUDIO=ON -DMATHOT_DEPS_DIR="$PWD/build-gfx/_deps" \
  -DCMAKE_C_FLAGS='-Wall -Wextra -Wpedantic'
cmake --build build-night-normal
SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy \
  ctest --test-dir build-night-normal --output-on-failure --no-tests=error

cmake -S . -B build-night-sanitize -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON -DMATHOT_FILES=ON \
  -DMATHOT_AUDIO=ON -DMATHOT_DEPS_DIR="$PWD/build-gfx/_deps" \
  -DCMAKE_C_FLAGS='-Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined' \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build-night-sanitize
SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy \
  ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build-night-sanitize --output-on-failure --no-tests=error
VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json \
  SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy \
  ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build-night-sanitize --output-on-failure --no-tests=error
```

Normal tam derleme `67/67` (`0` uyarı), LSan etkin tam sanitizer profili
NVIDIA RTX 5070 Laptop (`620.85.02`) X11 üzerinde `67/67`, Mesa `26.3.2`
`llvmpipe` X11 üzerinde `67/67` (`0` bastırma), Wayland `renderer.device`
NVIDIA ve `llvmpipe` üzerinde `1/1`, grafik kapalı SDL/dosya/ses profili
(`MATHOT_GRAPHICS=OFF`, `MATHOT_GPU_TESTS=OFF`, `MATHOT_CHECK_SDL=ON`)
LSan etkin `60/60` (`0` uyarı) geçti. Hata yolları (`--hardware` llvmpipe
reddi, geçersiz `SDL_VIDEODRIVER`) `0` sızıntıyla beklenen hatayı verdi;
negatif kontrol (`77 B` ve `mt_image_free` atlanan `65536 B`
`mt_renderer_capture` sızıntısı) `cmake/lsan.supp` etkinken LSan ile
yakalandı (`exit=1`). [Canlı iş](https://github.com/bigsidechannel/mathot/issues/153).

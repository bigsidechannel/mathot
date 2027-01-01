# Mathot · Google Colab ile işlemci testleri

Colab, GitHub'a gönderilmiş bir değişikliği ayrı bir Linux makinesinde
sınamak için isteğe bağlıdır. Motorun kurulumu ve GitHub Actions buna bağlı
değildir. Her profil belirtilen Git kaydının [VERSION](../VERSION) değerini kullanır.

## İlk bağlantı

Linux'ta Git, Bash ve uv ile depo kökünden çalış. Kuruluysa ilk komutu atla.

```bash
uv tool install google-colab-cli==0.8.1
colab version
colab usage
```

[Google'ın komut satırı aracı](https://github.com/googlecolab/google-colab-cli)
ilk yetkilendirmede bağlantı verir. Hesap sahibi adresi açar, izinleri inceler
ve onay kodunu yalnızca komutu başlattığı terminale girer. Kodu, giriş
bağlantısını ve hesap bilgilerini sohbet, günlük veya depoya kopyalama.
Aynı kullanıcıyla tekrar giriş isteniyorsa işletim sisteminin anahtarlığını
kontrol et. Başka bir makine kendi yetkilendirmesini yapar. Oturumu kaldırmak
için hesap sahibi `colab logout` kullanabilir.

## Ajanın uygulayacağı akış

1. Kullanıcının bulutta çalıştırılmasını istediği iş için tek profil seç.
   Önce `git status -sb` ile çalışma ağacını kontrol et. Bekleyen değişiklikleri
   atma. `colab usage` hesap bilgisi yerine uyarı verirse bağlı sayma.
2. İlk deneme için aşağıdaki komutu çalıştır. Betik yalnızca temiz ve GitHub
   main ile aynı kaydı kabul eder. Google'a çalıştırıcı Python dosyası, tam
   Git kimliği ve profil gider. Makine açık depodan o kaydı indirip doğrular.
   Özel depo anahtarı, yerel dosyalar veya Drive bağlantısı gerekmez.
3. Çıkış kodu sıfır, CTest hata sayısı sıfır ve son işaret
   `MATHOT_CPU_OK <tam Git kimliği> <profil>` olmalı. Raporuna ortamı, kaydı,
   profili, geçen ve atlanan testleri ekle. Standart çıktı yerelde
   `build-colab/` altında kalır. Hata iletileri terminalde de görünebilir.
4. Bağlantı kesilirse `colab sessions` ile kontrol et. Yalnızca bu işe ait
   olduğu doğrulanan açık oturumu `colab stop -s OTURUM_ADI` ile kapat.
   Sonuç belirsizken işi tekrar başlatma.

```bash
bash scripts/colab.sh debug
```

| Profil | İş |
|---|---|
| debug | İlk derleme ve çekirdek testleri |
| release | Optimizasyon açıkken aynı testler |
| asan | Bellek erişim hataları |
| ubsan | C dilinde tanımsız davranışlar |

[Başlatıcı](../scripts/colab.sh) geçici CPU oturumu ister. GPU, yüksek
bellek veya sürekli açık oturum istemez. Kullanım koşulları hesaba bağlıdır.
300 saniye çıktı gelmezse istemci zaman aşımına uğrar.
[Çalıştırıcı](../scripts/colab_cpu.py) Git, Clang veya GCC, Python ve
internet erişimi bekler. Önce clang-18, sonra clang, ardından gcc aranır. CMake 3.25+, CTest veya Ninja eksikse geçici dizine
pip ile CMake ve Ninja kurar. Dosya ve ses modülleri açık, grafik kapalıdır.
Derleme ve CTest tek işçi kullanır. Vulkan performansı, ekran, fiziksel
hoparlör ve Windows doğrulaması ayrı yapılır.

## Editör ve Vulkan testlerini ayrı bir Colab CPU oturumunda çalıştırma

Grafik denemeleri için Linux üzerinde SDL 3.4.22, Xvfb, Xauth, Openbox,
Mesa Vulkan (llvmpipe), Vulkan doğrulama katmanları ve `glslc` gerekir.
SDL'yi [doğrulanmış kaynak arşivinden](../third_party/README.md)
derlerken X11 geliştirme paketlerine `libxtst-dev` ve `libxss-dev`
ekle. SDL kurulumunu `CMAKE_PREFIX_PATH` ve `LD_LIBRARY_PATH` ile
yalnız bu oturumda göster. Clang 18 ile bellek denetimi için
`libclang-rt-18-dev` kur. Görüntü denetimi ImageMagick 7'nin `magick`
veya 6'nın `identify` ve `convert` komutlarını kullanabilir.

Her derleme dizinini tek işçiyle ayrı çalıştır. Aşağıdaki komutlar
Colab içindeki depo kökü ve grafik testlerine hazır bir dizin içindir.
Pencere sunumu ve yeniden boyutlandırma için Xvfb içinde pencere
yöneticisini başlat.

```bash
export SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2
cmake --build build-night-normal -j1
xvfb-run -a -s "-screen 0 1440x900x24" bash -c '
  openbox >/tmp/mathot-wm.log 2>&1 &
  wm=$!
  trap "kill $wm || true" EXIT
  ctest --test-dir build-night-normal -j1 --no-tests=error --output-on-failure
'
```

`LP_NUM_THREADS=2` llvmpipe işçi sayısını sınırlar. Derleme ile CTest yine
`-j1` kullanır. D10.5 için çekirdek ve grafik kontrollerini ayrı çalıştırmak
istersen aşağıdaki ilk komutu CPU oturumunda, son iki satırı grafik
oturumunda aynı Xvfb ve Openbox betiğinin içinde çalıştır.

```bash
ctest --test-dir build-debug -j1 -R '^(tilemap\.procgen2d|editor\.editor_map)$' --output-on-failure --no-tests=error
B=build-night-normal
python3 tools/mathot_cli.py studio map-import "$B/mathot-editor" "$B/mathot-player" --shots-dir /content/mapshots
```

İkinci grafik geçişinde `B=build-night-sanitize` ve
`LSAN_OPTIONS=suppressions=$PWD/cmake/lsan.supp` kullan. `map_import_ok`
işareti iki pencere boyutunda canlı aktarımı, sekiz karo yönünü, taşınan
projenin Studio ve Player karşılaştırmasını ve bozuk kayıt reddini özetler.

[Bellek ve görsel denetimler](KABUL_KRITERLERI.md) için aynı ekran
ayarlarını kullan. Yazılım sürücüsü ve sanal ses çıkışı fiziksel aygıt
ölçütlerini karşılamaz. Çıktıları geçici dizinde tut. Gerekli kanıtları
aldıktan sonra yalnız bu iş için açtığın oturumu kapat.

## Hesapsız yerel doğrulama

Aşağıdaki komut aynı Git kaydını GitHub'dan geçici dizine indirir.
Yerel değişiklikleri sınamaz. Bu sonucu Colab başarısı olarak bildirme.

```bash
python3 scripts/colab_cpu.py "$(git rev-parse HEAD)" asan
```

## D12.3 · Script 2.0 AOT

CPU profillerinde CMake önce yerel `mtscript` aracını, ardından iki üretilmiş
C23 kaynağını derler. Yapılandırılmış bir Colab dizininde tek başına sınamak için:

```sh
cmake --build build-debug -j1 --target mathot_script_aot_test mathot_script_net_test
ctest --test-dir build-debug -j1 -R '^(script_net[.]|script[.])' --output-on-failure --no-tests=error
```

`build-debug/mathot_script_aot_test_*.c` dosyaları incelenebilir.
Bu koşu yerel Linux hedefini doğrular. Çapraz derleme için
[ana makine derleyicisi](../src/script/README.md) ayrıca gerekir.

## D13.1 · Player betik değişikliği

SDL, Vulkan ve Xvfb kurulumu sonrasında depo kökünde çalıştır:

```sh
cmake --preset debug -B build-game -DMATHOT_GRAPHICS=ON \
  -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON -DMATHOT_GAME_SCRIPTS="$PWD/tests/aot/game"
cmake --build build-game -j1 --target mathot_player mathot_editor_app mathot_script_aot_test
ctest --test-dir build-game -R '^script[.]' --output-on-failure
SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy xvfb-run -a python3 tests/aot_player.py build-game/mathot-player
```

Test geçici projeyi Linux paketi olarak açar. Derlenmiş, düzenlenmiş, geçersiz ve geri yüklenmiş kaynak
için puanı ve derlenmiş çağrı günlüğünü birlikte denetler.

## D13.2 · Eski projeyi koruma

Colab'da `root` kullanıcısı 0555 izinli dizine yazabilir. Grafik araçlarını
kurduktan sonra testleri ayrıcalıksız bir hesapta çalıştır. Aşağıdaki örnek
`/content/build-game` altında derlenmiş uygulamaları kullanır. SDL özel bir
dizindeyse `env` satırına o dizinin `LD_LIBRARY_PATH` değerini ekle.

```sh
guest=$(mktemp -d)
chown nobody "$guest"
runuser -u nobody -- env HOME="$guest" XDG_RUNTIME_DIR="$guest" \
  SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2 \
  xvfb-run -a -s "-screen 0 1440x900x24" bash -ec '
    cd "$HOME"
    B=/content/build-game
    python3 /content/scripts/studyo-kalici.py "$B/mathot-editor"
    python3 /content/scripts/studyo-varlik-ileri.py "$B/mathot-editor" "$B/mathot-player"
  '
```

Değişen kaynak arşivini açarken `tar xmzf` ile yerel zaman damgalarının
korunmasını önle. Derleme günlüğünde değişen kaynakların derlendiğini doğrula.

## D14.1 · C23 modül göçü

Yukarıdaki SDL ve Vulkan ortamında grafik, ses ve dosya özellikleri açık
Debug derlemesinde çalıştırın. Dinamik kütüphaneleri yükleme testi ekran
gerektirmez. Studio deneyi Xvfb ve yerel C derleyicisi kullanır.

```bash
cmake --build build-game -j1 --target mathot_reload_test mathot_editor_app mathot_player
SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy xvfb-run -a ctest --test-dir build-game \
  -R 'editor.reload_library|editor.studio_scale|editor.invalid_test_args|player.invalid_args' \
  --output-on-failure --no-tests=error
```

Release, ASan ve UBSan için aynı özelliklerle ilgili önayarı yapılandırın.
`mathot_reload_test` hedefini derleyip `editor.reload_library` testini çalıştırın.
Eski v1 tablosu, iki farklı v2 yerleşimi ve yinelenen alanlı geçersiz modül
ayrı kütüphanelerdir. Linux sonucu Windows DLL yükleme kanıtı sayılmaz.

## Linux geliştirme başlatıcısı

`bash tests/studio_dev.sh` geçici bir ev dizininde yeni commit, başarısız
doğrulama, önceki sürümün açılması ve proje yolunu sınar. Derleyici ve Git
bu testte taklit edilir. Gerçek deneme için SDL ve Vulkan ortamında temiz
bir Git kopyasında `scripts/studio-dev.sh --update` çalıştır. Colab kaynak
arşivinde Git bilgisi olmadığı için bu adımda ayrı sınama kopyası kullan.

```bash
scripts/studio-dev.sh --status
for mode in normal compact; do
  SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy xvfb-run -a \
    -s "-screen 0 1440x900x24" scripts/studio-dev.sh --test-hub "$(mktemp -d)" "$mode"
done
```

Colab'daki geçici kopya kullanıcı kurulumu değildir. Fedora'daki
[yerel başlatıcı](GETTING_STARTED.md#linux-development-launcher) aynı
teslimden ayrıca derlenir. Kaynak ve etkin derleme kimliklerini karşılaştır.

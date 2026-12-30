# Mathot · Google Colab ile işlemci testleri

Colab, GitHub'a gönderilmiş bir değişikliği ayrı bir Linux makinesinde
sınamak için isteğe bağlıdır. Motorun kurulumu ve GitHub Actions buna bağlı
değildir. Geliştirme araçları değiştiği için motor sürümü 1.43.0 olarak kaldı.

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
export SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy
cmake --build build-night-normal -j1
xvfb-run -a -s "-screen 0 1440x900x24" bash -c '
  openbox >/tmp/mathot-wm.log 2>&1 &
  wm=$!
  trap "kill $wm || true" EXIT
  ctest --test-dir build-night-normal -j1 --no-tests=error --output-on-failure
'
```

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

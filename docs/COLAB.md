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

## Hesapsız yerel doğrulama

Aşağıdaki komut aynı Git kaydını GitHub'dan geçici dizine indirir.
Yerel değişiklikleri sınamaz. Bu sonucu Colab başarısı olarak bildirme.

```bash
python3 scripts/colab_cpu.py "$(git rev-parse HEAD)" asan
```

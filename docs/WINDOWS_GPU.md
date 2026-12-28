# Windows x64 Vulkan testi · mathot #27

Bu paket Windows'un kendi Vulkan sürücüsünü sınar. Bir Windows 10 veya
11 x64 masaüstü, Vulkan 1.3 destekli ayrık veya tümleşik GPU ve güncel
üretici sürücüsü gerekir. CMake, Python, derleyici ve Vulkan SDK kurulumu
gerekmez. Yönetici yetkisi istemez ve raporu kendiliğinden göndermez.

## Paketleme öncesi liste denetimi

Linux üzerinde grafik, GPU testleri, örnekler, dosya ve ses desteği açıkken
`build.gpu_manifest` aynı test listesini CTest üzerinden denetler.
`python3 scripts/gpu-paketi.py --check-list build-night-normal` ile
arşiv oluşturmadan eksik, fazla veya yinelenen adları denetleyebilirsin.
Bu işlem Windows donanım sınamasını karşılamaz.

## Çalıştırma

1. [Sürümler](https://github.com/bigsidechannel/mathot/releases)
   sayfasından `mathot-<sürüm>-Windows-GPU.zip` dosyasını al ve
   SHA-256 özetini `SHA256SUMS` ile karşılaştır. Geliştirme sürümü için
   [GitHub Actions](https://github.com/bigsidechannel/mathot/actions/workflows/windows-gpu.yml)
   içinde sınanacak commit'in başarılı çalışmasından
   `mathot-windows-gpu.zip` dosyasını indir. Arşivi yazılabilir yeni bir
   klasöre çıkar. `COMMIT` dosyasını ve sürümü kontrol et.
2. Yerel Windows masaüstünde ekran ölçeğini %100 seç. Pencereler için
   yeterli alan bırak. Test sırasında küçültme veya boyut değiştirme.
3. `gpu-test.cmd` dosyasını çalıştır. Açılıp kapanan pencereler ve
   küçültme denemesi beklenir. Her testin 30 saniye süresi vardır.
4. `gpu-result.txt` içinde Windows sürümü, kaynak commit'i, derleyici,
   Vulkan aygıtı, sürücü ve 15 sonuç yer almalı. Başarıda 15/15 ve
   `CTest exit code 0` beklenir. Sonucu hangi sistemde çalıştırdığınla
   birlikte [#27](https://github.com/bigsidechannel/mathot/issues/27)
   kaydına ekle veya proje sorumlusuna ilet.

Ayrıntılar aynı dizindeki `gpu-details.txt` dosyasındadır. Yerel klasör
yollarını paylaşmadan önce gözden geçir. Kasıtlı geçersiz girdi denemeleri
hata günlüğü üretir. Kararı CTest sonucuna göre ver. Yeniden çalıştırma
önceki raporları değiştirir.

## Kapsam

`renderer.device` bir kare sunar ve çizicinin seçtiği Vulkan aygıtını
bildirir. Bu pakette `--hardware` yalnız `discrete` ve `integrated`
türlerini kabul eder. Diğer 14 denetim dokuları, 2B hedef çizimini, gömülü shader'ı,
sprite, çizgi, eğri, Türkçe metin, panel, pencere, sahne, varlık ve
medya örneklerini sınar. Medya örneği hazır paketi ve aynı verilerin
klasörünü karşılaştırır. `renderer.resize` boyut değişimini,
`renderer.present` ayrıca küçültme ve geri açmayı sınar. Aynı ikili iki
farklı komutla çalışır. Test paketi Vulkan sürücüsü içermez.

Aygıt türü tek başına işletim sistemini kanıtlamaz. Wine üzerinde SDL
Windows bildirebilir. Wine, llvmpipe veya sanal GPU sonuçlarını ayrı
kaydet. Fiziksel Windows koşulu için doğrudan Windows sürücüsünü kullanan
donanımın ve 15 testin birlikte doğrulanması gerekir.

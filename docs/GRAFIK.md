# mathot grafik mimarisi

Bu belge hedef tasarımı tanımlar. [2D çizim yolu](../src/renderer/README.md) uygulandı.
Gerçekleşen denemeler en alttaki iş kayıtlarında listelenir.

## 1 · Vulkan 1.3 tabanı

Linux ve Windows için asgari grafik API sürümü Vulkan 1.3. Daha yeni
aygıtlarda da temel yol 1.3 ile çalışmalı. Aygıtın sürümünü, pencereye
sunum desteğini ve kullanılan isteğe bağlı özellikleri ayrı doğrula.
Uygun aygıt bulunamadığında gereken sürümü ve algılanan desteği bildir.

## 2 · GPU belleği

Vulkan kaynaklarının bellek tahsisinde Vulkan Memory Allocator (VMA)
kullanılacak. [VMA'nın C arayüzü](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/blob/master/include/vk_mem_alloc.h)
motorun C23 kodundan çağrılabilir. VMA uygulamasını ayrı bir C++ derleme
biriminde tut. C++ derleyicisi ve gereken bağlama ayarları bu bağımlılığın
derleme gereksinimleridir. [VMA 3.5.0](../third_party/README.md) sabitlendi.

CPU tarafında standart malloc/free kararı sürüyor. VMA tahsisleri motor
içinde kalacak. Kaynak yok edilirken GPU'nun bekleyen kullanımını gözet.
Testte aynı kaynakları tekrar oluşturup bırakarak tahsislerin temizlendiğini doğrula.

## 3 · Grafik modülünün sınırı

Oyun, motorun C arayüzüne çizim verileri ve kaynak kimlikleri iletir.
Vulkan ve VMA türleri genel başlıklara çıkmaz. İlk uygulama Vulkan olacak.
İkinci bir grafik API'si planlanmadı. Arayüz sınırını sınamak için yalnızca
motorun genel başlıklarını kullanan bir C23 örneği derle.

## 4 · Shader derleme ve canlı yenileme

GLSL kaynaklarını derleme sırasında SPIR-V biçimine dönüştür. Dağıtım
paketi önceden derlenmiş shader dosyalarını kullanır. Geliştirme ortamında
kaynak değiştiğinde yeniden derleme ve çalışan uygulamada yenileme desteklenecek.
Hatalı shader ile denemede son geçerli görüntü korunmalı, derleyici tanısı
günlüğe yazılmalı. Başarılı yenilemede eski kaynaklar GPU kullanımı bitince bırakılmalı.

## 5 · 2D nesneleri toplu çizme

Sprite batching ile uyumlu çizimleri bir araya getir. Örtüşen yarı saydam
nesnelerin çizim sırasını koru. Sınama için aynı sahneyi tekil ve toplu
çizimle karşılaştır. Görüntü aynı kalmalı ve uyumlu nesneler içeren örnekte
çizim çağrısı sayısı düşmeli.

## 6 · Çizim kuyruğu (Render Queue)

Oyun her kare için çizim isteklerini motora iletir. Motor bu istekleri
kendi kuyruğunda toplar ve çizim sırasını koruyarak uyumlu işleri birleştirir.
Bu kuyruk CPU tarafındaki çizim isteklerini tutar. Vulkan komutlarının
GPU'ya gönderilmesi sonraki aşamadır.

## 7 · Komut verisinin sahibi

Başarılı kuyruk çağrısı dönmeden önce motor, komutu ve geçici verilerini
kendi belleğine kopyalar. Örneğin bir çizginin noktaları geçici bir dizideyse
yalnızca dizinin adresini saklamak yeterli olmaz. Çağıran dönüşte diziyi
değiştirebilir veya bırakabilir. Kalıcı doku verisi her çizimde kopyalanmaz.
Motor kaynak kimliği üzerinden ilgili kaynağı kullanımda tutar.

## 8 · Ertelenmiş kaynak silme (Deferred Destruction)

Oyun bir dokuyu bıraktığında kimliği yeni istekler için geçersiz olur.
Daha önce kabul edilen çizimler geçerliliğini korur. Kaynak, hem henüz
gönderilmemiş kuyruk kullanımları sonuçlandıktan hem de ilgili bütün GPU
işlerinin bittiği doğrulandıktan sonra serbest bırakılır. İptal edilen
karelerin kuyruk referansları da bırakılmalıdır.

**Kabul senaryosu** — Bir doku ile çizim isteği gönder. Kare sunulmadan
dokuyu bırak ve aynı kimlikle tekrar çizim iste. İlk çizim doğru dokuyu
kullanmalı, ikinci istek geçersiz kimlik hatası vermeli. GPU tamamlandığında
kaynak bir kez bırakılmalı. Aynı senaryoyu kare iptaliyle de sına.

## 9 · Ortografik 2D kamera

Kamera konum, yakınlaştırma ve döndürmeyi destekleyecek. Kamera hareketi
dünya koordinatlarını ve fizik sonuçlarını değiştirmemeli. Aynı sahnede
kamerayı taşıyıp döndürerek ve yakınlaştırmayı değiştirerek bunu doğrula.

## 10 · Oyun arayüzü ve geliştirici araçları

Oyun içi arayüz mathot çizim sistemiyle geliştirilecek. Ekrana sabitlenen
öğeler dünya kamerası hareket ederken yerini korumalı. Dear ImGui ileride
geliştirici araçları ve hata ayıklama için değerlendirilebilir. Şu anda
bağımlılık olarak seçilmedi.

## #7 · Tek renk sunum kanıtı

19 Aralık 2026, Fedora 45, Clang 23.1.6 Debug, SDL 3.4.22, Khronos
doğrulama katmanı 1.4.363. X11'de eşzamanlama denetimi açıkken
yeniden boyutlandırma, küçültme ve geri açma doğrulandı.
Yükleyici günlüğünde katmanın aygıta eklendiği kontrol edildi.
[Sunum semaforu ömrü](https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html)
görüntüye bağlıdır.

| Aygıt | Vulkan | Sonuç |
|---|---|---|
| NVIDIA GeForce RTX 5070 Laptop, 620.85.02 | 1.4.357 | X11 15/15, doğrulama hatası yok. Wayland boyut denemesi geçti. |
| llvmpipe LLVM 23.1.5, yazılım | 1.4.354 | X11 15/15, doğrulama hatası yok. |
| AMD Radeon 860M, RADV 26.2.8 tek başına | 1.4.354 | X11 sunum zinciri başlatılamadı. Aygıt adı ve VkResult -3 ile MT_ERROR_UNSUPPORTED doğrulandı. Wayland denemesi tamamlanmadı. |

Bu oturumda yalnızca RADV sürücüsünü seçen bağımsız Xlib vkcube da
başarısız oldu. Kök neden belirlenmedi. AMD üzerinde başarı iddiası yok.
Sürücüleri ayrı sınamak için yalnızca ilgili süreçte VK_DRIVER_FILES
değerini aygıtın ICD JSON dosyasına ayarla.

## #8 · Ertelenmiş silme kanıtı

Fedora 45, X11, RTX 5070 Laptop üzerinde Clang Debug ve GCC Release,
llvmpipe üzerinde Clang Debug 16/16 geçti. Khronos 1.4.363 eşzamanlama
denetiminde hata yoktu. C23 testi bırakılan dokunun her pikselini kırmızı
okudu. Bekleyen, iptal edilen ve GPU'ya gönderilen üç doku için silme
sayacı sırasıyla 1, 2 ve 3 oldu. Yinelenen iptal ve bekleme sayacı artırmadı.

## #9 · Canlı yenileme kanıtı

Fedora 45 X11, NVIDIA RTX 5070 Laptop Clang Debug ve GCC Release,
llvmpipe Clang Debug 17/17 geçti. Khronos 1.4.363 eşzamanlama
denetiminde hata yoktu. Gömülü mavi efekt, geçerli kırmızı kaynak,
bozuk düzenlemede iki kırmızı kare, düzeltmede yeşil ve dosya kaybında
yeşil piksel okundu. Release arşivinde izleme veya SDL süreç başlatma
simgesi bulunmadı. [Kullanım ve sınırlar](../src/renderer/README.md)

## #10 · Toplu çizim kanıtı

Fedora 45 X11, RTX 5070 Laptop Clang Debug ve GCC Release, llvmpipe
Clang Debug 19/19 geçti. Vulkan doğrulama katmanı ve eşzamanlama
denetimi hata bildirmedi. İki dokulu altı saydam sprite için çağrılar
6'dan 3'e düştü. Tüm RGBA8 baytları eşleşti. Kaynak dizi kuyruk
çağrısından sonra sıfırlandı. Taşınan, çeyrek tur döndürülen ve 1,25
kat yakınlaştırılan kamerada görüntü değişirken on adımın fizik sonucu
her iki denemede (18, 9) oldu. [Örnek kare](sprites.png)

## #20 · 2D çizgi, eğri, Türkçe yazı ve panel kanıtı

20 Aralık 2026, Fedora 45 X11, NVIDIA GeForce RTX 5070 Laptop GPU
(Vulkan 1.4.357) Debug 35/35 ve Release 34/34, llvmpipe (LLVM 23.1.5,
Vulkan 1.4.354) Debug 35/35 geçti. Khronos doğrulama ve eşzamanlama
denetiminde hata görülmedi. [Çizgi testi](../tests/lines.c) üç dünya
çizgisinde çağrı sayısının 3'ten 1'e düştüğünü ve tüm RGBA8 baytlarının
eşleştiğini, kaynak dizi sıfırlanınca görüntünün korunduğunu, döndürülmüş
ve yakınlaştırılmış kamerada dünya çizgisinin taşınıp ekran uzayı
çizgisinin sabit kaldığını, sıfır uzunluklu çizginin nokta çizdiğini ve
sprite-çizgi sırasının korunduğunu doğruladı. [Eğri testi](../tests/curves.c)
kapalı çoklu doğrunun dört kenarını, kuadratik Bézier eğrisinde 32→1 toplu
çizim piksel eşitliğini, tepe ve çeyrek noktalarının boyanıp kiriş ile
kontrol noktasının boş kaldığını ve hareketli kamerada ekran uzayı eğrisinin
sabitliğini doğruladı. [Yazı ve panel testi](../tests/ui_text.c) `I/İ`,
`i/ı`, `C/Ç`, `S/Ş`, `G/Ğ`, `O/Ö`, `U/Ü` diakritik piksellerini, bozuk
UTF-8 reddini ve 400 × 300 ile 640 × 360 pencere boyutlarında sağ-alt
panel ile ortalanmış Türkçe metnin tek çizim çağrısında konumlandığını
doğruladı. Windows GPU testi yapılmadı.

## #23 · AMD RADV X11 ve Wayland tanısı

20 Aralık 2026, Fedora 45 (Wayland oturumu + XWayland), Mesa RADV 26.2.8
(AMD Radeon 860M Graphics KRACKAN1, Vulkan 1.4.354) ile aynı sistemdeki
NVIDIA RTX 5070 Laptop (Vulkan 1.4.357) ve bağımsız `vkcube` karşılaştırıldı:

| Sürücü ve pencere | Bağımsız `vkcube` | mathot |
|---|---|---|
| AMD RADV 26.2.8 · X11 (XWayland) | `vkcube --wsi xcb --c 5` → `Segmentation fault` (çıkış 139) | `vkCreateSwapchainKHR` → `VkResult -3`, çökmeden `MT_ERROR_UNSUPPORTED` ve aygıt adı |
| AMD RADV 26.2.8 · Wayland | `vkcube --wsi wayland --c 5` ilk karede asılı kaldı | `mathot_clear --resize` ilk 640×480 sonrası `Wayland display connection closed by server`; `mathot_sprites --test` `VkResult -1000000000` (`VK_ERROR_SURFACE_LOST_KHR`) |
| NVIDIA RTX 5070 Laptop · Wayland | — | Aynı ikili ve Khronos doğrulama+eşzamanlama ile 11/11 GPU testi geçti |
| NVIDIA RTX 5070 Laptop · X11 | — | 35/35 Debug (12/12 GPU), 34/34 Release geçti |
| llvmpipe (LLVM 23.1.5) · X11 | — | 35/35 Debug (12/12 GPU) geçti |
| llvmpipe (LLVM 23.1.5) · Wayland | — | 11/11 GPU testi (Khronos doğrulama+eşzamanlama) geçti |

**Sonuç ve destek sınırı**: Aynı motor ikilisi aynı Wayland oturumunda
NVIDIA ile 11/11 GPU testini sıfır doğrulama hatasıyla geçerken, bağımsız
`vkcube` dahi RADV 26.2.8 üzerinde XWayland'de segfault vermekte ve
Wayland'de sunumu tamamlayamamaktadır. Hata motor kaynaklı değil, hibrit
sistemdeki RADV/WSI sürücü etkileşimi kaynaklıdır; motor bu durumda çökmeden
tanı mesajı ve hata koduyla çıkış yapar.

## #22 · Windows için taşınabilir test ve Linux doğrulaması

20 Aralık 2026, Fedora 45, GCC 16, SDL 3.4.22. Grafik, GPU, SDL,
dosya ve ses seçenekleri açık. Khronos doğrulama ve eşzamanlama
denetiminde hata görülmedi. [Aygıt denetimi](../tests/device.c)
dahil 13 GPU testi var. Wayland'da pencere yöneticisine bağlı
`renderer.present` dışarıda bırakıldı. Küçültme ve geri açma X11'de sınandı.

| Aygıt | X11 Debug | X11 Release | Wayland Debug GPU | Donanım koşulu |
|---|---|---|---|---|
| RTX 5070 Laptop, NVIDIA 620.85.02 | 38/38 | 37/37 | 12/12 | Ayrık GPU kabul edildi |
| llvmpipe, Mesa 26.2.8 LLVM 23.1.5 | 38/38 | 37/37 | 12/12 | CPU reddedildi |

[Windows x64 Release paketi](WINDOWS_GPU.md) Wine 11.23 ile NVIDIA
üzerinde 13/13 geçti. llvmpipe ile 12 çizim denetimi geçti ve
`renderer.device --hardware` beklendiği gibi reddedildi. Bu sonuçlar
Linux sürücülerine aittir. Fiziksel Windows denemesi #27 ile ayrı kaydedildi.

### Windows Server 2022 · Yazılım sürücüsü

[356b35d için paket ve Windows denemesi](https://github.com/melihbaha/mathot/actions/runs/50586081055)
iki işi de geçti. Windows 10.0.20348.6019 x64, Clang 23.1.8 Release,
SDL 3.4.22, Vulkan 1.4.363, Mesa 26.3.2 llvmpipe (LLVM 23.1.7).
Normal aygıt testi bir kare sundu. Pakette 12/12 işlev testi geçti,
yalnız `renderer.device --hardware` CPU'yu reddetti. Bu nedenle CTest
çıkış kodu 8 oldu. Aynı ZIP indirildikten sonra SHA-256 özeti, commit
ve Wine sonuçları tekrar doğrulandı. [Ana CI](https://github.com/melihbaha/mathot/actions/runs/50586068484)
8/8 geçti.

## #27 · Fiziksel Windows GPU sonucu

20 Aralık 2026 tarihinde [1.0.0 Windows x64 Release paketinin](https://github.com/melihbaha/mathot/releases/tag/v1.0.0)
[donanım denemesi](https://github.com/melihbaha/mathot/issues/27)
doğrulandı. Testi yapan kullanıcı paketi fiziksel Windows masaüstünde
temiz bir klasöre çıkarıp çalıştırdığını teyit etti.

| Sistem ve SDL | Aygıt | Vulkan ve üretici sürücüsü | Sonuç |
|---|---|---|---|
| Windows x64 10.0.26300.10251 · Windows / windows | Intel(R) Graphics (integrated) | 1.4.323 · Intel Corporation 101.7092 (raw 1661876) | 13/13 geçti, CTest 0 |

- Kaynak `242722f0e8a909b175825c4173b3a02aa28e65de`, Clang 23.1.8 (LLVM-MinGW UCRT).
- `mathot-1.0.0-Windows-GPU.zip` SHA-256 değeri
  `35b3e628b632b2b96c4d54f7a53368a0fb058cfaefa7edc9f9c711aa1ed5f845`
  yayımlanan arşivle eşleşti.
- `gpu-result.txt` SHA-256 değeri
  `39a7637a7f24d8d73048047d95ce205058273efb76bdec45aa8e9cabad1348b6`.
  Rapordaki sürüm, commit, derleyici ve 13 testin adı ile sırası arşivle
  eşleşti. `renderer.device` donanım koşuluyla ve diğer 12 testle geçti.

Bu kanıt yalnızca belirtilen motor sürümü ve aygıt için geçerlidir.
1.1.0 kamera değişikliklerini, başka Windows sürücülerini veya oyunu kapsamaz.

## #26 · Değişen RGBA8 dokusunun maliyeti

20 Aralık 2026, Fedora 45 X11, GCC 16.2.1 Release, SDL 3.4.22, FIFO.
[Ölçüm](../tests/texture_reuse.c) aynı 1200 × 760 yüzeyde önceden
hazırlanan iki RGBA8 dizisini sırayla yükler. Her dizide 3.648.000 bayt
vardır. Oluşturma yolunda her karede yeni bir kimlik alınır ve sunumdan
sonra bırakılır. Deneysel yol aynı Vulkan görselini, görünümünü ve kimliğini
tutar. İki yolda da aktarım tamponu her güncellemede ayrılıp bırakılır.
Piksel üretimi, oyun kodu ve geri okuma zaman ölçümüne girmez.

Her turda dört karşılaştırma çifti var. Önce çalışan yöntem her çiftte
değişir. Her blokta 12 ısınma karesi atılır, 60 kare ölçülür. Yöntem ve
aygıt başına her turda 240, üç turda 720 kare ölçüldü. Tablodaki her
hücre, üç turun p50 ve p95 değerlerinin ayrı ayrı medyanıdır. Örnekler
sıralanıp yüzdelik sırası yukarı yuvarlandı.

| Aygıt ve yöntem | Önceki kare | Yükleme | Kuyruk bekleme | Sunum | Toplam |
|---|---:|---:|---:|---:|---:|
| RTX 5070 Laptop 620.85.02 · oluştur/bırak | 0,008 / 0,179 | 0,309 / 0,505 | 0,336 / 0,362 | 6,229 / 7,338 | 6,949 / 7,978 |
| RTX 5070 Laptop · yeniden kullan | 0,002 / 0,202 | 0,299 / 0,487 | 0,340 / 0,380 | 6,241 / 6,990 | 6,952 / 7,804 |
| llvmpipe Mesa 26.2.8 · oluştur/bırak | 0,002 / 0,006 | 0,186 / 0,240 | 0,113 / 0,205 | 6,636 / 8,428 | 6,957 / 8,700 |
| llvmpipe · yeniden kullan | 0,000 / 0,001 | 0,178 / 0,223 | 0,107 / 0,200 | 6,680 / 8,737 | 6,978 / 9,030 |

Süreler CPU tarafında geçen milisaniyelerdir. 0,000 değeri yuvarlanmıştır.
Önceki kare sütunu çiti ve ömrü biten kaynakların temizliğini içerir.
Yüklemeden `vkQueueWaitIdle` süresi çıkarılıp ayrı sütuna yazıldı. Sunum
arka plan seçimini, kare gönderimini, FIFO sunumunu ve varsa kimliği
bırakmayı kapsar. Toplam doğrudan her karede ölçüldü. Yüzdelikleri toplama.

**Karar.** NVIDIA yükleme medyanı 0,010 ms kısaldı. Toplam medyan
6,949 ms ile 6,952 ms arasında kaldı. llvmpipe üzerinde de toplam süre
kazancı görülmedi. Bu senaryoda genel bir güncelleme API'si eklemek için
yeterli kazanç yok. Yeniden kullanım motorun içinde sınanan bir deney
olarak kaldı. Oyun hazırlık süresine ilişkin sonuç çıkarılmadı.

Denemeyi tekrarlamak için [GPU testlerini](../src/renderer/README.md)
Release profiliyle derle. Masaüstünde 1200 × 760 piksel alan bırak.
Doğrulama ve eşzamanlama denetimini ayrı çalıştır. Zamanlama turunda
etkin Vulkan doğrulama katmanı kullanma.

```sh
cmake --preset release -B build-measure -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON
cmake --build build-measure --target mathot_texture_test
SDL_VIDEO_DRIVER=x11 ./build-measure/mathot_texture_test --measure
```

Normal `renderer.texture` testi de aynı denetimleri süre eşiği olmadan
çalıştırır. Yeni ve güncellenmiş görsellerin tüm RGBA8 baytları eşleşti.
Kuyruktaki sprite ve arka plan yenilemeyi reddetti. İptal, gönderilen
kareyi bekleme, boyut uyuşmazlığı, boş veri, bırakılmış kimlik ve tam
bir kez temizleme sınandı. NVIDIA ve llvmpipe üzerinde Khronos doğrulaması
ve eşzamanlama denetimi açıkken X11 Debug 39/39, Release 38/38, Wayland
Debug 12/12 GPU testi geçti. Wayland'da `renderer.present` hariç tutuldu.
Grafik, dosya ve ses açık Release kurulumunda GPU testleri kapatıldığında
18/18 test ve arşivden kurulan C23 tüketicisi 1/1 geçti. Bu derlemenin
komutlarında `MT_MEASURE_UPLOAD` bulunmadığı doğrulandı.

## D16.6–D16.7 · Faz 2 profil, piksel hizası, SyncVal ve referans görüntüleri

2 Ocak 2027 tarihinde `96bdc16` üzerinde Google Colab High-RAM Linux
(Clang 18.1.3, SDL 3.4.22, Khronos doğrulama katmanı `1.3.275.0-1`,
`VK_LAYER_VALIDATE_SYNC=1`, Xvfb + Openbox, `LP_NUM_THREADS=2`) ortamında
Faz 2 (Dalga 16) kapanış doğrulaması tamamlandı.

### Swapchain ve okuma eşzamanlama düzeltmeleri (`0` sync hazard)

- **`src/renderer/vulkan/present.c` (`SYNC-HAZARD-PRESENT-AFTER-WRITE`):**
  `PRESENT_SRC_KHR` düzen geçişi `dstStageMask = VK_PIPELINE_STAGE_2_NONE`
  yerine `VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT` (`dstAccessMask = 0`) ile
  kayıtlanarak geçişin `vkQueueSubmit` sunum semaforu sinyaline (`b->ready`)
  zincirlenmesi sağlandı.
- **`src/renderer/vulkan/sprites.c` + `alloc.c`:** `r->instances` asgari 64
  örnekli (`3.584` B) başlangıç kapasitesiyle ayrılır ve `mt_vk_destroy_buffer`
  önce `vkDestroyBuffer`, ardından `vkFreeMemory` çağırır. Böylece 1–5 sprite
  içeren küçük sahnelerde VVL 1.3.275 SyncVal'in 6 tepe noktalı `vkCmdDraw`
  aralık taşmasından kaynaklanan `SYNC-HAZARD-WRITE-AFTER-READ` uyarısı da
  ortadan kalktı.
- **Sonuç:** `renderer.texture`, `renderer.sprites`, `renderer.render_target`,
  `renderer.lines`, `renderer.curves`, `renderer.resize`, `renderer.present`,
  `mathot_texture_test --d167-report`, `studyo-{cizim2d,harita-aktar,atlas-anim,varlik-ileri,eslik}.py`
  ve `--test-foundation` koşularında `VK_LAYER_VALIDATE_SYNC=1` altında
  **`0` sync hazard** elde edildi.

### Referans görüntüleri ve katman ayrımı

| Çizim katmanı | Aygıt / sürücü | Durum ve kanıt |
|---|---|---|
| CPU yazılım çizicisi (`soft2d`) | Başsız CPU (`mathot_soft2d_test`, `mathot_mipmap_test`) | 4 profil (`Debug`/`ASan`/`UBSan` 96/96, GCC `Release` 95/95) geçti; `nm -u` 0 heap, `clang-tidy-18` 0 uyarı. |
| Vulkan yazılım aygıtı (`llvmpipe`) | Mesa `25.2.8` `llvmpipe` (LLVM 20.1.2, Vulkan `1.4.318`, Xvfb) | `9/9` GPU CTest, `studyo-cizim2d.py` (`RENDER2D_SCALE_SNAP_D166_OK`), `mathot_texture_test --d167-report` (`hash58=22f83f264d15d489`, 7 yakınlaştırma), `gpu-asan` 0 sızıntı geçti. |
| Fiziksel GPU (NVIDIA / AMD / Intel) | — | **Bu Faz 2 Colab oturumunda ölçülmedi** (Colab yalnızca CPU/llvmpipe sunar). Fiziksel GPU üzerinde aynı metrikler `./build-gpu-rel/mathot_texture_test --d167-report <dizin>` ile ayrıca doğrulanmalıdır. |

- [`d167-compare-58pct.png`](d167-compare-58pct.png) (`320×200`, `3.598` B,
  SHA-256 `cf93ffb84aa656aca8e7cc9bd97ea164d680009aa9b917bb66711631ae057dec`,
  `llvmpipe` yazılım Vulkan): `%58` küçültmede soldan sağa Eski tek seviyeli
  doğrusal, `Smooth 2D` trilinear mip zinciri ve `Pixel Art` en-yakın
  örnekleme karşılaştırması.
- [`d167-mixed-zoom-58pct.png`](d167-mixed-zoom-58pct.png) (`320×200`, `634` B,
  SHA-256 `4f6794aced405dac171af810db907ef2067266075446cd45b597306bc6cf4e7c`,
  `llvmpipe` yazılım Vulkan): Aynı sahnede `%58` yakınlaştırmada `Smooth 2D`
  (sol) ve `Pixel Art` (sağ) birlikteliği (`25/50/58/75/100/150/200%`
  yakınlaştırma matrisi `mathot_texture_test --d167-report` ile doğrulandı).
- Ayrıntılı VRAM ve `p50`/`p95` kare süresi farkları [PERFORMANS.md](PERFORMANS.md)
  içindedir.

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

# mathot grafik mimarisi

Bu belge hedef tasarımı tanımlar. Grafik modülü henüz uygulanmadı.
Aşağıdaki kontroller uygulama aşamasında sınanacak davranışları gösterir.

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
derleme gereksinimleridir. VMA sürümü entegrasyonda sabitlenecek.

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

## Sıradaki kararlar

Çizim verilerini motor mu kopyalayacak, çağıran mı saklayacak?
Kare bitmeden bırakılan bir doku kimliği için hangi davranış garanti edilecek?

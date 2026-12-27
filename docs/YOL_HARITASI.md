# mathot geliştirme yol haritası

[Ürün vizyonu](VIZYON.md) · [Güncel durum ve sıradaki iş](DURUM.md) · [Mimari](MIMARI.md) · [Kalite kontrolleri](KALITE.md) · [Sürüm politikası](SURUMLER.md)

[Tam donanımlı 2D motor hedef kataloğu](2D_MOTOR_YOL_HARITASI.md)
çekirdekten arayüze ve dağıtıma kadar bağımlılık sırasını ve kabul
ölçütlerini tanımlar.

## Görsel 2D editör

[Üretim hedefleri ve kabul deneyleri](EDITOR_HEDEFLERI.md) aşağıdaki
sırayı kullanıcı işlemlerine ayırır. [#96](https://github.com/bigsidechannel/mathot/issues/96)
aşamalar arasındaki kanıtları izler.

### Onaylanan geliştirme sırası · 20 Aralık 2026

1. Hataları gider, veriyi koru ve yinelenen kodu azalt.
2. [Önizleme ve bağımsız oyun](https://github.com/bigsidechannel/mathot/issues/86) sonuçlarını aynı kayıt ve girdilerle karşılaştır.
3. Sahne ağacını, özellikleri ve varlık yönetimini birlikte iyileştir.
4. Panellerin taşınmasını ve yeniden boyutlandırılmasını sağla.
5. Olay ve eylemleri görsel olarak düzenlemeyi geliştir.
6. Editörden tek işlemle bağımsız oyun paketi üret.
7. Performans inceleme ve hata ayıklama araçlarını geliştir.

> **26 Aralık 2026 ürün yönü kararı:** Mathot profesyonel, hızlı ve
> eksiksiz bir **2D oyun üretim ortamı** olmayı hedefler; temiz
> projeden bağımsız oynanabilir 2D oyuna giden akış önceliklidir.
> 3D/Unreal klonu hedefi yoktur. Önceki 20 Aralık 2026 listesindeki
> 8. madde ("3B düzenleme araçları") güncel ürün yol haritasından
> çıkarılmıştır. Mevcut 1.x C23 API, mevcut 3B modülleri ve geçmiş 3B
> kanıtlar (#102, #115, #123, #139, #140) korunur. Geleceğe dönük
> koşullu öneriler onay taşımaz. Ayrıntılar ve geri dönüş notu
> [ürün vizyonundadır](VIZYON.md).

Unreal Engine yalnızca 2D üretim iş akışı için bir referanstır; 3D/Unreal
klonu hedefi yoktur. Bu sıra mevcut 1.x C23 sözleşmesini korur. Yeni
mimari ve veri biçimi kararları ayrıca ele alınır.

[Editör planı](EDITOR_PLANI.md) temel sırayı ve kabul ölçütlerini verir.
[Uzun vadeli plan](UZUN_VADELI_PLAN.md) #64–#67 destek işlerini,
#57 kararından sonraki koşullu seçenekleri ve vazgeçme ölçütlerini içerir.
Aşağıdaki tablo teslim hedeflerini gösterir. Bir sürümde modülün
bulunması aşamanın tamamlandığını göstermez.

| Aşama | Hedefler | Gösterilecek sonuç |
|---|---|---|
| [Editör kapsamı ve proje dosyaları](https://github.com/bigsidechannel/mathot/milestone/20) | #38–#40 | Boş projeyi oluştur, kaydet ve başka bir dizinde yeniden aç. |
| [Görsel sahne düzenleme](https://github.com/bigsidechannel/mathot/milestone/21) | #41–#44 | Bir görseli içe aktar, yerleştir, düzenle ve değişikliği geri al. |
| [Oynatılabilir önizleme](https://github.com/bigsidechannel/mathot/milestone/22) | #45–#47 | Sahneyi editörden oynat, durdur ve hataları kaynağında gör. |
| [2D içerik araçları](https://github.com/bigsidechannel/mathot/milestone/23) | #48–#50 | Animasyon, harita, çarpışma ve efektleri kod yazmadan düzenle. |
| [Kodsuz etkileşimler](https://github.com/bigsidechannel/mathot/milestone/24) | #51–#53 | Girdi ve sahne olaylarını bağlayarak küçük bir 2D örnek oluştur. |
| [Dağıtım ve editör kararlılığı](https://github.com/bigsidechannel/mathot/milestone/25) | #54–#57 | Örneği iki platforma dağıt ve sonraki kapsamı ölçümlerle belirle. |

## İki sahneli örnekten sonra

[#73](https://github.com/bigsidechannel/mathot/issues/73) teknik denemeyle
kapandı. Dış kullanıcı oturumu henüz yapılmadı. [#74–#83](UZUN_VADELI_PLAN.md)
teknik çalışmalarının masaüstündeki karşılığı kullanıcı işlemiyle doğrulanır.

## Geçmiş yol haritaları

Aşağıdaki öncelikler ait oldukları dönemi anlatır.
[Kapalı kilometre taşları](https://github.com/bigsidechannel/mathot/milestones?state=closed)
ve [doğrulama geçmişi](DOGRULAMA_GECMISI.md) sonuçları içerir.

## İkinci dönem · 1.x

20 Aralık 2026 tarihinde onaylandı. [Oyun #9](https://github.com/bigsidechannel/yorunge-lab/issues/9)
ile gerçek tüketici 1.0.0'a taşındı. 1.0.x bakım kapsamında doğrulanan
hatalar için ayrıldı. Motor kodu değişmediği için bu geçişe yama sürümü
verilmedi. [Windows donanım testi](WINDOWS_GPU.md) 1.0.0 ile tamamlandı.

Her satır önceki hedefin doğrulanmasına bağlıdır. İlk işin önkoşulları
oyun #9 ve motor #24. Kayıtlardaki kabul ölçütlerini küçük adımlarla
doğrula. [1.x sözleşmesini](API.md) koru. Hedef sürümleri yayımlarken
gerçek değişikliklere göre [sürüm politikasını](SURUMLER.md) uygula.

| Kilometre taşı | İş ve kabul ölçütleri |
|---|---|
| [1.1.0](https://github.com/bigsidechannel/mathot/milestone/11) | [#29 MtCamera2 ile dünya ve ekran dönüşümlerini ekle](https://github.com/bigsidechannel/mathot/issues/29) (tamamlandı) |
| [1.2.0](https://github.com/bigsidechannel/mathot/milestone/12) | [#30 Sprite animasyonlarında zaman ve durum geçişlerini yönet](https://github.com/bigsidechannel/mathot/issues/30) (tamamlandı) |
| [1.3.0](https://github.com/bigsidechannel/mathot/milestone/13) | [#31 Temel 2D çarpışma ve hareketi doğrula](https://github.com/bigsidechannel/mathot/issues/31) (tamamlandı) |
| [1.4.0](https://github.com/bigsidechannel/mathot/milestone/14) | [#32 Karo haritasını dünya koordinatlarıyla çiz](https://github.com/bigsidechannel/mathot/issues/32) (tamamlandı) |
| [1.5.0](https://github.com/bigsidechannel/mathot/milestone/15) | [#33 2D parçacık efektlerinin yaşam döngüsünü yönet](https://github.com/bigsidechannel/mathot/issues/33) (tamamlandı) |
| [1.6.0](https://github.com/bigsidechannel/mathot/milestone/16) | [#34 Arayüzde odak ve etkileşimleri genişlet](https://github.com/bigsidechannel/mathot/issues/34) (tamamlandı) |
| [1.7.0](https://github.com/bigsidechannel/mathot/milestone/17) | [#35 Kayıt, ayarlar ve oyun kumandası desteğini doğrula](https://github.com/bigsidechannel/mathot/issues/35) (tamamlandı) |
| [1.8.0](https://github.com/bigsidechannel/mathot/milestone/18) | [#36 Gerçek iş yükünü profille ve ölçülen darboğazları iyileştir](https://github.com/bigsidechannel/mathot/issues/36) (tamamlandı) |
| [1.9.0](https://github.com/bigsidechannel/mathot/milestone/19) | [#37 Gerçek oyunla 1.x kararlılık matrisini doğrula](https://github.com/bigsidechannel/mathot/issues/37) (tamamlandı) |

## [0.1.0 · Statik çekirdek](https://github.com/bigsidechannel/mathot/milestone/1)

Linux ve Windows üzerinde genel başlıkla derlenen bağımsız örnek ve CTest sonuçları.

| İş | Önkoşul |
|---|---|
| [#1 C23 statik hedefini ve genel başlığı oluştur](https://github.com/bigsidechannel/mathot/issues/1) | Yok |
| [#2 Hata kodlarını ve merkezi günlüklemeyi ekle](https://github.com/bigsidechannel/mathot/issues/2) | #1 |
| [#3 Linux ve Windows derlemelerini CI üzerinde doğrula](https://github.com/bigsidechannel/mathot/issues/3) | #1, #2 |

## [0.2.0 · Pencere ve çalışma döngüsü](https://github.com/bigsidechannel/mathot/milestone/2)

SDL3 örneği açılır, girdiyi eyleme dönüştürür ve sabit adımla ilerler.

| İş | Önkoşul |
|---|---|
| [#4 SDL3 penceresi ve olay döngüsünü ekle](https://github.com/bigsidechannel/mathot/issues/4) | #3 |
| [#5 Eylem eşleme ve sabit fizik adımını sına](https://github.com/bigsidechannel/mathot/issues/5) | #4 |
| [#6 2D vektör ve dönüşüm işlemlerini tanımla](https://github.com/bigsidechannel/mathot/issues/6) | #3 |

## [0.3.0 · Vulkan ve 2D çizim](https://github.com/bigsidechannel/mathot/milestone/3)

Oyun kodu olmadan bir 2D sahne gösterilir, kamera ve kaynak ömrü sınanır.

| İş | Önkoşul |
|---|---|
| [#7 Vulkan 1.3 ile tek renk sun ve pencereyi yeniden boyutlandır](https://github.com/bigsidechannel/mathot/issues/7) | #4 |
| [#8 VMA ve kaynak kimlikleriyle ertelenmiş silmeyi uygula](https://github.com/bigsidechannel/mathot/issues/8) | #7 |
| [#9 GLSL derlemesi ve geliştirmede canlı yenilemeyi ekle](https://github.com/bigsidechannel/mathot/issues/9) | #7 |
| [#10 Çizim kuyruğu, ortografik kamera ve sprite batching örneği hazırla](https://github.com/bigsidechannel/mathot/issues/10) | #5, #6, #8, #9 |

## [0.4.0 · Dosyalar, varlıklar ve ses](https://github.com/bigsidechannel/mathot/milestone/4)

Aynı örnek klasör ve paket üzerinden varlıkları paylaşarak görüntü ve ses üretir.

| İş | Önkoşul |
|---|---|
| [#11 Sanal dosya sistemi ve TOML ayarlarını ekle](https://github.com/bigsidechannel/mathot/issues/11) | #3 |
| [#12 Merkezi varlık yönetimi ve görsel yüklemeyi ekle](https://github.com/bigsidechannel/mathot/issues/12) | #10, #11 |
| [#13 miniaudio üzerinden ses ve müzik oynat](https://github.com/bigsidechannel/mathot/issues/13) | #11, #12 |
| [#14 Dağıtım için .pak oluşturma ve okuma yolunu doğrula](https://github.com/bigsidechannel/mathot/issues/14) | #12, #13 |

## [0.5.0 · Sahne ve oyun entegrasyonuna hazırlık](https://github.com/bigsidechannel/mathot/milestone/5)

Bağımsız sahne örneği, kalite ölçümleri ve ayrı tüketici projesi doğrulanır.

| İş | Önkoşul |
|---|---|
| [#15 Sahne geçişlerini ve oyun arayüzünü örnekle](https://github.com/bigsidechannel/mathot/issues/15) | #5, #10, #12 |
| [#16 Geliştirici konsolu ve Tracy ölçümlerini doğrula](https://github.com/bigsidechannel/mathot/issues/16) | #15 |
| [#17 Bağımsız tüketici ve dağıtım testini tamamla](https://github.com/bigsidechannel/mathot/issues/17) | #14, #16 |

## [0.6.0 · Yörünge Lab entegrasyonu](https://github.com/bigsidechannel/mathot/milestone/6)

İlk oyun v0.5.0 ile doğrulandı. 0.6.0 kilometre taşı [sürüm kararı](#uyum)
ile tamamlandı. Oyun kodu ve Git alt modülü oyun deposunda kalır.

| Sıra | Kayıt | Doğrulama |
|---|---|---|
| 1 | [mathot #18](https://github.com/bigsidechannel/mathot/issues/18) ve [oyun #5](https://github.com/bigsidechannel/yorunge-lab/issues/5) | Gereksinim analizi, sabit alt modül, temiz klonda iki derleme |
| 2 | [oyun #6](https://github.com/bigsidechannel/yorunge-lab/issues/6) | Girdi ve sabit adımla aynı atış sonuçları |
| 3 | [oyun #7](https://github.com/bigsidechannel/yorunge-lab/issues/7) | Vulkan penceresi, grafik ve kullanıcı arayüzü |
| 4 | [oyun #8](https://github.com/bigsidechannel/yorunge-lab/issues/8) | Ses ve prototip karşılaştırması |
| 5 | [mathot #19](https://github.com/bigsidechannel/mathot/issues/19) | Uyumluluk, ölçümler ve motor sürüm kararı |

### İlk inceleme · 20 Aralık 2026

[Prototipte](https://github.com/bigsidechannel/yorunge-lab/tree/3e6d007)
oyun kuralları SDL'den bağımsızdır. [İlk bağlantı](https://github.com/bigsidechannel/yorunge-lab/commit/b74820c)
uygulama hedefinde genel başlıktan sürüm okur. Mantık hedefi motora bağlanmaz.
Fedora 45 temiz klonda önceki yol 1/1, motorlu yol 2/2 geçti. Her ikisi
offscreen llvmpipe ve X11 RTX 5070 Laptop ile üç kare sundu. Bu aşamada
iki derleme de SDL_Renderer üzerinden Vulkan kullanır. Performans kazanımı
ve Windows oyun uyumluluğu henüz ölçülmedi.

| Alan | Geçişte korunacak davranış ve eksik |
|---|---|
| Girdi | Boşluk ve Enter tek fırlatma üretir. Ok tekrarını ayrıca sına. Motorun pencere katmanı tekrar olaylarını süzer. |
| Zaman | Prototip değişken adımı 50 ms ile sınırlar. Sabit adımda küçültme sonrası zaman birikimini, engel çarpışmasını, yatay hatayı ve son 12 kaydı karşılaştır. |
| Pencere | SDL_Renderer ve motor aynı pencereye birlikte sunum yapmamalı. Tek sahipli yolu seçip boyut, küçültme, geri açma ve kapanışı sına. |
| Çizim | Cairo metin ve eğrileri ARGB8888 üretir. Motor RGBA8 bekler. Geçişte kanal sırası, alfa, Türkçe yazı, 1200 × 760 oran ve panel konumu görüntüyle doğrulanmalı. Dinamik dokunun maliyetini ölç. |
| Ses | Prototip sessizdir. Yeni oyun içeriği seçmeden aygıtsız test sesi, durdurma ve sessiz açılışı doğrula. |
| Ölçüm | Aynı görev, girdi dizisi, çözünürlük, aygıt ve profilde kare sürelerini karşılaştır. Beklemede çizilmeyen kareleri ayrı say. |

### Girdi ve zaman · 20 Aralık 2026

[Oyun bağlantısı](https://github.com/bigsidechannel/yorunge-lab/commit/4ae2463)
v0.5.0 üzerindeki MtInput ile 10 ms adımlar kullanıyor. 4, 17, 33 ve
50 ms kare aralıklarında 20 tur boyunca görev, engel, konum ve son
12 kayıt doğrudan kurallarla eşleşti. Temiz klonda Fedora 45 GCC Debug
ve Release 3/3, yerelde Clang ASan ve UBSan birlikte 3/3 geçti.
Bu aşamada sunum SDL_Renderer üzerinden yapıldı.

### Pencere ve Vulkan sunumu · 20 Aralık 2026

[Oyun değişikliği](https://github.com/bigsidechannel/yorunge-lab/commit/d1c07a2)
ile motorlu hedef pencere ve sunumu v0.5.0'a taşıdı. Ok tekrarlarını
korumak için SDL olaylarını yalnız oyun okuyor. Cairo sahnesi değişince
yeni RGBA8 dokusu yükleniyor. Bu işlemin süresi aşağıdaki hazırlık ölçümüne dahil.

Fedora 45 X11, llvmpipe ve RTX 5070 Laptop ile Debug ve Release 4/4 geçti.
Temiz klonda Release sonucu tekrarlandı. Üç oyun durumunda GPU çıktısı
kanal başına bir birim toleransla Cairo ile eşleşti. İki farklı pencere
oranı, küçültme ve geri dönüş sınandı.

[Windows doğrulaması](https://github.com/bigsidechannel/yorunge-lab/commit/0ae1d39)
Windows 10 x64 10.0.19044.7846 sanal masaüstünde yapıldı. LLVM-MinGW
ile çapraz derlenen Release hedefinde dört kontrol ve üç karelik oyun
testi iki tur geçti. Boyut değişimi, küçültme ve geri dönüş doğrulandı.
Vulkan yükleyicisi llvmpipe (LLVM 23.1.7) seçimini kaydetti. Bu sonuç
fiziksel Windows GPU performansını kapsamaz.
Motor API'si ve sürümü değişmedi.

### Aygıtsız ses · 20 Aralık 2026

[Oyun testi](https://github.com/bigsidechannel/yorunge-lab/commit/17581cf)
v0.5.0 test tonunu 10 ms adımlarla belleğe karıştırır. İlk sessizlik,
iki kanalda 100 ms sinyal, durdurma ve kaynak bırakma doğrulandı.
Fedora 45 GCC Debug ve Release ile ses testi ekransız geçti. X11
llvmpipe ve RTX 5070 Laptop ile iki profilde de 5/5 geçti. Windows ses
testi yapılmadı. Normal oyun ses motorunu başlatmıyor.

### Sunum karşılaştırması · 20 Aralık 2026

[Oyun #8 ölçümü](https://github.com/bigsidechannel/yorunge-lab/blob/56c8007/docs/PERFORMANS.md)
Fedora 45 X11, RTX 5070 Laptop, 1200 × 760 ve Release profiliyle yapıldı.
Her ayarda 708 kare ölçüldü, 492 bekleme adımı ayrı sayıldı.
Çizim ve sunum toplamında p50 ve p95 değerleri SDL varsayılanında
11,889 ve 13,894 ms, SDL VSync 1 ile 11,870 ve 13,346 ms, mathot FIFO
ile 6,953 ve 8,060 ms oldu. Oyun durumu, yatay konum, atış ve çizim
sayıları eşleşti. Doku yükleme dahil mathot hazırlık medyanı 3,039 ms.
Normal döngünün 16 ms beklemesi ölçüm dışında. Sonuçlar tek sahne
ve aygıtla sınırlı. [#19](https://github.com/bigsidechannel/mathot/issues/19)
uyumluluk, eksikler ve sürüm kararını kapsar.

<a id="uyum"></a>
### #19 · Uyumluluk ve sürüm kararı · 20 Aralık 2026

[Oyun #8](https://github.com/bigsidechannel/yorunge-lab/issues/8) kapandı.
[Oyun 56c8007](https://github.com/bigsidechannel/yorunge-lab/tree/56c8007)
içindeki `external/mathot` ve uzak v0.5.0 etiketi aynı commit'i gösteriyor
(`0db8e70822369ec4ce4f0ad6610b79671d06ec6f`). Motor deposunda
`git diff --name-only v0.5.0..41f6ecc` yalnız belgeleri listeliyor.
Genel API, çalışma zamanı ve dağıtım paketi değişmedi. [Sürüm politikasına](SURUMLER.md)
göre **v0.5.0 korunur**. 0.6.0 entegrasyon hedefi için yeni etiket,
paket veya oyun alt modülü güncellemesi gerekmiyor. Sonraki motor
sürümü, teslim edilen işlevlerin etkisine göre seçilecek.

| Alan | Sonuç ve izleme |
|---|---|
| Girdi | Sabit fizik ve eylemler uyumlu. Ok tekrarı için oyun SDL olaylarını doğrudan tüketiyor. #4 ve #5 tek basış davranışını kapsıyor. İsteğe bağlı tekrar iletimi [#25](https://github.com/bigsidechannel/mathot/issues/25) önerisinde. |
| Çizim | Vulkan sunumu doğrulandı. Türkçe metin ve eğrileri hâlâ Cairo çiziyor. Motorun kendi 2D çizimi ve panel denetimleri [#20](https://github.com/bigsidechannel/mathot/issues/20) kapsamında. |
| Doku | #8 ve #10 kaynak ömrünü ve çizim sırasını kapsıyor. Sık değişen RGBA8 verisinin yeniden kullanımı [#26](https://github.com/bigsidechannel/mathot/issues/26) önerisinde. Mevcut ölçüm tek başına aktarım darboğazını kanıtlamıyor. |
| Ses ve platform | Aygıtsız karışım doğrulandı. Oyun sessiz. Windows sanal masaüstü sonucu fiziksel GPU kapsamına girmez. Motorun donanım sonucu [#27](https://github.com/bigsidechannel/mathot/issues/27), RADV X11 tanısı [#23](https://github.com/bigsidechannel/mathot/issues/23) kaydındadır. |

Açık ve kapalı kayıtlarla yorumları taradık. #25 ve #26 bir sürüme
atanmamış önerilerdir. Geçişte yeni bir motor hatası doğrulanmadı.
Kapanışta Fedora 45 üzerinde motor dosya profili 14/14 ve çekirdek
Release 7/7 geçti. Motorlu oyun Release testleri X11 llvmpipe ve
RTX 5070 Laptop üzerinde ayrı ayrı 5/5 geçti. Her iki sürücüde üç
karelik sunum da başarılı oldu.

## Onaylanan sonraki kilometre taşları

| Hedef | Kayıt | Kabul odağı |
|---|---|---|
| [0.7.0](https://github.com/bigsidechannel/mathot/milestone/7) | [#20](https://github.com/bigsidechannel/mathot/issues/20) (tamamlandı) | 2D çizgi/eğri, Türkçe UTF-8 yazı, hizalı panel ve piksel denetimi |
| [0.8.0](https://github.com/bigsidechannel/mathot/milestone/8) | [#21](https://github.com/bigsidechannel/mathot/issues/21) (tamamlandı) | Asenkron yükleme, KTX2, bellek ve süre ölçümleri |
| [0.9.0](https://github.com/bigsidechannel/mathot/milestone/9) | [#22](https://github.com/bigsidechannel/mathot/issues/22), [#23](https://github.com/bigsidechannel/mathot/issues/23) ve [#28](https://github.com/bigsidechannel/mathot/issues/28) (tamamlandı) | Linux GPU matrisi, Windows yazılım sürücüsü, RADV tanısı ve dağıtım regresyonları |
| [1.0.0](https://github.com/bigsidechannel/mathot/milestone/10) | [#24](https://github.com/bigsidechannel/mathot/issues/24) (tamamlandı) | [Genel API kararlılığı](API.md), geçiş ve geriye uyumluluk sözleşmesi |

### Kapsam kararı · 20 Aralık 2026

Kullanıcı, [tuş tekrarı #25](https://github.com/bigsidechannel/mathot/issues/25)
ve [değişen RGBA8 dokuları #26](https://github.com/bigsidechannel/mathot/issues/26)
için mevcut API davranışını koruyan ölçüm ve doğrulamaları onayladı.
Bu iki ölçüm sırasında oyun alt modülü v0.5.0 olarak kaldı.

[#25 denemesinde](../src/platform/README.md) tek olay okuyucusu 18
tekrarı ayırt etti. Varsayılan çağrı 12 basış ve bırakma olayını korudu.
Boşluk ve Enter basılı tutulduğunda ek onay oluşmadı.
[#26 karşılaştırmasında](GRAFIK.md) aynı Vulkan görselini yeniden
kullanmak toplam kare medyanını düşürmedi. Doku API'si korundu.

[Windows fiziksel GPU testi #27](https://github.com/bigsidechannel/mathot/issues/27)
kullanıcı kararıyla #22 içinden ayrıldı. 0.9.0 ve 1.0.0'ın kapanışından
bağımsızdır. 1.0.0 ile [Intel Graphics üzerinde 13/13](GRAFIK.md) geçti.
[Çalıştırma rehberi](WINDOWS_GPU.md) gerekli ortamı ve raporu tanımlar.

ECS, 3D ve görsel editör için sürüm belirlenmedi.

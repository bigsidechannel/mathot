# mathot geliştirme yol haritası

İlk beş sürümün işleri ve önkoşulları aşağıdadır. Kapanışları [GitHub kilometre taşlarından](https://github.com/bigsidechannel/mathot/milestones?state=closed) doğrula. [0.5.0 dağıtım ve geçiş adımları](DAGITIM.md) bağımsız tüketiciyi kapsar. Bir iş kaydı birden fazla küçük adıma bölünebilir. Her adımda ilgili belge ve testi birlikte güncelle.

[Mimari](MIMARI.md) · [Kalite kontrolleri](KALITE.md) · [Sürüm politikası](SURUMLER.md)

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

## Sonraki adaylar

ECS, 3D, görsel editör, KTX2, asenkron yükleme ve özel bellek yöneticileri için sürüm belirlenmedi. 1.0 kararı genel API kararlılığı değerlendirildikten sonra verilecek.

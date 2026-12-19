# mathot tasarımı

## Kararlar

- Motor ve oyun bağımsız Git depolarında tutulacak.
- C23 ve CMake ile önce statik kütüphane üretilecek. Linux için .a,
  Windows için MSVC ile .lib hedefleniyor. Bu karar bütün bağımlılıkların
  statik bağlanmasını gerektirmez.
- SDL3 pencere ve girdiyi yönetir. Çizim [Vulkan 1.3 ve GLSL](GRAFIK.md) kullanır. VMA uygulaması için ayrı bir C++ derleme birimi gerekecek.
- Önce 2D geliştirilecek. Platform ve girdi kodu ilerideki 3D çizimden bağımsız kalmalı.
- Temel sistemleri kendimiz yazacağız. Yardımcı kütüphanelerde lisansı,
  Linux ve Windows desteğini ve derleme maliyetini değerlendireceğiz.
- Görsel editör ileride geliştirilecek. İlk sürümde sahneler kodla tanımlanacak.

## C23 arayüzü ve bellek yönetimi

**Mimari** — İlk sürüm prosedürel C işlevleriyle kullanılacak. Pencere açmak,
girdi okumak ve çizim yapmak için bir varlık-bileşen sistemi (ECS) kurmak
gerekmeyecek. İleride ECS desteği bu temel üzerinde ayrı bir katman olarak
eklenebilecek.

**Bellek** — Dinamik bellek için başlangıçta standart `malloc` ve `free`
kullanılacak. İhtiyaç ortaya çıkarsa birlikte serbest bırakılan geçici
veriler için arena, aynı boyuttaki nesnelerin sık oluşturulup bırakıldığı
durumlar için havuz (pool) değerlendirilecek.

**Adlandırma** — Motorun C arayüzünde aşağıdaki biçimler kullanılacak.
Örnekler adlandırmayı gösterir. İşlev imzaları henüz belirlenmedi.

| Öğe | Biçim | Örnekler |
|---|---|---|
| Türler | `Mt` + PascalCase | `MtWindow`, `MtRenderer`, `MtTexture` |
| İşlevler | `mt_` + snake_case | `mt_window_create`, `mt_renderer_init`, `mt_texture_load` |
| Sabitler | `MT_` + büyük harf ve alt çizgi | `MT_SUCCESS`, `MT_ERROR`, `MT_VERSION_MAJOR` |

## Matematik, hata yönetimi ve kaynaklar

Vektör, matris ve dönüşümleri kendimiz yazacağız. Hata kodları, ayrıntılı
mesajlar ve merkezi günlük birlikte kullanılacak. Doku, model ve ses
kaynaklarına kimliklerle (handle) erişilecek. Projeye özel clang-format
kontrolü otomatik çalışacak. [Uygulama ve belgeleme kuralları](GELISTIRME.md)

## Çalışma zamanı kararları

| Alan | Karar | Uygulamada doğrulanacak davranış |
|---|---|---|
| Girdi | Fiziksel girdileri oyun tarafından adlandırılan eylemlere eşle. | İki farklı tuş aynı eylemi tetikleyebilir. Tek basış, aynı görüntü karesindeki birden fazla fizik adımında yinelenmez. |
| Zaman | Fiziği sabit süreli adımlarla ilerlet. Görüntü üretimini bu sıklıktan bağımsız tut. | Aynı başlangıç ve aynı adımlara uygulanan girdiler, farklı görüntü hızlarında aynı simülasyon sonucunu verir. |
| Sahne | Sahne yöneticisi etkin sahneyi ve geçişleri yönetir. Sahne içeriğini oyun tanımlar. | Geçişten sonra önceki sahneye yanlışlıkla girdi gitmez. |
| Ayarlar | Yapılandırma dosyalarında TOML kullan. | Geçersiz bir ayarda dosya ve ilgili alan anlaşılır bir hatayla bildirilir. |

Örnek olarak bir karede fizik adımı gerçekleşmezse tek basışın bir sonraki
adıma ulaşması gerekir. Tek basış ile basılı tutma ayrımı bu yüzden önemlidir.
Fizik adımının süresi, sahne geçişlerinin ayrıntıları ve TOML ayrıştırıcısı
henüz seçilmedi.

## Önerilen dizinler

| Hedef dizin | İçerik |
|---|---|
| `engine/core/` | Motorun başlatılması, kapatılması ve ortak hata yönetimi |
| `engine/platform/` | SDL3 penceresi ve işletim sistemi olayları |
| `engine/input/` | Aygıt olaylarından üretilen girdi durumu |
| `engine/renderer/` | Vulkan kaynakları ve ilk aşamada 2D çizim |
| `engine/math/` | Oyunlar arasında paylaşılabilen matematik işlemleri |
| `engine/audio/` | Ses oynatma |
| `engine/resources/` | Varlık yükleme ve kaynak ömrü |
| `examples/` | Oyundan bağımsız motor örnekleri |
| `tests/`, `tools/`, `docs/` | Testler, geliştirme araçları ve belgeler |

## Yörünge Lab entegrasyonu

İlk derlenebilir motor sürümünden sonra oyun, Git alt modülüyle test edilmiş
bir motor etiketinin commit kimliğini sabitleyecek. Alt modül referansı oyun
deposuna aittir. Motor bağımsız derlenebilmeli. Tasarım sürümü henüz
statik kütüphane sunmuyor.

## Varlıklar

[Ses ve varlık tasarımı](VARLIKLAR.md) miniaudio, sanal dosya sistemi,
merkezi varlık yönetimi ve dağıtım paketlerini kapsar.

## Kalite ve geliştirme araçları

[Test ve kalite planı](KALITE.md) CTest, hata denetimi, Tracy, geliştirici
konsolu, dört derleme profili ve aşamalı GitHub kontrollerini tanımlar.

## Açık kararlar

Çizim komutlarının sahibi [motordur](GRAFIK.md). Eylem API’sinin biçimi ve .pak dosyalarının iç yapısı henüz belirlenmedi. Motorun bir oyuna özel
atış, görev veya istatistik verilerini bilmemesi hedefleniyor.

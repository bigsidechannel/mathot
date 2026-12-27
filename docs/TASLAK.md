# mathot tasarımı

## Kararlar

- Motor ve oyun bağımsız Git depolarında tutulacak.
- C23 ve CMake ile önce statik kütüphane üretilecek. Linux için .a,
  Windows için MSVC ile .lib hedefleniyor. Bu karar bütün bağımlılıkların
  statik bağlanmasını gerektirmez.
- SDL3 pencere ve girdiyi yönetir. Çizim [Vulkan 1.3 ve GLSL](GRAFIK.md) kullanır. VMA uygulaması için ayrı bir C++ derleme birimi gerekecek.
- Önce 2D geliştirilecek. Platform ve girdi kodu mevcut 3B çizimden bağımsız kalmalı.
- **26 Aralık 2026 [vizyon kararı](VIZYON.md):** Mathot profesyonel,
  hızlı ve eksiksiz bir 2D oyun üretim ortamı olmayı hedefler; temiz
  projeden bağımsız oynanabilir 2D oyuna giden akış önceliklidir.
  3D/Unreal klonu hedefi yoktur. Mevcut 1.x C23 API, 3B modülleri ve
  geçmiş kanıtlar korunur; yeni 3B editör yatırımı güncel yol
  haritasından çıkarıldı.
- **26 Aralık 2026 [2D sprite animasyonu kararı (#145)](EDITOR_PLANI.md):**
  Kullanıcı onayıyla **Seçenek 3** seçildi: nesne kimliğine bağlı ortak
  klip modeli ve tür etiketli kare kaynağı (PNG yolu ve gelecekte
  `mathot-atlas-v1` kararlı kare kimliği). Ayrı sürümlü genişletilebilir
  veri biçimi, eski `mathot-anim-v1` okuma, geri dönüş yolu, 1.x C23
  kaynak uyumluluğu, İngilizce API ve Türkçe Doxygen korunur. Faz 1
  (`#146`) ve Faz 2 (`#147`, `81d5e08`, CI `52016720604` `8/8`) kapatıldı.
  `#145` kapalı; `#154` (`ccaff60`, CI `52087807994` `8/8`) ve `#156`
  (`097fc4b`, CI `52085492457` `8/8`) kapatılarak onaylı `v1.43.0` sürüm
  kayıtlarına alındı.
- **27 Aralık 2026 [Obsidian Dark tasarım sistemi (#148), kabuk/panel yapısı (#149) ve Content Drawer/Console/cila (#150)](UI_TASARIM_SISTEMI.md):**
  Kullanıcı onayıyla `#148` Adım 1 (`a1cf303`, CI `52020243940` `8/8`
  kapalı) kapsamında merkezi tek C23 `StudioTheme` token yapısı
  ([theme.h](../examples/studio/theme.h),
  [theme.c](../examples/studio/theme.c)), `4/8/12 px` boşluk, `4/6 px` köşe
  yarıçapları, `16/14 px` tutarlı çizgi ikonları, sayısal hizalama ve
  İngilizce editör UI sözlüğü uygulandı. `#149` Adım 2 (`33c1e70`, CI
  `52023362263` `8/8` kapalı) kapsamında çift üst şerit kaldırılarak ince
  `Menu Bar` + tek `Toolbar`, viewport üstünde tek satır yarı saydam yüzer
  kapsül (`Speed`/`Zoom`/`Gizmo`/`Grid`), gerçek ağaç açma/kapamalı
  `Outliner`, 4 açılır kapanır kaydırılabilir kartlı `Inspector`
  (`Transform`/`Sprite`/`Animation`/`Rules`) ve `File`/`Tools` menülerine
  taşınan `Export Manifest`/`Package Game` akışı uygulandı. `#150` Adım 3
  kapsamında alt panel gerçek iki sekmeye (`Content Drawer` | `Console`)
  dönüştürüldü; 2 sütunlu `Content Drawer` (solda 6 kategori ve gerçek
  klasör ağacı, sağda arama kutusu ve düzenli çok satırlı kart ızgarası,
  duyarlı `Animations`/`Effects`/`Rules`), `Console` (`Output` +
  `Diagnostics`), sade `Status Bar` (bağlamsal ipucu/seçim ve kamera/fare
  koordinat özeti) ve `-Wformat=2` denetimi tamamlandı. Oyun sahnesi
  renkleri, kullanıcı verileri, 1.x C23 API ve test kimlikleri korunur.
- Temel sistemleri kendimiz yazacağız. Yardımcı kütüphanelerde lisansı,
  Linux ve Windows desteğini ve derleme maliyetini değerlendireceğiz.
- Kodla sahne oluşturma korunur. [Görsel editör](EDITOR_PLANI.md)
  mevcut C23 ve Vulkan altyapısını kullanır. Masaüstü prototipi ile
  tamamlanması beklenen iş akışlarını ayrı değerlendir.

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
Örnekler adlandırmayı gösterir. Uygulanan imzalar genel başlıklardadır.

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
[Fizik adımının süresini](../src/input/README.md) çağıran seçer.
[Pencere kuyruğu](../src/platform/README.md) otomatik tekrarı varsayılan
olarak eler. Ayrı çağrıyla istenen tekrar bilgisini uygulama değerlendirir.
[Sahne yöneticisi](../src/scene/README.md) geçişi adımlar arasında
yapar. Yeni sahne hazır olunca eskisini bırakır. [Oyun arayüzü](../src/ui/README.md)
seçimi fizik adımında günceller ve panelleri ekran pikseliyle çizer. Ayarlarda [tomlc17](../src/filesystem/README.md) kullanılır.

## Dizinler ve bağımlılıklar

[Modül mimarisi](MIMARI.md) genel ve özel API ayrımını, CMake hedeflerini
ve bağımlılık kurallarını açıklar. [Yol haritası](YOL_HARITASI.md)
her kilometre taşını GitHub kayıtlarına bağlar.

## Yörünge Lab entegrasyonu

[Yörünge Lab 1.2.0](https://github.com/bigsidechannel/yorunge-lab/commit/f7d9744)
motorun v1.31.0 etiketini (`4eb71b6`) sabitler. Alt modül referansı oyun
deposuna aittir. Motor bağımsız bir statik kütüphane sunuyor.
Sürüm sabitlemesi [ayrı C23 tüketicisinde](DAGITIM.md) doğrulanır. İlk bağlantı [oyun deposunda](https://github.com/bigsidechannel/yorunge-lab/commit/b74820c) v0.5.0 ile kuruldu. [İlk uyumluluk değerlendirmesinden](YOL_HARITASI.md#uyum) sonra
[oyun #9](https://github.com/bigsidechannel/yorunge-lab/issues/9) ile v1.0.0'a geçildi.

## Varlıklar

[Ses ve varlık tasarımı](VARLIKLAR.md) miniaudio, sanal dosya sistemi,
merkezi varlık yönetimi ve [sıkıştırmasız .pak v1](PAK.md) dağıtımını kapsar.

## Kalite ve geliştirme araçları

[Test ve kalite planı](KALITE.md) CTest, hata denetimi, geliştirici
[konsolu ve Tracy ölçümlerini](../src/debug/README.md), dört derleme profili ve aşamalı GitHub kontrollerini tanımlar.

## Oyun ve motor sınırı

Çizim komutlarının sahibi [motordur](GRAFIK.md). Eylem numaralarını oyun seçer.
Oyuna özgü atış, görev ve istatistik verileri motorun dışında kalır.

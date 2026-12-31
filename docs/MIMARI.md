# mathot modül mimarisi

## 27 Aralık 2026 · Editör sınırları

[CMake](../CMakeLists.txt) ortak oynatma kaynaklarını
`mathot_studio_runtime` nesne kütüphanesinde tek kez derler. Editör ve
player bu kodu bağlar. Panel çizimi, gizmo, giriş yönlendirme, sahne
düzenleme komutları, proje yazımı ve paketleme editör hedefinde kalır.
[Modül haritası](../apps/studio/README.md) uygulama ayrımını,
[çekirdek](../src/editor/README.md) veri sahipliğini açıklar.

[Harita sahipliği ve canlı aktarım](kararlar/005-harita-aktarimi.md)
kararı, harici haritayı boyanmış karolardan ayrı tutar. İçe aktarımı
`mathot_editor_core` doğrular. Bağlantı ve izleme Studio'ya aittir.
Ortak çalışma zamanı aynı harita görünümünü çizer ve çarpışmaları sorgular.

[Editör seçimi](kararlar/002-secim.md) sahneye göre saklanır. Birincil
nesne ile çoklu seçim sırası kalıcı kimliklere bağlıdır. Oyuncu bu
bilgiyi yüklemez ve oyun paketleri seçim dosyasını içermez.

**Veri kararı.** 1.x boyunca sahne kimliği kalıcıdır. Dizi konumu yalnız
geçici erişim ve çizim sırası için kullanılır. Yeni nesne özelliklerini
kimlikle ilişkilendir. Her özellik için kopyalama, silme, geri alma,
yeniden açma ve oyuncu aktarımı sınanmalıdır. Tüm projeyi yeni bir
bileşen biçimine taşımak kayıt ve C23 uyumluluğunu riske atacağından
mevcut biçim korundu. Genel bileşen deposu henüz yok.

**Sınır ve geri dönüş.** İki uygulama hâlâ Studio ve MtEditorApp veri
yapılarını paylaşır. Tam bellek ayrımı sağlanmadı. [Düzenleme belleği](../apps/studio/edit_storage.c) artık yalnız editörde
ayrılır. StudioEditData tanımı yalnız editör hedefinde görünür. Tıklama bölgeleri,
tanılar, sahne listesi, kural ve döşeme geçmişi ile sahne geçiş yedekleri
bu depodadır. Simülasyon ilk geçişten önce editörün yedekleme işlevini
çağırır. Oyuncuda bu işlev boş kalır. Ortak yapı düzeni iki hedefte aynıdır.
Katmanlar, düğüm etiketleri, sahne listesi ve prefab bağlantıları büyüyebilir.
Sahne v1 kaydında sürüm 0 eski başlatıcılarla uyumludur. Daha yeni sürümü
kaydetme girişimi hedef dosyayı açmadan MT_ERROR_UNSUPPORTED döndürür.
Animasyonun klip ve kare sınırları [teknik borç](TEKNIK_BORCLAR.md) olarak izlenir. [Kabul deneyleri](KABUL_KRITERLERI.md)
kayıt kaybı, farklı oyuncu çıktısı veya kapasite aşımı gösterirse ilgili
değişikliği ayır, önceki davranışla karşılaştır ve yayını durdur.
Değişiklik 1.44.0 adayında birikir. Genel yapı düzeni ve dosya biçimi aynı.

[Ürün vizyonu](ROADMAP.md) öncelik ve karar sınırlarını açıklar.
26 Aralık 2026 kararıyla mathot, temiz projeden bağımsız oynanabilir
2D oyuna giden akışı önceliklendiren profesyonel bir 2D oyun üretim
ortamıdır; yeni 3B editör yatırımı güncel ürün yol haritasından
çıkarılmıştır, mevcut 1.x C23 API ve mevcut 3B modülleri korunur.
[#38](https://github.com/melihbaha/mathot/issues/38) kapsamında
[editör çekirdeği](../src/editor/README.md) grafik kapalıyken çalışır.
[Masaüstü uygulaması](../apps/studio/README.md) SDL3 olaylarını alır
ve Vulkan ile çizer. Düzenlenen veriyi oynatma kopyasından ayırır.
[Sahne biçimi ve kararlar](ROADMAP.md) bu sınırların parçasıdır.
[#51](https://github.com/melihbaha/mathot/issues/51) kapsamında
20 Aralık 2026 tarihinde kullanıcı onayıyla kodsuz etkileşimler için
**Olay ve Eylem Listesi (`mathot-rules-v1`)** seçildi; düğüm grafiği
yüksek arayüz/hata ayıklama maliyeti nedeniyle ertelendi. Mevcut 1.x C23
tüketicileri etkilenmez; geri dönüş ölçütü karmaşık çoklu dallanmada
doğrusal listenin yetersiz kaldığının gerçek örneklerle kanıtlanmasıdır.

İlk hedef yapının özeti aşağıdadır. Şu anda core modülünde sürüm, hata kodları ve günlükleme uygulanmıştır.
[Girdi ve sabit adım](../src/input/README.md), [2D matematik](../src/math/README.md) ve [sprite animasyonu](../src/animation/README.md) statik kütüphaneye dahildir.
[Sahne yöneticisi](../src/scene/README.md) varlık deposuyla derlenir.
[Menü](../src/ui/README.md) grafik gerektirmez. Paneller grafik seçeneğiyle açılır.
[platform örnekleri](../src/platform/README.md) ayrı hedeflerdir. Dizinler,
ilgili modülün ilk uygulama adımında kendi README.md dosyasıyla açılır.
Mevcut yönetim ve sürüm dosyaları korunur.

```text
mathot/
├── .github/
├── assets/
├── cmake/
├── docs/
├── examples/
├── include/mathot/
│   └── mathot.h
├── src/
│   ├── core/
│   ├── animation/
│   ├── platform/
│   ├── memory/
│   ├── math/
│   ├── physics/
│   ├── particles/
│   ├── tilemap/
│   ├── renderer/
│   │   └── vulkan/
│   ├── input/
│   ├── save/
│   ├── editor/
│   ├── audio/
│   ├── filesystem/
│   ├── resources/
│   ├── scene/
│   ├── ui/
│   └── debug/
├── shaders/
├── tests/
├── third_party/
├── tools/
├── AGENTS.md
├── CHANGELOG.md
├── CMakeLists.txt
├── README.md
└── VERSION
```

## Genel arayüz ve derleme

Tüketici C23 kodu `#include <mathot/mathot.h>` ile başlar. Genel başlıklar
`include/mathot/` içinde bulunur. İç başlıklar ve uygulama ayrıntıları
`src/` altında kalır. Motor bağımsız bir statik kütüphane olarak sunulur.
[Bağımsız tüketici](../examples/consumer/README.md) kurulu mathot::mathot hedefine bağlanır. [Dağıtım](DAGITIM.md) iç başlıkları içermez.

Her modül ayrı bir CMake hedefi ve bağımsız testlerle yönetilir. Hedefin
kendi derleme ayarlarını ve uygulama bağımlılıklarını PRIVATE tut.
Tüketiciye gereken kullanım koşullarını PUBLIC veya INTERFACE ile tanımla.
Statik kütüphane kullanan son programın bağlantı gereksinimlerini temiz
bir tüketici projesiyle sına. Vulkan ve VMA türlerini genel API'ye çıkarma.

## İlk bağımlılık planı

Tablo ilk uygulama için önerilen doğrudan motor bağımlılıklarını gösterir.
Her satır sağdaki modülleri kullanır. Ters yönde bağımlılık kurulmaz.
Bu sınırlar ilk CMake hedefleri oluşturulduğunda testlerle doğrulanacak.

| Modül | Kullandığı modüller | Sorumluluk |
|---|---|---|
| core | Yok | Sürüm, hata kodları ve günlük altyapısı |
| [jobs](kararlar/004-is-kuyrugu.md) | core | Sınırlı iş kuyruğu ve kayıpsız kapanış |
| math | Yok | Vektörler ve dönüşümler |
| animation | core | Sprite animasyon zamanlaması ve durum geçişleri |
| physics | core, math | Temel 2D çarpışma sorguları ve sabit adımlı hareket |
| tilemap | core, math, physics, rng | Dünya koordinatlı 2D karo haritası, görünürlük kırpması ve deterministik üretim |
| particles | core, math | Sabit kapasiteli deterministik 2D parçacık yaşam döngüsü |
| memory | core | Standart bellek işlemleri ve sahiplik |
| platform | core | SDL3 penceresi, zaman ve olaylar |
| filesystem | core, memory | Mantıksal yollar ve veri okuma |
| input | core, platform | Girdileri eylemlere eşleme |
| save | core | Sürümlü ve bütünlük doğrulamalı kayıt/ayar deposu |
| editor | core | Sürümlü proje ve sahne yönetimi (editör çekirdeği) |
| renderer | core, math, memory, platform | Çizim kuyruğu, kamera ve özel Vulkan uygulaması |
| audio | core, resources | Ses oynatma ve miniaudio arayüzü |
| resources | filesystem | Yükleme, paylaşım ve kaynak ömrü |
| scene | core, input, resources | Etkin sahne ve geçişler |
| ui | renderer, input, resources | Arayüz çizimi ve kullanıcı etkileşimi |
| debug | core | Sayaçlar, ölçüm ve geliştirici komutları |

Uygulamada resources dosyayı filesystem üzerinden okur. Tüketici görseli
renderer ile GPU’ya kopyalar. Ses katmanı ikili varlığın sahibini tutar. Renderer çizim sırasında kendi kaynak kimliğini
kullanır. Böylece resources modülüne geri bağımlılık oluşmaz. Benzer şekilde
debug komutlarını uygulama kaydedebilir. Core kendi günlüğünü yazmak için
debug modülünü başlatmak zorunda kalmaz.

## Dış bağımlılıklar

Üçüncü taraf içerik eklendiğinde third_party/README.md içinde her bileşen
için kaynak bağlantısı, sabit sürüm veya commit, lisans ve atıf koşulları,
kullanım gerekçesi, derleme kapsamı ve doğrulanan platformları kaydet.
Güncellemede eski ve yeni sürümü karşılaştır, ilgili testleri çalıştır.
[SDL3 kaynak sürümü](../third_party/README.md) sabitlendi. Platform örnekleri ve isteğe bağlı grafik modülünde kullanılıyor.

## Paylaşılan nesne grupları (Prefab) veri modeli · #71

1.x C23 uyumluluğunu ve `mathot-scene-v1` biçimini korumak için paylaşılan
nesne grupları proje altında `prefabs/<ad>.mtprefab` (`mathot-prefab-v1`)
dosyalarında, sahne örnekleri ve yerel farklılık bit maskeleri ise
`<sahne>.prefabs` (`mathot-prefab-refs-v1`) yan dosyasında saklanır.
Kaynak prefab güncellendiğinde yalnızca yerel geçersiz kılma (`override_mask`)
işaretli olmayan alanlar sahneye yansıtılır; eksik dosya ve prefab
döngüleri (`A -> B -> A`) `Tanı` sekmesinde kaynak kimliğiyle bildirilir.

## 2D sprite animasyon nesne ve kare kaynağı modeli · #145

26 Aralık 2026 tarihinde kullanıcı onayıyla
[#145](https://github.com/melihbaha/mathot/issues/145) için
**Seçenek 3** (iki kare kaynağı türünü tanımlayan ortak nesne/klip modeli
ve aşamalı uygulama) seçildi:

- **Ortak nesne/klip modeli:** Animasyon klibi doğrudan sahnedeki nesne
  kimliğine bağlanır. Kare kaynağı **tür etiketlidir** (tagged union / tür
  kimlikli kayıt): proje içi PNG dosya yolu ve gelecekte
  `mathot-atlas-v1` atlas dosyası ile kararlı kare kimliği.
- **Veri biçimi ve geriye uyumluluk:** Yeni model ayrı sürümlü ve
  genişletilebilir bir veri biçimiyle saklanır; mevcut `mathot-anim-v1`
  okuması ve eski projeler korunur. Eksik kare kaynağı, boş çizelge ve
  bilinmeyen sürüm durumları güvenle raporlanır.
- **1.x C23 ve API sözleşmesi:** 1.x C23 kaynak uyumluluğu korunur;
  yeni genel API adları İngilizce, Doxygen açıklamaları Türkçe yazılır.
- **Geri dönüş yolu:** Uygulama adımları eski `mathot-anim-v1`
  davranışını ve verisini korur; yeni biçim veya çalışma zamanı
  beklenen eşliği sağlayamazsa proje ve okuyucu mevcut v1 akışına geri
  dönebilir.
- **Faz ayrımı:** Faz 1 ([#146](https://github.com/melihbaha/mathot/issues/146))
  ortak model ve PNG kare kaynaklarıyla nesneye bağlı animasyonu
  uyguladı: `STUDIO_ANIM_CLIPS_MAX=16` klip ×
  `STUDIO_ANIM_CLIP_MAX_FRAMES=16` kare, tür etiketli
  `StudioAnimSourceKind` (`STUDIO_ANIM_SRC_NONE`,
  `STUDIO_ANIM_SRC_PNG_PATH`, Faz 2 için ayrılmış
  `STUDIO_ANIM_SRC_ATLAS_ID`). `mathot-anim-v2` başlığını kullanıp
  mevcut v1 `mode`/`count`/`frame` gövdesini korur ve `clips=<n>`,
  `clip|<node_id>|<mode>|<count>` ile
  `cframe|<idx>|<duration_ns>|png|<rel_path>` satırlarını ekler;
  sahnede klip yokken `mathot-anim-v1` yazılır ve v1 okuma/geri dönüş
  yolu korunur ([sim.c](../src/game_runtime/sim.c)). Yalnız göreli PNG
  yolları kabul edilir; bozuk v2 dosyaları hedef yapıyı değiştirmeden
  reddedilir ve kayıt `studio_save_bundle` ile atomiktir.
  Faz 2 ([#147](https://github.com/melihbaha/mathot/issues/147))
  [atlas.c](../src/game_runtime/atlas.c) ile `mathot-atlas-v1` JSON
  doğrulamasını (`STUDIO_ATLAS_MAX=16`, `STUDIO_ATLAS_MAX_FRAMES=256`,
  ızgara üst verisi `cell_w`/`cell_h`/`margin`/`spacing` ve kararlı
  kimlikli açık `{id, x, y, w, h, pivot}` kare kayıtları), atomik
  atlas+PNG içe/yeniden içe aktarımını, `mathot-anim-v2`
  `cframe|<idx>|<ns>|atlas|<atlas_path>|<frame_id>` satırlarını ve
  editör/bağımsız oynatıcı ortak kare çözümlemesini
  (`studio_anim_resolve_node`, `studio_anim_format_trace_line`) uygular;
  `81d5e08` ve CI `52016720604` (`8/8`) ile kapatıldı.

## 2D editör merkezi tasarım sistemi ve kabuk yapısı · #148 / #149 / #150

27 Aralık 2026 kullanıcı onayıyla
[#148](https://github.com/melihbaha/mathot/issues/148) Adım 1
(`a1cf303`, CI `52020243940` `8/8`) kapsamında 2D editörün tüm arayüz
renk, boşluk, köşe yarıçapı, ikon ve durum tokenları
[theme.h](../apps/studio/theme.h) ve
[theme.c](../src/game_runtime/theme.c) içinde tek bir merkezi `StudioTheme`
C23 yapısında toplandı; kurallar ve terim sözlüğü
[UI_TASARIM_SISTEMI.md](UI_TASARIM_SISTEMI.md) dosyasında belgelendi.
[#149](https://github.com/melihbaha/mathot/issues/149) Adım 2
(`33c1e70`, CI `52023362263` `8/8`) kapsamında `studio_apply_layout`
([sim.c](../src/game_runtime/sim.c)) ikinci `40 px` viewport üst şeridini
kaldırarak viewport'u doğrudan tek `Toolbar` altından başlatır;
`viewport_pick` ([editor.c](../apps/studio/editor.c)) tuval seçimini etkin
`s->layout.viewport` üzerinden `mt_editor_scene_pick` ile yapar.
[#150](https://github.com/melihbaha/mathot/issues/150) Adım 3
kapsamında alt panel gerçek iki sekmeye (`Content Drawer` | `Console`)
ayrıldı; [library.c](../src/game_runtime/library.c) içindeki
`studio_refresh_folders` / `studio_asset_in_folder` ile gerçek proje ve
yerleşik klasör ağacı (`StudioFolder`) oluşturuldu.
[view.c](../apps/studio/view.c) ince `Menu Bar`, tek `Toolbar`,
viewport üstünde tek satır yarı saydam yüzer kapsül
(`Speed`/`Zoom`/`Gizmo`/`Grid`), gerçek ağaçlı `Outliner` (`TREE_TOGGLE`,
arama, kilit/görünürlük), 4 açılır kapanır kaydırılabilir kartlı
`Inspector` (`Transform`, `Sprite`, `Animation`, `Rules`), 2 sütunlu
`Content Drawer` (sol 6 kategori + gerçek klasör ağacı, sağ arama ve
düzenli çok satırlı kart ızgarası, duyarlı `Animations`/`Effects`/`Rules`),
`Console` (`Output` + `Diagnostics`) ve sade `Status Bar` (bağlamsal
ipucu/seçim ve kamera/fare koordinat özeti) çizer. `Export Manifest` ve
`Package Game` `File`/`Tools` menülerindedir; `mathot-editor` ve
`mathot-player` `-Wformat=2` ile derlenir. Oyun sahnesi çizimi,
[mathot-player](../apps/player/player.c) piksel eşliği ve 1.x C23 genel API
sözleşmesi etkilenmez.

[Uygulama sırası](ROADMAP.md) · [Geliştirme kuralları](GELISTIRME.md)

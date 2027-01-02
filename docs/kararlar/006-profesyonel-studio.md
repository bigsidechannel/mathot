# 006 · Mathot 2.1 Studio & Engine Professionalization

1 Ocak 2027 · İncelenen taban `cbf311c` · Uygulama hedefleri

[Dalga kuyruğu](../DALGA_KUYRUGU.md) her paketin durumunu ve kanıtını tutar.
[Faz çubukları](../atlas/studio.svg) bu kayıtlardan üretilir. İlk iş D15.1'dir.
D15 çalışma zamanı ve HUD mantığının, D16 doku ve kamera yolunun sahibidir.
İkisi bağımsız ilerleyebilir. Ortak `world.c` içinde HUD önce ayrılır, örnekleme
kararı ayrı değişiklikte yapılır. D17 iki arabirimi Studio'ya bağlar. D18 son
ürünü dağıtıma hazırlar. Açık dünya ve ileri efektler katalogda kalır.

## 1 · Bağımsız Project Hub ve şablonlar · GH-07.10

**Mevcut durum.** `apps/studio/editor.c` argümansız açılışta Hub'ı gösterir.
Ancak `src/editor/app.c` önce örnek düğümleri kurar. `src/game_runtime/library_assets.c`
vadiyi ve hazır görselleri yükler. `apps/studio/workspace.c` yedi nesneli
sahneyi hazırlar. `hub_ui.c` içindeki Esc veya Sample Scene düğmesi bu sahneyi
açar. `tools/starters/catalog.json` içindeki blank hareketli oyuncu içerir.
Şablon sayısı etikette 15, `MT_HUB_TEMPLATE_MAX` sınırı 16'dır.

**Karar.** Başlangıç → Hub → proje seçimi veya oluşturma → çalışma alanı.
Proje açılıncaya kadar yalnız Hub arayüzü ve son proje bilgileri yüklenir.
Başarısız açılış ve iptal Hub'a döner. Proje kapatırken kaydetme koruması çalışır.
`--project`, `.mtproj`, `--new-project` ve test girişleri doğrudan çalışır.
Empty 2D için `cmake/Starters.cmake` sıfır düğümü destekler, `src/editor/hub.c`
SDK ve modülü yalnız isteyen şablona kopyalar. Minimal Technical Showcase
isteğe bağlı teknik örnektir. Tür şablonları ve eski kimlikler korunur.

**Kabul.** Hub'da Esc gizli bir dünya açmaz. Boş sahnede nesne, puan, HUD,
oyun betiği veya demo dokusu yoktur. CLI ve Hub aynı katalogdan aynı projeyi
üretir. Boş, 15 ve 16'dan büyük kataloglar kesilmeden veya açık tanıyla işlenir.
Kayıp proje yolu ve eksik SDK kullanıcı verisine dokunmaz.

## 2 · Studio arayüzü · GH-07.11

**Mevcut durum.** `apps/studio/layout.c` Drawer sol alanını 176/196 px'e ayırır.
`drawer.c` 18 px yüksekliğinde altı filtreyi iki sütuna, kural eylemlerini
22 px'lik şeride sıkıştırır. `inspector_panel.c` 56/62 px etiket sütunları
ve seçili nesneden bağımsız kural toplamı gösterir.

**Karar.** `apps/studio/theme.h`, `widgets.c`, `layout.c` ve
`src/game_runtime/theme.c` ortak ölçü ve renk tanımlarını kullanır.
%100 ölçekte 4/8/12/16 px aralık, 28 px kontrol (dar kipte 24), 32 px bölüm
başlığı, 44 px araç çubuğu ve 24 px durum satırı hedeflenir. Başlangıçta
Outliner 240 px, Inspector 320 px genişlikte, alt panel 240 px yüksekliktedir.
Dar ekranda paneller daralır, katlanır veya kayar. Etiketler ölçülür.
Inspector seçime göre bileşen gösterir. Assets içinde klasör ağacı ayrı,
arama ve tür filtresi üsttedir. Rules, Animation, Systems ve Console bağımsız
sekmelerdir. Tek Add Rule işlemi olay, koşul ve eylem formu açar.

**Kabul.** 960×660, 1360×824, 1920×1080 ve 2560×1440 boyutlarında
%100/125/150/200 ölçeklerde kırpılma, örtüşme ve yanlış tıklama yoktur.
Inspector'da `Prefab`, `+ Prefab` ve `Sync` ayrı işlev adı ve ipucu taşır. `Z 1/1`
ne sayıldığını söyler. Araç çubuğunda tek yakınlaştırma göstergesi bulunur, `1x` ile
`100%` birlikte görünmez (D17.11).
Klavye odağı görünür. Boş proje → varlık → kural → HUD → Play → yeniden açma
akışı fare ve klavyeyle sınanır. Gerçek ekran görüntüleri kaydedilir.

## 3 · Değişken, olay ve HUD bağlama · GH-06.10

**Mevcut durum.** `src/editor/app.c` içinde Inspector'ın `MT_ECMD_ADD_RULE`
komutu 250 ms'de +10 veren bir zamanlayıcı ekler. Drawer'ın `+ Score`
eylemi `apps/studio/input_activate_systems.c` yoluyla temas kuralı oluşturur.
`src/game_runtime/sim.c` puana 10 ekler ve bazı davranışları
`sprites/player.png` ve `sprites/goal.png` adlarından çıkarır. `world.c`
Score metnini doğrudan çizer. `sim_physics.c` yalnız `bind:score` tanır.
`sim_runtime.c` puanı özel alanda, 16 değişkenden ilk sekizini `rv_` ile kaydeder.

**Karar.** Değişken kimliği addan bağımsızdır. Tür, proje/sahne/nesne kapsamı,
ilk değer, kalıcılık ve değişiklik sayacı açıkça kaydedilir. Girdi, temas,
zamanlayıcı, Script ve C23 olayları sabit adımda sıralanır. Mevcut olay kuyruğu
kotalı işlenir. Tek kural modeli koşulu değerlendirir ve eylemi uygular.
Değişen değerler olay üretir. Tüm yazımlardan sonra metin, görünürlük ve
çubuk güncellenir. Puan isteyen oyun bunu normal bir değişkenle tanımlar.

**Kabul.** Yeni Rules v3 ve UI v2 biçimleri eski Rules v1/v2 ile UI v1
verilerini bellekte dönüştürür. Kullanıcı kaydetmeden dosya yazılmaz.
SDK ABI v1/v2, `src/editor/rules_bridge.c`, `tools/rules_bridge.py`, LSP,
paketleyici ve denetleyici aynı modeli görür. 16 kalıcı değer, eksik kimlik,
tür uyuşmazlığı, kota aşımı ve geri alma sınanır. `live_debug.c` tekrar özeti,
Studio ve paketli Player aynı girdide eşleşir.

## 4 · Varlık bazlı görüntüleme · GH-01.10

**Mevcut durum.** `world.c` normal sprite çiziminde lineer, piksel hizalı
oynatmada en yakın örneklemeyi seçer. `map_runtime.c` en yakın örneği sabitler.
`src/renderer/vulkan/texture.c` tek seviye oluşturur. `sprites.c` iki
örnekleyiciye sahip olsa da küçük ölçekler için mip zinciri yoktur.
`apps/studio/view.c` yakınlaştırmayı başlangıç kamerasına göre verir.
%58 bir doku oranı değildir. Kaynak görselin çizilmiş kenarları ve
küçültme sırasında oluşan titreşim ayrı ölçülmelidir.

**Karar.** Smooth 2D için renk uzayına ve alfaya duyarlı tam mip zinciri,
doğru görüntü geçişleri, trilinear filtre ve son geçerli seviyeye kadar LOD.
Atlas kenarlarını komşu renk almayacak şekilde genişlet. Pixel Art için en
yakın örnekleme ve istenirse tam sayı hizalama kullan. Karolar da profil
seçer. MSAA geometri kenarlarını etkiler, sprite içi doku küçültmesini çözmez.

**Kabul.** Aynı sahnede iki profili %25/50/58/75/100/150/200 yakınlaştırmada
ve hareketli kamerada karşılaştır. Saydam kenar, atlas sızıntısı, tek piksellik
boyut ve desteklenmeyen biçimi sınayıp performans ve bellek farkını kaydet.
Yazılım çizicisi, Vulkan yazılım aygıtı ve fiziksel GPU kanıtlarını ayır.

## 5 · Platform başına tek motor paketi · GH-13.10

**Mevcut durum.** v2.0.0'da dört Windows arşivi, API ZIP ve bir örnek oyun
bulunur. `.github/workflows/check.yml` SDK ve API çıktıları üretir.
`windows-gpu.yml` uygulama ve test paketleri, `macos.yml` grafiksiz SDK,
`wasm.yml` Star Courier üretir. Merkezi sürüm listesi yoktur.

**Karar.** Önce [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab)
bağımlılığını 2.x ile doğrula. Star Courier, Sky Jumper ve Nova Swarm
kaynaklarını, lisanslarını, oyun testlerini ve Itch.io akışını oraya taşı.
Motorun WASM derleme kontrolünü koru. Hub ve README örneklere bağlantı verir.
`scripts/paketle-uygulamalar.sh` ve `scripts/paketle-windows-editor.py`
çıktılarını ortak dosya listesine bağla. SDK, Studio, Player, veri, bildirim
ve gerekli çalışma zamanı bağımlılıklarını birlikte hazırla. Test kitleri
yalnız CI'da kalır. Doxygen HTML, Pages'e gider.

**Kabul.** Windows x64 ZIP, Linux x64 tar.gz ve macOS arm64 DMG ile
`SHA256SUMS` tek izin listesidir. GitHub'ın otomatik kaynak arşivleri ayrı
sayılır. Her pakette temiz sistemde yeni proje, SDK tüketimi, kayıt ve oyun
dışa aktarma çalışır. Eski sürüme dokunulmaz. Yayın için ayrıca onay alınır.

## 6 · Ürün dili, README ve belgeler · GH-19.08

**Mevcut durum.** README karışık dillidir. Doxygen ve sürüm geçmişinde Türkçe
metin, Pages ve rehber testlerinde iki dilli yapıya bağımlılık bulunur.

**Karar.** UI, CLI, SDK açıklamaları, ana rehberler, katkı belgeleri, issue
şablonları, değişiklik günlüğü ve sürüm notları İngilizce olur. Türkçe yalnız
iç mühendislik, yapay zekâ ve devir kayıtlarında kullanılır. Oyunların
yerelleştirme desteği korunur. `Doxyfile`, `tools/docs_catalog.py`,
`tools/build_docs_site.py` ve `.github/workflows/docs-pages.yml` tek Pages
sitesinde rehberleri, Playground'u ve API'yi birleştirir.

**README sırası.** Ürün tanımı ve indirme → güncel Studio ekranı → belgeler
ve ilk oyun → yetenekler → Yörünge Lab örnekleri → platformlar ve derleme →
SDK/API → İngilizce yol haritası ve otomatik göstergeler → katkı ve lisans.
Lisans MIT'tir ve kökteki `LICENSE` dosyasındadır. README lisans bölümü bunu, `third_party/README.md` yalnız üçüncü taraf bildirimlerini gösterir.

**Kabul.** İlk ekrandan indirme ve rehber erişilebilir. Dahili takip
kullanıcı navigasyonuna karışmaz. Eski bağlantılar yönlendirilir.
Public README iç ilerleme çubuklarını içermez, bunlar `docs/` altındadır. İlk
ekran gerçek Studio ve sahne görüntüleriyle açılır. Test fikstürü görselleri
yoktur. README Quick Start tek komutla Studio'yu açan `studio` ön ayarını
gösterir. Örnek listesi `examples/` ile eşleşir ve `world2d`/`runtime2d` akışını
gösteren bir örnek içerir. `apps/studio/README.md` kişisel derleme yolu ve iç
`.c` envanteri taşımaz. `include/mathot/*.h` yorumları tümüyle İngilizcedir.
C23 SDK ana betik yoludur. `script_vm.h` bayt kodu VM'in kapsamı ve sınırları
yazılıdır (D18.11–D18.16).
`tests/test_docs_site.py`, `tests/test_docs_examples.py` ve atlas denetimleri
dil, bağlantı, kod örneği ve ilerleme tutarlılığını doğrular.

## 7 · Faz 2.5 · Public C23 SDK ergonomisi ve font desteği · GH-06.11, GH-11.10

**Kaynak.** Dış kullanıcı denetimi (1 Ocak 2027). Paketler D19.1–D19.7'dir.

**Mevcut durum.** `include/mathot/window.h` yalnız kapatma, yeniden boyutlandırma,
küçültme, geri yükleme ve tuş basma/bırakma olaylarını `MtEvent` içinde verir.
Fare, metin girişi ve gamepad olayları pencere katmanından geçmez. `MtWindowConfig`
tam ekran, dikey eşzamanlama, HiDPI, en küçük boyut ve simge seçeneği içermez.
`include/mathot/input.h` tuşları ham `uint32_t` tarama kodlarıyla bağlar.
Gamepad bağlama işlevleri var, ancak pencere olaylarından beslenmez. `ui.h` ve
`renderer.h` içinde özel font yükleme veya çizme API'si yoktur. Yazı sabit gömülü
fonta bağlıdır.

**Karar.**

- `MtEvent` fare hareketi, düğme, tekerlek, metin girişi ve gamepad olaylarını
  taşır. Var olan olay türlerinin sayısal değerleri ve sırası değişmez. Yeni türler
  sona eklenir. Yapı büyürse ABI uyumluluk testi ve `docs/sdk-manifest.json` aynı
  teslimde güncellenir.
- `MtWindowConfig` yeni seçenekleri alır. Sıfırdan başlatılan eski yapı eski
  davranışı verir. Desteklenmeyen seçenek sessizce yok sayılmaz, açık hata döner.
- `MtKey` SDL tarama koduyla gidiş-dönüş eşleşen okunabilir bir sıralamadır.
  Ham `uint32_t` yolu uyumluluk için kalır ve eski olarak belgelenir. Eylem bağlama
  tuş, fare düğmesi, gamepad düğmesi ve eksenini tek eylem adına bağlar.
- Özel font için önce API taslağı ve bağımlılık kararı yazılır (D19.5). Aday
  yollar TTF rasterleştirme ve hazır bitmap font atlasıdır. Bağımlılık seçilirse
  lisansı, sürümü ve doğrulama yolu `third_party/README.md` içine yazılır. Gömülü
  font yedek olarak kalır. Grafiksiz derleme font API'sini açık hatayla reddeder.
  Taslak onaylanmadan D19.6 başlamaz.

**D19.5 · Özel font API ve bağımlılık kararı.**

| Seçenek | Artılar | Eksiler | Karar |
|---|---|---|---|
| `stb_truetype.h` 1.28 (TrueType `.ttf`) | Tek başlık C, `stb_image.h` ile aynı sabit commit (`1da9ade1`), MIT/Public Domain lisanslı (`third_party/licenses/stb_truetype.txt`), harici paylaşımlı kütüphane yok, her piksel boyutunda dinamik rasterleştirme, UTF-8 ve kerning desteği | Güvenilmeyen TTF ofsetlerini kendi başına doğrulamaz (Mathot yükleme öncesi sıkı SFNT/tablo/glif sınır doğrulayıcısı uygular) | **Seçildi** (yalnız `MATHOT_GRAPHICS=ON` altında `mathot_download` + SHA-256) |
| Yalnız hazır bitmap atlas (BMFont/PNG) | Çalışma zamanı rasterleştirme maliyeti yok | Her yazı tipi, boyut ve alfabe için çevrimdışı araç gerektirir; doğrudan `.ttf` yüklemez | **Yedek yol** (gömülü 5×11 font mevcut `mt_ui_text*` ve `font == NULL` yedeği olarak korunur) |
| FreeType | Tam OpenType/hinting/CFF kapsamı | Ağır çok-dosyalı derleme grafiği, statik C23 SDK ve çapraz paketleme karmaşıklığı | **Reddedildi** |

- **Public C23 API (`include/mathot/ui.h`, İngilizce Doxygen):**
  - Sabitler: `MT_FONT_MAX_BYTES = 32 * 1024 * 1024` (32 MiB), `MT_FONT_MAX_PIXEL_HEIGHT = 256` (1..256 px).
  - Türler: opak `MtFont`, değer yapıları `MtFontConfig` (`pixel_height`) ve `MtFontMetrics` (`pixel_height`, `ascent`, `descent`, `line_gap`, `line_height`).
  - Yaşam döngüsü ve sorgular (başlıkta her zaman tanımlı):
    - `mt_font_load_file(const char *path, MtFontConfig config, MtFont **out)`
    - `mt_font_load_memory(const void *data, size_t bytes, MtFontConfig config, MtFont **out)`
    - `mt_font_destroy(MtFont *font)`
    - `mt_font_metrics(const MtFont *font, MtFontMetrics *out)`
    - `mt_font_measure(const MtFont *font, float scale, const char *utf8, MtVec2 *out)`
    - `mt_font_has_glyph(const MtFont *font, uint32_t codepoint)`
  - Grafik çizimi (`#ifdef MATHOT_HAS_GRAPHICS`):
    - `mt_ui_draw_text(MtRenderer *renderer, MtFont *font, MtVec2 position, float scale, const char *utf8, MtColor color)`
    - `mt_ui_draw_text_wrapped(MtRenderer *renderer, MtFont *font, MtRect bounds, float scale, const char *utf8, MtColor color)`
- **Glif önbelleği ve ömür güvenliği:** `MtFont` tembel (on-demand) raf-paketli (shelf-packed) RGBA8 glif atlası (`512×512` → `1024×1024` → `2048×2048`, glif çevresi `1 px` saydam-beyaz `(255,255,255,0)` boşluk) tutar. Tüm pikseller beyaz RGB + kapsama alfası taşıdığından `MT_BLEND_ALPHA` + `MT_FILTER_LINEAR` altında koyu hale oluşmaz ve tüm dizge tek `mt_renderer_sprite_regions` çizim çağrısında birleşir. `MtRenderer` kapanış kancası ile `MtFont` ve `MtRenderer` herhangi bir sırada sızıntısız/UAF'sız yok edilir.
- **UTF-8, eksik glif ve gömülü yedek:** Geçersiz UTF-8 (`overlong`, vekil kod, kesik dizi) `MT_ERROR_INVALID_ARGUMENT` döner ve çıktıyı/kuyruğu korur. Eksik glif sırası: `U+FFFD` → `.notdef` (glif 0, boş değilse) → `'?'` → sentetik yedek kutu. Grafikli derlemede `font == NULL` gömülü 5×11 fonta düşer; grafiksiz (`MATHOT_GRAPHICS=OFF`) derlemede tüm `mt_font_*` işlevleri çıktıyı değiştirmeden `MT_ERROR_UNSUPPORTED` (ve `mt_font_has_glyph` `false`) döner; başsız metin ölçümü mevcut `mt_ui_text_measure` / `mt_ui_text_wrap` üzerinden devam eder.

**Kabul.** Her yeni olay türü ve seçenek için başarı yolu ile geçersiz girdi,
kuyruk taşması, bilinmeyen SDL olayı ve bellek yetersizliği yolu sınanır.
`examples/consumer` ve ABI uyumluluk testi eski tüketiciyi değişmeden derler.
Font için eksik dosya, bozuk TTF, eksik glif, aşırı boyut ve bellek yetersizliği
durumu değiştirmez. Genel başlıkların yorumları İngilizcedir (bölüm 6). Ağır
doğrulama yalnız Google Colab'da çalışır.

## 8 · Dış kullanıcı denetimi bulguları

Bu bölüm denetimin maddelerini sahiplerine bağlar. Mevcut paketler silinmedi.

| Bulgu | Paket |
|---|---|
| Inspector'da `Prefab`, `+ Prefab`, `Sync`, `Z 1/1`, `1x` ve `100%` karışıklığı | D17.11 |
| README'de iç ilerleme grafikleri | D18.11 |
| Test fikstürü görselleri (`ZOrderAlign161`, düz kareler, eksik doku yer tutucuları) | D18.12 |
| Tek komutla görsel Studio ön ayarı ve Quick Start | D18.13 |
| README örnek listesi ve `world2d`/`runtime2d` örneği | D18.14 |
| `apps/studio/README.md` kişisel yollar ve iç dosya envanteri | D18.15 |
| Türkçe public API yorumları, `script_vm.h` kapsamı | D18.16 |
| Fare, metin, gamepad olayları, pencere seçenekleri, `MtKey`, özel font | D19.1–D19.7 |
| `LICENSE` eksikliği, SDL3 `EXACT` kilidi, `Nesne_` öneki, `MT_ERROR_UNKNOWN` yorumu | Hijyen yaması, teslim edildi |

Hijyen yaması MIT `LICENSE` dosyasını ekledi. SDL3 için en düşük sürüm 3.4.0'dır.
CI ve paketler 3.4.22 ile doğrulanır. Grafikli macOS derlemesi Vulkan SDK'dan
MoltenVK ve `glslc` ister. macOS CI şu an yalnız grafiksiz çekirdeği ve SDK'yı
sınar. D18.5 bunu kapatır. Her sürüm arşivi motorun `LICENSE` dosyasını da taşımalı;
`scripts/lisans-kontrol.py` izin listesi D18.3–D18.5 içinde buna göre güncellenir.

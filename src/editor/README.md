# editor · Sürümlü proje ve sahne yönetimi

## Sahne ve geçmiş

[Doğrulama](scene.c) sıralı bir geçici kimlik dizini oluşturur, üst
bağlantılarını çözer ve yolları yinelemeli olarak işaretler. Düğüm sırası
çizim sırasıdır. Düğüm dizisini doğrulama için sıralama. Tekil ekleme
yinelenen kimliği hemen reddeder. Dosya yükleme geçici sahneyi bir kez
doğrular ve ancak başarıda hedef sahneyi değiştirir.

[Önizleme](runtime.c) doğrulanmış sahnenin bağımsız bir kopyasını alır.
[Geçmiş](tools.c) 32 düğümlük değişmez blokları başvuru sayısıyla paylaşır.
Yalnız aynı konum, uzunluk ve bayt içeriği eşitse blok tekrar kullanılır.
Yeni kayıt tamamlanmadan eski dalı bırakma. Geri yükleme bağımsız
dizi oluşturur. Yapı içi dolgu baytları farklıysa paylaşım azalabilir.
Bu yaklaşım MtEditorNode içinde sahip olunan işaretçi bulunmadığı sürece
geçerlidir. Yeni veri alanında kopyalama ve bırakma kararını yeniden incele.

[Ölçek testi](../../tests/editor_scale.c) 100, 1.000 ve 10.000 nesneyi,
kayıt birleştirmeyi, boyut değişimini, geçmiş taşmasını ve dal değiştirmeyi sınar.

[Genel arayüz](include/mathot/editor_project.h) görsel 2D editörün
temel proje oluşturma, taşıma ve yeniden açma katmanını sağlar.
Mevcut 1.x C23 tüketicilerini etkilemez, SDL veya GPU gerektirmez.

## Proje biçimi ve kurallar

- `mt_editor_project_set_main_scene` yalnız kendisinin oluşturduğu
  `project.mtproj.tmp` dosyasını taşır ya da temizler. Bu yol önceden
  doluysa `MT_ERROR_IO` döner. Önceki proje ve çıktı değeri korunur.
- `mt_editor_project_create` boş veya yeni bir klasörde `project.mtproj`,
  `assets/` ve `scenes/` yapısını oluşturur.
- Dolu klasörde mevcut dosyalara dokunmaz ve `MT_ERROR_INVALID_ARGUMENT`
  döndürür.
- `project.mtproj` yalnızca göreli yollar (`scenes/main.mtscene`), sürümlü
  başlık (`mathot-project-v1`) ve 64 bit FNV-1a sağlama toplamı tutar;
  Türkçe karakter ve boşluk içeren yollar başka dizine taşındığında ek
  işlem olmadan açılır.
- Eksik dosya `MT_ERROR_IO`, desteklenmeyen sürüm `MT_ERROR_UNSUPPORTED`,
  bozuk bütünlük veya eksik alan `MT_ERROR_INVALID_ARGUMENT` döndürür.

## Project Hub, şablonlar ve son projeler

- [`hub.c`](hub.c) (`editor_project.h`), argümansız açılışta kullanılan
  başsız Project Hub çekirdeğini sağlar: 15 tür şablonu (`blank`, `platformer`,
  `topdown`, `metroidvania`, `roguelike`, `fighter`, `bullet_hell`,
  `tower_defense`, `physics_puzzle`, `cozy_rpg`, `rhythm`, `visual_novel`,
  `twin_stick`, `deckbuilder`, `endless_runner`), vitrin kopyalama
  (`mt_editor_hub_copy_showcase`), mini sahne önizleme kutuları ve canlı
  SDK/sürüm/varlık sağlık denetimi (`mt_editor_hub_inspect_project`).
- `mt_editor_hub_recent_load` / `save`, `mathot-hub-v1` başlığı ve 64-bit
  FNV-1a sağlama toplamıyla atomik `.tmp` değişimi kullanır; önceden var olan
  `.tmp` dosyasına, sembolik bağlantıya veya bozuk sürüme karşı önceki veriyi
  korur.

## Testler

[Proje testi](../../tests/editor_project.c) ve [sahne testi](../../tests/editor_scene.c)
için `ctest --test-dir build-debug -R editor --output-on-failure` çalıştır.

## Sürümlü sahne verisi (`editor_scene.h`)

`mt_editor_scene_save` önce `.tmp` dosyasına yazar, ardından atomik olarak
hedef dosyayla değiştirir. `mt_editor_scene_load` yarım yazma, bozuk
sağlama toplamı, bilinmeyen sürüm (`MT_ERROR_UNSUPPORTED`) veya yinelenen
kimlikte mevcut geçerli sahneyi korur.

## Kayıt ve yeniden açma

Sahne kaydı aynı dizinde yalnız yeni oluşturduğu geçici dosyayı kullanır.
`.tmp` doluysa sırayla `.tmp0`–`.tmp9` denenir. Hiçbiri açılamazsa işlem
`MT_ERROR_IO` ile durur. Var olan geçici dosyalar ve hedef korunur.
Aynı sahneye eşzamanlı yazanlar için son başarılı değiştirme geçerli olur.

[Oturum testi](../../tests/editor_app.c) yeni oturumda sahne yükledikten
sonra nesne eklemeyi sınar. Kimlik sayacı kullanılan değerleri atlar.
Sahne dosyası (`mathot-scene-v1`) düğümleri saklar; eski okuyucularla
uyumluluğu korumak için masaüstü editörü karo/çarpışma (`.tiles`,
`mathot-tiles-v1`), animasyon (`.anim`, `mathot-anim-v1`), efekt (`.fx`,
`mathot-fx-v1`) ve kuralları (`.rules`, `mathot-rules-v1` /
`mathot-rules-v2`, FNV-1a) isteğe bağlı yan dosyalar olarak atomik kaydeder. Yan dosyası olmayan
eski projeler veri kaybetmeden açılır; desteklenmeyen yan dosya sürümü
reddedilip açık çalışma korunur.
[Bağımsız oyun dağıtımı](https://github.com/melihbaha/mathot/issues/54) açıktır.

## Masaüstü

[2D editör](../../apps/studio/README.md) SDL ve Vulkan ile bu
oturumu kullanır. Tuval seçimi birim sprite için yarı boyut 0,5 kullanır.
İşaretçi önce kamera, sonra nesnenin ters dönüşüyle yerel eksenlere
taşınır. Bir sürükleme tek geçmiş adımıdır. Örnek sahnenin önizlemesi
kendi hareketlerini çalışma kopyasına uygular. Genel `mt_editor_app_tick`
davranışı korunur.

## Başsız Betik Düzenleyici ve Komut Paleti

- [`script_editor.c`](script_editor.c) (`editor_script.h`): UTF-8 uyumlu
  Piece-Table metin tamponu, satır başı önbelleği (çizimde sıfır yığın
  tahsisi), çoklu geri al/yinele, bul/değiştir (tek geri alma adımlı toplu
  değiştirme), atomik `.tmp` dosya kayıt/yükleme, Mathot Script 2.0 sözdizimi
  ayrıştırıcısı ve artımlı derleme/canlı hata ayıklama oturumu (`MtScriptSession`).
- [`palette.c`](palette.c) (`editor_palette.h`): Türkçe karakter katlamalı
  bulanık arama (fuzzy matching) ve kategori önekli (`>`, `@`, `#`, `,`, `?`)
  sıfır tahsisli komut paleti süzgeci.

## Harita aktarımı · D10.5

[`editor_map.h`](include/mathot/editor_map.h) dosyadan `mt_map_load`,
kapalı bir kaynak kümesinden `mt_map_decode` ile harita yükler.
`MtMap2D *map = NULL` ile başla. Başarıda önceki harita bırakılır.
Hata durumunda eski işaretçi ve bütün görünümleri geçerlidir.
`mt_map_free` işlemi tüm bağlı görünümlerin ömrünü sonlandırır.

| Kaynak | İşlenen veri |
|---|---|
| [LDtk](https://ldtk.io/docs/game-dev/json-overview/layer-instances/) `.ldtk` | Proje içi ve harici `.ldtkl` seviyeleri, `worlds`, `Tiles`, `AutoLayer`, `IntGrid`, `Entities`, katman ofsetleri, varlık dayanak noktası, `__tile` görseli ve özel alanlar. İlk seviye merkezde kalır. Kaynaktaki üstten alta katman sırası çizim için çevrilir. |
| [Tiled JSON](https://doc.mapeditor.org/en/stable/reference/json-map-format/) `.tmj` | Dik ızgara, sabit alan veya parçalı sonsuz harita, grup, karo, görüntü ve nesne katmanları. Dört `renderorder` yönü her ızgara parçasında uygulanır. Sabit harita merkezlenir, sonsuz haritanın kaynak başlangıcı korunur. Sayı dizisi ve Base64 kabul edilir. `MATHOT_FILES=ON` ile zlib ve gzip katmanlarında açılan boyut ve sağlama toplamı doğrulanır. |
| [Tiled karo seti](https://doc.mapeditor.org/en/stable/reference/tmx-map-format/) | Gömülü veya harici `.tsj` ve `.tsx` düzenli atlasları, PNG, kenar boşluğu, aralık, ofset ve dikdörtgen çarpışma grupları. Tek başına açılan `.tsx` bütün karoları sırayla gösterir. [Yön bayrakları](https://doc.mapeditor.org/en/stable/reference/global-tile-ids/) görsele ve kutulara aynı sırayla uygulanır. |

Sahne ekseni yukarı, kaynak görüntü ekseni aşağı yönlüdür. Bir dünya
birimi Tiled'da ilgili eksenin karo boyutuna, LDtk'da `defaultGridSize`
değerine karşılık gelir. `Collision`, `Collisions`, `Collider`, `Colliders`,
`Solid`, `Solids` ve `Walls` adları büyük/küçük harf ayrımı olmadan katı
olarak tanınır. Çarpışma katmanındaki LDtk `intGridCsv` değerleri sıfırdan
farklıysa grup kodları korunur. Ayrıca tüm LDtk `IntGrid` katmanları (katı
olmayan yüzey/tehlike/biyom verileri ve `autoLayerTiles` bulunan katmanlar
dahil) `+Y yukarı` satır düzeniyle `MtMapIntGrid` olarak saklanır ve
`mt_map_intgrid_get` ile `mt_map_intgrid_sample_world` üzerinden okunabilir.
Görünürlüğü kapatmak fiziği kapatmaz.
Varlığın `solid` veya `Solid` mantıksal alanı katman seçimini değiştirebilir.
Tiled karo nesnelerinde `objectalignment` dayanak noktasıdır. Varsayılan
sol alttır. Karonun kısmi çarpışma kutuları varsa katı nesne grubu ikinci
bir tam kutu eklemez. Böylece örneğin kapı açıklığı korunur.

`MtMapField.value` JSON değerinin özgün bayt aralığıdır. Büyük tam sayılar,
diziler, `null` ve kaçışlar korunur. `mt_map_source` ile görsel dahil
kaynak baytları alınabilir. Anlık görüntünün tamamı ve bağlantı ömrü
[karar 005](../../docs/kararlar/005-harita-aktarimi.md) içinde açıklanır.

Sınırlar 64 dosya, toplam 32 MiB kaynak, 48 iç içe düzey, 2.048 katman,
tür başına 262.144 sahne öğesi ve toplam 33.554.432 görüntü pikselidir.
TSX okuyucu DTD ve harici varlıkları kabul etmez. Döndürülmüş karo nesnesi,
dikdörtgen olmayan katı şekil, ayrı görüntülerden oluşan karo seti,
`zstd` ve dik olmayan Tiled haritaları desteklenmez. Bir harita geçersizse
[Studio](../../apps/studio/README.md) son çalışan sürümü gösterir.
[Çekirdek testi](../../tests/editor_map.c) kaynakları ve hatalı girişleri
grafik aygıtı olmadan denetler.

## Kural ↔ Script 2.0 köprüsü ve Rules v3 · D12.2 / D15.4

[`editor_rules.h`](include/mathot/editor_rules.h) ve
[`rules_bridge.c`](rules_bridge.c) yığın tahsisi, SDL3 veya Vulkan
bağımlılığı olmadan tek olay-koşul-eylem görsel kural modelini
(`mathot-rules-v1`/`v2`/`v3`) ve Mathot Script 2.0 köprüsünü sağlar:

- `MtRuleCondition` (`always` veya `var:<ad>[#<id>]:<tür><işleç><değer>`),
  `MT_RULE_TRIG_VAR_CHANGED`, `mt_rules_eval_condition` (`MtVarStore` ile sabit
  kimlik/kapsam çözümlemesi) ve `mt_rules_match_event` (`MtEventQueue` olay
  eşlemesi) tüm kural türlerini tek modelde birleştirir.
- `mt_rules_build_preset` Inspector (`MT_ECMD_ADD_RULE`), Drawer, `editor_app`
  ve `player` için ortak doğrulamalı kural üretimini sağlar; `mt_rules_upgrade_v3`
  eski `v1`/`v2` kurallarını diske yazmadan bellekte `v3` biçimine yükseltir.
- `MT_RULE_ACT_CALL_SCRIPT` (`effect=8`) `<script_path>#<func>(<args>)`
  çağrısını doğrular (`mt_rules_validate_script_path`,
  `mt_rules_parse_script_call`); göreli `.mt2`/`.mtscript` yollarında mutlak
  yol, `..`, sürücü eki, ters eğik çizgi ve kontrol karakterleri reddedilir.
- `mt_rules_parse_text` `v1`/`v2`/`v3` belgelerinin tümünü doğrular;
  `mt_rules_format_text` kullanılan özelliklere göre sürümü otomatik seçer.
- `mt_rules_export_script2` görsel kuralları `rules_step` işlevli Script 2.0
  kaynağına dönüştürür ve `tools/rules_bridge.py` ile bayt düzeyinde eşleşir.
- `mt_rules_bridge_host_specs` 16 standart konak işlev bağlamasını
  (`MT_RULES_BRIDGE_HOST_COUNT`) döndürür. [Çekirdek testi](../../tests/editor_rules.c)
  ayrıştırma, biçimlendirme, koşul/olay değerlendirme, güvenlik reddi ve dışa
  aktarmayı grafik olmadan sınar.

## Değişken deposu ve kalıcılık · D15.2 / D15.8

[`editor_vars.h`](include/mathot/editor_vars.h), [`vars.c`](vars.c) ve
[`vars_codec.c`](vars_codec.c), yığın tahsisi, SDL3 veya Vulkan bağımlılığı
olmadan kimliği sabit, tür ve kapsam denetimli değişken deposu (`MtVarStore`,
`MT_VAR_STORE_MAX = 64`) ile kalıcı değişken anlık görüntüsü/serileştirmesi
sağlar:

- Sabit kimlikler: `mt_var_define` her değişkene monoton artan `uint64_t id`
  atar; `mt_var_rename` kimliği ve ID tabanlı bağları korur, `mt_var_remove`
  silinen kimliği yeniden kullanmaz.
- Türler ve kapsamlar: `BOOL`, `INT64`, sonlu `FLOAT` (`NaN`/`Inf` reddi) ve
  sabit tamponlu `STRING` (`MT_VAR_STRING_MAX = 128`); `PROJECT` ve `SCENE`
  için `owner_node_id == 0`, `NODE` için `owner_node_id != 0` zorunludur.
  Adlar `(scope, owner_node_id)` içinde benzersiz ASCII tanımlayıcılardır.
- Değişim ve sıfırlama: `change_counter` yalnız gerçek değer değişiminde
  artar; `mt_var_reset_scope` ve `mt_var_reset_all` kalıcı (`persistent`)
  değişkenleri koruyan veya tümünü sıfırlayan iki kip sunar;
  `mt_var_store_hash` ve `mt_var_store_persistent_hash` deterministik 64-bit
  FNV-1a durum özeti üretir.
- Kalıcı değişken kodlayıcıları (`D15.8`): `mt_var_persist_capture`,
  `mt_var_persist_apply` (iki geçişli atomik doğrulama, kalıcı olmayanların
  sıfırlanması ve yeniden adlandırmaya dayanıklı ID eşleşmesi),
  `mt_var_persist_format_record`/`parse_record`, `mathot-vars-save-v1` ve
  sahne yan dosyası `mathot-vars-v1` (`.vars`, FNV-1a sağlama toplamlı)
  64'e kadar tüm kalıcı değişkenleri 4 türün tamamıyla (`FLOAT` IEEE-754 hex,
  `STRING` UTF-8 hex) kayıpsız taşır.
- Atomik hata koruması: tür uyuşmazlığı, kapasite aşımı, geçersiz/yinelenen ad,
  eksik kimlik, kapsam/sahip uyumsuzluğu, `NaN`/`Inf`, bozuk sağlama toplamı
  veya kesik girişte depo bayt düzeyinde değişmez.
  [Çekirdek testi](../../tests/editor_vars.c) başarı ve tüm hata yollarını
  grafik olmadan doğrular.

## Sıralı olay kuyruğu · D15.3

[`editor_events.h`](include/mathot/editor_events.h) ve [`events.c`](events.c),
yığın tahsisi, SDL3 veya Vulkan bağımlılığı olmadan sabit adımlı deterministik
olay kuyruğu (`MtEventQueue`, `MT_EVENT_QUEUE_MAX_CAPACITY = 64`) sağlar:

- Altı olay kaynağı ve deterministik sıralama: `INPUT`, `CONTACT`, `TIMER`,
  `SCRIPT`, `C23` ve `VAR_CHANGED` olayları her sabit adımda (`step_index`)
  öncelik (yüksekten düşüğe), kaynak sırası ve monoton sıra numarası (`seq`)
  ile kotalı işlenir; `step_trace_hash`, `trace_hash` ve `mt_event_queue_hash`
  deterministik 64-bit FNV-1a özeti üretir.
- `MtVarStore` ve `MtEventBus` entegrasyonu: `mt_event_queue_var_set` gerçek
  değişimde otomatik `VAR_CHANGED` olayı üretir (taşma veya döngüde depo
  yazımını geri alır); `mt_event_queue_bridge_*`, `mt_event_queue_ingest_bus`
  ve `mt_event_queue_publish_bus` mevcut `include/mathot/events.h` API'sini
  değiştirmeden iki yönlü köprü sunar.
- Taşma, döngü, zincir derinliği ve kota koruması: kapasite aşımında
  `MT_EVENT_DIAG_OVERFLOW`, doğrudan (`A -> A`) veya dolaylı (`A -> B -> A`)
  yeniden tetiklemelerde `MT_EVENT_DIAG_LOOP`, derinlik aşımında
  `MT_EVENT_DIAG_CHAIN_DEPTH` ve adım kotasında `MT_EVENT_DIAG_QUOTA` tanısı
  üretilip aynı adımda durulur; `mt_event_queue_recover_step` sonraki adıma
  temiz geçiş sağlar. [Çekirdek testi](../../tests/editor_events.c) başarı ve
  tüm sınır/hata yollarını grafik olmadan doğrular.

## Varlık içe aktarma üstverisi · D16.1

[`editor_assets.h`](include/mathot/editor_assets.h) ve
[`assets_meta.c`](assets_meta.c), yığın tahsisi, SDL3 veya Vulkan bağımlılığı
olmadan görsel/doku varlıkları için deterministik içe aktarma üstverisi
(`MtAssetImportMeta`) ve `project.meta` `import=` satır kodlayıcısını sağlar:

- Dört açık alan: profil (`legacy`, `smooth_2d`, `pixel_art`), renk uzayı
  (`srgb`, `linear`), alfa kipi (`straight`, `premultiplied`) ve mip tercihi
  (`off`, `on`). Yeni görsel içe aktarmada `smooth_2d` varsayılan olarak
  `srgb`/`straight`/`on`, `pixel_art` ise `srgb`/`straight`/`off` üretir;
  eksik üstverili eski projeler `legacy`/`srgb`/`straight`/`off`
  (`has_explicit=false`) ile açılır ve diske yazım yapmaz.
- Sıkı doğrulama ve atomik geri alma: bilinmeyen alan, `asset_id == 0`,
  ön sıfır, kontrol karakteri veya taşma durumunda çıktı değişkenleri bayt
  düzeyinde korunur. [Çekirdek testi](../../tests/editor_assets.c) tüm 24
  geçerli birleşimi ve 15 reddetme yolunu grafik olmadan doğrular.

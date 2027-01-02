# mathot sürüm geçmişi

## Yayımlanmamış

- Added a [Linux development launcher](docs/GETTING_STARTED.md#linux-development-launcher) that updates Studio and Player together. The [2.1 progress chart](docs/atlas/studio.svg) tracks the four planned phases. The engine version remains 2.0.0.

- D14.1 (`GH-06.07`) C23 modüllerine isteğe bağlı ABI v2 şeması, ad ve türle durum göçü ve Inspector düzenlemesi ekler. Eski ABI v1 modülleri korunur. Bu özellik yayımlanmadığından `VERSION` 2.0.0 kalır.

- README ve [atlas](docs/atlas/README.md) gelecek hedeflerinin paket kapsamını 2.0 kabul ölçütlerinden ayrı gösterir. CI eski çıktıları reddeder. İlk kullanıcı testi belgelendi. Motor ve SDK değişmedi.
- D13.2 eski projeyi açarken ve Player varlık taraması sırasında gereksiz `project.meta` yazımını önler. Proje değiştirirken önceki varlık dizini ve önizlemeleri temizlenir. Dosya biçimi ve SDK değişmediği için `VERSION` 2.0.0 kalır.
- D13.1 ile Studio ve Player için isteğe bağlı `MATHOT_GAME_SCRIPTS` eklendi. Dizin derlemesi kaynakları ikiliye gömer. Düzenlenen betikler yeniden derleme beklemeden yorumlanır. Genel SDK ve proje biçimi korunur, `VERSION` 2.0.0 kalır.
- D12.3 (`GH-06.06`) ile [mtscript](src/script/README.md) ve `mathot_aot` eklendi. Seçilen Script 2.0 betikleri derleme sırasında C23'e çevrilir ve hedefe bağlanır. Genel SDK ve kayıt biçimi değişmediği için `VERSION` 2.0.0 kalır.
- D12.2 (`GH-06.05`, `GH-06.08`) ile VM 2.0 isimli işlev çağrısı (`mt_script2_find_func`, `mt_vm2_call`, `MtVm2CallSpec`, `MtVm2FuncInfo` `param_types`/`return_type`), yığın tahsissiz [`src/editor/include/mathot/editor_rules.h`](src/editor/include/mathot/editor_rules.h) (`mathot-rules-v1`/`v2`, `MT_RULE_ACT_CALL_SCRIPT`, `mt_rules_export_script2`, 16 standart `mt_rules_bridge_host_specs` bağlaması), Studio **+ Script** / **-> Script** (`scripts/rules_generated.mt2`) köprüsü, `oyun-paketle.py`/`varlik-denetle.py` `mathot-rules-v2` desteği ve sıfır bağımlılıklı `mathot_cli.py lsp` (LSP 3.17) ile `mathot_cli.py rules to-script` eklendi. 2 yeni geriye uyumlu C23 işlevi mevcut çağrıları değiştirmez (`387` genel işlev); `VERSION` `2.0.0` kalır.
- D12.1 (`GH-04.09`, `GH-04.06`) ile sıfır yığın tahsisli [`include/mathot/world2d.h`](include/mathot/world2d.h) (1/2/4/8/16-bit `MtDataLayer2`, yüzey malzemeleri, akış yönleri, ısı haritası, sonsuz arka/ön plan `MtParallaxLayer2` ve Metroidvania `MtCameraZoneRig2`), `mt_astar_tilemap_weighted` (`MtPathCostOptions`), LDtk `MtMapIntGrid` veri katmanı koruması (`mt_map_intgrid_get`, `mt_map_intgrid_sample_world`) ve ortak Studio/Player çalışma zamanında ön plan paralaks silüetleri ile `.camera` bölge tetikleyicileri eklendi. 18 yeni geriye uyumlu C23 işlevi mevcut çağrıları değiştirmez; `VERSION` `2.0.0` kalır.
- D11.1 ile [Türkçe belgeler](docs/BASLANGIC.md) ve [İngilizce belgeler](docs/GETTING_STARTED.md) konu bazında eşlendi. Site araması Türkçe karakterlerle ve sade Latin harfleriyle çalışır. [Studio](docs/STUDYO.md), [C23 SDK](docs/C23_SDK_VSCODE_TR.md) ve oyun paketleme örnekleri güncellendi. Motor API’si ve `VERSION` değişmedi.

- D10.6 ile ajanlar için `docs/llms.txt` ve `docs/sdk-manifest.json`
  (`mathot_cli.py llms`) ve şemalı `mathot_cli.py scene apply` eklendi.
  C23 API değişmedi. `VERSION` 2.0.0 kalır.
- D10.5 ile [tohumlu dünya üretimi](src/tilemap/README.md), Studio'da
  [LDtk ve Tiled canlı aktarımı](apps/studio/README.md) ve taşınabilir
  `.mtmap` sahne eki eklendi. Beş yeni C23 işlevi mevcut çağrıları
  değiştirmez. Dalga 10, 2.1 hedefiyle geliştirilir. `VERSION` 2.0.0 kalır.

## 2.0.0 — 2026-12-30

- **Saf 2D kırıcı sürüm (`2.0.0`):** `math3`, `physics3`, `scene3`, `render3`,
  `gltf_mesh`, 3B Vulkan ağ yolu (`mesh3.c`, `shaders/mesh3d.*`), `cube3d`
  örneği ve 3B testleri kaldırıldı. `audio_dsp` (`MtSpatialListener`,
  `MtSpatialSource`) ve `spline` (`MtCatmullRom2`) yalnızca 2D vektörlerle
  (`MtVec2`) sadeleştirildi.
- **Mimari & DX yenilemesi (`2.0.0`):**
  - Stüdyo ve oyuncu `apps/studio/` ve `apps/player/` altına taşındı; 39+
    stüdyo testi `tests/studio/` içine izole edildi; `mathot_sdk2d.h` yalnızca
    `assets/editor/mathot_sdk2d.h` konumunda tek kaynak yapıldı.
  - Monolitik stüdyo dosyaları (`studio.h`, `sim.c`, `gizmo.c`, `drawer.c`,
    `commands.c`, `input_events.c`, `foundation_test.c`) odaklanmış alt
    modüllere bölündü.
  - 36 küçük wrapper betiği [`tools/mathot_cli.py`](tools/mathot_cli.py) tek
    İngilizce CLI'sında toplandı.
  - Şişkin 1.x günlükleri `docs/archive/` altına arşivlendi; kök `README.md`,
    `CONTRIBUTING.md`, `docs/GETTING_STARTED.md` ve GitHub issue şablonları
    İngilizce hibrit belge politikasına geçirildi.
  - WebAssembly / Itch.io HTML5 paketleme (`tools/package_wasm.py`,
    `.github/workflows/wasm.yml`), macOS (`macos-14`) CI iş akışı ve
    [`showcase/star_courier/`](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/star_courier) oynanabilir
    2D vitrin oyunu eklendi.
- **D8.34** · [Tanı listesinden](apps/studio/README.md) `Shift+F7`
  ve `Enter` ile sorunlu nesneye, `F2` ve `F3` ile ad ve dönüşüm
  alanlarına gidilebilir. `Shift+F3` bozuk görsel bağlantısını onarır.
  İki pencere boyutunda odak, geri alma ve yeniden açma sınanır.
- **D8.35** · [Paket denetimi](docs/PAKET_UYUMLULUK.md) SDK, uygulama,
  oyun ve Windows GPU kitindeki bildirimleri paket içeriğiyle karşılaştırır.
  Taşınmış editör eksiksiz bir bildirim dizini üretir. Dışa aktarma
  başarısız olduğunda önceki oyun paketi korunur.

- Dalga 8 D8.32–D8.33 kapsamında [geriye uyumlu 1.x C23 kayıt sürümü göçü](src/save/README.md)
  (`MtSaveMigrateInfo`, `MtSaveMigrateFn`, `MtSaveReadOptions`, `MtSavePair`,
  `mt_save_version`, `mt_save_remove`, `mt_save_write_versioned`,
  `mt_save_read_migrated`, `mt_save_equal`) ve [deterministik tekrar oynatma](src/net/README.md)
  (`MtReplayPlayer`, `mt_replay_hash`, `mt_replay_player_init`,
  `mt_replay_player_feed`, `mt_replay_player_done`, sıkılaştırılmış
  `mt_replay_load`), stüdyo `STUDIO_SAVE_VERSION_V1`/`V2`, `v1->v2` şema
  göçü (`points->score`, `collected->vis_<id>=0`),
  `studio_save_slot_capture`/`apply`, `studio_replay_record_frame`/
  `step_frame`/`apply_to_input`, `logic_rt` telemetrisi, `package.c` geçici
  `.so.hot.`/`.dll.hot.` filtresi, `mathot-player --load-save`/`--replay` ve
  `scripts/studyo-oyun-mantigi.py` (`editor.logic_adv`) eklendi (`4226738`).
  Alan 11 (`Oyun mantığı`) 11/11 tamamlandı; eklenen API ve stüdyo/oyuncu
  davranışları 1.44.0 adayı kapsamındadır.

- Dalga 8 D8.29–D8.31 kapsamında [geriye uyumlu 1.x C23 varlık taşıma ve
  önbellek sorgu yardımcıları](src/resources/README.md) (`MtAssetRelocate`,
  `mt_resources_relocate`, `mt_asset_path`, `mt_resources_is_cached`),
  stüdyo sıkı `.meta` ayrıştırıcısı, `studio_rename_asset`,
  `studio_reimport_asset`, `studio_delete_asset`,
  `studio_asset_prune_missing_cache`, bozuk yerinde yenilemede görsel/atlas
  önizleme koruma (`stale_preview`), `audio_mixer.cues` yeniden bağlama ve
  `scripts/studyo-varlik-ileri.py` (`editor.asset_adv`) eklendi (`5c0fa0f`).
  Alan 10 (`Varlık yönetimi`) 8/8 tamamlandı; eklenen API ve stüdyo
  davranışları 1.44.0 adayı kapsamındadır.

- Dalga 8 D8.25–D8.28 kapsamında [geriye uyumlu 1.x C23 tuş bağı yeniden
  atama](src/input/README.md) (`MtKeyBinding`, `MtKeyRebind`,
  `mt_input_unbind`, `mt_input_rebind`, `mt_input_get_bindings`),
  [işaretçi odak devri ve UTF-8 metin sarma](src/ui/README.md)
  (`mt_ui_pointer_hover`, `MtUiTextWrapSpec`, `MtUiTextLayout`,
  `mt_ui_text_wrap`, `mt_ui_text_wrapped`) ve [erişilebilirlik parlaklık/gri
  tonlama yardımcıları](src/accessibility/README.md) (`MtColorPair`,
  `mt_color_luminance`, `mt_color_contrast_ratio`, `mt_color_grayscale`),
  stüdyo sıkı `.input`/`.ui` ayrıştırıcıları, `studio_input_map_axis2d_kb`,
  `input_ui_rt` telemetrisi, renk dışı üçlü geometrik odak çerçevesi,
  `mathot-player --test-input-script` ve `scripts/studyo-girdi-arayuz.py`
  (`editor.input_ui_adv`) eklendi (`6f9e546`). Alan 09 (`Girdi ve oyun
  arayüzü`) otomatik ölçütlerinin tamamı (6/7; `09.07` fiziksel oyun
  kumandası insan/cihaz) tamamlandı; eklenen API ve stüdyo davranışları
  1.44.0 adayı kapsamındadır.

- Dalga 8 D8.21–D8.24 kapsamında [geriye uyumlu 1.x C23 çoklu veri yolu ses mikseri](src/audio_dsp/README.md)
  (`MtAudioBusState`, `MtAudioBusMixer`, `mt_audio_bus_mixer_default`,
  `mt_audio_bus_mixer_gain`) ve [ses oynatım uzantıları](src/audio/README.md)
  (`MtVoiceSpec`, `mt_audio_play_bus`, `mt_audio_pan`, `mt_audio_set_spatial`,
  `mt_audio_set_mixer`, `mt_audio_stop_bus`, `mt_audio_stop_all`,
  `mt_audio_voice_count`), stüdyo `studio_audio_stop_all`,
  `studio_audio_mix_add_stereo`/`studio_audio_mix_stats`, sıkı `.audio`
  ayrıştırıcısı, uzamsal zaman çizelgesi olay yönlendirmesi, `audio_rt`
  telemetrisi ve `scripts/studyo-ses-ileri.py` (`editor.audio_adv`) eklendi
  (`9917859`). Alan 08 (`Ses`) otomatik ölçütlerinin tamamı (6/8; `08.07` ve
  `08.08` insan/cihaz) tamamlandı; eklenen API ve stüdyo davranışları 1.44.0
  adayı kapsamındadır.

- Dalga 8 D8.18–D8.20 kapsamında [geriye uyumlu 1.x C23 animasyon geçiş
  olayları](src/animation/README.md) (`MtAnimEvent`, `MtAnimTransition`,
  `mt_anim_transition_begin`, `mt_anim_transition_step`), stüdyo döngü
  tek-tetikleme toplayıcısı (`studio_anim_events_collect_cycle`), sıkı
  `.timeline` ayrıştırıcısı, `shake=`/`burst=` olay yükü yönlendirmesi ve
  `scripts/studyo-anim-ileri.py` (`editor.anim_adv`) eklendi (`d02610f`).
  Alan 07 (`Animasyon`) 8/8 tamamlandı; eklenen API ve stüdyo davranışları
  1.44.0 adayı kapsamındadır.

- Dalga 8 D8.14–D8.17 kapsamında [geriye uyumlu 1.x C23 harita kamera kırpması](src/tilemap/README.md)
  (`mt_tilemap_clamp_camera`), `tile_col_rev` tabanlı anında A* yol yenileme,
  `studio_camera2d_step_clamped` / `studio_camera2d_measure_boundary`,
  `studio_measure_large_map` ve `scripts/studyo-harita-dunya.py`
  (`editor.map_world`) eklendi (`c0a5cdd`). Alan 05 (`Harita ve dünya`)
  7/7 tamamlandı; eklenen API ve stüdyo davranışları 1.44.0 adayı
  kapsamındadır.

- Dalga 8 D8.11–D8.13 kapsamında [geriye uyumlu 1.x C23 çizim çağrısı bütçesi](src/renderer/README.md)
  (`mt_renderer_draw_budget`, `mt_renderer_draw_budget_limit`,
  `mt_renderer_draw_budget_exceeded`, `mt_renderer_draw_budget_reset`),
  `studio_camera2d_measure_jitter`, `world.c` tam piksel kamera tek aşamalı
  yuvarlaması, `studio_debug_set_draw_budget` / Perf HUD bütçe göstergesi ve
  `mathot-player --width/--height/--draw-budget` eklendi (`eae7850`).
  `tests/sprites.c` ve `scripts/studyo-cizim2d.py` (`editor.render2d`) dört
  pencere oranında saydam katman eşliğini, 24 karelik tam piksel hareketini
  ve çizim bütçesini doğrular. Eklenen API ve stüdyo davranışları 1.44.0
  adayı kapsamındadır.

- Dalga 8 D8.8–D8.10 kapsamında [dışbükey poligon collider](apps/studio/README.md)
  (`STUDIO_COLLIDER_POLYGON`, en çok 8 köşe), tuvalde köşe sürükleme,
  içbükey/eksik `poly|` reddi, `Escape` iptali ve tek adım Ctrl+Z/Ctrl+Y
  geri alma eklendi (`b5afbd5`). Dar Inspector (`<236 px`) şekil satırı
  2×2 ızgaraya sarılır; `PREFAB_SYNC` ve alan düzenlemelerinde sahne ve
  sistem geri alma geçmişi eşzamanlı tutulur; `mathot-player --state-out`
  ile editör, `--project` ve `--pak` çalışma anı durumları bayt bayt
  karşılaştırılır (`scripts/studyo-carpisma-prefab.py`). Eklenen stüdyo ve
  oyuncu davranışları 1.44.0 adayı kapsamındadır.

- Editörde Tab, Shift+Tab ve ok tuşları artık sahne ağacındaki sıralamayı,
  kapalı dalları ve arama sonuçlarını izler. Ctrl+↑ ve Ctrl+↓ ile grup
  seçip klavyeden hizalamak ve tek adımda geri almak mümkündür.

- C23 geçiş denetimi artık 1.0.0 ile kurulu paketin hata kodlarını ve
  hata sonrası davranışını karşılaştırır.

- [İş kuyruğu](src/jobs/README.md) sınırlı kapasite, çoklu üretici ve
  kabul sırasına göre kayıpsız kapanış sağlar. Linux'ta en küçük CMake
  paketi de Threads hedefini bulur. Eklenen C23 API 1.44.0 adayıdır.

- Tutamaç havuzu hatalı sayaç ve boş yuva indislerini, arena kapasiteyi
  aşan konumu reddeder. 216.000 karelik kullanım ölçümü eklendi.

- D8.2 kapsamında yatay platform sürtünmesi için
  `mt_body2_resolve_platform` ve eşit kütleli iki gövdenin mesafe bağı için
  `mt_body2_constrain_distance` eklendi. Mevcut gövde yapısı ve çağrılar
  korundu. Bu iki yeni işlev 1.44.0 adayı kapsamındadır.

- README’deki [2D hedef haritası](docs/atlas/README.md) 13 alandaki
  ölçütleri numaralı karelerle gösterir. Alan yüzdeleri, haftalık artış,
  birikimli ilerleme ve etkileşimli panel aynı kaynaktan üretilir.

- Dalga 8 D8.1 ile `ai_physics2` modülüne geriye uyumlu 1.x C23
  katman/maske filtreli çoklu kutu ışın sorgusu
  (`MtRayTarget2`, `MtRayLayerHit2`, `mt_raycast_aabb2_filtered`)
  eklendi; çıktı belleğini değiştirmeden önce ışın ve eşleşmeyen
  katmandakiler dahil tüm hedef kutuları doğrulanır. `tests/physics2.c`
  (`06.04`: `MtInput`+`MtStepper2` ile 30/60/120 Hz ve düzensiz kare
  aralıklarında bit düzeyinde eşitlik), `tests/adv2d.c` (`06.05`:
  katman/maske, eşit uzaklıkta düşük dizin seçimi ve sentinel koruma)
  ve `tests/physics2_ext.c` (`06.08`: ileri/geri çoklu bölge
  `ENTER`/`STAY`/`EXIT` sırası, sınır teması, içeride katman değişimi,
  üç kare hızı eşliği ve geçersiz girdi) testleri eklendi; Progress
  Atlas `75/117` olarak güncellendi. `VERSION` `1.43.0` kaldı
  (1.44.0 adayı olarak birikmektedir).
- `scripts/test-verisi.sh` içindeki satır içi PNG başlık kontrolü
  ortak `studio_png` okuyucusuna (`read_png(..., expected_size=(16, 12))`)
  taşındı ve eksik/sembolik bağlantılı `studio_png.py` reddi eklendi.
  `tests/build_sync_fixtures.py` gerçek RGB8 PNG üretimi, 11 bozuk
  akış/parça/biçim/boyut durumu ve sentinel koruma testiyle,
  `tests/studio_png_stream.py` ise `test-verisi.sh` ortak okuyucu ve
  depo fikstür PNG (`red.png`, `green.png`) denetimiyle güncellendi.
  Motor sürümü 1.43.0 kaldı.
- Depo genelinde kalan son iki PNG doğrulayıcısı (`tools/editor_art.py`
  ve `scripts/kalite-kontrol.py`) ortak `studio_png` okuyucusuna
  (`read_png(..., rgb8=True, allow_interlace=True, expected_size=...)`)
  taşındı. `tests/studio_png_stream.py` AST denetimi `scripts/*.py` ve
  `tools/*.py` genelinde `zlib.decompress` dönüşünü engeller;
  `tests/docs_quality_pack.py` gerçek `1360x824`/`960x660` PNG
  örnekleriyle ek akış, bölünmüş `IDAT`, `IEND` sonrası veri ve boyut
  uyuşmazlığı reddini sınar. Motor sürümü 1.43.0 kaldı.
- Son üç betik (`studyo-paket`, `studyo-varlik-denetimi`, `atlas-aktar`)
  ortak `studio_png` okuyucusuna taşındı ve `scripts/` altındaki
  sınırsız `zlib.decompress` kullanımı tamamen kaldırıldı. `read_png`
  artık açma öncesi `max_dim` kontrolü yapar; `tests/studio_png_stream.py`
  AST denetimiyle `scripts/` içinde `zlib.decompress` dönüşünü engeller.
  Motor sürümü 1.43.0 kaldı.
- Beş stüdyo aracı (`studyo-anim`, `studyo-kare-olcum`,
  `studyo-guncelleme`, `studyo-zorder-hizala`, `studyo-paketle-editor`)
  ortak `studio_png` okuyucusuna taşındı ve bu araçlardaki sınırsız
  `zlib.decompress` kullanımı kaldırıldı. `read_png` artık açma öncesi
  `expected_size` kontrolü yapar; `windows-gpu.yml` bağımsız pakete
  `scripts/studio_png.py` dosyasını ekler. Motor sürümü 1.43.0 kaldı.
- Eşlik aracı ve ortak PNG okuyucusu artık yalnız karşılaştırılan
  alanı satır akışıyla RGB8'e çevirip kırpma ve PAE/MAE hesabını
  yapar. Tam PNG bütünlük denetimleri, ölçü değerleri ve hata
  durumunda önceki çıktılar korunur; motor sürümü 1.43.0 kaldı.
- Gizmo, ergonomi, çekmece, ayırıcı, eşlik ve atlas araçları aynı PNG
  doğrulamasını kullanır. Motor API'si değişmediği için sürüm 1.43.0 kaldı.
- PNG dönüşümünde RGB veya RGBA çıktısı 160 MiB sınırını aşacaksa
  stüdyo araçları görüntüyü açmadan durur. Önceki eşlik raporu ve
  görüntüler korunur. Bu değişiklik motorun dosya biçimini etkilemez.
- Ortak stüdyo PNG okuyucusu indeksli PNG palet sınırlarını, eksik
  veya geçersiz `PLTE`/`tRNS` parçalarını ve geçerli 1/2/4/8 bit
  derinliklerini (dolgu bitleri, beş filtre ve Adam7 geçişleri dahil)
  doğrular. Motor API'si değişmediği için sürüm 1.43.0 olarak kaldı.
- RGB8 görüntülerde saydam renk, teslim ve animasyon kontrollerinde
  görünür sayılmaz. Kurallar aracı da bu saydamlığı piksel özetine katar.
- Beş stüdyo aracı PNG parça sırasını ortak okuyucuda doğrular.
  Yinelenen başlık ve kesintili görüntü verisi reddedilir. Piksel
  filtreleri ve RGB dönüşümü aynı örneklerle sınanır. Motor API'si
  değişmediği için sürüm 1.43.0 olarak kaldı.
- Stüdyo araçlarında PNG piksel verisinin açılması sınırlandı. Kesik
  ve fazladan sıkıştırılmış veri reddedilir. Sahne ve animasyon
  regresyonlarında adım süreleri isteğe bağlı olarak yazdırılabilir.
  Değişiklik araçlarla sınırlı olduğu için motor sürümü 1.43.0 kaldı.
- Gizmo, ergonomi ve çekmece doğrulama araçları artık bozuk proje ve
  görüntüleri reddeder. İki boyut da geçerse `--shots-dir` görüntülerini
  ve isteğe bağlı `--json-out` raporunu yazar. Motor API'si ve dosya
  biçimleri değişmediği için sürüm 1.43.0 olarak kaldı.

- **Temiz Linux/Windows paketleme, 47'li C23 SDK göçü ve geriye uyumluluk matrisi (#82 · Dalga 6 · D6.2):**
  `scripts/tuketici-kontrol.py` listesi `1.36.0`..`1.42.0` sürümlerini
  kapsayacak şekilde `47` eski tüketiciye genişletildi. `foundation_test.c`
  içine `check_legacy_compat_matrix_d62` ve `scripts/studyo-guncelleme.py`
  içine isteğe bağlı `--player` doğrulaması eklendi (`docs/PAKET_UYUMLULUK.md`).
  `scripts/gpu-paketi.py`, `.github/workflows/windows-gpu.yml` ve
  `docs/WINDOWS_GPU.md` içindeki Windows GPU test listesi
  `renderer.render_target` dahil `15` teste eşitlendi.
- **Çok türlü kanıt oyunları ve `mathot-player` test kancaları (Dalga 6 · D6.1):**
  Motor deposu dışında 2 sahneli `platformer-kanit` ve `topdown-kanit` kanıt
  oyunları kurularak GPU, ASan/LSan ve `oyun-paketle.py` Linux paketiyle
  doğrulandı (`docs/KANIT_OYUNLARI.md`). `apps/player/player.c` içine
  `studio_replay_init`, `active_layer_filter = -1`, `studio_estimate_memory_kb`,
  `--test-jump-at`, `--shot` ve `--test-right` için `input_map` sağ tuş
  beslemesi eklendi.
- **Büyük sahne ölçeklenebilirliği, etiket/katman arama ve görünüm eleme (#75 · Dalga 5 · D5.3):**
  O(1)/O(log N) `studio_node_meta_find_const`, `tag:`/`#`, `layer:`/`@` ve
  `locked:` Outliner sorguları, katman görünürlüğü/kilidi/solo şeridi ve
  çizim döngüsünde katman + görüş alanı (frustum) elemesi eklendi.
- **Canlı Profiler bellek/çizim, konsol nesne atlama ve `MtReplayLog` hata tekrarı (#83 · Dalga 5 · D5.2):**
  `Perf HUD` ve `Debug` sayfası canlı `Draws`/`Mem (KB)` değerlerini gösterir;
  `Output` konsol satırları `#id` nesnelerine tıklanarak atlar; `Rec`/`Replay`/
  `Exp Test` ile deterministik `.mtrply` kaydı ve `mathot-replay-test-v1`
  regresyon dosyası üretilir.
- **Kalıcı varlık kimliği taşıma, bağımlılık grafiği ve tek tıkla onarım (Dalga 5 · D5.1):**
  `project.meta` eşitlemesi taşınan dosyaları içerik özetiyle aynı `asset_id`
  altında sahne/animasyon/kural/UI genelinde otomatik yeniden bağlar;
  `Diagnostics` paneline `Refs`/`Broken` özeti ve `Repair All` eklendi.
  Ayrıca `game_ui.c` `-Wnull-character` uyarısı giderildi ve
  `cmake/Dependencies.cmake` içine 3 denemeli indirme yeniden denemesi eklendi.
- **C23 + `MtScriptVm` canlı hot-reload ve AI/yol bulma ajanları (Dalga 4 · D4.2):**
  `.ai` (`mathot-ai-v1`) çoklu ajan bankası (`Chase` A* duvar dolaşma,
  `Patrol` devriye, `Flee` kaçış), `Systems -> AI/Feel` içinde `+ AI`/`AI Mode`,
  turuncu A* yol çizimi ve `Systems -> C23` içinde `Init VM`/`Run VM`/`Watch`
  canlı yenileme desteği eklendi.
- **Kodsuz kural değişkenleri, koşullu sahne geçişi, FSM ve breakpoint (#78 · Dalga 4 · D4.1):**
  `StudioRule` içine `Set Var`, `If Scene` ve `FSM` eylemleri, 16 yuvalı
  `StudioVarBank` ve `Trace` açıkken satır başı `BP` duraklatma noktası
  eklendi; `.rules` v1 sağlama toplamı korunur.
- **Gerçek `MtI18n`, metin ölçeği ve tuş yeniden atama (#80 · Dalga 3 · D3.3):**
  `StudioGameUiBank` artık `MtI18n` ile `@anahtar` çevirilerini (`EN`/`TR`),
  `text_scale` ölçeklemesini ve `16:9`/`4:3`/`9:16` önizleme çerçevesini
  destekler; `Input` sayfası bağlı tuş adlarını ve `+ Act` düğmesini gösterir.
- **Görsel ses mikseri, ducking ve döngülü olay bağlantısı (#79 · Dalga 3 · D3.2):**
  `Audio` sayfasına 4 tıklanabilir veriyolu çubuğu (`Mst`/`Mus`/`SFX`/`UI`),
  anlık aktivite göstergesi, `Vol-`/`Vol+`, otomatik müzik kısma (`Duck`),
  olay şablonu seçimi ve `Loop` anahtarı eklendi.
- **Zaman çizelgesi olay işaretçileri ve milisaniye eşliği (Dalga 3 · D3.1):**
  `Timeline` araç çubuğuna `+ Evt` eklendi; `anim_events` `.timeline`
  dosyasına (`event|...`) atomik kaydedilir, Undo/Play yedeğine dahildir
  ve `studio_timeline_runtime_step` içinde oynatıcıyla birebir ms
  hassasiyetinde tetiklenir.
- **Play kipinde canlı fizik hata çizimi (Dalga 2 · D2.3):**
  Oynatma sırasında `Colliders` katmanı rol renkleri (Static yeşil,
  Dynamic camgöbeği/çarpışmada turuncu, Kinematic mor, Trigger altın),
  24 noktalı gerçek daire konturu, hız vektörü okları ve temas/normal
  işaretleriyle tek kez çizilir.
- **Süpürmeli CCD ve hazır karakter kontrolcüleri (Dalga 2 · D2.2):**
  `StudioCollider` içine `char_mode` (`Off`/`Platf`/`TopDn`), `move_speed`
  ve `ccd` eklendi; hızlı gövdelerde alt-adımlı duvar/karo tünelleme
  koruması, platformer/top-down hazır düğmeleri ve `Fr-`/`Fr+` sürtünme
  kontrolleri geldi. `.physics` ve `.mtprefab` eski satırlarıyla geriye
  uyumludur.
- **Tilemap stüdyosu ve tam chunk kırpma (#81 · Dalga 2 · D2.1):**
  `Auto Col` (su hariç otomatik çarpışma + A* yenileme + tek Undo),
  `Atlas` dokulu karo çizimi, tüm katmanlarda chunk kırpma ve 4 kenar
  auto-tile kabartması eklendi.
- **Canlı parçacık editörü ve 2D kamera ölü bölge/paralaks (#77 · Dalga 1 · D1.4):**
  `Particles` sekmesine `Preview` ve ince ayar düğmeleri (`Rate`/`Life`/
  `Spd`/`Grav`/`Size`), `Cam` sayfasına ölü bölge (`DZ -/+`), viewport
  ölü bölge çerçevesi ve seçili görseli bağlayan artan hızlı paralaks eklendi.
- **Tek-sayfa GPU atlas UV ve etkileşimli dilimleyici (#76 · Dalga 1 · D1.3):**
  Atlas kareleri artık tek `sheet_texture` üzerinden UV alt-bölgesiyle
  çizilip birleştirilir; `Animation -> Slice` paneli atomik yeniden
  dilimleme ve kararlı kare kimliği koruması sunar.
- **Gerçek GPU 2D ışık haritası ve post-process (Dalga 1 · D1.2):**
  Editör ve `mathot-player` artık 2D ışıkları `MtRenderTarget` +
  `MT_BLEND_MULTIPLY` ışık haritasında birleştirir; `GPU FX` düğmesi
  `post2d.frag` efektlerini (`Bloom` ve `CRT` dahil) yalnız oyun sahnesine
  uygular (`--test-lighting-gpu`).
- **Vulkan 2D render target, karışım ve post-process (Dalga 1 · D1.1):**
  `MtBlendMode` genişletildi (`MT_BLEND_MULTIPLY`, `MT_BLEND_PREMULTIPLIED`),
  ekran dışı 2D çizim hedefi (`MtRenderTarget`), bölge destekli GPU
  post-process (`MtPostProcess2`: vignette/sunset/night/sepia/noir/bloom/CRT)
  ve özel SPIR-V yükleme (`mt_renderer_post_shader`) eklendi.
  `tests/render_target.c` ve [dalga kuyruğu](docs/DALGA_KUYRUGU.md) eklendi.
- [#166](https://github.com/melihbaha/mathot/issues/166) `Rules` sekmesine
  temasta hedef nesneyi çalışma anında kaldıran `+ Collect` (`SR_ACT_COLLECT`)
  eylemi eklendi. Toplama adım sonunda uygulanır, katı çarpışmayı kapatır ve
  `restart` / `Stop` ile temiz geri yüklenir.
- [#165](https://github.com/melihbaha/mathot/issues/165) Oyun paketi
  editörün `.autosave` kurtarma kopyasını artık içermez. Editörün dışa aktarma
  yolu ve `scripts/oyun-paketle.py` aynı kuralı uygular.
- [#164](https://github.com/melihbaha/mathot/issues/164) `File > Delete
  Scene` başka bir sahnenin geçiş kuralının hedefi olan sahneyi silmez. Bozuk
  veya fazla uzun kural dosyası artık sessizce kısmen yüklenmez.
- [#163](https://github.com/melihbaha/mathot/issues/163) Kalan sahne
  açılamadığında veya başlangıç kaydı yazılamadığında etkin sahnenin
  dosyalarını kaybetmesine yol açan silme hatası giderildi.
- [#162](https://github.com/melihbaha/mathot/issues/162) Windows GPU
  paketi boyutlandırma ve sunum testlerini ayrı çalıştırır.
- [#161](https://github.com/melihbaha/mathot/issues/161) Proje sahnesi
  yeniden açıldığında kaydedilen tekli veya çoklu seçim geri gelir.
  [Seçim dosyası](docs/kararlar/002-secim.md) oyun paketine girmez.

- Editörde katman, nesne etiketi ve prefab bağlantı dizileri büyüyebilir.
  Eksik okunabilen bağlantılar ve adsız katmanların geri yüklenmesi düzeltildi.
  Döşeme ve kural geçmişi yalnız editörde ayrılır.
- Projeyle taşınan görev rehberleri ve çevrimdışı mimari denetimler eklendi.

- Ortak sahne çizimi ve oynatma kodu editör panellerinden ayrıldı.
  Sahne doğrulama ve önizlemede yinelenen taramalar azaltıldı.
  Geri alma değişmeyen blokları paylaşır. Outliner, kilitler ve çoklu
  seçim 256 nesnenin üstüne çıkabilir. Üst üste seçimde 64 sınırı kalktı.

- **Obsidian Dark**: Editör araçları tek üst sırada toplandı. Alt panel
  açılışta katlıdır. Etkin sekmeye tekrar tıklamak paneli katlar.
  Dönüşüm ve hizalama araçları çizgi ikonlarına geçti. Çizim sırası
  Inspector kapalıyken Outliner'da gösterilir.

- **Panel ayırıcıları ve temiz Content Drawer (#160, `1.44.0` aday birikimi):**
  - Üç panel ayırıcısı (Outliner, Inspector, alt panel) güvenli min/max
    sınırları (`152`/`204`/`154 px`, viewport `>= 320×180`, alt panel
    `>= 608 px`), `EW`/`NS` sistem imleci, odak/seçim/history korunumu,
    atomik `wbx` `console=0/1` kaydı, `NaN`/`Inf`/negatif/bozuk dosya
    reddi ve küçültme/geri yüklemede kullanıcı `panel_*` tercihlerinin
    korunmasıyla sağlamlaştırıldı.
  - Dar `152 px` Outliner'da 2 satır kırpmasız Tile bar, dar tuvalde
    (`320..379 px`) 2 satır yüzer gizmo/viewport kapsülü ve
    `assets/editor/` altında yalnız dağıtılan `editor-data/` ile
    bayt-bayt özdeş dahili dosyaların (ve yalnız bunları içeren
    klasörün) filtrelenmesi eklendi.
  - Yeni `--test-panels-160` ve `--test-panels-160-compact`
    ([layout_test.c](tests/studio/layout_test.c)) iki boyutta
    (`1360×824`, `960×660`) `clipped=0 overlap=0` ile doğrulandı
    (`build` `44/44`, `build-gpu` `46/46`).

- **Etkileşimli 2D Gizmo ve Camera Bounds (#159, `1.44.0` aday birikimi):**
  - Ortak çizim/hit geometrisi, HiDPI `SDL_GetWindowPixelDensity` ölçeği
    ve viewport kırpmalı 2D doğrudan dönüşüm gizmosu eklendi
    ([gizmo.h](apps/studio/gizmo.h), [gizmo.c](apps/studio/gizmo.c)):
    `W` Move (X/Y eksen okları, merkez serbest taşıma, Snap sırasında
    sabit off-grid eksen korunumu), `E` Rotate (mavi halka, açı yayı,
    15° snap ve canlı açı rozeti), `R` Scale (yerel X/Y ve orantılı 4
    köşe tutamacı, `0.1..1000.0` sınır).
  - Her sürükleme tam tek atomik undo/redo kaydı üretir; no-op geçmişe
    yazılmaz, `Esc`/sağ tık/odak kaybı başlangıç dönüşümlerini geri
    yükler. Parent + alt düğümler, çoklu seçim ve `PREFAB_OVR_POS` /
    `PREFAB_OVR_SCALE` işaretlemeleri desteklenir; düğüm/katman kilidi,
    `Play`, `hide_gizmo`, `Tile`/`Collision` aracı ve `Shift`/`Alt`/UI
    öncelikleri korunur.
  - Gerçek oyuncu kamerası (`960×600`, `zoom=60`, `16×10` dünya birimi,
    oran `1.6`) için yalnızca düzenleme kipinde çizilen `View -> Camera
    Bounds` çerçevesi eklendi.
  - Kısayol uyarlaması: çıplak `W`/`E`/`R` gizmo kipleri oldu;
    `Export Manifest` -> `Ctrl+E`, `+15°` döndürme -> `Ctrl+R` oldu
    (`Shift+R`, `Alt+R`, `Ctrl+Shift+R` korundu). İlgili testler
    ([diag_test.c](tests/studio/diag_test.c),
    [project_flow.c](apps/studio/project_flow.c)) güncellendi.
  - Yeni [gizmo_test.c](tests/studio/gizmo_test.c) ve
    [studyo-gizmo.py](tools/mathot_cli.py) iki boyutta (`1360×824`,
    `960×660`) ve yeni süreç kaydet/aç ile doğrulandı (`clipped=0`,
    `bounds_ratio=1.600`, `studyo-eslik.py` `state_diff=0`,
    `studyo-olcek.py` HiDPI `1×`/`2×` `error=0.00000 px`).

## 1.43.0 — 2026-12-27

`#154` (`ccaff60`, CI `52087807994` `8/8`) ve `#156` (`097fc4b`,
CI `52085492457` `8/8`) kapatıldı, yayın onayı verildi. Bu sürümün
CI, paket ve doğrulama bilgileri [GitHub Release](https://github.com/melihbaha/mathot/releases/tag/v1.43.0)
kaydında yer alır.

**Sürüm gerekçesi:** `#138`, `#141–#144` ve `#146–#155` birikiminde
geriye uyumlu yeni 2D editör, sprite/atlas animasyon, Obsidian Dark
tasarım sistemi, kabuk/panel/Content Drawer/Console yenilemesi, ergonomi,
birleşik oyun teslim doğrulaması, Linux GPU sanitizer yapılandırması ve
kare başı performans iyileştirmeleri eklendiği için 1.x politikasına göre
orta sürüm (`1.43.0`) artırıldı. 1.x C23 genel API ve tüm dosya
biçimleri korundu (API adları İngilizce, Doxygen Türkçe).

**Doğrulama ve açık sınırlar:** `#152` (`ac1ed45`, CI `52080512115`
`8/8`, ilk Windows Release HTTP retry), `#153` (`df37624`, CI
`52082119805` `8/8`), `#155` (`573e9a6`, CI `52084829257` `8/8`),
`#156` (`097fc4b`, CI `52085492457` `8/8`) ve `#154` (`ccaff60`, CI
`52087807994` `8/8`, `Rules` `+10 Score` kırpması) tamamlanıp
kapatıldı. `#154` iki boyutta doğrulandı (`44/44` çekirdek, `46/46`
Debug GPU, `73/73` Release X11, `#152` birleşik teslim zinciri
`tab=rules clipped=0`, `studyo-kurallar.py` iki boyut `all_types=4
overlap=0 clipped=0`, `studyo-cekmece.py`, `studyo-raf.py` Wayland
`4/4`). Son görseller: `/tmp/mathot-154-shots/rules-1360x824.png` ve
`/tmp/mathot-154-shots/rules-960x660.png`. Açık sınırlar: `#96`
kapsamında fiziksel Windows GPU, hoparlör/ses çıkışı ve dış insan
katılımcı oturumu (`#73`) sınanmadı.

- `scripts/studyo-windows.cmd` içinde `--test-anim-save` ve
  `--test-anim-reload` adımları `--test-rules` ile aynı `%run%`
  dizininde `editor_scene.mtscene` üzerine yazma korumasına (`save_current`,
  `!opened`) takılmaması için aynı yeni ayrı `%run%\anim` alt dizinine
  alındı; loglar `%run%` altında kaldı ve kayıt koruması değiştirilmedi
  (Windows GPU CI `52088674565`, #158).

- `apps/studio/frame_perf_test.c` `_WIN32` dalında `<psapi.h>`
  `<windows.h>` öncesinden sonrasına taşındı (`perf_test.c` sırası;
  Windows GPU CI `52088355883` `HANDLE`/`DWORD` hatası, #157).
  `CMakeLists.txt` değişikliği gerekmedi; `bash scripts/windows-gpu.sh`
  (`240/240`, `mathot-windows-gpu.zip`) ve Linux CTest (`build` `44/44`,
  `build-gpu` `46/46`) geçti.

- `Rules` sekmesinde `+10 Score` eylem etiketi kırpması (`65 px > 64 px`,
  `apps/studio/view.c` `rule_browser`) `th->space_xs` (`4 px`)
  sütun boşlukları, `trig_w = 50 px`, `act_w = 68 px` ve `detail_x =
  row_r.x + 152 px` düzeniyle giderildi (#154). `delivery_test.c` ve
  `scripts/studyo-teslim.py` sekme değiştirmeden gerçek `Rules`
  görünümünde `ui_clipped_count == 0` ve tıklama alanı çakışmasızlığını
  (`tab=rules rules_hits_ok=1 clipped=0`) doğrular; `rules_test.c` ve
  `scripts/studyo-kurallar.py` iki boyutta (`1360×824`, `960×660`) tüm
  4 kural türünü (`+10 Score` dahil) ve satır tıklama davranışını sınar.

- Çok nesneli ve çok animasyonlu 2D sahnede editör ve bağımsız oyuncu kare
  başı tahsis, draw ve süre ölçümü ile düşük riskli Vulkan/stüdyo
  iyileştirmeleri uygulandı (`573e9a6`, CI `52084829257` `8/8`, #155):
  [tests/alloc_probe.c](tests/alloc_probe.c),
  [src/game_runtime/frame_metrics.c](src/game_runtime/frame_metrics.c) ve
  [scripts/studyo-kare-olcum.py](scripts/studyo-kare-olcum.py) ile `128`
  nesne + `16` animasyon klibi (8 PNG + 8 Atlas; draw sayıları
  `1093`/`918`/`1059`/`138`) üzerinde önce/sonra ölçümü eklendi. Doku
  başına kalıcı `VkDescriptorSet` önbelleği (`256`'lık havuz parçaları ve
  `destroy_texture` geri iadesi), O(1) açık adresli doku tablosu, sürekli
  eşlenmiş (`MAPPED_BIT`) 2× büyüyen örnek arabelleği, `view.c` toplu
  sprite/çizgi gönderimi (aynı çizim sırası) ve `StudioAnimRuntime` O(1)
  `clip_index` / kimlik aralığı hızlı elemesiyle Mesa `llvmpipe` kare başı
  tahsisi `3298 -> 18` (-%99.5, oyuncu `428 -> 13`), NVIDIA Release CPU
  `p50` editör `5.56×`/`7.29×`, oynatma `8.55×` ve oyuncu `1.73×` iyileşti;
  `step`/`draw` tahsisi `0` (sunum `present` sürücü tahsisleri devam
  eder), tüm 4 kipte önce/sonra `PAE=0`, editör/oyuncu durum özeti
  birebir eşit (`0e4f1bc69e970917`, `score=110`), kapanışta `375/375`
  doku serbest bırakıldı ve [tests/sprites.c](tests/sprites.c)
  `check_descriptor_churn` (`300` doku) eklendi. 1.x C23 uyumu korundu,
  Bu iyileştirme 1.43.0 birikimine alındı.

- Linux C23 ASan/UBSan/LSan tam GPU doğrulaması sağlamlaştırıldı
  (`df37624`, CI `52082119805` `8/8`, #153):
  13 GPU testindeki LSan raporlarının motor dışı (`libX11`, Mesa ICD
  `dlclose` unmap, NVIDIA tescilli sürücü/D-Bus ve Wayland `libfontconfig`)
  olduğu bağımsız SDL3+Vulkan denemesiyle kanıtlandı; yalnızca Linux
  sanitizer GPU test hedefleri için [cmake/Sanitizer.cmake](cmake/Sanitizer.cmake),
  [tests/lsan_nodelete.c](tests/lsan_nodelete.c) ve dar
  [cmake/lsan.supp](cmake/lsan.supp) eklendi (`libmathot.a` ve normal
  derlemeler değişmedi). `src/ui/text.c`, `tests/studio/sprite_anim_test.c`
  ve `tests/studio/map_perf_test.c` içindeki kalan `-Wall -Wextra -Wpedantic`
  uyarıları giderildi.

- Temiz projeden bağımsız 2D oyun teslimi regresyonu (`ac1ed45`, CI
  `52080512115` `8/8`, ilk Windows Release HTTP retry, #152) iki pencere
  boyutunda PNG/Atlas klipleri, WAV ve kural kurulumu, ayrı süreçte yeniden
  açma, taşınan paketin 24 kare eşliği ve kayıt/eksik kaynak korumalarını
  otomatik doğrular.

- 2D editör seçme/çoğaltma/silme, koruma ve Snap/ızgara ergonomisi
  sağlamlaştırıldı (`2f1d63c`, CI `52027680445` `8/8`, #151): `node_locked` (düğüm ve katman kilidi) tüm
  seçim/hizalama/taşıma/silme yollarına bağlandı, oynatma sırasında
  ekleme/kural/çoğaltma/silme/taşıma/hizalama/undo/redo engellendi,
  `Undo`/`Redo` ve silme atomik sonraki sahne kopyasıyla geçmişe alındı
  ve `reconcile_selection` ile eski seçim sızıntısı giderildi.
  `snap_step_pos` ile negatif ve off-grid başlangıçlardan `0.25/0.5/1/2`
  ızgara adımlarına nudge/çoğaltma hizalaması eklendi; UTF-8 güvenli
  `Copy` adı kesmesi ve `autosave` korundu. Gerçek UI/klavye kabul testi
  ([ergonomy_test.c](tests/studio/ergonomy_test.c),
  [studyo-ergonomi.py](tools/mathot_cli.py); en fazla 2 PNG:
  `1360×824` ve `960×660`) eklendi.

- 2D editör alt paneli, Content Drawer, Console ve durum çubuğu Adım 3
  kapsamında yeniden yapılandırıldı (`2c97667`, CI `52025466484` `8/8`,
  #150): alt panel başlığında gerçek
  iki sekme (`Content Drawer` | `Console`; `F7`/`F11` mevcut davranışı
  korundu) kuruldu. `Content Drawer` 2 sütunlu düzene geçti: solda 6
  kategori (`All`, `Sprites`, `Audio`, `Animations`, `Effects`, `Rules`)
  ve gerçek klasör ağacı (`studio_refresh_folders`,
  `studio_asset_in_folder`, daralt/genişlet ve kaydırma), sağda arama
  kutusu ve düzenli çok satırlı kart ızgarası (kategori/klasör filtreleme,
  kaydırma, seçim, WAV önizleme ve sürükle-bırak). `Animations` tüm PNG ve
  Atlas düğmelerini `960×660` ve `1360×824` çözünürlüklerinde duyarlı
  satır akışı ve iç kaydırmayla taşmasız sunar; `Effects` ve `Rules`
  düzenleme işlevleri korundu. `Console` sekmesi `Output` ve tıklanabilir
  `Diagnostics` (`DIAG_JUMP`) alt görünümlerini birleştirir. Sade
  `Status Bar` solda bağlamsal ipucu/seçim, sağda fare/kamera koordinat
  ve yakınlaştırma/ızgara özeti gösterir (alt yardımcı export düğmesi
  yok). `mathot-editor` ve `mathot-player` hedeflerine `-Wformat=2`
  eklendi, tüm biçim dizgeleri sabit string literal olarak doğrulandı;
  gerçek kategori/klasör/arama/kart sürükle-bırak/Console testi ve iki
  boyut ekran görüntüsü yolu (`--test-drawer`, `--test-drawer-compact`,
  `scripts/studyo-cekmece.py`) eklendi.

- 2D editör üst kabuğu, viewport katmanı ve yan panelleri Adım 2 kapsamında
  yeniden yapılandırıldı (`33c1e70`, CI `52023362263` `8/8`, #149): ikinci `40 px` viewport üst şeridi
  kaldırılarak ince `Menu Bar` (sağda aktif proje/sahne bağlamı) ve tek
  `33 px` `Toolbar` (solda dosya/proje, geri/ileri ve araçlar; ortada renk
  kodlu `Play`/`Pause`/`Stop`; sağda sahne geçişi, `Snap`/`Grid` ve
  görünüm) kuruldu. Viewport üzerinde yalnız tek satır yarı saydam yüzer
  kapsül (`Speed`, tıklanabilir `Zoom`, `Gizmo`, `Grid`) bırakıldı;
  `Outliner` gerçek ağaç dal çizgileri ve açma/kapama oku (`TREE_TOGGLE`),
  `Inspector` ise 4 açılır kapanır kaydırılabilir kart (`Transform`,
  `Sprite`, `Animation`, `Rules`), eksen renkleri (`X` kırmızı, `Y` yeşil,
  `Rotation` mavi) ve dar/takaslı panel uyumluluğuyla güncellendi. `Export
  Manifest` ve `Package Game` `File`/`Tools` menülerine taşındı;
  `--test-shell` / `--test-shell-compact` ve `--test-theme` /
  `--test-theme-compact` iki boyutta genişletildi.

- 2D editör için merkezi Obsidian Dark tasarım sistemi (`StudioTheme`,
  `apps/studio/theme.h`/`theme.c`, `docs/UI_TASARIM_SISTEMI.md`)
  eklendi: tüm editör UI renkleri merkezi yapıya alındı (oyun sahnesi
  renkleri ve `mathot-player` eşliği korundu), `4/8/12 px` boşluk,
  `4/6 px` köşe yarıçapları, `16/14 px` tutarlı çizgi ikonları, sayısal
  hizalama, odak halkası + `2 px` sol vurgu çizgisi, `hover/active/disabled`
  durumları, `File/Edit/View/Tools/Help` menüleri, standart İngilizce editör
  UI metinleri (kısayollar yalnız menü sağında ve tooltip alanında) ve
  `--test-theme` / `--test-theme-compact` doğrulamaları eklendi (`a1cf303`,
  CI `52020243940` `8/8`, #148 Adım 1).

- `mathot-atlas-v1` atlas ve kararlı kare kimliği desteği eklendi
  (`STUDIO_ATLAS_MAX=16`, `STUDIO_ATLAS_MAX_FRAMES=256`, atomik
  atlas+PNG içe/yeniden içe aktarım, `mathot-anim-v2`
  `cframe|...|atlas|<atlas_path>|<frame_id>` biçimi, editör atlas
  kontrolleri ve bağımsız `mathot-player` ortak sabit adım çözümlemesi).
  `81d5e08` (CI `52016720604` `8/8`) ile kapatıldı; 1.x C23 kaynak
  uyumluluğu korundu, `VERSION` `1.42.0` kaldı (#147).

- Nesneye bağlı PNG sprite animasyonu eklendi (`16` klip × `16` kare,
  tür etiketli kare kaynağı `StudioAnimSourceKind`, `mathot-anim-v2`
  atomik kaydı, `mathot-anim-v1` okuma ve geri dönüş koruması, editör
  `+PNG`/`Bağla`/`PNG>` kontrolleri ve bağımsız `mathot-player` ortak
  sabit adım yürütmesi). 1.x C23 kaynak uyumluluğu korundu; sürüm
  yayımlanmamış birikim nedeniyle `1.42.0` kaldı (#146).

- Özel düzende `F11` kapatıldığında başlığın araçları örtmesi
  varsayılan `40 px` başlık payı korunarak düzeltildi (`--test-shell`,
  `--test-shell-compact` ve `scripts/studyo-duzen.py` geçti) (#144).

- Koyu tema kabuğu, `23 px` `Dosya`/`Düzen`/`Görünüm` menü çubuğu,
  `33 px` ikonlu araç çubuğu, merkezi oynatma kontrolleri, yarı saydam
  düzenleme kontrolleri (sağ sürükleme ve `1`/`2`/`0.5` hız), gizmo ve
  ızgara çizimi, `F9`/`F10` yan paneller, `F11` içerik alanı ve komut
  çalıştırmayan `F7` son altı durum iletisi günlüğü eklendi (#143).

- `Efekt` sekmesine parçacık ömrü, ses seviyesi ve HUD hizalamasını
  varsayılana (`500 ms`, `%80`, `Sol`, `Üst`) döndüren `Sıfırla`
  (`FX_RESET`) düğmesi eklendi (oynatmada gizlenir ve engellenir) (#142).

- `Anim` sekmesinde seçili kareyi silme (`Sil`, `ANIM_DELETE`;
  `anim_selected` ve oynatma sıfırlaması, `studio_dirty` tetiklemesi ve
  oynatma korumasıyla) eklendi. Kabul testleri tek `anim_limit` ile iki
  boyutta (`1360×824`, `960×660`) ve ayrı süreç yeniden açmayla
  genişletildi (`empty_reset=1`, `clean_dirty=1`, `play_guard=1`,
  `samples=18`); sürüm `1.42.0` kaldı (#141).

- `Kural` sekmesinde kural satırını aşağı taşıma (`v`, `RULE_MOVE_DOWN`;
  16 adımlı `RULE_UNDO` geçmişi ve oynatma korumasıyla) eklendi (#138).

## 1.42.0 — 2026-12-22

Geriye uyumlu 2D editör otomatik kayıt kurtarma şeridi (`Kurtar` /
`Yoksay`), tuvalde `Alt+Sol Tık` üst üste nesne seçimi, `Alt+R`/`Alt+B`/
`Alt+H`/`Alt+V` çoklu hizalama modları, `<sahne>.layers` içinde atomik
nesne kilidi kalıcılığı, `[` / `]` ızgara adım boyutu seçimi, Prefab'a
dön (`PREFAB_RESET` / `Ctrl+Shift+R`) / ayırma (`PREFAB_DETACH`) ve
çoklu seçimde toplu `H` / `Ctrl+L` eklendiği için 1.x sözleşmesine göre
orta sürüm artırıldı. 1.x C23 genel API ve tüm dosya biçimleri korundu.

Doğrulanan ortamlar: Fedora 45 (X11, fiziksel NVIDIA GeForce RTX 5070
Laptop GPU `620.85.02` + Mesa `llvmpipe`, sanal ses, CTest +
`studyo-teslim.py`), Windows Server 2022 (`windows-gpu.yml`, Mesa
`llvmpipe`, sanal ses, `studyo-windows.cmd` -> `WINDOWS_PROJECT_OK`) ve
GitHub Actions (`ubuntu-24.04` + `windows-2022`, debug/release/asan/ubsan/clang-tidy).
Açık sınırlar: fiziksel Windows GPU/hoparlör, dış insan kullanıcı oturumu
(#73) ve yeni 3B editör veri modeli/mimarisi kararı kullanıcı girdisi bekler.

- Çoklu seçimde `H` (tek geri alma adımında toplu gizleme/gösterme) ve
  `Ctrl+L` (seçili tüm nesneleri toplu kilitleme) eklendi (#137).

- Gerçek editörde Prefab'a bağlı seçili nesnede yerel değişiklikleri
  kaynak `.mtprefab` değerlerine döndüren `Prefab'a dön` (`PREFAB_RESET`
  / `Ctrl+Shift+R`, `Z`/`Y` geçmişi ve kopuk kaynak tanısıyla) ve
  bağlantıyı kaldıran `Ayır` (`PREFAB_DETACH`) eklendi (#136).

- Gerçek editörde `[` ve `]` kısayollarıyla ızgara adım boyutunu
  (`0.25`, `0.50`, `1.00`, `2.00` birim; `Shift+Ok` ve sürükleme
  hizalamasıyla uyumlu, `studio_dirty` tetiklemez) değiştirme eklendi (#135).

- Nesne kilitleri (`Ctrl+L` / `K`) mevcut `<sahne>.layers`
  (`mathot-layers-v1`) yan dosyasında geriye uyumlu `locked=<id>`
  satırlarıyla `studio_save_bundle` atomik paketine ve `studio_edit_hash`
  kirli durum özetine alınarak yeni süreçte kalıcı hâle getirildi (#134).

- Gerçek editörde çoklu hizalama `Alt+R` (sağa), `Alt+B` (alta), `Alt+H`
  (yatay merkez) ve `Alt+V` (dikey merkez) kısayollarıyla tamamlandı
  (tek geri alma adımı, kilitli nesne ve oynatma korumasıyla) (#133).

- Gerçek editörde tuvalde `Alt+Sol Tık` ile üst üste binen görünür
  nesneler arasında sırayla geçiş yapma (gizli nesne atlama, boş alanda
  seçim temizleme ve oynatma korumasıyla) eklendi (#132).

- Gerçek editörde proje veya sahne açılışında geçerli `.autosave`
  bulunduğunda tuvalin alt kenarında `Kurtar` / `Yoksay` kurtarma şeridi
  (`Z`/`Y` geri alma, oynatma koruması ve bozuk `.autosave` korumasıyla)
  eklendi (#131).

## 1.41.0 — 2026-12-22

Geriye uyumlu 2D editör performans HUD'u (`F1`), Prefab kaydetme,
yerleştirme, iki sahneli paylaşım/yayım ve atomik `.prefabs` kaydı,
seçime odaklama (`Shift+F`) ve canlı kural izleyici (`F4` / `İzle`)
eklendiği için 1.x sözleşmesine göre orta sürüm artırıldı. 1.x C23
genel API ve tüm dosya biçimleri korundu.

Doğrulanan ortamlar: Fedora 45 (X11 + başsız Mutter Wayland 1×/2×,
fiziksel NVIDIA GeForce RTX 5070 Laptop GPU `620.85.02` + Mesa `llvmpipe`,
sanal ses, 70/70 CTest), Windows Server 2022 (`windows-gpu.yml`, Mesa
`llvmpipe`, sanal ses, `studyo-windows.cmd` -> `WINDOWS_PROJECT_OK`) ve
GitHub Actions (`ubuntu-24.04` + `windows-2022`, debug/release/asan/ubsan/clang-tidy).
Açık sınırlar: fiziksel Windows GPU/hoparlör, dış insan kullanıcı oturumu
(#73) ve yeni 3B editör veri modeli/mimarisi kararı kullanıcı girdisi bekler.

- İki sahneli Prefab paylaşımı (`main.mtscene` + `scene2.mtscene`), boş
  sahnede/seçimsiz durumda Özellikler panelinden `+Prefab` ve `Yay`
  erişimi ile kopuk prefab yayımında `Tanı` sekmesinin otomatik açılıp
  tek tıkla (`DIAG_JUMP`) ilgili nesneye atlaması eklendi (#130).

- Gerçek editörde `F4` kısayolu ve `Kural` sekmesindeki `İzle` düğmesiyle
  canlı kural izleyici (son 8 kural tetiklemesinde adım numarası ve
  önce/sonra değer özeti, izleme açık/kapalı tam eşlik, `studio_dirty`
  tetiklemez) eklendi (#129).

- Editör kaydında `<sahne>.prefabs` yan dosyası `studio_save_bundle`
  atomik paketine (6. dosya) ve `studio_edit_hash` kirli durum özetine
  alındı; yazım engelinde önceki sahne dosyalarının geri alınması
  doğrulandı (#128).

- Editörde `Shift+F` kısayoluyla kamerayı tek veya çoklu seçili nesneye
  odaklama (uygun yakınlaştırmayla, oynatmada da çalışır ve tasarımı
  değiştirmez; `F` tüm sahneyi sıfırlamayı korur) eklendi (#127).

- Gerçek editörde Prefab bağlantılarının (`<sahne>.prefabs`) sahneyle
  kalıcı kaydedilmesi/yüklenmesi, yerel ad/ölçek/görsel değişikliklerinin
  `override_mask` ile korunması ve `Yay` (`PREFAB_SYNC` / `Ctrl+Shift+U`,
  `Z`/`Y` geri alma ve oynatma koruması uyumlu) ile sahneye yayılması
  eklendi (#126).

- Gerçek editörde seçili nesneyi `prefabs/<ad>.mtprefab` olarak kaydetme
  (`Prefab yaz` / `Ctrl+P`) ve sahneye yeni kimlikle yerleştirme
  (`+Prefab` / `Ctrl+Shift+P`, `Z`/`Y` geri alma ve oynatma koruması
  uyumlu) eklendi (#125).

- Editörde `F1` kısayoluyla tuval sağ üst köşesinde canlı kare süresi
  (ms), FPS ve nesne/varlık/kural sayısını gösteren performans HUD'u
  (oynatmada da çalışır, tasarımı değiştirmez) eklendi (#124).

## 1.40.0 — 2026-12-21

Geriye uyumlu 2D editör çoklu seçim, kutu seçimi, toplu sürükleme,
hizalama, nesne kilitleme, kural kaynağı değiştirme, panel kenar takası
ve 3B `render3` Z-buffer/PBR kalite testi eklendiği için 1.x sözleşmesine
göre orta sürüm artırıldı. 1.x C23 genel API ve tüm dosya biçimleri
korundu.

Doğrulanan ortamlar: Fedora 45 (X11 + başsız Mutter Wayland 1×/2×,
Vulkan `llvmpipe`, sanal ses, 44/44 CTest), Windows 10 19044.7943 sanal
makinesi (Mesa 26.3.2 `llvmpipe`, sanal ses, `studyo-windows.cmd` ->
`WINDOWS_PROJECT_OK`) ve GitHub Actions (`ubuntu-24.04` + `windows-2022`
debug/release/asan/ubsan/clang-tidy ve `windows-gpu.yml` `50875231313`).
Açık sınırlar: fiziksel GPU/hoparlör, dış insan kullanıcı oturumu (#73)
ve yeni 3B veri modeli/mimarisi kararı kullanıcı girdisi bekler.

- Mevcut `render3` modülüyle çizim sırasından bağımsız Z-buffer derinlik
  örtüşmesi ve yönlü PBR aydınlatma kalite testi (`render3.render3_quality`)
  eklendi (#123).

- `F12` kısayoluyla sol (Sahne ağacı) ve sağ (Özellikler) panelleri
  kenarlar arasında takas etme, `mathot-layout-v1` içinde geriye uyumlu
  `swap=0|1` satırıyla saklama ve `F8` ile sıfırlama eklendi (#122).

- Sahne ağacında kilit düğmesi (`LOCK_NODE`, `K`) ve `Ctrl+L` kısayoluyla
  nesne kilitleme/kilidi açma (taşıma, döndürme, sıfırlama, silme ve
  çoklu seçim korumalı) eklendi (#121).

- Tuvalde boş alandan sürükleyerek kutuyla çoklu seçim, çoklu seçili
  nesneleri fareyle birlikte sürükleme ve `Alt+L` (sol) / `Alt+T` (üst)
  hizalama kısayolları (`Z`/`Y` geri alma ve kaydetme uyumlu) eklendi (#120).

- `Kural` sekmesinde hareket ve temas satırlarına kaynak nesneyi doğrudan
  değiştiren `Kaynak` (`RULE_NEXT_SOURCE`) düğmesi (`RULE_UNDO` geri alma
  ve eksik kaynak onarımı uyumlu) eklendi (#119).

- Gerçek editörde `Ctrl+A` ve `Shift+Tık` ile çoklu nesne seçimi,
  sahne ağacı ve tuvalde çoklu seçim vurgusu, `Shift+Ok` ile tek adımda
  toplu taşıma ve `Delete` ile tek adımda toplu silme (`Ctrl+Z`/`Ctrl+Y`
  ve kaydetme uyumlu) eklendi (#118).

## 1.39.0 — 2026-12-21

Geriye uyumlu 2D editör hata göstergeleri, eksik görsel onarımı,
boşluk/Türkçe yol dağıtım doğrulaması ve 3B GLB 2.0 hiyerarşi testi
eklendiği için 1.x sözleşmesine göre orta sürüm artırıldı. 1.x C23
genel API ve tüm dosya biçimleri korundu.

Doğrulanan ortamlar: Fedora 45 (X11 + başsız Mutter Wayland, Vulkan
`llvmpipe`, sanal ses), Windows 10 19044.7943 sanal makinesi (Mesa
26.3.2 `llvmpipe`, Vulkan 1.4.363, sanal ses) ve GitHub Actions
(`ubuntu-24.04` + `windows-2022`, debug/release/asan/ubsan/clang-tidy).
Açık sınırlar: fiziksel GPU/hoparlör ve dış insan kullanıcı oturumu
(#73) ayrı doğrulama bekler.

- Özellikler panelinde eksik veya bozuk görsel bağlantısı için `[!]`
  uyarısı ve tek tıkla `Yeniden bağla` düğmesi (`Ctrl+Z`/`Ctrl+Y` ve
  kaydetme uyumlu) eklendi (#116).

- Mevcut `scene3` modülüyle 3B düğüm hiyerarşisi ve glTF 2.0 `.glb`
  inceleme testi (`core3d.scene3_glb`) eklendi (#115).

- `Kural` sekmesinde eksik kaynak, eksik hedef veya eksik WAV dosyası
  olan satırlarda renk dışı `[!]` uyarısı gösterilir (#114).

- Boşluk ve Türkçe karakter içeren dizine taşınan iki sahneli bağımsız
  oyun paketi Linux ve Windows 10 VM üzerinde doğrulandı (#113).

## 1.38.0 — 2026-12-21

Geriye uyumlu 2D editör üretim kısayolları ve iki sahneli bağımsız
paketleme doğrulaması eklendiği için 1.x sözleşmesine göre orta sürüm
artırıldı. 1.x C23 genel API ve tüm dosya biçimleri korundu.

Doğrulanan ortamlar: Fedora 45 (X11 + başsız Mutter Wayland, Vulkan
`llvmpipe`, sanal ses), Windows 10 19044.7943 sanal makinesi (Mesa
26.3.2 `llvmpipe`, Vulkan 1.4.363, sanal ses) ve GitHub Actions
(`ubuntu-24.04` + `windows-2022`, debug/release/asan/ubsan/clang-tidy).
Açık sınırlar: fiziksel GPU/hoparlör ve dış insan kullanıcı oturumu
(#73) ayrı doğrulama bekler.

- Seçili nesnenin dönüş açısını ve ölçeğini `0` tuşuyla sıfırlama
  (`Ctrl+Z`/`Ctrl+Y` ve kaydetme uyumlu) eklendi (#112).

- Seçili nesne için `H` görünürlük açma/kapama ve `R` / `Shift+R` ±15°
  döndürme kısayolları (`Ctrl+Z`/`Ctrl+Y` ve kaydetme uyumlu) eklendi (#111).

- Boş projeden iki sahneli ve alt klasör varlıklı oyunun editörden tek
  tıkla paketlenip temiz dizine taşınması ve bağımsız oyuncuda ikinci
  sahneye geçişi doğrulandı (#110).

- Seçili nesnenin sahne içi çizim sırasını `Alt+Yukarı` / `Alt+Aşağı`
  kısayollarıyla öne veya arkaya alma (`Ctrl+Z`/`Ctrl+Y` ve kaydetme
  uyumlu) eklendi (#109).

- Seçili nesneyi `Ctrl+D` veya Özellikler panelindeki `2×` düğmesiyle
  yeni benzersiz kimlikle çoğaltma (`Ctrl+Z`/`Ctrl+Y` ve kaydetme
  korumasıyla uyumlu) eklendi (#108).

## 1.37.0 — 2026-12-21

Geriye uyumlu 2D editör üretim özellikleri ve 3B doğrulama testi
eklendiği için 1.x sözleşmesine göre orta sürüm artırıldı. 1.x C23 genel
API ve tüm dosya biçimleri korundu.

Doğrulanan ortamlar: Fedora 45 (X11 + başsız Mutter Wayland, Vulkan
`llvmpipe`, sanal ses), Windows 10 19044.7943 sanal makinesi (Mesa
26.3.2 `llvmpipe`, Vulkan 1.4.363, sanal ses) ve GitHub Actions
(`ubuntu-24.04` + `windows-2022`, debug/release/asan/ubsan/clang-tidy).
Açık sınırlar: fiziksel GPU/hoparlör ve dış insan kullanıcı oturumu
(#73) ayrı doğrulama bekler.

- Sol (`F9`), sağ (`F10`) ve alt (`F11`) panelleri gizleyip geri getirme
  ve `mathot-layout-v1` dosyasında geriye uyumlu saklama eklendi (#107).

- Alt varlık rafına gerçek zamanlı ad/yol araması, `assets/` alt klasör
  taraması ve aynı adlı varlıklarda göreli yol gösterimi eklendi (#106).

- `SR_ACT_SWITCH_SCENE` kuralı proje içi sahnelere (`scenes/*.mtscene`)
  hem editör `Oynat` önizlemesinde (`Durdur` geri yüklemeli) hem de
  bağımsız `mathot-player` çalıştırıcısında geçiş yapar (#105).

- Proje içi çoklu sahne oluşturma (`+Sahne`) ve kirli değişiklik
  korumalı sahne geçişi (`Sahne>`) eklendi (#104).

- Kural listesinde satır yukarı taşıma (`^`) ve 16 adımlı geri alma
  (`Geri al`) eklendi (#103).

- Mevcut `math3`/`scene3`/`physics3` modülleriyle 3B ışınla seçme,
  taşıma, geri alma ve kamera yakınlaştırma/döndürme testi (`core3d.pick3d`)
  eklendi (#102).

- Sahne ağacına gerçek zamanlı ad araması (`Ctrl+F`) ve temizleme (`×`,
  `Esc`) eklendi (#101).

- Sağ panelden tek tıkla atomik bağımsız oyun paketleme (`Oyunu paketle`,
  saf C23 + SDL3) eklendi (#100).

- Kural satırlarında hedef nesne (`Hedef`), ses dosyası (`Ses`) ve tekil
  silme (`×`) düzenlemesi eklendi (#99).

- Sol, sağ ve alt panel ayırıcıları fareyle sürüklenip kaydedilebilir
  hale getirildi (#98).

- Alt varlık rafındaki bırakma ipucu geniş/dar pencere ve `%100`/`%200`
  ölçeklerinde sekmelerle çakışmayacak biçimde düzenlendi (#97).

- 5 dosyalı sahne kaydı iki aşamalı atomik taşıma, `.bak` yedeği ve geri
  alma korumasıyla güçlendirildi (#95).

- Animasyon ve efekt değişiklikleri kapanışta ve proje geçişinde korunur.
  Bozuk ayar dosyaları reddedilir. Eski projeler önceki sahnenin
  ayarlarını devralmaz (#94).

- Yalnız karo veya çarpışma hücresi düzenlenince kapanışta ve proje
  değişiminde kaydetme uyarısı çıkar. Aynı hücreyi tekrar boyamak
  geçmişe gereksiz adım eklemez (#93).

- Önizleme ve bağımsız oyun geçen süreyi aynı sabit adımlarla işler.
  Düşük kare hızında hareket ve zamanlayıcılar birlikte ilerler (#92).

- Kural sekmesinden hareket hızı ve sahne geçiş süresi değiştirilebilir (#91).

- Kural sekmesinden hedefe temasta 10 puan veren kalıcı kural eklenebilir.
  Dört satır görünür ve uzun listelerde ileri geri gezinilebilir (#90).

- Proje kurallarını ekleme ve temizleme işlemleri kapatma ve proje
  değişiminde kaydetme uyarısı verir. Başarısız kural kaydı düzenlemeyi açık tutar (#88).

- Özellikler paneli toplam kural sayısını, proje ve yerleşik kural sayılarını ayrı gösteriyor (#87).

- Bağımsız oynatıcı kaydedilen proje kurallarını her adımda çalıştırıyor.
  Önizleme ve duraklatılmış tek adım aynı yürütmeyi kullanıyor (#86).

- Linux Apps paketlemesi bağımsız oynatıcı eksikse veya çalıştırılamıyorsa hata veriyor (#85).

- Linux Apps başlatıcısı göreli proje yollarını komutun çalıştırıldığı dizinde çözüyor (#84).

## 1.36.0 — 2026-12-20

#61 Tuvalde seçim ve dar yerleşim düzeltildi. #62 Türkçe 2D
çalışma alanı, örnek sahne ve Linux başlatıcısı eklendi. #41 PNG ve WAV
rafı ile görsel bağlantısı kayıt turu Fedora üzerinde sınandı.
[Kullanım ve sınırlar](apps/studio/README.md).

#58 Sahne kaydında mevcut geçici dosyalar korunur. #59 Yeniden açılan
sahnede eklenen düğüm boş bir kimlik alır. #60 Yönlendirme hesapları
aşırı büyük ve küçük değerlerde sınanır. Yeni genel çağrılar nedeniyle
orta sürüm artırıldı.

2D özerk ajan yönlendirme davranışları (`include/mathot/steering.h`:
`mt_steer2_seek`, `mt_steer2_flee`, `mt_steer2_arrive`,
`mt_steer2_separation`, `mt_steer2_integrate`) eklendi. 1.x genel API
sözleşmesi korundu.

## 1.35.0 — 2026-12-20

Sabit kapasiteli yapay zekâ davranış ağacı (`include/mathot/behavior.h`:
`MtBtTree`, `MT_BT_LEAF`, `MT_BT_SEQUENCE`, `MT_BT_SELECTOR`,
`MT_BT_INVERTER`, `mt_bt_init`, `mt_bt_add_leaf`, `mt_bt_add_composite`,
`mt_bt_attach`, `mt_bt_set_root`, `mt_bt_tick`) eklendi. 1.x genel API
sözleşmesi korundu.

## 1.34.0 — 2026-12-20

Sabit kapasiteli deterministik zamanlayıcı çizelgeleyici (`MtTimerScheduler`:
`mt_timer_scheduler_init`, `mt_timer_scheduler_add`,
`mt_timer_scheduler_cancel`, `mt_timer_scheduler_step`) ve bekleme süresi
sayacı (`MtCooldown`: `mt_cooldown_init`, `mt_cooldown_ready`,
`mt_cooldown_trigger`, `mt_cooldown_step`, `include/mathot/timers.h`) eklendi.
1.x genel API sözleşmesi korundu.

## 1.33.0 — 2026-12-20

Kuşaklı (generational) tutamaç havuzu (`MtHandlePool`: `mt_handle_pool_init`,
`mt_handle_pool_alloc`, `mt_handle_pool_valid`, `mt_handle_pool_free`) ve
sabit tamponlu hizalı doğrusal arena tahsisçisi (`MtArena`: `mt_arena_init`,
`mt_arena_alloc`, `mt_arena_reset`, `include/mathot/pool.h`) eklendi. 1.x
genel API sözleşmesi korundu.

## 1.32.0 — 2026-12-20

PCG32 tabanlı deterministik rastgele sayı üreteci (`MtRng`: `mt_rng_seed`,
`mt_rng_u32`, `mt_rng_unit`, `mt_rng_range_i32`, `mt_rng_range_f32`),
ağırlıklı seçim (`mt_rng_weighted_index`) ve Fisher-Yates karıştırma
(`mt_rng_shuffle_u32`, `include/mathot/rng.h`) eklendi. 1.x genel API
sözleşmesi korundu.

## 1.31.0 — 2026-12-20

Sabit kapasiteli pub/sub olay veri yolu (`MtEventBus`: `mt_event_bus_init`,
`mt_event_bus_subscribe`, `mt_event_bus_publish`, `mt_event_bus_dispatch`) ve
deterministik sonlu durum makinesi (`MtFsm`: `mt_fsm_init`,
`mt_fsm_add_transition`, `mt_fsm_trigger`, `include/mathot/events.h`) eklendi.
1.x genel API sözleşmesi korundu.

## 1.30.0 — 2026-12-20

2D kübik Bézier (`mt_bezier2_eval`, `mt_bezier2_tangent`), 2D/3D Catmull-Rom
eğrileri (`mt_catmull_rom2_eval`, `mt_catmull_rom3_eval`) ve sabit hızlı yay
uzunluğu parametreli 2D yol takipçisi (`MtPath2`, `mt_path2_init`,
`mt_path2_sample_distance`, `include/mathot/spline.h`) eklendi. 1.x genel API
sözleşmesi korundu.

## 1.29.0 — 2026-12-20

Sabit kapasiteli, dinamik bellek ayırmayan 2D uzamsal hash ızgarası
(`include/mathot/spatial2.h`: `MtSpatialGrid2`, `mt_spatial2_init`,
`mt_spatial2_clear`, `mt_spatial2_insert`, `mt_spatial2_query`) eklendi.
Çoklu hücreye yayılan öğeler alan sorgusunda tekilleştirilerek döner.
1.x genel API sözleşmesi korundu.

## 1.28.0 — 2026-12-20

2D fizik genişletmeleri (`include/mathot/physics2_ext.h`) eklendi:
32-bit çarpışma katmanı/maske filtreleme (`mt_layers_match`), Enter/Stay/Exit
tetikleyici bölgeleri (`MtTriggerZone2`, `mt_trigger2_init`,
`mt_trigger2_update`) ve daire-doğru parçası çarpışma sorgusu
(`mt_collide_circle_segment2`). 1.x genel API sözleşmesi korundu.

## 1.27.0 — 2026-12-20

Deterministik 2D değer gürültüsü (`mt_noise_value2`), çok katmanlı fBm
(`mt_noise_fbm2`) ve prosedürel RGBA8 doku üreticileri (`mt_proc_tex_checker`,
`mt_proc_tex_noise`, `include/mathot/noise.h`) eklendi. 1.x genel API
sözleşmesi korundu.

## 1.26.0 — 2026-12-20

Yumuşatma (easing) ve değer animasyonu (`tween.h`: 12 standart easing eğrisi,
tek seferlik/döngülü/ping-pong `MtTween`) ile yumuşak hedef takipli ve
travma tabanlı kamera sarsıntılı 2D kamera kontrolörü (`MtCameraRig2`)
eklendi. 1.x genel API sözleşmesi korundu.

## 1.25.0 — 2026-12-20

3B yörünge kamerası kontrolörü (`MtOrbitCamera3`: `mt_orbit_camera3_rotate`,
`mt_orbit_camera3_zoom`, `mt_orbit_camera3_to_camera`) ile 3B sahne grafiği
çizicileri (`mt_render3_draw_scene` CPU ve `mt_renderer_scene3` GPU Vulkan)
eklendi. `mathot-cube3d` artık fareyle döndürülen yörünge kamerası ve üst-alt
hiyerarşili 3B sahne grafiği kullanır. 1.x genel API sözleşmesi korundu.

## 1.24.0 — 2026-12-20

Donanım Vulkan 1.3 GPU derinlik arabelleği (`VK_FORMAT_D32_SFLOAT` Z-Buffer)
eklendi. `mt_renderer_mesh3` çoklu 3B nesneler arasında gerçek GPU derinlik
testi (`VK_COMPARE_OP_LESS_OR_EQUAL`) ve `[0, 1]` Vulkan Z projeksiyonu
uygular; `mathot-cube3d` dönen gezegen ve yörünge uydusuyla derinlik
sıralamasını sergiler. 1.x genel API sözleşmesi korundu.

## 1.23.0 — 2026-12-20

Donanım hızlandırmalı Vulkan 1.3 3B PBR grafik hattı (`mt_renderer_mesh3`,
`src/renderer/vulkan/mesh3.c`) eklendi. `mesh3d.vert` ve `mesh3d.frag`
SPIR-V shader'ları 112 bayt push constant, VMA vertex/index arabelleği ve
arka yüz budamasıyla doğrudan GPU üzerinde 3B ağları çizer; `mathot-cube3d`
tam GPU 3B PBR sunumuna geçirildi. 1.x genel API sözleşmesi korundu.

## 1.22.0 — 2026-12-20

`mathot-editor v3` kullanılabilirlik güncellemesi (`mt_editor_app_pan` ile
sağ tık kamera kaydırma, `MT_ECMD_LOAD_SCENE` ile `L` tuşundan sahne yükleme,
sağ panelde canlı kural ve puan göstergesi) ile ikinci oynanabilir 2D örnek
oyun (`mathot-arcade`, `examples/arcade.c`: Star Hopper 2D — `physics2`,
`particles2`, `ui` ve Vulkan 1.3) eklendi. 1.x genel API sözleşmesi korundu.

## 1.21.0 — 2026-12-20

glTF 2.0 `.glb` 3B üçgen ağı yazma/yükleme (`gltf_mesh.h`), Vulkan 1.3 için
`glslc` ile SPIR-V'e derlenen 3B PBR shader'lar (`shaders/mesh3d.vert`,
`shaders/mesh3d.frag`) ve son kullanıcı çalıştırılabilir uygulama paketleme
betiği (`scripts/paketle-uygulamalar.sh`) eklendi. 1.x genel API sözleşmesi
korundu.

## 1.20.0 — 2026-12-20

Görsel 2D editör stüdyo özellikleri (`mathot-editor v2`, `editor_app.h`)
eklendi: viewport üzerinde karo ve çarpışma boyama fırçaları
(`mt_editor_app_set_tool`, `mt_editor_app_paint_at`), kodsuz davranış kuralı
ekleme ve canlı önizlemede yürütme (`mt_editor_app_add_rule`), düğüm ince
ayarı (`mt_editor_app_nudge`) ve tek tıkla dağıtım manifesti dışa aktarma
(`MT_ECMD_EXPORT_MANIFEST`). 1.x genel API sözleşmesi korundu.

## 1.19.0 — 2026-12-20

3B çizim hattı (`render3.h`) ve Vulkan 3B PBR küp demosu (`mathot-cube3d`,
`examples/cube3d.c`) eklendi. Hazır birim küp ağı (`mt_mesh3_unit_cube`),
yönlü PBR yüzey gölgeleme (`mt_pbr_shade`), arka yüz budaması ve Z-buffer
derinlik testiyle 3B sahne çizimi (`mt_render3_clear`, `mt_render3_draw_mesh`)
sağlanır. 1.x genel API sözleşmesi korundu.

## 1.18.0 — 2026-12-20

Görsel 2D editör masaüstü uygulaması (`mathot-editor`) ve grafikten bağımsız
oturum API'si (`editor_app.h`) eklendi. Araç çubuğu (`+ Nesne`, `Geri Al`,
`Yinele`, `Izgara`, `Oynat/Durdur`, `Kaydet`), sol sahne hiyerarşisi, orta 2D
viewport (fareyle seçim, sürükleme, ızgara hizalama, yakınlaştırma) ve sağ
özellikler (Inspector) paneli SDL3 + Vulkan üzerinde çalışır. 1.x genel API
sözleşmesi korundu.

## 1.17.0 — 2026-12-20

Uzun vadeli plan Aşama 12 tamamlandı: `audio_dsp.h` (3B/2D mesafe zayıflama,
sabit güç stereo panning, mikser veri yolu kazancı ve alçak geçiren DSP
filtresi), `i18n.h` (UTF-8 çalışma zamanı çoklu dil tablosu ve çoğul seçimi)
ile `accessibility.h` (metin ölçekleme, azaltılmış hareket, yüksek karşıtlık
ve renk körlüğü uyarlaması) eklendi. Uzun vadeli geliştirme planının tüm 12
aşaması (`v1.10.0–v1.17.0`) tamamlandı. 1.x genel API sözleşmesi korundu.

## 1.16.0 — 2026-12-20

Uzun vadeli plan Aşama 11 tamamlandı: 3B çekirdek modülleri `math3.h`
(3B vektör, dörtlü/quaternion, 4x4 matris, perspektif kamera ve frustum
budaması), `physics3.h` (3B AABB/küre çarpışma ve 3B ışın izleme) ile
`scene3.h` (3B düğüm hiyerarşisi, PBR malzeme ve glTF 2.0 `.glb` başlık/JSON
doğrulaması) eklendi. 1.x genel API sözleşmesi korundu.

## 1.15.0 — 2026-12-20

Uzun vadeli plan Aşama 9–10 tamamlandı: `script_vm.h` (adım sınırlı yığın
tabanlı baytkod sanal makinesi ve içerik özeti tabanlı hot-reload) ile
`net_replay.h` (deterministik girdi kaydı/tekrar oynatma, anlık görüntü
enterpolasyonu ve gecikme/paket kaybı ağ benzetimi) eklendi. 1.x genel API
sözleşmesi korundu.

## 1.14.0 — 2026-12-20

Uzun vadeli plan Aşama 7–8 tamamlandı: `graphics2_adv.h` (2D noktasal
ışık/gölge görüş hattı, 2D iskelet hiyerarşisi ve poz karışımı, renk
etiketi destekli UTF-8 zengin metin satır kırma) ile `ai_physics2.h` (2D
AABB ışın izleme, döndürülmüş OBB SAT çarpışma, karo haritasında A* yol
bulma ve davranış ağacı birleştiricileri) eklendi. 1.x genel API sözleşmesi
korundu.

## 1.13.0 — 2026-12-20

#51, #52, #53, #54, #55, #56, #57 Editör Aşama 5–6 (kodsuz görsel
davranış kural motoru, girdi/temas/zamanlayıcı olayları, otomatik kayıt ve
kurtarma ile dağıtım manifesti) `editor_logic.h` ile eklendi. Görsel 2D
editör çekirdeğinin tüm altı aşaması (`#38–#57`) tamamlandı. 1.x genel API
sözleşmesi korundu.

## 1.12.0 — 2026-12-20

#45, #46, #47, #48, #49, #50 Editör Aşama 3–4 (izole oynatılabilir
önizleme, nesne/varlık kaynaklı tanı raporu, animasyon zaman çizelgesi ve
karo boyama/çarpışma tuvali) `editor_runtime.h` ile eklendi. 1.x genel API
sözleşmesi korundu.

## 1.11.0 — 2026-12-20

#41, #42, #43, #44 Editör Aşama 2 (görsel sahne düzenleme çekirdeği)
tamamlandı. `editor_tools.h` ile varlık sağlık denetimi ve yeniden bağlama,
kamera tabanlı üstten alta nesne seçimi, döngü korumalı hiyerarşi
düzenleme, ızgara hizalama ve sürükleme birleştirmeli geri al/yinele
(`MtEditorHistory`) eklendi. 1.x genel API sözleşmesi korundu.

## 1.10.0 — 2026-12-20

#38, #39, #40 Editör Aşama 1 (proje ve sürümlü sahne dosyaları) ile
[uzun vadeli geliştirme planı](docs/ROADMAP.md) tamamlandı.
`editor_project.h` (UTF-8 Türkçe yol, klasör taşıma, dolu klasör koruması)
ve `editor_scene.h` (atomik yazma, FNV-1a bütünlük, bilinmeyen sürüm ve
yinelenen kimlik koruması) 1.x genel API sözleşmesini koruyarak eklendi;
orta sürüm artırıldı.

## 1.9.0 — 2026-12-20

#37 İkinci dönem (1.x) kararlılık doğrulaması tamamlandı. Tüm 1.x
modüllerini 10.000 kare boyunca birlikte çalıştıran uzun süreli kararlılık
testi (`stability.soak`) ve [kararlılık matrisi](docs/KARARLILIK.md)
eklendi. Temiz kurulum, 0.5.0–1.8.0 tüketici geçişleri, ASan/UBSan,
Linux/Windows CI ve Yörünge Lab oyun senaryoları doğrulandı. 1.x genel API
sözleşmesi korundu.

## 1.8.0 — 2026-12-20

#36 Karma 2D oyun iş yükü için tekrarlanabilir profilleme testi
(`perf.benchmark`) eklendi ve `mt_body2_advance` / `mt_body2_step` içindeki
tekrarlı engel doğrulaması ile ayrık AABB kontrolü iyileştirildi. Aynı
Release ortamında medyan kare süresi 173,31 µs'den 27,54 µs'ye düştü,
deterministik durum özeti (`3d838767a889d2f2`) ve 1.x genel API sözleşmesi
birebir korundu. Ölçüm kapsamı genişlediği için orta sürüm artırıldı.

## 1.7.0 — 2026-12-20

#35 Sürümlü ve FNV-1a bütünlük doğrulamalı kayıt/ayar deposu (`MtSave`,
`MtSaveType`, `MtSaveValue`, `mt_save_create`, `mt_save_destroy`,
`mt_save_set`, `mt_save_get_*`, `mt_save_write_file`, `mt_save_read_file`)
ile oyun kumandası bağlama, ayırma, düğme eşleme ve klavye ile birlikte
çalışma (`MtGamepadButton`, `MtGamepadEvent`, `MtGamepadDisconnect`,
`mt_input_bind_gamepad`, `mt_input_gamepad_connect`,
`mt_input_gamepad_disconnect`, `mt_input_gamepad_connected`,
`mt_input_push_gamepad`) eklendi. 1.x genel API sözleşmesi korunduğu için
orta sürüm artırıldı.

## 1.6.0 — 2026-12-20

#34 Arayüz odak geçişi, devre dışı denetim atlama, işaretçi etkileşimi ve
ölçeklenebilir denetim alanı (`MtUiWidget`, `MtUiFocus`, `MtUiEvent`,
`MT_UI_NO_FOCUS`, `mt_ui_focus_step`, `mt_ui_pointer_hit`,
`mt_ui_control_rect`) eklendi. 1.x genel API sözleşmesi korunduğu için
orta sürüm artırıldı. Odak geçişi, etkinleştirme, devre dışı denetimler ve
farklı ölçeklerde yazı ile etkileşim alanları doğrulandı.

## 1.5.0 — 2026-12-20

#33 Sabit kapasiteli, deterministik 2D parçacık havuzu (`MtParticlePool2`,
`MtParticleConfig`, `MtParticle2`, `MtEmitter2`, `MtParticleStats`,
`mt_particles2_create`, `mt_particles2_destroy`, `mt_particles2_clear`,
`mt_particles2_burst`, `mt_particles2_step`, `mt_particles2_stats`,
`mt_particles2_items`, `mt_particles2_live_bytes`) eklendi. 1.x genel API
sözleşmesi korunduğu için orta sürüm artırıldı. Sabit başlangıç
koşullarında üretim, hareket, ömür bitişi, kapasite sınırı ve sahne
kapanışında sıfır bellek kalıntısı doğrulandı.

## 1.4.0 — 2026-12-20

#32 Dünya koordinatlı 2D karo haritası (`MtTilemap2`, `MtTileCoord`,
`MtTileBounds`, `mt_tilemap_validate`, `mt_tilemap_world_to_cell`,
`mt_tilemap_cell_to_world`, `mt_tilemap_cell_bounds`, `mt_tilemap_get`,
`mt_tilemap_visible_bounds` ve grafik açıkken `mt_renderer_tilemap`)
eklendi. 1.x genel API sözleşmesi korunduğu için orta sürüm artırıldı.
Hücre-dünya sınır koordinatları ve kamera hareketinde görünen karoların
referans görüntüyle eşleşmesi doğrulandı.

## 1.3.0 — 2026-12-20

#31 Temel 2D çarpışma sorguları (`MtAabb2`, `MtCircle2`, `MtHit2`,
`mt_collide_aabb2`, `mt_collide_circle2`, `mt_collide_aabb2_circle2`) ve
sabit adımlı deterministik hareket (`MtBody2`, `MtStepper2`,
`mt_stepper2_init`, `mt_body2_step`, `mt_body2_advance`) grafik bağımlılığı
olmadan eklendi. 1.x genel API sözleşmesi korunduğu için orta sürüm
artırıldı. Ayrık, temas eden, kesişen ve sınır durumları ile farklı kare
aralıklarındaki hareket eşitliği doğrulandı.

## 1.2.0 — 2026-12-20

#30 Deterministik sprite animasyon zamanlaması ve durum geçişleri
(`MtAnimClip`, `MtAnimState`, `mt_anim_validate`, `mt_anim_init`,
`mt_anim_restart`, `mt_anim_pause`, `mt_anim_resume`, `mt_anim_step`,
`mt_anim_current_frame`) grafik bağımlılığı olmadan eklendi. 1.x genel
API sözleşmesi korunarak yeni modül eklendiği için orta sürüm artırıldı.
Tek seferlik ve döngüsel kiplerde farklı kare aralıkları, duraklatma,
yeniden başlatma ve geçersiz süre sınırları Linux GCC, Windows Clang,
ASan, UBSan ve bağımsız C23 tüketici geçiş testleriyle doğrulandı.

## 1.1.0 — 2026-12-20

#29 Dünya ile ekran arasında iki yönlü dönüşüm eklendi. MtCamera2 artık
grafik kapalıyken de kullanılabilir. Mevcut çizim arayüzü korunarak yeni
işlevler eklendiği için orta sürüm artırıldı.

## 1.0.0 — 2026-12-20

#24 C23 kaynak uyumluluğu taahhüdüyle ana sürüm 1 oldu. Genel çağrılar
0.9.0 ile aynı kaldı. CMake aynı ana sürümde uyumlu paketleri seçebilir.
Tam sürüm isteyen EXACT çağrıları korunur. Windows fiziksel GPU denemesi
#27 ile açık.

## 0.9.0 — 2026-12-20

Yeni isteğe bağlı pencere işlevi nedeniyle orta sürüm artırıldı.
Linux üzerinde NVIDIA ve llvmpipe, Windows Server 2022 üzerinde
llvmpipe sınandı. Windows fiziksel GPU doğrulaması #27 ile açık.
Linux ve Windows dağıtım arşivleri dosya ve ses desteğini içerir.
Grafik kullanımı için kaynak derlemesi gerekir.

- #26 Aynı RGBA8 verisinde oluşturma ve yeniden kullanım maliyetini
  ayrı ölçen test ile bekleyen kare ve piksel regresyonları eklendi.
  Doku API'si korundu.

- #25 İsteğe bağlı `mt_window_poll_with_repeat` ile tek kuyrukta tuş
  tekrarlarını ayırt etme eklendi. Mevcut `mt_window_poll` ve sabit
  adım davranışları korundu.

- #28 UNIX dosya paketinin asenkron yükleme için gereken Threads
  bağımlılığını ses kapalıyken de bulması sağlandı.

- #22 Çizicinin seçtiği Vulkan aygıtını ve sürücüyü raporlayan test,
  [Windows x64 test paketi](docs/WINDOWS_GPU.md) ve donanım koşulu eklendi.
  [Windows fiziksel GPU testi #27](https://github.com/melihbaha/mathot/issues/27)
  ayrı izleniyor.

- #23 AMD RADV 26.2.8 X11/Wayland sunum zinciri tanısı bağımsız `vkcube`,
  NVIDIA Wayland ve llvmpipe Wayland karşılaştırmasıyla belgelendi.

## 0.8.0 — 2026-12-20

Asenkron varlık yükleme, iptal, sıkıştırılmamış 2D RGBA8 KTX2 çözme ve CPU
bellek takibi API'leri eklendiği için orta sürüm artırıldı. Linux GCC/Clang
(Debug, Release, ASan, UBSan, clang-tidy-18, Doxygen) ve Windows Clang
(Debug, Release, Win32 iş parçacığı) üzerinde CI 8/8 doğrulandı.

- #21 Asenkron varlık yükleme (`mt_asset_acquire_async`, `mt_asset_job_poll`,
  `mt_asset_job_wait`, `mt_asset_job_cancel`), CPU bellek takibi
  (`current_bytes`, `peak_bytes`) ve PNG/KTX2 karşılaştırma testi eklendi.

- #21 Sıkıştırılmamış 2D RGBA8 KTX2 (`UNORM`/`SRGB`) çözme desteği ve
  hatalı içerik / yenileme testleri eklendi.

## 0.7.0 — 2026-12-20

Yeni 2D çizgi, çoklu doğru, kuadratik Bézier eğrisi, Türkçe UTF-8 yazı ve
hizalı panel API'leri eklendiği için orta sürüm artırıldı. 0.6.0 entegrasyon
kilometre taşında motor kodu değişmediği için v0.6.0 etiketi oluşturulmadı.
Linux GCC, Windows Clang, ASan, UBSan, clang-tidy-18 ve Doxygen CI üzerinde;
Vulkan 1.3 piksel testleri Fedora 45 X11'de NVIDIA RTX 5070 Laptop ve
llvmpipe üzerinde doğrulandı. Windows fiziksel GPU testi yapılmadı.

- #20 Türkçe UTF-8 yazı ölçümü/çizimi (`mt_ui_text_measure`, `mt_ui_text`),
  dokusuz panel (`mt_ui_rect`), hizalı yerleşim (`MtAlign`,
  `mt_ui_anchor_rect`) ile çoklu pencere boyutunda piksel doğrulaması eklendi.

- #20 Açık/kapalı 2D çoklu doğru (`MtPolyline2`, `mt_renderer_polyline`),
  kuadratik Bézier eğrisi (`MtCurve2`, `mt_renderer_curve`) ve piksel
  doğrulama testi eklendi.

- #20 Dünya ve ekran uzayında pozitif kalınlıklı, toplu çizilen 2D çizgi
  API'si (`MtLine2`, `mt_renderer_lines`) ve piksel doğrulama testi eklendi.

- #19 [Yörünge Lab uyumluluk değerlendirmesi](docs/ROADMAP.md)
  tamamlandı. 0.6.0 entegrasyon hedefinde motor kodu ve genel API
  değişmediği için v0.5.0 korundu.

- #18 İlk oyun bağlantısı ve 0.6.0–1.0.0 planı belgelendi.

## 0.5.0 — 2026-12-20

Sahne, arayüz ve geliştirici API'leri eklendiği için orta sürüm artırıldı.
Linux GCC ve Windows Clang dağıtım denemeleri dosya ve ses desteği içerir.
Grafik ve Tracy ayrıca Linux'ta sınandı. Oyun geçişi ayrı tutuldu.

- #17 Taşınabilir CMake paketi, sürümü sabitlenmiş bağımsız tüketici,
  Doxygen HTML denetimi ve [geçiş rehberi](docs/DAGITIM.md) eklendi.

- #16 Geliştirici konsolu, kare ölçümleri, yerel Tracy kaydı ve CSV
  denetimi eklendi. Release geliştirici araçlarını içermez.

- #15 Tek etkin sahne, başarısız geçişte geri dönüş, sahne varlıklarının
  otomatik bırakılması, eylem menüsü ve kameradan bağımsız paneller eklendi.

## 0.4.0 — 2026-12-19

Yeni dosya, varlık ve ses API'leri için orta sürüm artırıldı. Klasör ve
paket okuma, TOML, görsel ve aygıtsız ses testleri Linux ve Windows CI
kapsamındadır. GPU görüntüsü ve aygıt yolu Linux'ta sınandı. Küçük,
güvenilen paketler bütünüyle belleğe alınır.

- #14 Sıkıştırmasız .pak v1, tekrarlanabilir paketleme aracı, klasörle
  bayt, görüntü ve ses eşitliği denetimi eklendi.

- #13 miniaudio ile bağımsız oynatım, döngü, ses düzeyi ve
  aygıtsız stereo karıştırma eklendi.

- #12 Paylaşılan ikili içerik, PNG ve JPEG çözme, sahip kimlikleri
  ve bozuk yenilemede son görüntüyü koruma eklendi.

- #11 Mantıksal dosya sistemi, tomlc17 R261116 ile tür denetimli
  ayar okuma ve tanı testleri eklendi.

## 0.3.0 — 2026-12-19

Yeni pencere ve çizim arayüzleri nedeniyle orta sürüm artırıldı.
Grafik seçeneği kapalıyken çekirdek C23 ile çalışır. Grafik açıkken
SDL3, Vulkan 1.3, glslc ve VMA için C++17 gerekir. Linux GPU testleri
[aygıt ve sürücü kısıtlarıyla](docs/GRAFIK.md) kaydedildi. Windows
kontrolleri bu sürümde çekirdek ve ekransız SDL3 örneklerini kapsar.

- #10 Kopyalanan çizim komutları, ortografik kamera, sıralı sprite
  toplama, çizim sayacı ve bağımsız [örnek](examples/sprites.c).

- #9 Grafik derlemesinde SPIR-V gömme ve geliştirmede tam ekran
  fragment efektini son geçerli görüntüyü koruyarak yenileme eklendi.

- #8 VMA 3.5.0 ile doku yükleme, kimlik bırakma, kare iptali, GPU
  tamamlanınca silme ve RGBA8 geri okuma eklendi.

- #7 İsteğe bağlı SDL3 grafik penceresi, Vulkan 1.3 tek renk sunumu,
  yüzeyin yeniden kurulması ve MT_ERROR_UNSUPPORTED eklendi.

## 0.2.0 — 2026-12-19

Yeni girdi ve 2D matematik işlevleri orta sürüm artışını gerektiriyor.
Çekirdek tüketicisi SDL3 kurmadan derlenebilir. Fedora 45'te X11 ve
Wayland, Windows CI'da ekransız SDL3 kullanıldı. Vulkan bu sürümde yok.

- #6 [2D dönüşüm ve vektörler](src/math/README.md), sınır değerleri ve
  sıfır vektörü için hata sözleşmesi.

- #5 Fiziksel tuşları zaman damgalarıyla [sabit adımlara](src/input/README.md)
  dağıtan C23 arayüzü ve SDL3 Boşluk/Enter örneği.

- #4 Pencere oluşturma hatasında kapanış denetimi ve Windows SDL3 testleri.

- #4 pencere örneği yeniden boyutlandırılabiliyor. SDL3 boyut olayları
  terminale yazılıyor ve otomatik testle doğrulanıyor.

- #4 pencere örneği artık pencereye ait kapatma isteğini veya uygulama
  çıkış olayını bekliyor. Her iki yol için otomatik test eklendi.

- #4 için SDL3 pencere açma, kapatma ve başlatma hatası testleri eklendi.

- #4 için isteğe bağlı SDL3 bağlantı örneği ve sürüm testi eklendi.

- #4 için [SDL3 kaynak arşivi ve lisans koşulları](third_party/README.md) belgelendi.

## 0.1.0 — 2026-12-19

İlk statik çekirdek kilometre taşı. Genel C23 başlığı, sürüm bilgisi,
hata kodları ve günlükleme artık Linux ve Windows'ta doğrulanıyor.
Pencere ve grafik sistemi henüz yok.

- Linux GCC ve Windows Clang ile Debug ve Release test matrisi.
- Ayrı statik analiz, Linux ASan ve UBSan kontrolleri.
- Ninja için Debug, Development, Profile ve Release hazır ayarları.

## 0.1.0-dev.2 — 2026-12-19

İkinci geliştirme sürümü çekirdeğin hata ve günlük arayüzünü ekler.
İlk kilometre taşının iki platformlu doğrulaması henüz tamamlanmadı.

- MtResult hata kodları ve kalıcı kod adları.
- Altı önem seviyesi, ayarlanabilir eşik ve özel kayıt alıcısı.
- Kaynak konumu, modül ve işlem bilgisiyle hata döndüren MT_FAIL.
- Linux Debug ve Release için örnek uygulama ve CTest kontrolleri.

## 0.1.0-dev.1 — 2026-12-19

İlk derlenebilir çekirdek. Tasarımdan uygulamaya geçildi. Hata yönetimi ve
Windows doğrulaması beklediği için 0.1.0 kilometre taşı henüz tamamlanmadı.

- Statik mathot kütüphanesi ve genel C23 başlığından erişilen mt_version().
- Linux üzerinde CTest ve yalnızca genel başlıkla arşivi kullanan örnek.
- Oyun, pencere ve grafik bağımlılığı yok.

## 0.1.0-design.7 — 2026-12-19

Yedinci tasarım aşaması modül sınırlarını ve uygulama sırasını kaydeder.
Genel başlık, modül başına CMake hedefi ve bağımlılık sürümlerini sabitleme
kararları belgelenmiştir. Beş kilometre taşı ve 17 iş planlandı.
Belge ve biçim denetimi mevcut. Henüz derlenebilir motor yok.

## 0.1.0-design.6 — 2026-12-19

Altıncı tasarım aşaması, motorun hangi profillerde nasıl sınanacağını
tanımlar. Bu aşamada belge, sürüm ve biçim denetimleri çalışır.

- CTest, C birim testleri, ASan, UBSan ve Vulkan doğrulama planı.
- Tracy, motor sayaçları ve geliştirici konsolu.
- Debug, Development, Profile ve Release profilleri ile aşamalı Linux ve
  Windows kalite kontrolleri. Derlenebilir motor henüz yok.

## 0.1.0-design.5 — 2026-12-19

Beşinci tasarım aşaması, varlıkların dosyadan yüklenmesinden son kullanıma
kadar olan süreci tanımlar. Kontroller belge ve biçim kapsamındadır.
Derlenebilir motor henüz yok.

- miniaudio, WAV, FLAC, MP3, PNG ve JPEG seçildi. KTX2 ileride ele alınacak.
- Geliştirmede klasörlerden, dağıtımda .pak dosyalarından okuyan VFS.
- Referans sayımı, otomatik temizlik ve geliştirme sırasında canlı yenileme.
  Asenkron yükleme sonraki aşamaya bırakıldı.

## 0.1.0-design.4 — 2026-12-19

Dördüncü tasarım aşaması oyun ile çizim katmanı arasındaki veri ömrünü
tanımlar. Kontroller belge ve biçim kapsamındadır. Kod henüz uygulanmadı.

- Çizim kuyruğu, geçici verilerin kopyalanması ve ertelenmiş kaynak silme.
- Ortografik 2D kamera ve motorun kendi oyun arayüzü. Dear ImGui kararı açık.

## 0.1.0-design.3 — 2026-12-19

Üçüncü tasarım aşaması grafik modülünün sınırlarını ve derleme gereksinimlerini
belirler. Belge ve biçim kontrolleri uygulanır. Motor henüz derlenebilir değil.

- Vulkan 1.3 tabanı, ayrı grafik modülü ve VMA ile GPU belleği yönetimi.
- C23 arayüzü korunur. VMA uygulaması C++ derleyicisi gerektirecek.
- Derleme sırasında GLSL → SPIR-V, geliştirmede canlı yenileme ve toplu 2D çizim.

## 0.1.0-design.2 — 2026-12-19

İkinci tasarım aşaması motorun çalışma zamanını tanımlar. Henüz
derlenebilir bir kütüphane yok. Kontroller belge ve biçim kapsamındadır.

- Eylem tabanlı girdi, sabit fizik adımları ve bağımsız görüntü üretimi.
- Sahne yöneticisi, sahne geçişleri ve TOML ayar dosyaları.
- Türkçe Doxygen açıklamaları, modül README kuralları ve oyun tarafında
  Git alt modülüyle motor sürümünü sabitleme kararı.

## 0.1.0-design.1 — 2026-12-19

İlk tasarım kaydı. Derlenebilir motor, editör veya dağıtılabilir statik
kütüphane henüz yok.

- C23, SDL3, doğrudan Vulkan ve GLSL ile Linux ve Windows hedefi.
- 2D önceliği, prosedürel API, standart bellek yönetimi, Mt adlandırması.
- Matematik modülü, merkezi günlük ve kaynak kimlikleri için tasarım kararları.
- Belge dizini, sürüm kontrolü ve clang-format yapılandırması.

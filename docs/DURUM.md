# Mathot Güncel Durum ve Devir (`2.0.0`)

1.x dönemine ait tüm ayrıntılı devir ve dalga kayıtları
[`docs/archive/SUMMARY_1X.md`](archive/SUMMARY_1X.md) içine arşivlenmiştir.

## Mevcut Sürüm ve Mimari (`2.0.0`)

- **%100 Saf C23 + Gerçek 2D Vulkan:** `vma.cpp` ve C++ derleyici bağımlılığı
  kaldırıldı; Vulkan bellek yönetimi saf C23 `src/renderer/vulkan/alloc.c` ile
  sağlanır. `shaders/sprite.vert` ve `sprite.frag` 128 baytlık push-constant
  ile GPU 2D çoklu nokta ışıklandırma, ortam ışığı ve SDF kenar yumuşatma
  (`mt_renderer_set_lighting2d`) destekler.
- **Tek Runtime Kuralı ve Temiz Public SDK:** `include/mathot/editor_*.h`
  başlıkları public SDK'dan sökülüp dahili `mathot_editor_core`
  (`src/editor/include/mathot/`) altına izole edildi; `physics2_ext.h` ->
  `physics2.h`, `graphics2_adv.h` -> `graphics2.h` olarak birleştirildi. Tüm
  ortak oyun/simülasyon runtime kaynakları `src/game_runtime/` altında
  toplanarak `apps/studio` ve `apps/player` tarafından paylaşılır.
- **3 Türde 2D Vitrin Oyunu:** `showcase/star_courier/` (top-down + WASM),
  `showcase/sky_jumper/` (2D platformer: CCD + tek yönlü platform + coyote/jump
  buffer) ve `showcase/nova_swarm/` (2D bullet-hell: spatial hash + steering +
  parçacık).
- **Ürün dizinleri:** Stüdyo `apps/studio/`, oyuncu `apps/player/`, 39+
  stüdyo testi `tests/studio/` altına taşındı; `mathot_sdk2d.h` yalnızca
  `assets/editor/mathot_sdk2d.h` konumunda tek kaynak olarak tutuluyor.
- **Modüler stüdyo:** `studio.h`, `sim.c`, `gizmo.c`, `drawer.c`,
  `commands.c`, `input_events.c` ve `foundation_test.c` sorumluluklarına
  göre alt modüllere bölündü.
- **Birleşik CLI:** 36 mikro wrapper betiği kaldırılıp
  [`tools/mathot_cli.py`](../tools/mathot_cli.py) altında toplandı.
- **Hibrit dil:** Kök `README.md`, `CONTRIBUTING.md`,
  `docs/GETTING_STARTED.md`, CLI ve GitHub issue şablonları İngilizce; iç
  devir ve ders belgeleri Türkçe.

## Dalga 10 · Dünya inşası

[D10.5](DALGA_KUYRUGU.md) için `MtProcGen2D` ve [harita aktarımı](kararlar/005-harita-aktarimi.md)
eklendi. Studio'da `Ctrl+K` ile `Import Map...` seçilir. Sahne kaydı
`.mtmap` ekini taşır. Yeniden açılışta canlı izlemek için kaynak yeniden
seçilir. Boyanmış karolar ve yerleşik düğümler korunur. Genel C23 SDK'sına
beş işlev eklendi. 2.1 hedefi yayımlanana kadar `VERSION` 2.0.0 kalır.

D10.6 (`GH-17.07`, `GH-17.02`) ile `docs/llms.txt`, `docs/sdk-manifest.json`
(`mathot_cli.py llms`) ve şemalı `mathot_cli.py scene apply` eklendi. Sahne
işlemleri düğüm düzeyindedir. Karo, kural ve çarpıştırıcı işlemleri sonraya
kaldı.

## Dalga 11 · Belgeler ve örnekler

[Belge sitesi](https://melihbaha.github.io/mathot/tr/) aynı konu için Türkçe ve İngilizce arasında geçiş yapar. [Başlangıç](BASLANGIC.md), [Studio](STUDYO.md) ve [C23 SDK](C23_SDK_VSCODE_TR.md) rehberlerine doğrudan erişilebilir. İki dilin menüleri ve arama dizinleri ayrıdır.

D11.2 (`GH-18.01`, `GH-18.08`) ile CLI ve Project Hub aynı tek kaynak şablon kataloğunu kullanır (`tools/starters/`, `cmake/Starters.cmake`), 15 şablonun ürettiği projeler bayt bayt eşleşir ve EN/TR rehberlerdeki tüm komut/kod örnekleri gerçek çalışma zamanında (`tests/test_docs_examples.py`, `editor.docs_player`) sınanır.

D11.3 (`GH-18.02`) ile `apps/playground/` altında saf C23 WebAssembly (`MtVm2` + `MtSoft2D` `360×240`) etkileşimli Mathot Script 2.0 oyun alanı eklendi ve belge sitesine (`playground.html`, `tr/oyun-alani.html`) çevrimdışı tek-dosya `playground-wasm.js` olarak bağlandı. Dört hazır örnek, kare adım/duraklatma, `pulse` olayı, canlı değişken izleme, sağlama toplamlı geri alma, `8000` adım / `512` çizim bütçesi ve çift yollu `tests/playground.c` ile `tests/test_playground_wasm.mjs` doğrulamaları Colab üzerinde geçti.

## Dalga 12 · Harita veri katmanları, kural köprüsü, LSP ve AOT

D12.1 (`GH-04.09`, `GH-04.06`) ile [`include/mathot/world2d.h`](../include/mathot/world2d.h) altında sıfır yığın tahsisli bit-paketlenmiş `MtDataLayer2` (1/2/4/8/16-bit IntGrid, ısı haritası, biyom, yüzey malzemesi, akış vektörü), arka/ön plan silüet sonsuz `MtParallaxLayer2`, Metroidvania `MtCameraZoneRig2`, ağırlıklı `mt_astar_tilemap_weighted`, LDtk `MtMapIntGrid` veri koruması ve ortak Studio/Player çalışma zamanında saydam ön plan paralaks ile `.camera` bölge tetikleyicileri eklendi. 18 yeni geriye uyumlu C23 işlevi Colab CPU/ASan/UBSan/Release GCC, Doxygen (`385` işlev) ve Vulkan/Xvfb/llvmpipe testlerinden geçti; `VERSION` `2.0.0` kalır.

D12.2 (`GH-06.05`, `GH-06.08`) ile VM 2.0 isimli işlev çağrısı (`mt_script2_find_func`, `mt_vm2_call`), yığın tahsissiz [`src/editor/include/mathot/editor_rules.h`](../src/editor/include/mathot/editor_rules.h) (`mathot-rules-v1`/`v2`, `MT_RULE_ACT_CALL_SCRIPT`, `mt_rules_export_script2`, 16 standart `mt_rules_bridge_host_specs` bağlaması), Studio **+ Script** / **-> Script** (`scripts/rules_generated.mt2`), `oyun-paketle.py`/`varlik-denetle.py` `mathot-rules-v2` desteği ve sıfır bağımlılıklı `mathot_cli.py lsp` (LSP 3.17) ile `mathot_cli.py rules to-script` eklendi. Colab CPU/ASan/UBSan/Release GCC, `PY_EXPORT_C23_COMPILED_OK`, Doxygen (`387` işlev, `+2`) ve Vulkan/Xvfb/llvmpipe testleri geçti; `VERSION` `2.0.0` kalır.

D12.3 (`GH-06.06`) ile [Script 2.0 AOT](../src/script/README.md) derleyicisi ve `mathot_aot` CMake işlevi eklendi. İsimli çağrılar, korutinler, anlık görüntü aktarımı, aritmetik hataları ve kotalar yorumlayıcıyla karşılaştırıldı. Genel SDK değişmedi.

## Dalga 13 · Oyun betikleri ve proje bütünlüğü

D13.1 ile [Studio ve Player](../src/script/README.md) aynı betik dizinini derleme sırasında işleyebilir. `MATHOT_GAME_SCRIPTS` varsayılan olarak kapalıdır. Açıldığında kaynak metni de ikiliye girer. Değişen betikler yorumlayıcıya yönlendirilir. Linux paketinde geçersiz betiğin eski kodu çalıştırmadığı doğrulandı.

D13.2 ile eski proje açılışında otomatik `project.meta` yazımı ve projeler arası varlık kaydı aktarımı giderildi. [Colab deneyi](COLAB.md) kayıt ve yeniden açmada aynı sonucu verdi (`x=0.4000`, puan 10). Salt okunur kayıt hatasında mevcut proje korundu.

D14.1 ile [C23 SDK](C23_SDK_VSCODE_TR.md) ABI v2 alanları Studio’da düzenlenebilir. Studio ve Player ortak yükleyicide eşleşen alanları aktarır. Geçersiz şema eski modülü devreden çıkarmaz.

## Dalga 15 · Oyun mantığından bağımsız motor

D15.1 (`GH-06.10`, `c6142cd`) ile çekirdek ve Studio başlangıcı boş sahneye (`mt_editor_app_init_empty`, `studio_load_ui`, `editor_empty_scene`) ayrıldı. Argümansız veya Hub başlangıcında düğüm, kural, HUD ve demo doku sayısı sıfırdır; Hub'da `Esc` proje yokken gizli örnek dünyayı açmaz. Örnek sahne ve demo dokuları yalnız açık `Load Sample Scene` seçimiyle (`editor_load_sample_scene`, `studio_load_sample_assets`) yüklenir. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.2 (`GH-06.10`, `e5ffdb8`/`e40065b`) ile `mathot_editor_core` altında yığın tahsissiz, SDL3/Vulkan bağımsız, kimliği sabit, tür ve kapsam denetimli değişken deposu (`src/editor/include/mathot/editor_vars.h`, `src/editor/vars.c`, `MtVarStore`, 64 yuva, `BOOL`/`INT64`/`FLOAT`/`STRING`, `PROJECT`/`SCENE`/`NODE`, `mt_var_reset_scope`, `change_counter`, FNV-1a durum özeti) ve çift yollu `tests/editor_vars.c` (`editor.editor_vars`) eklendi. Yeniden adlandırma kimliği ve ID bağlarını korur; tüm tür, `NaN`/`Inf`, ad, kapsam/sahip, eksik kimlik ve kapasite hatalarında depo bayt düzeyinde değişmeden kalır. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.3 (`GH-06.10`, `2e6f330`) ile `mathot_editor_core` altında yığın tahsissiz, SDL3/Vulkan bağımsız, sabit adımlı deterministik sıralı olay kuyruğu (`src/editor/include/mathot/editor_events.h`, `src/editor/events.c`, `MtEventQueue`, 64 yuva, `INPUT`/`CONTACT`/`TIMER`/`SCRIPT`/`C23`/`VAR_CHANGED`, öncelik/kaynak/monoton `seq` sıralaması, `MtVarStore` geri almalı `mt_event_queue_var_set`, iki yönlü `MtEventBus` köprüsü, `OVERFLOW`/`LOOP`/`QUOTA`/`CHAIN_DEPTH` tanı ve aynı adımda güvenli durma, `mt_event_queue_recover_step`, FNV-1a durum/iz özeti) ve çift yollu `tests/editor_events.c` (`editor.editor_events`) eklendi. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.4 (`GH-06.10`, `GH-06.08`, `4a65fc7`/`f73ae50`/`eb564d4`) ile `mathot_editor_core` altında yığın tahsissiz, SDL3/Vulkan bağımsız tek olay-koşul-eylem kural modeli (`mathot-rules-v3`, `MtRuleCondition`, `MT_RULE_TRIG_VAR_CHANGED`, bellek içi `v1`/`v2` → `v3` dönüşümü, `MtVarStore` koşul değerlendirmesi ve `MtEventQueue` olay eşlemesi) kuruldu; Inspector (`MT_ECMD_ADD_RULE`), Drawer, `editor_app` ve `player` aynı ortak `MtRuleEntry` yoluna birleştirildi; `tools/rules_bridge.py`, `tools/mathot_lsp.py`, `scripts/oyun-paketle.py` ve `scripts/varlik-denetle.py` C uygulamasıyla bayt düzeyinde eşitlendi. Colab CPU (`Debug`/`ASan`/`UBSan` 93/93, GCC `Release` 92/92, `clang-format-18`, `clang-tidy-18` 0 uyarı, `nm -u` 0 heap) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, `--test-foundation`, `--test-theme`, `studyo-kurallar.py`, `studyo-eslik.py`) testleri geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.5 (`GH-06.10`, `GH-11.02`, `f940f94`..`e4747bb`) ile `mathot_editor_core` altında yığın tahsissiz, SDL3/Vulkan bağımsız veri odaklı HUD bağlama çekirdeği (`src/editor/include/mathot/editor_hud.h`, `src/editor/hud_bind.c`, `MtHudBindBank`, UI v2 `mathot-ui-v2` / `bind=`, kimlik tabanlı yeniden adlandırmaya dayanıklı metin/`{value}`+`@i18n`, `NaN`/0-bölme korumalı `min..max` çubuk, bool/karşılaştırma görünürlük, dosya yazmadan bellek içi UI v1 / `bind:score` dönüşümü ve güvenli tanılar) ile çift yollu `tests/editor_hud.c` (`editor.editor_hud`) eklendi. Ortak Studio/Player çalışma zamanında (`game_ui.c`, `sim.c`, `sim_physics.c`, `sim_runtime.c`, `world.c`, `mathot_sdk2d.h`) kural, Script 2.0 ve C23 modülü değişken yazımları aynı sabit adımda (0 kare gecikme) HUD'a yansıtıldı ve `world.c` sabit `Score` çizimi boş sahnede 0 HUD kuralını koruyarak veri odaklı bağlama yoluna ayrıldı. Colab CPU (`FORMAT_18_ALL_22_OK`, `TIDY_18_HUD_CLEAN_OK`, `HUD_BIND_NO_HEAP_REFS_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 94/94, GCC 13 `Release` 93/93) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, `STUDIO_HUD_BIND_D155_OK`, `HUB_TEST_OK`, `fx_save_ok`/`fx_reload_ok`, `studyo-eslik.py`, `studyo-girdi-arayuz.py`) testleri geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.6 (`GH-06.10`, `f205858`/`280418c`/`9a2ff2a`) ile motor çekirdeğindeki (`src/game_runtime/sim.c`, `src/game_runtime/sim_runtime.c`) `sprites/player.png` ve `sprites/goal.png` dosya adlarından türetilen otomatik hareket, hedef sallanma/toplanma ve sabit `+10` puan mantığı kaldırıldı; bu davranışlar örnek sahnenin kendi `MtVarStore` (`score`), `mathot-rules-v3` (düğüm/değişken kimliğine bağlı hareket/çarpışma/puan/toplanma kuralları), `StudioTimelineBank` (`Crystal` `STUDIO_PROP_POS_Y` döngüsel animasyonu) ve `mathot-ui-v2` / `MtHudBindBank` (`ScoreHud`) verisine taşındı. Boş sahne (`mt_editor_app_init_empty`, `editor_empty_scene`) 0 düğüm, 0 değişken, 0 kural, 0 zaman çizelgesi ve 0 HUD garantisini korur; kuralsız `sprites/player.png`/`sprites/goal.png` düğümlerinde motor kendiliğinden hareket, animasyon veya puan üretmez; varlık dosya adları `sprites/hero_renamed.png` / `sprites/orb_renamed.png` olarak değiştirildiğinde hem Studio hem bağımsız `mathot-player` birebir aynı durum özetini üretir. Colab CPU (`FORMAT_18_ALL_11_OK`, `FORMAT_18_REPO_OK`, `TIDY_18_SRC_CLEAN_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 94/94, GCC 13 `Release` 93/93) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, `STUDIO_SAMPLE_DATA_D156_OK`, `D156_PLAYER_RENAME_PARITY_OK`, `HUB_TEST_OK`, `studyo-kurallar.py`, `studyo-eslik.py`, `studyo-girdi-arayuz.py`) testleri geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.7 (`GH-06.10`, `GH-20.07`, `8dfda7b`..`08b6f76`) ile eski Rules (`v1`/`v2` → `v3`), UI (`v1` → `v2`), kayıt (`save` `v1` → `v2`) ve C23 oyun modülü ABI (`v1`/`v2`) için bellek içi uyarlayıcı/göç katmanı, açılışta sıfır dosya yazımı ve atomik geri alma tamamlandı. `rules_bridge.c` ve `hud_bind.c` başarısız ayrıştırma/göçte hedef yapıyı bayt düzeyinde korur; `studio_rules_load`, `studio_game_ui_load`, `studio_save_slot_read_migrated`/`apply`, `studio_hot_module_hot_swap`/`load_so` (işletim sistemi geçici dizininde gölge kopya) ve `library_assets.c` açılışta diskte hiçbir dosya oluşturmaz veya değiştirmez (salt okunur proje dizininde `nobody` ile çekirdek düzeyinde doğrulandı). `tools/rules_bridge.py`, `tools/mathot_lsp.py`, `scripts/oyun-paketle.py` ve `scripts/varlik-denetle.py` C uygulamasıyla aynı Rules `v1`/`v2`/`v3` ve UI `v1`/`v2` doğrulama/göç kurallarını uygular. Colab CPU (`FORMAT_18_ALL_14_OK`, `EDITOR_CORE_NO_HEAP_REFS_OK`, `TIDY_18_CORE_CLEAN_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 94/94, GCC 13 `Release` 93/93) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, `STUDIO_LEGACY_MIGRATION_D157_OK`, `D157_NOBODY_RO_PLAYER_PAK_PARITY_OK`, `studyo-{kurallar,eslik,varlik-ileri,girdi-arayuz,oyun-mantigi,kalici}.py`) doğrulamaları geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D15.8 (`GH-06.10`, `d9e41a6`..`0e886d9`) ile Faz 1 tamamlandı: `mathot_editor_core` altına yığın tahsissiz `MtVarPersistSnapshot`, `mt_var_reset_all`, `mathot-vars-save-v1` ve `mathot-vars-v1` (`.vars` yan dosyası) kodlayıcıları (`src/editor/include/mathot/editor_vars.h`, `src/editor/vars.c`, `src/editor/vars_codec.c`) eklendi; `sim_runtime.c` ve `fsm_save.c` içindeki eski "yalnız ilk 8 `rv_`/`fsm_`/`n_` + özel `score` alanı" sınırı kaldırılarak `MtVarStore` içindeki 64'e kadar tüm kalıcı değişkenlerin (`BOOL`/`INT64`/`FLOAT`/`STRING`, `PROJECT`/`SCENE`/`NODE`, sabit kimlik) sağlama toplamlı v2 `pvar=` kayıtlarıyla deterministik ve atomik kaydedilip geri yüklenmesi (kalıcı olmayanların sıfırlanması, yeniden adlandırmaya dayanıklılık, eski v1/v2 geriye uyumluluğu) sağlandı. `live_debug.c` (`studio_replay_state_hash`) ve `studio_write_runtime_state` tüm kalıcı değişkenleri, sahne/düğüm durumunu, FSM'yi ve birleşik FNV-1a özetini (`state_hash`) ortak biçimde üreterek Studio Play, `live_debug` tekrar ve `mathot-player` (`--project`/`--pak`) eşliğini kanıtladı. Colab CPU (`FORMAT_18_ALL_18_OK`, `FORMAT_18_FOUNDATION_OK`, `VARS_CODEC_NO_HEAP_REFS_OK`, `TIDY_18_VARS_CLEAN_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 94/94, GCC 13 `Release` 93/93, `31a2755` çekirdek 15/19/19/19) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, 6/6 GPU CTest, `--test-foundation` Debug + ASan/LSan/UBSan 0 sızıntı `STUDIO_PERSIST_VARS_D158_OK`, `studyo-oyun-mantigi.py` `LOGIC_ADV_PVARS_D158_OK` & `logic_adv_ok ... pvars_d158_parity=1 pak_parity=1`, `studyo-eslik.py`, `studyo-girdi-arayuz.py`, `studyo-kurallar.py`, `nobody` `studyo-kalici.py` `persist_ok`) doğrulamaları geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

## Dalga 16 · Çizim ve varlık kalitesi

D16.1 (`GH-01.10`, `0bc94d3`/`14c9832`/`126e95b`) ile Faz 2'nin ilk paketi tamamlandı: `mathot_editor_core` altında yığın tahsissiz, SDL3/Vulkan bağımsız `MtAssetImportMeta` (`src/editor/include/mathot/editor_assets.h`, `src/editor/assets_meta.c`) ile her görsel varlık için profil (`legacy`/`smooth_2d`/`pixel_art`), renk uzayı (`srgb`/`linear`), alfa kipi (`straight`/`premultiplied`) ve mip tercihi (`off`/`on`; Smooth 2D varsayılan `on`, Pixel Art varsayılan `off`) deterministik `import=` satırlarıyla `mathot-assets-v1` `project.meta` içine kaydedildi ve `tests/editor_assets.c` (`editor.editor_assets`) eklendi. Eksik üstverili eski projeler açılışta diske tek bayt yazmadan `legacy` (`srgb`/`straight`/`off`) davranışını korur; bilinmeyen/bozuk üstveri alanları `studio_open_project`, `mathot-player` (`--project`/`--pak`), `oyun-paketle.py`, `varlik-denetle.py` ve `studio_project_check.py` tarafından sıkı biçimde reddedilerek önceki bellek ve disk durumu korunur. Colab CPU (`FORMAT_18_ALL_17_OK`, `ASSETS_META_NO_HEAP_REFS_OK`, `TIDY_18_ASSETS_CLEAN_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 95/95, GCC 13 `Release` 94/94) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, 6/6 GPU CTest, `--test-foundation` Debug + ASan/LSan 0 sızıntı `STUDIO_ASSET_IMPORT_META_D161_OK`, `studyo-varlik-ileri.py` Debug + ASan/LSan + `nobody` `import_meta_d161=1 pak_parity=1`, `studyo-eslik.py`, `studio sample`, `studyo-oyun-mantigi.py`, `nobody` `studyo-kalici.py`) doğrulamaları geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D16.2 (`GH-01.10`, `0b09481`/`393b227`/`b9d656c`/`f7bd989`) ile Vulkan tam mip zinciri, seviye bazlı bariyer geçişleri ve `VkImageView` görünüm aralığı tamamlandı: yığın tahsissiz `src/renderer/mipmap.h`/`mipmap.c` modülü ve `tests/mipmap.c` (`renderer.mipmap`) ile `src/renderer/vulkan/texture.c` (`mt_texture_create_ex`, `mt_texture_get_mip_info`, `mt_vk_create_texture_spec`, `mt_vk_readback_mip`) üzerinde `mip_mode == off`/`1×1` için tek seviye, `mip_mode == on` için tam `floor(log2(max(w,h)))+1` zinciri ve `VkImageView` `subresourceRange.levelCount = mipLevels` kuruldu. Opak ve `Premultiplied` dokularda `TRANSFER_DST_OPTIMAL` → `TRANSFER_SRC_OPTIMAL` → `SHADER_READ_ONLY_OPTIMAL` bariyerleriyle GPU `vkCmdBlitImage` zinciri, saydam kenarlı `Straight` alfa dokularda koyu haleyi önleyen CPU doğrusal-ışık/alfa-ağırlıklı zincir ve `vkGetPhysicalDeviceFormatProperties` doğrusal blit desteklemeyen biçimlerde güvenli CPU yedeği yürütülür; desteklenmeyen biçimler kısmi `VkImage`/`VkDeviceMemory` bırakmadan `MT_ERROR_UNSUPPORTED` döndürür. Studio/Player (`library.c`, `library_assets.c`) tüm görsel yükleme ve `studio_set_asset_import_meta` güncellemelerini canlı GPU dokularına bağlar (`tests/texture_mipmaps.c`, `tests/studio/asset_adv_test.c`). Colab CPU (`FORMAT_18_ALL_11_OK`, `MIPMAP_NO_HEAP_REFS_OK`, `TIDY_18_MIPMAP_CLEAN_OK`, `RENDERER_MIPMAP_CPU_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 96/96, GCC 13.3.0 `Release` 95/95) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, `VK_LAYER_KHRONOS_validation` 12/12 CTest, `VULKAN_MIPMAP_D162_OK`, `MIPMAP_SYNC_HAZARDS=0`, `studyo-varlik-ileri.py`, `studyo-eslik.py`, `build-gpu-asan` ASan+LSan 0 sızıntı 4/4 CTest + `studyo-varlik-ileri.py`) doğrulamaları geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D16.3 (`GH-01.10`, `dc04962`/`3ce84e3`) ile trilinear örnekleme, gerçek `maxLod` bağlaması ve tek seviyeli / Pixel Art güvenliği tamamlandı: yığın tahsissiz `src/renderer/mipmap.h`/`mipmap.c` modülüne `mt_mipmap_sampler_spec` (`MtTextureSamplerQuery`, `MtTextureSamplerSpec`) eklendi ve `src/renderer/vulkan/sprites.c`, `internal.h`, `texture.c`, `present.c` içinde sabit tek doğrusal örnekleyici yerine `MtRenderer.linear_samplers[32]` + `nearest_sampler` tembel önbelleği kuruldu. Çok seviyeli (`mipLevels > 1`) Smooth 2D dokular gerçek `min(mip_levels, view_level_count) - 1` sınırına bağlı trilinear örnekleyici (`VK_FILTER_LINEAR` + `VK_SAMPLER_MIPMAP_MODE_LINEAR`, `minLod = 0.0f`, `maxLod = (float)(effective - 1)`) kullanır; `mipLevels == 1` (`legacy`, `mip_mode == OFF`, `1×1`, `render_target`, `post_scene`) ve Pixel Art (`MT_FILTER_NEAREST` / `VK_SAMPLER_MIPMAP_MODE_NEAREST`) her zaman `maxLod = 0.0f` ile seviye 0'da kalır. `tests/mipmap.c` (`renderer.mipmap`) ve `tests/texture_mipmaps.c` (`renderer.texture`: renk kodlu 7 seviyeli mip testi, kesirli LOD 45px/22px trilinear doğrulaması ve 64×64 dama %25 küçültme titreşim karşılaştırması) eklendi. Colab CPU (`FORMAT_18_ALL_8_OK`, `MIPMAP_NO_HEAP_REFS_OK`, `TIDY_18_MIPMAP_CLEAN_OK`, `RENDERER_MIPMAP_CPU_OK`, Clang 18 `Debug`/`ASan`/`UBSan` 96/96, GCC 13.3.0 `Release` 95/95) ve SDL 3.4.22 + Vulkan/Xvfb/llvmpipe (`PLAYER_EDITOR_SYMS=0`, `VK_LAYER_KHRONOS_validation` 12/12 CTest, `VULKAN_TRILINEAR_D163_OK`, `MIPMAP_SAMPLER_SYNC_HAZARDS=0`, `studyo-varlik-ileri.py`, `studyo-eslik.py`, `build-gpu-asan` ASan+LSan+UBSan 0 sızıntı 5/5 CTest + `studyo-varlik-ileri.py`) doğrulamaları geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

D16.4 (`GH-01.10`, `GH-14.02`, `2bd6dc0`/`a2e58b0`/`9d6daf7`) ve D16.5 (`GH-01.10`, `a62b6d6`/`a2e58b0`/`9d6daf7`) ile atlas kenar genişletme (edge padding / extrude), saydam kenarlarda koyu haleyi önleyen alfa duyarlı filtreleme ve aynı sahnede karma `Pixel Art` + `Smooth 2D` sprite/atlas/dış harita karo çizimi tamamlandı: yığın tahsissiz `src/renderer/atlas_pad.h`/`atlas_pad.c` modülü mip sınırına hizalı (`pad=4`, `align=8`) kenar genişletme ve hücre içi yerinde doğrusal-ışık `Straight` alfa renk yayılımı sağlar; `mt_mipmap_build_chain_rgba8` tüm seviyelerde alfa renk yayılımı uygular. Ortak runtime (`library.c`, `sim_anim.c`, `atlas.c`, `world.c`, `map_runtime.c`, `library_assets.c`) sprite, atlas ve dış harita (LDtk/TMJ/TSX) karo sayfalarında `Pixel Art` (`MT_FILTER_NEAREST`, `mipLevels=1`) ve `Smooth 2D` (`MT_FILTER_LINEAR`/trilinear, kenar genişletmeli mip zinciri) profillerini aynı sahnede birlikte yürütür ve canlı profil güncellemelerinde GPU sayfalarını atomik yeniler. Sıcak High-RAM Colab `mathot-work` üzerinde (`9d6daf7`, `FORMAT_18_ALL_15_OK`, `ATLAS_PAD_MIPMAP_NO_HEAP_REFS_OK`, `TIDY_18_ATLAS_MIPMAP_CLEAN_OK`, `TIDY_18_MAP_RUNTIME_CLEAN_OK`, `PLAYER_EDITOR_SYMS=0`, Debug 5/5 + ASan 3/3) ve Vulkan/Xvfb/llvmpipe (`VK_LAYER_KHRONOS_validation`, `renderer.texture` `VULKAN_ATLAS_PAD_D164_OK`, `renderer.sprites`, `studyo-cizim2d.py` `RENDER2D_MIXED_PROFILES_D165_OK` + karma profil `--project`/`--pak` piksel eşliği, `studyo-harita-aktar.py`, `studyo-varlik-ileri.py`, `studyo-atlas-anim.py`, `studyo-eslik.py`, `--test-foundation`) doğrulamaları geçti. Genel C23 SDK değişmediğinden `VERSION` `2.0.0` kalır.

## Sıradaki iş

[#96 İlk kullanıcı akışı](https://github.com/melihbaha/mathot/issues/96)
ayrı izleniyor. **Faz 1 (D15.1–D15.8) ve D16.1–D16.5 tamamlandı.** Sırada **Faz 2 (`D16.6` + `D16.7`)** veya bağımsız **Faz 2.5 (`D19.1`)** var.
Önce [mimari kararları](kararlar/006-profesyonel-studio.md) ve [D15–D19 kuyruğunu](DALGA_KUYRUGU.md) oku.
D15 oyun mantığı, D16 çizim, D19 (Faz 2.5) public C23 SDK ve font, D17 Studio, D18 dağıtım ve İngilizce ürün dili işlerini kapsar.
Dış denetim bulguları bu kuyruğa işlendi, [bölüm 8](kararlar/006-profesyonel-studio.md#8--dış-kullanıcı-denetimi-bulguları) hangi bulgunun hangi pakette olduğunu gösterir.
MIT `LICENSE` ve SDL3 en düşük sürüm (3.4.0) hijyen yamasıyla teslim edildi.
[Faz ilerlemesi](atlas/studio.svg) yalnız doğrulanan paketlerle artar.
Yerel Linux deneme kurulumu kullanılıyorsa teslimde [Studio ve Player'ı yenile](GETTING_STARTED.md#linux-development-launcher).
Bu plan ve başlatıcı genel API'yi değiştirmediği için VERSION 2.0.0 kalır.
[Windows sanal makinesinde](WINDOWS_RC_TEST.md) `408a808` için Studio ve Player doğrulandı.
[2.0 kabul haritası](atlas/progress.svg) ile [2.1 → 3.0+ paket kapsamı](atlas/HEDEFLER.md) ayrı izlenir. [İlk kullanıcı oturumu](KABUL_KRITERLERI.md#ilk-kullanıcı-oturumu) için katılımcı kanıtı bekleniyor. Önceki `083c850` fiziksel Windows GPU
[15/15 geçti](WINDOWS_RC_TEST.md). `408a808` için sanal makinede 14/15 geçti.
Donanım şartı olan test yazılım aygıtını reddetti.

## Otomasyon kapsamı dışındakiler (`BLOCKED_HUMAN`)

- `12.09`, `12.10`, `13.10` · İlk kullanıcı kendi görsel ve sesiyle iki sahne kursun, ilk takıldığı adımı kaydetsin ve paketi başka bilgisayarda çalıştırsın.
- `08.07`, `08.08`, `09.07` · Fiziksel ses ve kumanda gözlemleri VM ile kanıtlanamaz. Geliştirme bu gözlemler beklenmeden sürer.

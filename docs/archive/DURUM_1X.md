# Mathot 1.x Handoff Archive

Archived from `docs/DURUM.md` on 2026-12-30 during the 2.0.0 architecture cleanup.

# mathot · Proje durumu

[Ürün vizyonu](../VIZYON.md) · [Editör planı](../EDITOR_PLANI.md) · [Gelecek hedefleri](../UZUN_VADELI_PLAN.md) · [Önceki doğrulamalar](../DOGRULAMA_GECMISI.md)

## Sıradaki iş

[#96 · İlk kullanıcıyla iki sahneli oyun akışını ölç](https://github.com/bigsidechannel/mathot/issues/96)

30 Aralık 2026 · Gamepad başlatma, menü gezintisi (D-pad/South) ve bağlantı
kopması `edf6ca0` üzerinde Colab Linux Xvfb llvmpipe ile doğrulandı:
`apps/studio/gamepad.c`, `gamepad_test.c`, `virtual_gamepad.h`;
`build-gpu` (GCC) CTest 109/109, ASan/UBSan `editor.*` 20/20,
`clang-format-18` 0 hata. `logic_adv` testindeki replay sızıntısı giderildi.
Fiziksel oyun kumandası doğrulaması (`09.07`) insanda bekliyor.

30 Aralık 2026 · [D8.32–D8.33](../DALGA_KUYRUGU.md) `4226738` üzerinde Colab
Linux Xvfb llvmpipe ile doğrulandı: geriye uyumlu 1.x C23 kayıt sürümü göçü
(`MtSaveMigrateInfo`, `MtSaveMigrateFn`, `MtSaveReadOptions`, `MtSavePair`,
`mt_save_version`, `mt_save_remove`, `mt_save_write_versioned`,
`mt_save_read_migrated`, `mt_save_equal`; `include/mathot/save.h`,
`src/save/save.c`, `SaveHeader`) ve deterministik tekrar oynatma
(`MtReplayPlayer`, `mt_replay_hash`, `mt_replay_player_init`,
`mt_replay_player_feed`, `mt_replay_player_done`, sıkı `mt_replay_load`;
`include/mathot/net_replay.h`, `src/net/net_replay.c`), stüdyo/oyuncuda
`STUDIO_SAVE_VERSION_V1`/`V2`, `studio_save_slot_remove`,
`studio_save_slot_write_versioned`, `studio_save_slot_read_migrated`
(`v1->v2` şema göçü), `studio_save_slot_capture`/`apply`,
`STUDIO_REPLAY_ACT_JUMP`/`INTERACT`, `studio_replay_record_frame`,
`studio_replay_step_frame`, `studio_replay_apply_to_input`, `logic_rt`
telemetrisi, `package.c` geçici `.so.hot.`/`.dll.hot.` filtresi,
`mathot-player --load-save`/`--replay`, `tests/studio/logic_adv_test.c` ve
`scripts/studyo-oyun-mantigi.py` (`editor.logic_adv`) eklendi.
`clang-format-18` 0 hata, Clang-18 sıkı C23 derlemesi,
`run-clang-tidy-18 -p build-tidy` `CI_TIDY_RC=0`, `api-belgesi.py`
(**372 işlev**), `build-gpu` (GCC 13.3.0, SDL3 3.4.22,
`PLAYER_EDITOR_SYMS=0`), `--test-foundation` OK
(`STUDIO_C23_SDK_OK`, `STUDIO_PROF_REPLAY_D52_OK`,
`STUDIO_LEGACY_COMPAT_D62_OK`), `studyo-oyun-mantigi.py`
(`LOGIC_ADV_BUILD_OK score=29 keys=1 fsm=Boosted rhash=b50477a869c59c25
shash=24adda191edb66f0 events=7`, `LOGIC_ADV_SAVE_VER_OK v1_src=1 v2_src=2
score=25 hash=029125213f73e14b px_diff=0 bad_rejected=3`,
`LOGIC_ADV_REPLAY_OK score=29 keys=1 fsm=Boosted hash=24adda191edb66f0`,
`logic_adv_ok save_ver_parity=1 c23_replay_parity=1 pak_parity=1
bad_rejected=1`), `studyo-guncelleme.py --player` (`update_saves_ok os=Linux
slots=3 valid=3 corrupted=1 rollback=sha_match legacy_reopen=3
legacy_player=1`), `build-gpu` hedefli CTest **6/6** (18,19 sn;
`editor.invalid_test_args` 0,14 sn, `player.invalid_args` 0,25 sn,
`editor.input_ui_adv` 8,04 sn, `editor.asset_adv` 1,74 sn,
`editor.logic_adv` 7,65 sn, `build.gpu_manifest` 0,36 sn), `build-debug`
CPU CTest **76/76** (249,91 sn; `SAVE_MIGRATION_CORE_OK v1_src=1 v2_src=2
equal=1 sim_hash=c772128861b102b7 rejected=7`, `C23_REPLAY_CORE_OK events=10
replay_hash=7956b72c4fe98103 state_hash=bb9029b4cd1fcec1 fps60_eq=1
var_dt_eq=1 bad_rejected=6`), `build-asan` (Clang-18, ASan+LSan) **76/76**
(261,93 sn), `build-ubsan` (Clang-18) hedefli **9/9** (0,97 sn;
`save.*` + `editor.*` + `script_net.*`) ve `build-release` (GCC)
`tuketici-kontrol.py --migration --cc gcc` (19 hata kodu eşliği + **47/47**
eski tüketici göçü) geçti. [Hedef haritasında](../atlas/README.md) **108/117**
ölçüt tamamlandı (%92,3; Alan 11 `Oyun mantığı` **11/11**). Sıradaki
otomatik adaylar: Alan 12 (`12.08`, Üretim editörü) ve Alan 13 (`13.08`,
Dağıtım ve kalite).

D8.29–D8.31 (`10.06`–`10.08`) `5c0fa0f` (`91d7a0c` CI 8/8) üzerinde,
D8.25–D8.28 (`09.03`–`09.06`) `6f9e546` (`22f366f` CI 8/8) üzerinde,
D8.21–D8.24 (`08.03`–`08.06`) `9917859` (`f17cb47` CI 8/8) üzerinde,
D8.18–D8.20 (`07.06`–`07.08`) `d02610f` (`d068c85` CI 8/8) üzerinde,
D8.14–D8.17 (`05.04`–`05.07`) `c0a5cdd` (`b531792` CI 8/8) üzerinde,
D8.11–D8.13 (`04.08`–`04.10`) `eae7850` üzerinde, D8.8–D8.10
(`03.07`–`03.09`) `b5afbd5` üzerinde kapanmıştı.

D8.5 Colab Linux Debug `d3c8cee` üzerinde [1.0.0 hata kodu
karşılaştırması](../API.md) 19 sonuçta eşleşti. Özgün günlük testi ve 47
eski tüketici geçti. Süre sınırını aşan `tools.consumer_colab` testi
`419f80b` ile aynı 30 saniye sınırı içinde 13,46 saniyede geçti.

D8.4 `a44f111` Linux Colab GCC 13.3.0 üzerinde [iş kuyruğu](../../src/jobs/README.md)
testini 10 Debug, 10 Release ve 10 ASan+UBSan koşusunda geçti. 31 bekleme
yuvasına dört üreticiden 491.590 iş kabul edildi. Kayıp ve yinelenme sıfır.
LSan açık, bastırma yoktu. En küçük Release kurulumu 45/45 geçti.
`scripts/tuketici-kontrol.py build-min --cc gcc --config Release`
yeni iş kuyruğunu bağımsız tüketicide doğruladı. `419f80b` Colab Linux
üzerinde Valgrind Helgrind ve DRD varsayılan ayarlarla sıfır hata bildirdi.
TSan bellek eşleme hatasıyla başlamadı. MinGW ile çapraz derleme yapıldı,
Windows'ta çalıştırma sınanmadı.

Motor sürümü 1.43.0, uyumlu API eklemeleri 1.44.0 adayıdır.
[Her değişiklik hemen eşitlenir](../../AGENTS.md). Gönderilmiş olması tek
başına test kanıtı değildir.

#96 için ilk kez kullanan bir katılımcının temiz kurulumdan iki sahneye,
kaydetme, yeniden açma ve taşınan paketi çalıştırmaya kadar karşılaştığı
ilk engeli kaydet. [#73](https://github.com/bigsidechannel/mathot/issues/73)
teknik deneyi bu gözlemi kapsamaz. Fiziksel Windows GPU ve hoparlör
deneyleri de bekliyor.

## D7.33 ve D8.1–D8.3 doğrulama geçmişi

29 Aralık 2026 · D7.22 (`3ee5c55`) sonrasında D7.23–D7.33, D8.1 ve
[ilerleme göstergesi](../atlas/README.md) eklendi. Artık her değişiklik
[depo kuralına](../../AGENTS.md) göre hemen GitHub ile eşitlenir.
Uzak dalın eşleşmesi test veya sürüm yayını kanıtı sayılmaz.
D7.22 de `[skip ci]` ile gönderildi. O sürümün 71/71 Debug ve iki ASan
araç testi GitHub doğrulaması değildi. Motor sürümü 1.43.0.

D7.33'te `scripts/test-verisi.sh` içindeki satır içi PNG başlık
kontrolü ortak `studio_png.py` modülüne
(`read_png(..., expected_size=(16, 12))`) taşındı ve betik başında
`studio_png.py` dosyasının mevcut, boş olmayan ve sembolik bağlantı
olmayan normal bir dosya olduğu denetlendi.
`tests/build_sync_fixtures.py` gerçek RGB8 PNG üretimi, 11 bozuk
akış/parça/biçim/boyut durumu, eksik/sembolik bağlantılı
`studio_png.py` reddi ve sentinel koruma testiyle güncellendi;
`tests/studio_png_stream.py` ise `test-verisi.sh` içinde satır içi
PNG/zlib kontrolü kalmadığını ve depo fikstür PNG'lerini (`red.png`,
`green.png`) `16x12` RGB8 olarak doğruladı. `docs/atlas/progress.svg`
ve `docs/atlas/index.html` güncel kuyruğa göre Colab'da yeniden üretildi.

Colab'da `MATHOT_TEST_TIMINGS=1 ctest --test-dir build-debug -j1` ve
aynı komutun `build-asan`, `build-ubsan` koşuları (`MATHOT_GRAPHICS=OFF`,
`MATHOT_FILES=ON`, `MATHOT_AUDIO=ON`, GCC 13.3.0) ayrı ayrı **74/74**
geçti. Sanitizer denetimi derlenen C koduna uygulanır, Python betiklerine
uygulanmaz. Toplam süreler Debug 155,46 sn, ASan 155,87 sn, UBSan
156,92 sn. Öne çıkan gruplar (Debug / ASan / UBSan sn):
`build_sync_fixtures` 8,78/8,36/8,54; `studio_png_stream`
0,93/0,91/0,91; `docs.progress_atlas` 0,23/0,23/0,22;
`docs_quality_pack` 9,01/8,58/8,85; `task_art_zorder`
10,97/11,16/10,91; `merge_atlas` 3,33/2,75/2,84;
`frame_scale_update` 10,10/10,14/10,35; `studio_pack_audit`
6,11/6,33/6,51; `studio_delivery_scenes` 20,84/20,75/20,73;
`studio_anim_recovery` 9,51/9,23/9,65; `studio_merge_anim_perf`
5,31/5,77/5,78; `studio_splitter_parity_atlas` 12,13/12,11/12,23;
`studio_gizmo_ergonomy_drawer` 14,68/15,13/15,22;
`studio_project_guard_sample` 10,92/11,05/11,10.

Colab'da `kalite-kontrol.py`, çevrimdışı `belge-kontrol.py` (Colab'da
GitHub oturumu bulunmadığından `--canli` çalıştırılmadı; `#96` açık
durumu yerelde salt okunur GitHub API sorgusuyla doğrulandı),
`progress_atlas.py --check`, `tests/progress_atlas.py`,
`tests/build_sync_fixtures.py`, `tests/kalite_kontrol.py` (4/4),
`tests/gorev.py` (2/2), `tests/studio_display.py` (3/3),
`tests/studio_png_stream.py` (12/12), `tests/docs_quality_pack.py`,
`tests/task_art_zorder.py`, gerçek `ffmpeg 6.1.1` ile
`bash scripts/test-verisi.sh` (0,59 sn, 6/6 dosya; `red.png` 99 B ve
`green.png` 98 B `16x12` RGB8), depodaki 21/21 PNG, 9/9
`assets/editor/*.png`, 2/2 `docs/ui/align-zorder-*.png` ve 2/2
`tests/fixtures/images/*.png` geçti. D7.33'te editör çizimi
değişmediği için D7.28 sanal editör ekran kanıtları geçerli kaldı.

README'deki [2D hedef haritası](../atlas/progress.svg) ve [etkileşimli
panel](../atlas/index.html) aynı katalogdan üretildi. 29 Aralık'ta 117
ölçütün 78'i tamamlandı (%66,7). Fizik alanı 8/8 oldu.
D8.1 Colab Debug üzerinde `1c0bb38` ile 74/74 geçti (266,53 sn).
D8.2 `4c174f0` üzerinde Linux Debug CPU yapılandırmasında iki fizik,
adv2d ve atlas testleri 4/4 geçti. Tam Git geçmişiyle
`scripts/tuketici-kontrol.py build-debug --cc /usr/bin/gcc --config Debug --migration`
47 eski tüketicide geçti. Grafik kapalı, dosya ve ses açıktı.
D8.3 [uzun oturum ölçümü](../../src/pool/README.md) `8ba84ce` ile geçti.
Colab GCC 13.3.0 üzerinde `tests/pool.c` ve `src/pool/pool.c` aşağıdaki
dört fizik profiliyle derlendi. ASan sızıntı denetimi açıktı, bastırma
kullanılmadı. 216.000 karede tepe 64 yuva ve 896 bayt, kapanışta
0 yuva ve 0 bayt ölçüldü. Sonraki otomatik iş [D8.4](../DALGA_KUYRUGU.md)
iş kuyruğunu yük altında kayıpsız kapatma ölçütüdür.
D8.2 için [yatay platform ve mesafe bağı](../../src/physics/README.md)
ölçütleri 06.06 ve 06.07, `5e88281` üzerinde Colab GCC 13.3.0 ile geçti.
`tests/physics2.c` dosyası `src/input/input.c`, `src/core/log.c` ve
`src/physics/physics2.c` ile `-std=c2x -Wall -Wextra -Werror -Iinclude`
ve `-lm` kullanılarak ayrı ayrı çalıştırıldı. Debug (`-O0`), Release
(`-O2 -DNDEBUG`), ASan (`-O1 -fsanitize=address -no-pie`) ve UBSan
(`-O1 -fsanitize=undefined -fno-sanitize-recover=undefined`) geçti.
Bu sonuçlar fizik testine aittir. Tam motor ve GPU kapsamı ayrıdır.
#96 ve fiziksel
Windows GPU/hoparlör doğrulaması BLOCKED_HUMAN altında.

Temiz kurulumdan başlayarak iki sahne oluşturma, kaydetme, yeniden
açma ve taşınan paketi çalıştırma sırasında ilk takılma noktasını kaydet.
[#73](https://github.com/bigsidechannel/mathot/issues/73) teknik deneyinin
kapatmadığı kısım gerçek katılımcı gözlemidir. Otomatik testler bunun
yerine geçmez. Fiziksel Windows GPU ve hoparlör de ayrıca sınanmalı.

## Progress Atlas · 29 Aralık 2026 · D8.1 öncesi ilk kayıt

[Progress Atlas](../atlas/index.html) 13 ürün alanındaki 117 kabul ölçütünü
kare haritası olarak gösterir: 72/117 doğrulandı (%61,5), son 7 günde +35.
Bu oran motorun genel tamamlanma yüzdesi değildir; kanıtı eklenmemiş
ölçütler "kanıt aranıyor" olarak kalır. #96 ve fiziksel cihaz ölçütleri
"insan / cihaz" durumundadır ve test tarafından tamamlanamaz.

Kaynak [atlas/kriterler.tsv](../atlas/kriterler.tsv) ve [DALGA_KUYRUGU.md](../DALGA_KUYRUGU.md).
Bunlardan biri değişince `python3 scripts/progress_atlas.py` ile
`progress.svg` ve `index.html` yeniden üretilir; `docs.progress_atlas`
CTest'i güncel olmayan çıktıyı, bozuk satırı ve sahte tamamlamayı reddeder.
Colab'da üretim, test (0,35 sn) ve Chromium'da masaüstü/mobil panel
etkileşimleri (sekme, filtre, kare seçimi, klavye, ipucu) konsol hatasız geçti.
Etkileşimli panel GitHub'da kaynak olarak görünür; tarayıcıda yerel açılır veya GitHub Pages açılırsa (bekleyen karar) yayınlanabilir.

## Temasta nesne toplama kuralı · 28 Aralık 2026

[#166](https://github.com/bigsidechannel/mathot/issues/166) için `Rules`
sekmesine temasta hedef nesneyi toplayan `+ Collect` (`SR_ACT_COLLECT`) eylemi
eklendi. Aynı temastaki `+ Score` ve `+ Audio` kuralları kural sırasından
bağımsız çalışır; hedef adım sonunda gizlenir, sonraki adımlarda tekrar temas
tetiklemez ve katı çarpışması devre dışı kalır. `Timer` `restart` ve `Stop`
sahneyi temiz geri yükler; geçici `consumed` alanı sahneyi kirletmez.
Araç çubuğu düğmeleri (`+ Move`, `+ Audio`, `+ Score`, `+ Collect`,
`+ Restart`, `Clear`, `Undo`, `Trace`) hem `1360x824` hem `960x660` boyutunda
tek sırada, sıfır kırpma ve çakışmayla doğrulandı (`studyo-kurallar.py` 2 PNG
görsel inceleme). Fedora 45, RTX 5070 Laptop, X11, tek işçi: `build-gpu`
48/48 (`STUDIO_COLLECT_RULE_OK`), ASan/UBSan+LSan 70/70, `studyo-koruma.py`,
`studyo-teslim.py`, `studyo-coklu-sahne.py` ve `studyo-zorder-hizala.py` (2/2
referans görsel birebir eşleşme) geçti.

## Paketlerde editör durumu · 28 Aralık 2026

[#165](https://github.com/bigsidechannel/mathot/issues/165) için editörde
kurulan iki sahneli proje paketlenince `scene2.mtscene.autosave` kurtarma
kopyası pakete giriyordu. Editörün dışa aktarması ve `oyun-paketle.py`
`.selection` ile birlikte `.autosave` dosyasını dışlıyor. Kaynak proje
değişmiyor. `studyo-coklu-sahne.py` artık editörde kurulan iki sahneli
projeyi paketleyip temiz dizinde çalıştırır ve sahne geçişini doğrular.

## Sahne silme ve geçiş kuralları · 28 Aralık 2026

[#164](https://github.com/bigsidechannel/mathot/issues/164) için başka bir
sahnenin `Sahne` geçiş kuralı hedefini silmek kırık bir geçiş bırakıyordu.
Silme artık durur ve kural sırasını bildirir. Kural dosyası bozuk, okunamaz
veya sınırı aşıyorsa da durur. `studio_rules_load` bozuk dosyayı kısmen
yüklemek yerine reddeder. Beş hedef yazımı (tam yol, dosya adı, kısa ad, `./`),
üç sahneli proje ve bozuk dosya `scripts/studyo-coklu-sahne.py` ile sınandı.
Fedora 45, RTX 5070, X11, tek işçi: `build-gpu` 48/48, ASan/UBSan 70/70.

## Sahne silme ve geri alma · 28 Aralık 2026

[#163](https://github.com/bigsidechannel/mathot/issues/163) için iki sahneli
geçici projede ikinci sahne bozuldu. `File > Delete Scene` ana sahneyi
ve beş yan dosyasını kaybediyordu. Artık kalan sahne ve bağlantılar
önceden doğrulanıyor. Proje kaydı en son yazılıyor. Taşıma ve kayıt
hatalarında önceki dosyalar geri alınıyor. Güç kesintisi sınanmadı.

- Fedora 45, RTX 5070 Laptop, sürücü 620.85.02, Vulkan 1.4.357,
  Debug, tek işçi. [Kabul listesi](../KABUL_KRITERLERI.md) ile X11 üzerinde
  `build-gpu` 48/48, ASan/UBSan ve sızıntı denetimi ile GPU dışı 56/56,
  GPU 14/14. İki görsel referans birebir eşleşti.
- `python3 scripts/studyo-coklu-sahne.py build-gpu/mathot-editor` gerçek
  menüden iptali, bozuk sahne ve katmanı, yan dosya yolunda klasörü,
  geçici proje yolunda dosyayı ve klasörü sınar. Beş hatada dosyalar
  aynı kaldı. Başarıda eski yedek korundu, kalan sahne seçimiyle açıldı
  ve oyuncu iki nesne yükledi. 66 sahne deneyi de geçti. Wayland üzerinde
  aynı sahne deneyi ve 14/14 GPU testi bellek denetimiyle tekrar geçti.
- `CMAKE_BUILD_PARALLEL_LEVEL=1 CTEST_PARALLEL_LEVEL=1 python3 scripts/tuketici-kontrol.py build-gpu --cc cc --config Debug --migration`
  ile 40 eski tüketici derlenip çalıştı. 99.0.0 isteği reddedildi.
  Bu sonuç kaynak uyumluluğu içindir.
- [Windows iş akışı](../../.github/workflows/windows-gpu.yml) aynı deneyi
  paketlenmiş ikililerle çalıştırır. Teslimdeki commit ve iki uzak
  kontrolün sonucunu #163 kaydında karşılaştır.

## Seçim kalıcılığı ve Windows paketi · 28 Aralık 2026

[#161](https://github.com/bigsidechannel/mathot/issues/161) kapsamında
[seçim kaydı](../kararlar/002-secim.md), açılış ve paket filtresi eklendi.

**Yerel kabul.** Fedora 45, SDL X11, RTX 5070 Laptop, Debug, tek işçi.
Önce üçlü seçimin yeni süreçte kaybolduğu yeniden üretildi. Düzeltmeden
sonra sıra `2,3,4,5,1,6` iken birincil kimlik 1 ve grup `1,2,3` geri geldi.
Dar pencerede tekli seçim 3 geri geldi. Boş, eksik, bozuk, kilitli, gizli,
silinmiş kayıtlar ve taşıma hatasından sonra önceki kayda dönüş geçti.

- [Kabul listesi](../KABUL_KRITERLERI.md) ile `build-gpu` CTest 48/48
  (GPU test kaydı kapalı). `build-night-sanitize` ASan/UBSan ve sızıntı
  denetimi açık, GPU dışı 56/56 ve GPU 14/14. Dış istisnalar
  [lsan.supp](../../cmake/lsan.supp) içinde.
- `python3 scripts/kalite-kontrol.py --gorsel build-gpu` iki referansla
  birebir eşleşti. [#161 deneyi](../../scripts/studyo-zorder-hizala.py)
  normal ve bellek denetimli çalıştı. Gruplama için test son seçimi doğrudan
  atar. Taşıma, hizalama ve geri alma geçti. Bağımsız oynatıcı her iki
  çizim sırasında beklenen rengi üretti. Seçim dosyası dağıtım klasörüne
  ve doğrudan üretilen arşive girmedi.
- Wayland ile bellek denetimli 14 GPU testi ve #161 deneyi tekrar geçti.
  Görsel referans karşılaştırması yalnız X11 üzerinde yapıldı.

**Teslim kontrolü.** [Paket deneyi](../../scripts/studyo-paket.py) ayrıca
Linux ve Windows arşivlerinde seçim dosyasının atlandığını ve aynı adlı
oyun varlığının korunduğunu denetler. Linux oyunu boş dizinde açılır.
Windows arşiv denetimi tek başına Windows çalıştırma kanıtı değildir.
`d8f9a0b` uzak dala gitti.
[Windows paketinde](https://github.com/bigsidechannel/mathot/actions/runs/52328668069)
eksik boyutlandırma deneyi [#162](https://github.com/bigsidechannel/mathot/issues/162)
kapsamında eklendi. `926fe74` için [çekirdek](https://github.com/bigsidechannel/mathot/actions/runs/52329053741)
geçti. [Windows](https://github.com/bigsidechannel/mathot/actions/runs/52329054382)
yazılım sürücüsünde 13/14 beklendiği gibi geçti, yalnız fiziksel aygıt
koşulu reddedildi. Sonraki kısayol testi gizli nesnenin otomatik
seçilmesini bekliyordu. Artık boş seçimi denetleyip nesneyi ağaçtan
seçerek `Shift+F` odağını sınar. Sonuçlar #161 ve #162 kayıtlarında
aynı commit üzerinden izlenir. Sürüm
`1.43.0`, geriye uyumlu editör özelliği `1.44.0` adayında.

## Önceki geliştirmeler · 27–28 Aralık 2026

[Güncel altyapı özeti](../ALTYAPI_DEVIR.md) · [Açık teknik borçlar](../TEKNIK_BORCLAR.md)

[Colab işlemci testleri](../COLAB.md) isteğe bağlıdır. GCC 13 ile gerçek Colab CPU oturumunda b4934f4 kaynaklarının Debug testleri 53/53 geçti.

**28 Aralık 2026.** Beş dalgalık saf 2D motor denetimi ve geliştirmesi
tamamlandı (`22/22` temel test, `48/48` normal GPU `ctest`, `70/70`
ASan/UBSan/LSan `ctest`, `PLAYER_EDITOR_SYMS=0`, `state_diff=0`):
- **Mimari, bellek güvenliği ve geri alma (`library.c`, `edit_storage.c`,
  `commands.c`, `persistence.c`, `workspace.c`):** `studio_unload()`
  altında tüm Aşama 9–20 kaynakları temizleniyor; `<proje>/project.meta`
  FNV-1a hash + mtime yeniden içe aktarma takibi bağlandı; büyük/küçük harf
  ve `_` duyarsız girdi eylem eşleşmesi eklendi; `.input`/`.ui`/`.audio`/
  `.camera`/`.particles`/`.fsm` yan dosyaları tek atomik kaydet/geri al
  döngüsüne alındı; sistem düzeyinde Undo/Redo (`StudioSysSnap`, 32 adım)
  ve Play->Stop tam durum geri yükleme eklendi (`STUDIO_UNDO_RESTORE_OK`).
- **Vulkan 2D çizim hattı (`include/mathot/renderer.h`,
  `shaders/sprite.vert`, `src/renderer/vulkan/{internal.h,shader.c,sprites.c}`):**
  `MtFilterMode` (`MT_FILTER_LINEAR`/`MT_FILTER_NEAREST`), `MtBlendMode`
  (`MT_BLEND_ALPHA`/`MT_BLEND_ADDITIVE`), `MtSpriteRegion` ve
  `mt_renderer_sprite_regions()` eklendi; 2x2 UV atlas alt bölgesi, nearest
  piksel örnekleme, toplamsal parçacık karışımı ve 1.024 öğelik tek çizim
  yığını `tests/sprites.c` ile doğrulandı.
- **Canlı C23 SDK hot-reload, güvenlik ve simülasyon (`mathot_sdk2d.h`,
  `hot_reload.c`, `export_pak.c`, `package.c`, `sim.c`, `world.c`, `gizmo.c`):**
  Bağımsız `mathot_sdk2d.h` (`assets/editor/` kopyasıyla birlikte), aynı
  `.so/.dll` yolundan `dlopen` önbelleğini aşan canlı derleme/yeniden yükleme
  (`SDL_ReadProcess` `STDERR_TO_STDOUT` düzeltmesi dahil, `STUDIO_C23_SDK_OK`),
  `MPAK` küçük endian serileştirme, yol geçişi (`..`) reddi, 0 bayt dosya
  desteği (`STUDIO_PAK_SECURITY_OK`), `package.c` indeks doğrulama hatası
  düzeltmesi, `particles_mat.c` yerçekimi entegrasyonu, `coyote time`/
  `jump buffer`/eğim/materyal, A* yol bulma, 2D FK iskelet, uzamsal stereo
  ses ve normal-map gölgelendirme bağlandı.
- **7 sayfalı Obsidian Dark çalışma tezgahı ve bağımsız `--pak` oyuncu
  (`drawer.c`, `input_events.c`, `editor.c`, `player.c`):** Alt çekmecede
  `Input`, `HUD`, `Audio`, `Cam`, `AI/Feel`, `C23`, `Debug` sayfaları (32
  örnekli kare süresi çubuk grafiği dahil, sıfır ham hex), `F5`/`F6` hızlı
  kayıt/yükleme, tıklanabilir/odaklanabilir oyun içi HUD, başsız
  `mathot-editor --pack-pak <proje> <dosya.pak>` ve `project/` klasörü
  olmadan çalışan `mathot-player --pak <dosya.pak>` doğrulandı
  (`GOOD_PAK_RC=0`, bozuk arşiv `BAD_PAK_RC=1`).

**28 Aralık 2026.** Aşama 9–20 editör, çizim ve canlı oynatma entegrasyonu
tamamlandı (`STUDIO_LIVE_INTEGRATION_OK`, `PLAYER_EDITOR_SYMS=0`):
- **Canlı simülasyon ve `mathot-player` (`sim.c`, `player.c`, `library.c`):**
  Klavye/gamepad eylem haritası, 2D ses mikseri kanal kazancı, 2D kamera takibi/sınır/sarsıntı,
  2D parçacık adımlaması, zamanlayıcı/çarpışma -> FSM geçişi, C23 hot-reload adımı,
  kare-kare canlı debugger ve atomik yan dosya kaydetme/yükleme (`persistence.c`, `workspace.c`).
- **Ortak çizim ve editör araçları (`world.c`, `drawer.c`, `view.c`, `input_events.c`):**
  Çok katmanlı paralaks, 2D parçacık havuzu çizimi, anchor yerleşimli oyun içi HUD/UI çizimi,
  navigasyon ızgarası ve kamera sınırı röntgen katmanları, `p50`/`p95` canlı performans HUD'u,
  alt çekmecede `Particles` ve `Systems` sekmeleri ve `Tools -> Engine Systems` kısayolu.
- **Tek tık `.pak` dağıtımı (`package.c`):** `Package Game` artık her bağımsız pakette
  FNV-1a bütünlük doğrulamalı `game.pak` arşivi üretiyor.

**28 Aralık 2026.** Saf 2D motor üst dalga planının tamamı (Aşama 9–20,
4 dalga / 12 çekirdek modül) teslim edildi ve `mathot_studio_runtime` üzerinden
hem `mathot-editor` hem `mathot-player` için ortaklaştırıldı (`PLAYER_EDITOR_SYMS=0`):
- **Dalga 1 (Aşama 9–11):** Girdi eylem sistemi ve gamepad (`input_actions.c`,
  `.input`, `STUDIO_INPUT_ACTIONS_OK`), 10 anchor ve H/V konteynerli oyun içi
  UI/HUD (`game_ui.c`, `.ui`, `STUDIO_GAME_UI_OK`), 4 kanallı 2D ses mikseri
  ve uzamsal pan (`audio_mixer.c`, `.audio`, `STUDIO_AUDIO_MIXER_OK`).
- **Dalga 2 (Aşama 12–14):** İleri 2D kamera, pixel-perfect, sarsıntı ve
  8 katmanlı paralaks (`camera2d.c`, `.camera`, `STUDIO_CAMERA2D_OK`), 47-karo
  auto-tiling, parça görünürlüğü ve platformer fizik hissi (`tile_phys_adv.c`,
  `STUDIO_TILE_PHYS_ADV_OK`), 2D parçacık yayıcı havuzu ve normal-map 2D ışık
  gölgelendirmesi (`particles_mat.c`, `.particles`, `STUDIO_PARTICLES_MAT_OK`).
- **Dalga 3 (Aşama 15–17):** Durum makineleri (FSM), zamanlayıcılar ve sürümlü
  kayıt yuvaları (`fsm_save.c`, `.fsm`, `STUDIO_FSM_SAVE_OK`), 2D A* yol bulma,
  animasyon olay işaretleri ve 2D iskelet FK (`nav_anim_adv.c`,
  `STUDIO_NAV_ANIM_ADV_OK`), SDL3 tabanlı C23 hot-reload modül yükleyici
  (`hot_reload.c`, `STUDIO_HOT_RELOAD_OK`).
- **Dalga 4 (Aşama 18–20):** Kalıcı kimlikli varlık hattı ve atlas paketleyici
  (`asset_pipeline.c`, `.meta`, `STUDIO_ASSET_PIPELINE_OK`), kare-kare canlı
  debugger ve p50/p95 profiler (`live_debug.c`, `STUDIO_LIVE_DEBUG_OK`),
  bütünlük doğrulamalı tek dosya `MPAK` paketleyici (`export_pak.c`,
  `STUDIO_EXPORT_PAK_OK`).

**28 Aralık 2026.** Işıklandırma, gölgeler ve shader araçları (8/8) aşaması
tamamlandı — 8 aşamalı ana ürün planının tamamı teslim edildi:
dinamik `StudioLightingState` (noktasal ve yönlü 2D ışık kaynakları, sahne
nesnesine bağlama, yarıçap/şiddet/renk denetimi), fizik collider'ları ve
çarpışma karolarından türetilen gerçek 2D `mt_light2_sample` ışın-engel gölge
hesabı ile zemin gölgeleri, 6 shader ön ayarı (`None`, `Vignette`, `Sunset`,
`Night`, `Sepia`, `Noir`) + Vulkan SPIR-V `mt_renderer_effect` tam ekran efekti,
atomik `.lighting` yan dosya kalıcılığı (`mathot-lighting-v1`, gelecek sürüm
reddi ve sahne çoğaltma/silme eşliği), alt çekmecede `Effects` / `Lighting`
sekmesi ve `mathot-editor`/`mathot-player` ortak çizim yolu (`STUDIO_LIGHTING_OK`,
`PLAYER_EDITOR_SYMS=0`).

**27 Aralık 2026.** Animasyon zaman çizelgesi (7/8) aşaması tamamlandı:
dinamik kapasiteli `StudioTimelineBank` (6 özellik kanalı: `Pos X`, `Pos Y`,
`Rot`, `Scale X`, `Scale Y`, `Visible`; 5 geçiş eğrisi: `Linear`, `EaseIn`,
`EaseOut`, `EaseInOut`, `Step`), atomik `.timeline` yan dosya kalıcılığı
(`mathot-timeline-v1`, geçersiz/gelecek sürüm reddi ve sahne çoğaltma/silme
eşliği), alt çekmecede `Frames` / `Timeline` geçişli etkileşimli zaman cetveli,
playhead kaydırma, anahtar kare sürükleme, `50 ms` snap, canlı editör önizlemesi
ve `mathot-editor`/`mathot-player` ortak deterministik çalışma zamanı
(`STUDIO_TIMELINE_OK`, `PLAYER_EDITOR_SYMS=0`).

**27 Aralık 2026.** Tilemap düzenleyici (6/8) aşaması tamamlandı:
8'li karo paleti (Stone, Grass, Dirt, Sand, Water, Brick, Wood, Metal),
fırça/doldurma kovası (4-komşuluk BFS flood fill)/dikdörtgen boyama (canlı
önizlemeli)/damlalık (pick)/katman temizleme araçları, arka/ön katmanlı
palet çizimi (`world.c`, editör ve `mathot-player` birebir ortak), çoklu
karo kimliği kalıcılığı (`mathot-tiles-v1`, geçersiz ID ve gelecek sürüm
reddi) ve dar `152 px` Outliner uyumlu kompakt tilemap araç çubuğu
(`STUDIO_TILEMAP_OK`, `PANELS_160_ALL_OK`, `PLAYER_EDITOR_SYMS=0`).

**27 Aralık 2026.** Prefab ve çoklu sahne sistemi (5/8) aşaması tamamlandı:
genişletilmiş `mathot-prefab-v1` (rotasyon, görünürlük, `StudioCollider` fizik
verisi, `child_prefab` hiyerarşisi ve gelecek sürüm `v2+` reddi), örnekten
kaynağa uygulama (`PREFAB_APPLY`) ile otomatik sahne eşitleme, Outliner prefab
vurgusu, fizik/dönüş/görünürlük override takibi, atomik başlangıç sahnesi
güncellemesi (`mt_editor_project_set_main_scene`), sahne çoğaltma/silme/doğrudan
açma ve `mathot-player` + çalışma zamanı sahne geçişi prefab eşliği
(`STUDIO_PREFAB_MULTISCENE_OK`, `PLAYER_EDITOR_SYMS=0`).

**27 Aralık 2026.** Görsel collider ve fizik editörü aşaması tamamlandı:
dinamik kapasiteli `StudioPhysicsBank` (kutu/daire collider, Static/Dynamic/Kinematic
gövde, Trigger, katman/maske, ofset, yerçekimi, sürtünme ve sekme), atomik `.physics`
yan dosya kalıcılığı (gelecek sürüm reddi ve geri alma koruması dahil), tuvalde
görsel collider çizimi ile sürüklenebilir 4 yönlü boyutlandırma tutamaçları,
Inspector `Physics` kartı ve `mathot-editor`/`mathot-player` ortak deterministik 2D
fizik çözücüsü eklendi (`STUDIO_PHYSICS_OK`). İki referans PNG (`1360x824`,
`960x660`) görsel incelemeyle güncellendi.

## Temel mimari · 27 Aralık 2026 · Yerel çalışma ağacı

[Modül sınırları](../MIMARI.md) ve [ölçek deneyi](../KABUL_KRITERLERI.md)
güncellendi. Tek işçiyle Linux normal 48/48, ASan+UBSan GPU dışı 56/56,
X11 üzerinden sızıntı denetimi açık tam koşu 69/69. #161 X11 kabulü
mevcut dış sürücü istisnalarıyla geçti. İki boyutta yerel GPU ekranları
[referans PNG'lerle](../UI_REFERANSLARI.md) bayt bayt aynı. 40 eski tüketici
geçişi, Linux paket çalıştırma, Windows çapraz derleme ve ZIP içerik
kontrolü başarılı. Windows üzerinde çalıştırma ve uzak CI bekliyor.

Wayland GPU 11/13. renderer.sprites için libdecor yığınında 8 bayt,
renderer.present için küçültmeden sonra aşama 4 zaman aşımı gözlendi.
Bu iki sonuç X11 başarısıyla kapatılmadı. Görsel araçları tekrar yazma.
Sonraki temel iş adayı Studio ve MtEditorApp içinden oyuncunun ihtiyaç
duyduğu verileri daha küçük bir yapıya ayırmak. Yeni karar için kullanıcı
onayı al. Aşama 2 kapsamı değişmedi.

## Önceki yerel doğrulama

Adım 1 #159 (`cb0ca30`, CI `52093850966` 8/8) ve Adım 2 #160
(`0e9b77b`, CI `52120461985` 8/8) kapalı.
`VERSION` `1.43.0`; özellikler `1.44.0` adayında birikir.
#161 yerel kabul doğrulaması tamamlandı (`build-gpu`: `ZORDER_ALIGN_ALL_OK
shots_count=2 player_parity=1`, `46/46` CTest; `build-night-sanitize`
ASan+UBSan: `ZORDER_ALIGN_ALL_OK player_parity=1`, `54/54` GPU dışı CTest).
[Obsidian Dark](../UI_TASARIM_SISTEMI.md) yenilemesi yerelde uygulandı.
Tek üst sıra, katlanabilir alt panel, düz Outliner ve Inspector, tekil
çizim sırası ve ikonlu hizalama iki pencere boyutunda sınandı.
Son UI kabulünde GPU sızıntı denetimi kapalıydı. Önceki tam sanitizer
koşusunda renderer.sprites, renderer.present ve example.scenes başarısızdı
(Wayland/libdecor sızıntı raporları ve küçültme zaman aşımı). Tam GPU
süitinin geçtiği varsayılmamalı. [Görsel dayanaklar](../UI_REFERANSLARI.md).
[Ajan orkestrasyonu](../AJAN_ORKESTRASYONU.md) ve [2D motor hedefleri](../2D_MOTOR_YOL_HARITASI.md).

## Panel ayırıcıları ve temiz Content Drawer · [#160](https://github.com/bigsidechannel/mathot/issues/160)

- **Üretim ve mimari özet ([studio.h](../../apps/studio/studio.h),
  [sim.c](../../apps/studio/sim.c), [library.c](../../apps/studio/library.c),
  [view.c](../../apps/studio/view.c), [editor.c](../../apps/studio/editor.c))**:
  Güvenli min/max sınırları (`STUDIO_LEFT_MIN_W=152`,
  `STUDIO_RIGHT_MIN_W=204`, `STUDIO_BOTTOM_MIN_H=154`,
  `STUDIO_VIEWPORT_MIN_W=320`, `STUDIO_VIEWPORT_MIN_H=180`,
  `STUDIO_BOTTOM_MIN_W=608`), sistem boyutlandırma imleçleri (`EW`/`NS`),
  atomik `wbx` düzen kaydı (`console=0/1`), `NaN`/`Inf`/negatif/bozuk
  düzen reddi, küçültme/geri yükleme sırasında kullanıcı `panel_*`
  tercihlerinin korunması, dar `152 px` Outliner 2 satır Tile bar ve
  dar tuval (`320..379 px`) 2 satır yüzer kapsül düzeni uygulandı.
  [library.c](../../apps/studio/library.c) içinde `is_bundled_editor_file`
  yalnız dağıtılan `editor-data/<dosya>` ile bayt-bayt özdeş
  `assets/editor/` dosyalarını ve yalnız bu dosyaları içeren
  `assets/editor` klasörünü gizler; farklı içerikli aynı adlı dosyalar,
  karışık klasörler ve kullanıcı `icons`/`type` varlıkları korunur.
- **Gerçek SDL regresyon testi ([layout_test.c](../../tests/studio/layout_test.c),
  [editor.c](../../apps/studio/editor.c))**:
  `--test-panels-160` (`1360×824`) ve `--test-panels-160-compact`
  (`960×660`) eklendi; üç ayırıcı min/max sürükleme, odak/seçim/history
  undo-redo korunumu, dar Outliner Tile bar, dar tuval kapsülleri,
  min `154 px` yükseklikte `Folders` kaydırması, kullanıcı `icons`/`type`
  + gerçek dahili `assets/editor/icons.png` + farklı içerikli
  `assets/editor/type.png` + karışık klasör + saf dahili gizleme,
  `assets/editor/type.png` sürükle-bırak (`drag_ok=1`), `Console`
  (`console=1`) kaydı/geri yüklemesi, `F9`/`F10`/`F11`/`F12`,
  `MINIMIZED`/`PIXEL_SIZE_CHANGED`/`RESTORED`, 8 bozuk/NaN/dizin düzen
  reddi ve `F8` sıfırlama doğrulandı.
- **Doğrulama (Fedora 45, NVIDIA RTX 5070 Laptop Vulkan `1.4.357`, X11 +
  başsız Mutter 51.2 Wayland, sanal ses)**:
  `PANELS_160_OK compact=0/1 min_max=1 focus_hist=1 console_save=1
  corrupt=1 restore=1 folders_scroll=1 editor_filter=1 drag_ok=1
  clipped=0 overlap=0`,
  `python3 scripts/studyo-ayirici.py build-gpu/mathot-editor`,
  `studyo-olcek.py` (Wayland `1×` `zoom=63.750` ve `2×` `zoom=160.000`,
  her ikisinde `error=0.00000 px`, `step=5 picked=0`, `step=8 picked=8`;
  `studio_splitter_hit` yoğunluk çarpanı kaldırılıp ham piksel
  paylarına `5/5/3.5 px` alındı),
  `studyo-eslik.py` (`viewport=850x568 state_diff=0 PAE=257`;
  `--parity-preview` döngüsü harici X11 `SDLK_F1` olayından yalıtıldı),
  `studyo-perf-hud.py` (`perf_hud_ok toggle=1 play=1 clean=1`),
  `studyo-duzen.py`, `studyo-cekmece.py`,
  `--test-theme`/`--test-theme-compact`,
  `--test-shell`/`--test-shell-compact`, `studyo-gizmo.py`,
  `studyo-kurallar.py`, `build` CTest `44/44` ve `build-gpu` CTest
  `46/46` geçti. İki kalıcı PNG incelendi:
  `/tmp/mathot-160-shots/layout-drawer-1360x824.png` ve
  `/tmp/mathot-160-shots/layout-drawer-960x660.png`.
  1.x C23 uyumu ve Obsidian Dark korundu.


Onaylı `v1.43.0` sürümünün `VERSION` ve
[examples/consumer/CMakeLists.txt](../../examples/consumer/CMakeLists.txt)
karşılığı `1.43.0` oldu. Yayın engeli
`#158` (Windows GPU CI `52088674565`: `--test-anim-save` adım 8) için
[editor.c](../../apps/studio/editor.c) `save_current` kayıt koruması
değiştirilmeden [studyo-windows.cmd](../../scripts/studyo-windows.cmd)
içinde `--test-anim-save` ve `--test-anim-reload` aynı yeni ayrı alt
dizinde (`%run%\anim`) çalıştırıldı; loglar mevcut `%run%` altında
kaldı. Gerçek Linux (NVIDIA RTX 5070, X11) doğrulamasında aynı
dizinde `--test-rules` sonrası `--test-anim-save` adım 8'de reddedildi
(`editor_scene.*` SHA256 korundu), ayrı alt dizinde `anim-save` ve
`anim-reload` geçti ve önceki dosyalar korundu. Yayın engeli
`#157` (Windows GPU CI `52088355883`: `apps/studio/frame_perf_test.c`
`_WIN32` dalında `<psapi.h>`/`<windows.h>` sırası nedeniyle
`HANDLE`/`DWORD` tanımsız) `tests/studio/perf_test.c` sırasına
(`<windows.h>` önce) alınarak yerelde düzeltildi; `CMakeLists.txt`
değişikliği gerekmedi. `bash scripts/windows-gpu.sh` (`240/240`,
`mathot-windows-gpu.zip` SHA256 `b711884d24c4b864ad128a18ae9bad19b4d6b69a0cca0075006f6f17b6a3cdbe`),
Linux CTest `build` `44/44` ve `build-gpu` `46/46` geçti. CI ve paket
doğrulama sonuçları
[`v1.43.0` GitHub Release](https://github.com/bigsidechannel/mathot/releases/tag/v1.43.0)
kaydında izlenir.
[#154 · Rules sekmesinde +10 Score etiketinin kırpılmasını önle](https://github.com/bigsidechannel/mathot/issues/154)
(`ccaff60`, CI `52087807994` `8/8`) ve
[#156 · v1.43.0 aday belgelerini eşitle ve sürüm notu taslağını hazırla](https://github.com/bigsidechannel/mathot/issues/156)
(`097fc4b`, CI `52085492457` `8/8`) uzak depoda kapalıdır. #155
(`573e9a6`, CI `52084829257` `8/8`), #153 (`df37624`, CI `52082119805`
`8/8`) ve #152 (`ac1ed45`, CI `52080512115` `8/8`, ilk Windows Release
HTTP indirme hatası retry ile geçti) uzak depoda kapalıdır.

[#96 Editörün üretim hedeflerini boş projeden bağımsız oyuna kadar izle](https://github.com/bigsidechannel/mathot/issues/96)
ana takip olarak açıktır. #95, #97–#156 tamamlandı (#145 kullanıcı
**Seçenek 3** onayıyla `feddf3e` içinde kapatıldı; #141 `fd526ec` CI
`51975432038` `8/8` geçti; #146–#156 uzak depoda kapalı). Vizyon
`c136794` CI `51976269777` `8/8` geçti ve senkron temiz. `#138`,
`#141–#144` ve `#146–#155` birikimi [CHANGELOG.md](../../CHANGELOG.md)
içinde `1.43.0 — 2026-12-27` başlığına taşındı (`Yayımlanmamış` boş
bırakıldı). Önceki sürüm:
[`v1.42.0` GitHub
Release](https://github.com/bigsidechannel/mathot/releases/tag/v1.42.0).
26 Aralık 2026 [vizyon kararıyla](../VIZYON.md) Mathot profesyonel, hızlı
ve eksiksiz bir 2D oyun üretim ortamı olmayı hedefler; temiz projeden
bağımsız oynanabilir 2D oyuna giden akış önceliklidir, 3D/Unreal klonu
hedefi yoktur. Mevcut 1.x C23 API, 3B modülleri ve geçmiş kanıt korunur;
yeni 3B editör yatırımı güncel yol haritasından çıkmıştır ve koşullu
öneriler onay taşımaz. `#96`, insan katılımcısı (#73 dış kullanıcı
oturumu) ve fiziksel Windows GPU/hoparlör sınırları ayrı izlenir.

## Rules sekmesinde `+10 Score` kırpma düzeltmesi · [#154](https://github.com/bigsidechannel/mathot/issues/154)

- **Düzeltme ([view.c](../../apps/studio/view.c))**: `rule_browser`
  satır sütunları `col_gap = th->space_xs` (`4 px`) token boşluğuyla
  hizalandı: `num` sağ sınırı `row_r.x + 22 px` (`18 px`), tetikleyici
  `trig_w = 50 px` (`Input` `36`, `Timer` `38`, `Invalid` `46`, `Collide`
  `48 px`), eylem `act_w = 68 px` (`Move` `35`, `Audio` `36`, `Scene`
  `40`, `Invalid` `41`, `+10 Score` `65 px`) ve detay başlangıcı
  `detail_x = act_x + act_w + col_gap` (`row_r.x + 152 px`; önceki
  `150 px` ile yalnızca `2 px` fark, sağ tıklama alanları ve düğme
  davranışı aynen korundu, sabit etiketlerde ellipsis kullanılmadı).
- **Gerçek regresyonlar ([delivery_test.c](../../tests/studio/delivery_test.c),
  [rules_test.c](../../tests/studio/rules_test.c),
  [studio.h](../../apps/studio/studio.h), [editor.c](../../apps/studio/editor.c),
  [studyo-teslim.py](../../scripts/studyo-teslim.py),
  [studyo-kurallar.py](../../scripts/studyo-kurallar.py))**:
  - `delivery_test.c` adım 30'daki `FILTER, 4` sekme geçişi kaldırıldı;
    kayıt öncesi (adım 30) ve sonrası (adım 31) gerçek `Rules` sekmesinde
    `s->filter == 6`, `!s->show_log`, `s->ui_clipped_count == 0` ve
    `rules_ui_hits_ok(s)` (sınır + sıfır çakışma + tüm araç/satır düğmesi
    erişilebilirliği) doğrulanır (`DELIVERY_BUILD_OK ... tab=rules
    rules_hits_ok=1 clipped=0`).
  - `rules_test.c` ve `studyo-kurallar.py` iki boyutta (`--test-rules`
    `1360×824` ve `--test-rules-compact` `960×660`) tüm 4 kural türünü
    (`Input/Move`, `Collide/Audio`, `Collide/+10 Score`, `Timer/Scene`)
    aynı anda çizip kırpma (`0`), çakışma (`0`) ve `+10 Score` satırı
    `Target`/`Source`/`^` tıklama davranışını doğrular (`rules_ok` satırı
    `studyo-windows.cmd` uyumluluğu için birebir korundu).
- **Önce başarısız -> Sonra başarılı kanıt (Fedora 45, NVIDIA GeForce
  RTX 5070 Laptop GPU Vulkan `1.4.357`, X11 + başsız Mutter 51.2
  Wayland, sanal ses)**:
  - **Kırmızı faz (`view.c` değişmeden)**: `studyo-kurallar.py`
    (`compact=0` ve `compact=1`) `rules step 22: ... filter=6 count=4
    clipped=1` (`rc=1`); `studyo-teslim.py` `delivery build step 30
    (Rules): ... filter=6 clipped=1 hits_ok=1` (`rc=1`).
  - **Yeşil faz (`view.c` sonrası)**: `build` CTest `44/44`, `build-gpu`
    CTest `46/46`, `build-gfx-release` CTest `73/73` (`0` uyarı),
    `studyo-teslim.py build-gpu` (`DELIVERY_BUILD_OK compact=0/1 ...
    tab=rules rules_hits_ok=1 clipped=0`, `DELIVERY_INTEGRATED_OK ...`,
    `delivery_ok ... integrated=ok two_scales=ok`), `studyo-kurallar.py
    build-gpu/mathot-editor --shots-dir /tmp/mathot-154-shots`
    (`rules_ui_ok compact=0/1 ... all_types=4 score_row=1 overlap=0
    clipped=0`, `RULES_SHOTS_OK count=2`), `studyo-cekmece.py`,
    `--test-theme`/`--test-theme-compact`,
    `--test-shell`/`--test-shell-compact`, `studyo-raf.py` (Wayland
    `1×`/`2×` `4/4` `overlap=0`), `studyo-kural-izle.py`,
    `studyo-kural-izle-ui.py`, `studyo-tani.py` ve `clang-format 18.1.8`
    geçti. İki kalıcı PNG incelendi:
    `/tmp/mathot-154-shots/rules-1360x824.png` ve
    `/tmp/mathot-154-shots/rules-960x660.png`. `ccaff60`, CI
    `52087807994` `8/8` geçti ve `#154` uzak depoda kapatıldı; fiziksel
    Windows GPU/hoparlör sınanmadı, 1.x C23 uyumu korundu, onaylı
    `v1.43.0` sürümüne dahil edildi.

## Çok nesneli ve animasyonlu 2D sahne kare maliyeti · [#155](https://github.com/bigsidechannel/mathot/issues/155)

27 Aralık 2026, Fedora 45 (NVIDIA GeForce RTX 5070 Laptop GPU `620.85.02`
Vulkan `1.4.357` ve Mesa `llvmpipe`, X11, sanal ses) üzerinde editör
(`mathot-editor`, `1360×824` ve `960×660` düzenleme + `1360×824` oynatma)
ve bağımsız oyuncuda (`mathot-player`, `960×600`) aynı çok nesneli ve çok
animasyonlu 2D sahne (`128` nesne, `16` klip = `8` PNG × 4 kare + `8`
`mathot-atlas-v1` × 4 kare, `32` karo, `3` kural; `15` ısınma + `120`
sabit kare) için kare başına `malloc`/`calloc`/`realloc`, draw sayısı,
aşama süreleri (`step`/`draw`/`present`) ve kaynak ömrü ölçüldü
([alloc_probe.c](../../tests/alloc_probe.c),
[frame_metrics.c](../../apps/studio/frame_metrics.c),
[perf_test.c](../../tests/studio/perf_test.c),
[studyo-kare-olcum.py](../../scripts/studyo-kare-olcum.py)):

- **Kök bulgular (Önce)**:
  - `step` ve `draw` aşamaları sabit durumda `0` dinamik tahsis yaparken,
    tüm kare içi tahsisler `mt_renderer_present` yolundaydı:
    `bind_textures` her karede `vkResetDescriptorPool` + draw başına
    `vkAllocateDescriptorSets`/`vkUpdateDescriptorSets` çağırıyor, Mesa
    `llvmpipe` üzerinde `editor_edit` için kare başına `3298` (`395.760` /
    120 kare), `player_play` için `428` (`51.033` / 120 kare) tahsis
    üretiyordu.
  - `mt_vk_texture` her sprite/glifte ~375 dokuluk bağlı listeyi doğrusal
    tarıyor; `view.c` sahne sprite'larını, karoları, ızgarayı, yuvarlatılmış
    kutuları ve metin gliflerini tek tek gönderiyor; `top()` `studio_dirty`
    özetini karede iki kez hesaplıyor; `studio_anim_resolve_node` her
    statik düğümde tüm `anim_runtime` listesini tarıyordu.
- **Düşük riskli iyileştirmeler (1.x C23 uyumlu)**:
  - [internal.h](../../src/renderer/vulkan/internal.h),
    [sprites.c](../../src/renderer/vulkan/sprites.c),
    [texture.c](../../src/renderer/vulkan/texture.c),
    [device.c](../../src/renderer/vulkan/device.c): Doku başına kalıcı
    `VkDescriptorSet` önbelleği ve `256`'lık serbest bırakılabilir havuz
    parçaları (`destroy_texture` geri iadeli), O(1) açık adresli doku
    arama tablosu (geri kaydırmalı silme), sürekli eşlenmiş (`MAPPED_BIT`)
    2× büyüyen örnek arabelleği ve eksen hizalı çizgi / `angle == 0` hızlı
    yolu.
  - [view.c](../../apps/studio/view.c), [sim.c](../../apps/studio/sim.c),
    [studio.h](../../apps/studio/studio.h): `mt_renderer_sprites` /
    `mt_renderer_lines` toplu yığın gönderimi (birebir aynı çizim sırası),
    tek `studio_dirty` hesabı ve `StudioAnimRuntime` için O(1) `clip_index`
    + düğüm kimliği aralığı hızlı elemesi.
  - [sprites.c](../../tests/sprites.c): `check_descriptor_churn` (`300` doku
    oluşturma/çizim/yarısını silme/yeniden oluşturma/tam bırakma ömür testi).
- **Önce -> Sonra sonuç özeti (ayrıntılı tablolar [PERFORMANS.md](../PERFORMANS.md))**:
  - **Draw sayıları (sabit)**: `editor_edit 1360×824` `1093`,
    `editor_edit 960×660` `918`, `editor_play 1360×824` `1059/1060`,
    `player_play 960×600` `138`.
  - **NVIDIA RTX 5070 X11 Release**: `editor_edit 1360×824` `cpu p50/p95`
    `1005.5/2065.2 -> 181.0/315.3 µs` (**5.56×**), `editor_edit 960×660`
    `1055.1/1853.9 -> 144.8/257.8 µs` (**7.29×**), `editor_play 1360×824`
    `1356.6/2175.8 -> 158.7/248.4 µs` (**8.55×**), `player_play 960×600`
    `66.7/101.1 -> 38.6/60.9 µs` (**1.73×**, `draw` `44.5 -> 20.0 µs`).
    `step` ve `draw` tahsisi `0`; `present` yolunda devam eden `~23`
    tahsis + `1` realloc NVIDIA/X11 WSI sunum sürücüsü kaynaklıdır.
  - **Mesa `llvmpipe` X11 Release**: `editor_edit 1360×824` kare başına
    tahsis `3298 -> 18` (**-%99.5**, 120 karede `395.760 -> 2.160`),
    `present p50` `10.44 -> 7.07 ms` (**-%32.3**), `cpu p50` `457.9 ->
    138.2 µs` (**3.3×**); `player_play 960×600` tahsis `428 -> 13`
    (**-%97.0**, `51.033 -> 1.584`). `present` yolundaki kalan `13–18`
    tahsis (`6–9` realloc) ICD/WSI iç tahsisleridir.
  - **Eşlik, kaynak ömrü ve görseller**: Tüm 4 kipte önce/sonra piksel
    farkı `PAE=0`, editör oynatma ve oyuncu durum özeti birebir eşit
    (`state_hash=0e4f1bc69e970917`, `score=110`), `tex_destroyed_delta=0`,
    kapanışta `375/375` doku serbest bırakıldı, `clipped=0`. Son iki
    görsel (`/tmp/mathot-155-shots/scene-perf-1360x824.png` ve
    `/tmp/mathot-155-shots/scene-perf-960x660.png`) incelendi.
- **Doğrulama (`573e9a6`, CI `52084829257` `8/8`, `#155` kapalı)**:
  Son şef tekrarında `build` çekirdek `44/44`, `build-gfx-release` X11
  `73/73`, iki GPU sanitizer (`build-night-sanitize` ASan/UBSan/LSan
  NVIDIA `67/67` ve Mesa `llvmpipe` `67/67`), birleşik teslim zinciri,
  `#36` `perf.benchmark` (`27.69 µs`, `checksum=3d838767a889d2f2`),
  `#56` `studyo-performans.py`, `#81` `studyo-harita-olcum.py`, `#124`
  `studyo-perf-hud.py`, `studyo-eslik.py`, `studyo-atlas-anim.py`,
  `studyo-sprite-anim.py`, `studyo-ergonomi.py` ve `studyo-cekmece.py`
  geçti. Wayland `window-minimize` zaman aşımı ve bir geçici kodsuz
  açılış hatası X11 yeniden çalıştırmada geçti; CPU/`present` süreleri
  çevreye bağlı zaman oynaklığı gösterir. Fiziksel Windows GPU sınanmadı;
  1.x C23 uyumu korundu, `VERSION` `1.42.0` kalır.

## Birleşik C23 ASan/UBSan ve uyarı denetimi · [#153](https://github.com/bigsidechannel/mathot/issues/153)

27 Aralık 2026, Fedora 45 Clang 23.1.8, Debug C23, `-Wall -Wextra
-Wpedantic` ve birleşik `-fsanitize=address,undefined
-fno-omit-frame-pointer -fno-sanitize-recover=undefined` ile 13 GPU
testindeki LeakSanitizer raporlarının kök nedeni kesinleştirildi:

- **Yüklenen modül eşlemesi ve bağımsız SDL3+Vulkan denemesi (sıfır motor
  kodu)**: `dlclose` öncesi `/proc/self/maps` anlık görüntüsü ve motoru
  bağlamayan bağımsız SDL3+Vulkan denemesi, 13 GPU testindeki tüm
  sızıntıların bayt bayt dış sistem/sürücü kitaplıklarından geldiğini ve
  motorda (`libmathot.a`) `0` bayt sızıntı olduğunu doğruladı:
  - **Mesa `26.3.2` llvmpipe X11**: `mathot_device_test` ve bağımsız
    probe birebir `50184` bayt / `914` tahsis (`libX11.so.6.4.0` `50056 B`
    / `913` + `libvulkan_lvp.so` `128 B` / `1`; doku/pipeline kullanan
    testlerde `libvulkan_lvp.so` `240 B` / `3`). `dlclose` modülleri
    çıkıştan önce unmap etmediğinde global kökler erişilebilir kaldığı
    için Mesa llvmpipe'ta **0 bayt sızıntı** ve **0 bastırma** ile 67/67
    geçer.
  - **NVIDIA RTX 5070 Laptop `620.85.02` Vulkan `1.4.357` X11**:
    `mathot_device_test` ve bağımsız probe birebir `77880` bayt / `1326`
    tahsis; `dlclose` korumasıyla iki koşu da birebir `27568` bayt / `411`
    tahsis (`libnvidia-glcore.so.620.85.02`, `libnvidia-glsi.so.620.85.02`
    ve sürücünün açtığı `libdbus-1.so.3`; ek swapchain yıkımında
    `libnvidia-glcore.so` `+5584 B` / `+3` tahsis). `libX11.so.6.4.0`,
    `libvulkan_lvp.so` ve `libvulkan_radeon.so` (`128 B`) yalnızca
    `dlclose` unmap kaynaklıdır.
  - **Wayland (`SDL_VIDEODRIVER=wayland`, NVIDIA)**:
    `mathot_device_test` (`335114 B / 7689`) ve bağımsız probe
    (`335071 B / 7689`) aynı dış yığını (`libSDL3` -> `libdecor-gtk` ->
    `libgtk-3` -> `libpango`/`libpangocairo` -> `libfontconfig.so.1`,
    `~312822 B / 7279`) ile NVIDIA/Mesa sürücü tahsislerini üretir.
- **Dar ve kanıtlı LSan yapılandırması**:
  [cmake/lsan.supp](../../cmake/lsan.supp) yalnız kanıtlı 4 dış kitaplığı
  (`libnvidia-glcore.so`, `libnvidia-glsi.so`, `libdbus-1.so`,
  `libfontconfig.so`) bastırır; motor (`libmathot.a`), `libSDL3`,
  `libvulkan` veya `<unknown module>` için genel bastırma yoktur.
  [tests/lsan_nodelete.c](../../tests/lsan_nodelete.c) ve
  [cmake/Sanitizer.cmake](../../cmake/Sanitizer.cmake)
  ([CMakeLists.txt](../../CMakeLists.txt)) yalnızca Linux ASan/LSan GPU test
  hedeflerinde `dlclose` unmap'ini durdurarak modül adlarını korur ve
  13 GPU CTest testine `LSAN_OPTIONS=path_list_prepend:suppressions=...`
  ekler (`libmathot.a`, normal derlemeler ve Windows GPU paketi
  değişmez).
- **Derleyici uyarı temizliği (`0` uyarı)**:
  [src/ui/text.c](../../src/ui/text.c) (`ascii_glyphs` `MATHOT_HAS_GRAPHICS`
  içine alındı),
  [tests/studio/sprite_anim_test.c](../../tests/studio/sprite_anim_test.c)
  (kullanılmayan `p` kaldırıldı) ve
  [tests/studio/map_perf_test.c](../../tests/studio/map_perf_test.c)
  (`uint32_t` döngü sayaçları); `apps/player/player.c` uyarısı `#152`
  (`ac1ed45`) içinde zaten giderilmişti. Normal, tam sanitizer ve
  grafiksiz sanitizer derlemelerinde `0` uyarı.
- **Doğrulama**:
  - `build-night-normal` (NVIDIA X11): `67/67`, `0` uyarı.
  - `build-night-sanitize` (`ASAN_OPTIONS=detect_leaks=1:halt_on_error=1`,
    `UBSAN_OPTIONS=halt_on_error=1`): NVIDIA X11 `67/67`, Mesa llvmpipe
    X11 `67/67`, Wayland `renderer.device` NVIDIA `1/1` ve Mesa llvmpipe
    `1/1`.
  - `build-night-core-sanitize` (grafik kapalı, SDL/dosya/ses açık, LSan
    etkin): `60/60`, `0` uyarı.
  - Hata yolları (LSan etkin): Mesa llvmpipe `mathot_device_test --hardware`
    beklenen red (`exit=1`, `0` sızıntı) ve geçersiz `SDL_VIDEODRIVER`
    reddi (`exit=1`, `0` sızıntı); ayrıca `platform.sdl_{init,create}_failure`
    ve `renderer.shader` geçti.
  - Negatif kontrol (`cmake/lsan.supp` + `tests/lsan_nodelete.c` etkin,
    NVIDIA X11 tam GPU pencere/çizici akışı): bilerek bırakılan `77 B`
    tahsis ve `mt_image_free` atlanan `mt_renderer_capture` (`65536 B`)
    tahsislerinin ikisi de LSan tarafından yakalandı (`exit=1`).
  - `libmathot.a` ve normal `mathot_device_test` ikililerinde `dlclose`
    simgesi yok; `clang-format --dry-run --Werror`,
    `tests/studio_display.py` (`3/3`) ve `scripts/belge-kontrol.py --canli`
    geçti. `df37624` ile CI `52082119805` `8/8` geçti ve `#153` uzak
    depoda kapatıldı. 1.x C23 uyumu korundu, `VERSION` `1.42.0` kalır.
    Sonuçlar ve komutlar [kalite planında](../KALITE.md).

## Birleşik bağımsız 2D oyun teslimi · [#152](https://github.com/bigsidechannel/mathot/issues/152)

Tek boş projeden bağımsız oynanabilir 2D oyun teslimi otomatik zinciri
tamamlandı ([delivery_test.c](../../tests/studio/delivery_test.c),
[editor.c](../../apps/studio/editor.c), [player.c](../../apps/player/player.c),
[studio.h](../../apps/studio/studio.h),
[CMakeLists.txt](../../CMakeLists.txt),
[studyo-teslim.py](../../scripts/studyo-teslim.py)):

- **Gerçek UI iki boyutta kurulum (`1360×824` ve `960×660`)**:
  `--test-delivery-build` / `--test-delivery-build-compact` boş projede
  gerçek SDL dosya bırakma ile 3 PNG, `mathot-atlas-v1` + sheet ve WAV
  aktarır; `File -> New Scene` ile `scene2.mtscene` oluşturur,
  Content Drawer `assets` klasöründen sürükle-bırak ve Inspector
  düzenlemeleriyle `Hero` (2 karelik PNG klip `150/200 ms`, `Loop`),
  `Beacon` (2 karelik kararlı ID Atlas klip `pose_a`/`pose_b`, `150/200 ms`,
  `Loop`) ve `Prop` nesnelerini kurar; `Rules` sekmesinde gerçek
  hareket (`4.0 u/s`), temas sesi (`assets/hit.wav`) ve temas puanı
  (`+10`) kurallarını ekleyip `S` ile `mathot-anim-v2` + `mathot-rules-v1`
  olarak kaydeder (`DELIVERY_BUILD_OK compact=0/1 scenes=2 nodes=3
  clips=2 rules=3 clipped=0`).
- **Ayrı süreçte yeniden açma + gerçek `File`/`Tools -> Package Game`**:
  `--test-delivery-reopen` normal ve kompakt projeleri yeni süreçte açar,
  `File -> Next Scene` ile iki sahne gidiş-dönüşünü doğrular, `File ->
  Package Game` ile bağımsız paket üretir ve `Tools -> Package Game`
  eksik oynatıcı enjeksiyonunda önceki paketin bayt bayt korunduğunu
  sınar (`DELIVERY_REOPEN_EXPORT_OK file_export=1 tools_guard=1`).
- **Taşınan Unicode paket başlatıcısı ve tek koşuda eşlik**:
  `apps/player/player.c` argüman ayrıştırıcısı `--test-right` ve
  `--anim-trace` seçeneklerini aynı koşuda birleştirecek ve
  `PLAYER_AUDIO_STREAM` kanıtı üretecek biçimde güncellendi. Paket
  boşluk + Türkçe/Unicode dizine (`Temiz Sistem/Taşınmış Oyun Şölen 152`)
  taşınır; tüm kaynak projeler ve dış varlıklar silindikten sonra
  `oyna.sh` farklı çalışma dizininden çalıştırılır. 24 sabit karelik
  aynı koşuda 24 `project_frame` satırı ve 48 animasyon iz satırı
  (PNG `node=1` + Atlas `node=2`, `0 -> 1 -> 0`) editörle birebir
  eşleşir (`audio_stream=1`, `audio_fires=1`, `score=10`); `f=0`, `f=12`
  ve `f=23` ekran görüntülerinde `Hero` (`red -> green -> red`), `Beacon`
  (`blue -> yellow -> blue`) ve `Prop` (`cyan`) pikselleri doğrulanır.
- **Hata korumaları ve test-only ayrımı**:
  `--test-delivery-missing` 5 eksik kaynak tanısını (`assets/png_b.png`,
  `assets/atlas_hero.atlas.json`, `pose_b`, `assets/hit.wav`,
  `assets/prop.png`) doğrular; `--test-delivery-save-fail` `.anim` (4) ve
  `.rules` (3) commit hatalarında tüm sahne dosyalarının bayt bayt
  korunduğunu ve kirli durumun sürdüğünü sınar. Test-only adımlar
  yorumla işaretlidir: `export_out_dir`/`export_base_override`, eşlik
  kamera oranı hizalaması (`home_zoom`), save-fail kirli mutasyonları ve
  `save_fail_commit = 4/3`.
- **Doğrulama (Fedora 45, NVIDIA RTX 5070 Laptop Vulkan `1.4.357`, X11 +
  Mutter Wayland, sanal ses)**:
  `44/44` çekirdek CTest (`build`), `46/46` grafik CTest (`build-gpu`),
  `scripts/studyo-teslim.py build-gpu --shots-dir /tmp/mathot-152-shots`
  (`DELIVERY_INTEGRATED_OK ...`, `DELIVERY_SHOTS_OK count=4`, `delivery_ok
  linux_app=mathot-1.42.0-Apps-Linux-x86_64.tar.gz nocode=matched
  integrated=ok two_scales=ok`), `studyo-paketle-editor.py`,
  `studyo-atlas-anim.py`, `studyo-sprite-anim.py`, `studyo-eslik.py`
  (`state_diff=0`, `PAE=257`) ve `studyo-ergonomi.py` geçti; 4 kabul
  PNG'si incelendi. Açık küçük bulgu: `apps/studio/view.c:1786`
  satırında `Rules` sekmesindeki `"+10 Score"` etiketi `65 px > 64.0f`
  (`1 px`) kırpma sayacı üretiyor (`view.c` kapsam dışı tutulduğu için
  `DERSLER.md` kaydına alındı; `#154` ayrı açıldı). `ac1ed45` ile
  CI `52080512115` `8/8` geçti (ilk Windows Release HTTP indirme hatası
  retry ile geçti) ve `#152` uzak depoda kapatıldı; fiziksel
  Windows GPU/hoparlör sınanmadı, 1.x C23 uyumu korundu, `VERSION`
  `1.42.0` kalır.

## Seçme, çoğaltma, silme, koruma ve Snap/ızgara ergonomisi · [#151](https://github.com/bigsidechannel/mathot/issues/151)

`#150` (`2c97667`, CI `52025466484` `8/8` geçti) üzerine açık `#151`
kapsamında editörün seçim, çoğaltma, silme, geri alma/yineleme ve
Snap/ızgara akışları sağlamlaştırıldı ([editor.c](../../apps/studio/editor.c),
[sim.c](../../apps/studio/sim.c),
[ergonomy_test.c](../../tests/studio/ergonomy_test.c),
[studio.h](../../apps/studio/studio.h),
[studyo-ergonomi.py](../../tools/mathot_cli.py)):

- **Tek/çoklu seçim, silme ve geri alma eşliği**: `Undo`/`Redo`
  (`MT_ECMD_UNDO`/`MT_ECMD_REDO`) ve `delete_selected_nodes` atomik
  sonraki sahne kopyasıyla geçmişe yazılır; `reconcile_selection` silinen
  veya kilitlenen kimlikleri birincil/çoklu seçimden temizler ve
  `picking_parent` / `anim_preview_node_id` durumlarını güvenle sıfırlar.
  `studio_new_project`, `studio_open_project`, `open_project_scene`,
  `load_current`, `MT_ECMD_ADD_NODE` ve `duplicate_selected` eski çoklu
  seçim sızıntısını temizler.
- **Katman/düğüm/oynatma korumaları**: `node_locked`
  (`studio_is_locked || studio_node_layer_locked`) seçim, hizalama,
  taşıma (`studio_move_selected`, `nudge_selected`, sürükleme) ve silme
  yollarına bağlandı. Oynatma sırasında `Add`, `Rule`, `Duplicate`,
  `Delete`, `Nudge`, `Align`, `Move`, `Undo` ve `Redo` engellenir.
- **Snap/ızgara ve negatif/off-grid başlangıç**: `snap_step_pos` ile
  çoğaltma (`duplicate_selected`) ve taşıma (`nudge_selected`) ızgara
  açıkken `0.25/0.5/1/2` adımlarında negatif ve off-grid başlangıçlardan
  hedef hücreye hizalanır; UTF-8 güvenli `Copy` adı kesmesi ve
  `autosave` güncellemesi korunur.
- **Kabul testi ve test-only ayrımı**:
  [ergonomy_test.c](../../tests/studio/ergonomy_test.c) ve
  [studyo-ergonomi.py](../../tools/mathot_cli.py) (`--test-ergonomy`,
  `--test-ergonomy-compact`, `--test-ergonomy-reopen`; en fazla 2 PNG:
  `ergonomy-1360x824.png` ve `ergonomy-960x660.png`) eklendi. Gerçek
  Outliner/Viewport seçimi, `Ctrl+D`, `Edit` menü `Duplicate`/`Delete`,
  Inspector `Copy`/`Delete`, `Delete` tuşu, lock/katman/playing koruma,
  Snap açık/kapalı (`0.25/0.5/1/2`), negatif/off-grid nudge ve sürükleme,
  çoklu göreli düzen (`Ctrl+A` + `Shift+Right`), üst/çocuk silme/geri
  alma, kimlik/asset/rotation/scale eşliği, tek adım undo/redo, redo dalı
  iptali ve yeni süreçte kaydet/aç sınanır. Test-only atamalar açıkça
  işaretlidir: başlangıç sahne düğümleri (`ParentA`, `ChildB`,
  `LayerLockedC`), kilitli katman kurulumu (`s->layers[0]`,
  `s->node_meta[0]`) ve `s->saved_hash` sıfırlaması.
- **Fixture düzeltmesi ve doğrulama**: İki PNG incelemesinde önceki
  `builtin:robot` yolunun yerleşik kütüphanede bulunmadığı ve `Missing`
  uyarısı ürettiği görüldüğünden başlangıç düğümleri gerçek yerleşik
  `sprites/box.png` varlığına taşındı; `node_asset_valid` ile başlangıç,
  kapanış ve yeni süreçte yeniden açma adımlarında `media` bulunma,
  `!audio && !broken && texture.id != 0` ve varlık eşliği doğrulaması
  (`assets_ok=1`) eklendi. `clang-format --dry-run --Werror` temiz;
  `build-gpu/mathot-editor` ile
  `SDL_VIDEODRIVER=x11 python3 scripts/studyo-ergonomi.py build-gpu/mathot-editor`
  iki boyutta geçti (`ERGONOMY_TEST_OK compact=0/1 size=1360x824/960x660
  ... assets_ok=1`, `ergonomy_reopen_ok count=4 parent_ok=1 dup_parity=1
  assets_ok=1`, `ERGONOMY_ALL_OK shots_count=2`). Şef Fedora NVIDIA RTX
  5070 Laptop Vulkan 1.4.357 X11 ve sanal sesle `44/44` CTest,
  `cogalt`/`coklu-islem`/`kilit`/`izgara`/`katman`/`hizala`/`panel`/
  `koruma`, tema, kabuk, Atlas ve PNG animasyonları (`state_diff=0`,
  `PAE=257`) geçti. İlk iki görsel incelendi; fixture düzeltmesi
  sonrasında geçerli medya testle doğrulandı. CI `52027680445` `8/8` geçti, `#151` kapalı,
  `VERSION`
  `1.42.0` yayımlanmamış birikim olarak kalır.

## Content Drawer, Console sekmesi, sade Status Bar ve görsel cila (Adım 3) · [#150](https://github.com/bigsidechannel/mathot/issues/150)

`#150` (`2c97667`, CI `52025466484` `8/8` geçti) uzak depoda kapatıldı.

27 Aralık 2026 kullanıcı onayıyla `#149` (`33c1e70`, CI `52023362263`
`8/8`) üzerine Adım 3 kapsamında alt panel, 2 sütunlu Content Drawer,
Console/Diagnostics erişimi, sade Status Bar ve son görsel cila uygulandı
([view.c](../../apps/studio/view.c), [editor.c](../../apps/studio/editor.c),
[library.c](../../apps/studio/library.c), [studio.h](../../apps/studio/studio.h),
[sim.c](../../apps/studio/sim.c), [theme_test.c](../../tests/studio/theme_test.c),
[studyo-cekmece.py](../../tools/mathot_cli.py),
[UI_TASARIM_SISTEMI.md](../UI_TASARIM_SISTEMI.md)):

- **Alt panel gerçek iki sekme (`Content Drawer` | `Console`)**: Alt
  panel başlık çubuğunda (`30 px`) `Content Drawer` (`BOTTOM_TAB, 0`) ve
  `Console` (`BOTTOM_TAB, 1`) gerçek sekmeleri kuruldu; `F7` ve `F11`
  mevcut görünürlük ve geçiş davranışları korundu. `Console` sekmesi
  `Output` (`CONSOLE_VIEW, 0`, son 6 durum iletisi) ve `Diagnostics N`
  (`FILTER, 3`, `DIAG_JUMP` atlaması) alt görünümlerini barındırır;
  tanı uyarısı oluştuğunda otomatik açılır.
- **2 sütunlu Content Drawer ve gerçek klasör ağacı**: Sol sütunda 6
  kategori (`All`, `Sprites`, `Audio`, `Animations`, `Effects`, `Rules`)
  ile gerçek proje/yerleşik klasör ağacı (`studio_refresh_folders`,
  `studio_asset_in_folder`, `All Folders`, `assets/` alt klasörleri ve
  `sprites/`, `FOLDER_TOGGLE` daralt/genişlet, `FOLDER_SELECT` filtre,
  `FOLDER_SCROLL` + fare tekerleği) yer alır. Sağ sütunda arama kutusu
  (`ASSET_SEARCH`/`ASSET_SEARCH_CLEAR`), bırakma ipucu, satır kaydırma ve
  düzenli çok satırlı kart ızgarası (`1360×824`'te 6×2, `960×660`'da 4×2
  kart; seçim, WAV önizleme ve viewport/Inspector'a sürükle-bırak)
  sunulur.
- **Duyarlı Animations / Effects / Rules düzeni**: `Animations` görünümünde
  tüm 3 PNG ve 5 Atlas düğmesi duyarlı satır akışı (`FlowRow`) ve iç
  kaydırma (`ANIM_SCROLL`) ile hem `960×660` hem `1360×824`'te çakışmasız
  ve taşmasız erişilebilir; `Effects` ve `Rules` tüm düzenleme işlevlerini
  sağ sütunda korur.
- **Sade Status Bar ve görsel cila**: Eski alt panel kısayol düğmeleri
  status bar'dan kaldırıldı; solda bağlamsal hover ipucu veya aktif seçim
  + durum özeti, sağda fare dünya koordinatı (viewport içinde) veya kamera
  konumu + `Zoom %` + `Grid` özeti gösterilir. Alt yardımcı dışa aktarım
  düğmesi yoktur (`File`/`Tools` menülerinde). `mathot-editor` ve
  `mathot-player` hedeflerine `-Wformat=2` eklendi ([CMakeLists.txt](../../CMakeLists.txt)),
  `sim.c` ve `editor.c` içindeki tüm format dizgeleri sabit string literal
  olarak uyarısız doğrulandı; dar Outliner karo barı genişlik oranı
  düzeltildi.
- **Doğrulama (Fedora 45, NVIDIA GeForce RTX 5070 Laptop GPU, Vulkan
  `1.4.357`, X11 + başsız Mutter 51.2 Wayland, sanal ses)**:
  - Çekirdek CTest `44/44`, `tests/studio_display.py` `3/3` geçti;
    `-Wformat=2` ile `mathot-editor` ve `mathot-player` sıfır uyarı.
  - `--test-shell` / `--test-shell-compact` (`clipped=0`),
    `--test-theme` / `--test-theme-compact` (`menus=5 bottom_tabs=2
    cats=6 clipped=0 tokens_ok=1`),
    `scripts/studyo-cekmece.py --shots-dir /tmp/mathot-150-shots`
    (`DRAWER_TEST_OK compact=0/1 folders=5 grid_rows=2 drag_added=1
    anim_btns=8 console_ok=1 clipped=0`, `DRAWER_ALL_OK shots_count=6`)
    geçti. Şef iki boyuttaki dört ekran görüntüsünü (`drawer` iki boyut,
    `drawer-anim` kompakt, `drawer-console` normal) önceki görsellerle
    karşılaştırdı; alt sekmeler, hizalama ve kartlar okunaklı.
  - Wayland `scripts/studyo-raf.py` (4/4: `1×`/`2×` × `1360×824`/`960×660`,
    `tabs=2 cats=6 overlap=0`), `scripts/studyo-erisim.py` (`1×`/`2×`) ve
    X11 üzerinde `studyo-{varlik-arama,tani,kurallar,anim,efekt,duzen,eslik,panel,koruma,prefab-ui,paketle-editor,atlas-anim,sprite-anim}.py`
    (13/13; oyuncu eşliği `viewport=850x568 state_diff=0 PAE=257`) geçti.
  - `clang-format --dry-run --Werror` temiz; fiziksel Windows GPU/hoparlör
    sınanmadı. 1.x C23 API korundu, `VERSION` `1.42.0` yayımlanmamış
    birikim olarak kalır (kullanıcı kararı olmadan `1.43.0` yapılmaz).

## Menü, tek Toolbar, Viewport kapsülü ve Outliner/Inspector (Adım 2) · [#149](https://github.com/bigsidechannel/mathot/issues/149)

`#149` (`33c1e70`, CI `52023362263` `8/8` geçti) uzak depoda kapatıldı.

27 Aralık 2026 kullanıcı onayıyla `#148` (`a1cf303`, CI `52020243940`
`8/8`) üzerine Adım 2 kapsamında üst kabuk, viewport katmanı, Outliner
ve Inspector yeniden yapılandırıldı
([view.c](../../apps/studio/view.c), [editor.c](../../apps/studio/editor.c),
[sim.c](../../apps/studio/sim.c), [studio.h](../../apps/studio/studio.h),
[UI_TASARIM_SISTEMI.md](../UI_TASARIM_SISTEMI.md)):

- **İnce Menu Bar + tek Toolbar (çift üst şerit kaldırıldı)**: `40 px`
  viewport üst şeridi kaldırılarak viewport doğrudan `56 px` üst kabuk
  altından başlatıldı (`1360×824` için `850×568`, `960×660` için
  `519×404`). Proje/sahne bağlamı ince menü çubuğunun sağında gösterilir;
  tek `33 px` araç çubuğunda solda dosya (`Save`, `New`, `Open`),
  geri/ileri (`Undo`/`Redo`) ve araçlar (`Select`/`Tile`/`Collision`,
  `Object`), ortada renk kodlu `Play`/`Pause`/`Stop` (+ oynatmada
  `Step`), sağda proje sahne geçişi (`+ Scene`, `Next Scene`), `Snap`,
  `Grid`, `Backdrop` ve `Frame Scene` yer alır. `Export Manifest` (`E`)
  ve `Package Game` Inspector altından `File` ve `Tools` menülerine
  taşındı.
- **Viewport tek yüzer kapsül**: Oynatma kapalıyken tuvalin sağ üstünde
  yalnız tek satır yarı saydam kapsül (`Speed 1x/2x/0.5x`, tıklanabilir
  `100%` yakınlaştırma göstergesi, `Gizmo`, `Grid`; dar tuvalde kompakt
  biçim) gösterilir; `viewport_pick` etkin `s->layout.viewport` sınırları
  üzerinden `mt_editor_scene_pick` ile tuval seçimini korur.
- **Sol Outliner**: Gerçek ağaç dal çizgileri, üst nesneler için
  açma/kapama oku (`TREE_TOGGLE`, `studio_tree_is_collapsed` /
  `studio_tree_toggle_collapse`), arama (`Search...`), `focus_tint` +
  `2 px` sol çizgi seçimi, işlevli kilit/görünürlük ikonları ve kaydırma
  göstergesi eklendi; alttaki yedek `Outliner`/`Inspector` düğmeleri
  kaldırıldı.
- **Sağ Inspector**: 4 açılır kapanır kart (`Transform`, `Sprite`,
  `Animation`, `Rules`), hizalı etiket/değer ızgarası, eksen renkleri
  (`X` kırmızı, `Y` yeşil, `Rotation` mavi), dar (`152/204 px`) ve
  takaslı (`F12`) panel boyutları için dikey kaydırma
  (`INSPECTOR_SCROLL` + fare tekerleği) ve satır kırpma koruması
  eklendi; kısayol metinleri yalnız menü sağında ve alt tooltip alanında
  tutuldu. `Content Drawer` yapısı Adım 3 için korundu.
- **Doğrulama (yerel hızlı doğrulama, Fedora NVIDIA RTX 5070 Laptop, X11,
  sanal ses)**: `--test-shell` / `--test-shell-compact` (`clipped=0
  cards=4 capsule=1 single_bar=1 tree_toggle=1 narrow_ok=1`),
  `--test-theme` / `--test-theme-compact` (`clipped=0 tokens_ok=1`),
  oyuncu eşliği (`viewport=850x568 state_diff=0 PAE=257`), panel, düzen,
  oyun paketleme (`File` + `Tools` menülerinden), çoklu sahne, Prefab UI,
  kilit, ağaç arama, tanı, yeniden bağlama, çoğaltma, hizalama, üst üste
  seçim, çoklu işlem ve koruma testleri geçti. Şef 44/44 CTest, raf, erişim, panel, düzen, paketleme, kural, koruma,
  efekt, animasyon, Atlas ve PNG animasyon testlerini geçti. İki boyutta
  dört görsel incelendi; Copy ikonu ve tam sayaç etiketleri doğrulandı.
  `33c1e70`, CI `52023362263` `8/8` geçti ve `#149` kapatıldı; `VERSION`
  `1.42.0` yayımlanmamış birikim olarak kalır.

## Obsidian Dark tasarım sistemi (Adım 1) · [#148](https://github.com/bigsidechannel/mathot/issues/148)

`#148` (`a1cf303`, CI `52020243940` `8/8` geçti) uzak depoda kapatıldı.

27 Aralık 2026 kullanıcı onayı ve `#143` üzerine yeni kapsam olarak
merkezi C23 `StudioTheme` tasarım sistemi
([theme.h](../../apps/studio/theme.h),
[theme.c](../../apps/studio/theme.c),
[UI_TASARIM_SISTEMI.md](../UI_TASARIM_SISTEMI.md)) uygulandı:

- Tüm editör UI renkleri tek merkezi `StudioTheme` yapısına alındı
  (`background #0E1014`, `panel #16191F`, `surface #1F242C`,
  `hover #29303B`, `border #2E3542`, `separator #232934`,
  `text #E6EAF0`, `secondary #9AA4B2`, `muted #636D7E`,
  `focus #2D7FF9` + yumuşak ton + `2 px` sol çizgi, `Play #2EA043`,
  `Pause #D29922`, `Stop #D94A4A`, `X #E05252`, `Y #4BB543`,
  `Rotation #4C8BF5`). Oyun sahnesi çizim renkleri ve oynatma temizleme
  rengi `mathot-player` eşliği için korundu.
- `4/8/12 px` boşluk ölçeği, `4 px` düğme/girdi ve `6 px` kart/kapsül
  köşe yarıçapları, `16/14 px` tutarlı çizgi ikonları, sabit rakam
  genişlikli sağa hizalı sayısal biçimlendirme (`label_numeric`),
  `2 px` odak halkası ve `default / hover / active / disabled` bileşen
  durumları [view.c](../../apps/studio/view.c) içinde uygulandı.
- Tüm editör UI metinleri İngilizce sözlüğe (`File`, `Edit`, `View`,
  `Tools`, `Help`, `Outliner`, `Inspector`, `Transform`, `Position`,
  `Scale`, `Rotation`, `Sprite`, `Animation`, `Rules`,
  `Content Drawer`, `Console`, `Play`, `Pause`, `Stop`, `Snap`, `Grid`)
  taşındı; kullanıcı verisi, UTF-8 Türkçe karakter çizimi ve dosya
  biçimleri korundu. Kısayol etiketleri yalnız açılır menülerin sağında
  ve alt tooltip alanında gösterilir; kırpılmış sabit metin ve anlamsız
  kısaltmalar (`A.Bağla`, `Sol F9`, `K`) kaldırıldı.
- Tema ve taşmasızlık doğrulaması için
  [theme_test.c](../../tests/studio/theme_test.c) (`--test-theme`,
  `--test-theme-compact`) eklendi; `--test-shell` / `--test-shell-compact`
  ve mevcut stüdyo testleri İngilizce durum/tanı metinlerine uyarlandı.
  Fedora NVIDIA RTX 5070 Laptop, X11 ve sanal ses ile iki boyutta
  `THEME_TEST_OK` ve `SHELL_TEST_OK`, `clipped=0`, 44/44 CTest,
  raf (iki ölçek), erişim, panel, kural, koruma, efekt, düzen, Atlas ve
  PNG animasyon testleri geçti. Oyuncu eşliği `state_diff=0 PAE=257`.
  İki boyutta önce/sonra görseli incelendi; ikinci viewport şeridi ve
  alt yardımcı düğmeler sonraki adımlarda taşınacak. `a1cf303`, CI
  `52020243940` `8/8` geçti ve `#148` kapatıldı.

## Atlas ve kararlı kare kimlikleri · [#147](https://github.com/bigsidechannel/mathot/issues/147)

`#147` (`81d5e08`, CI `52016720604` `8/8` geçti) uzak depoda kapatıldı.

`#145` **Seçenek 3** kapsamında Faz 2 olarak
[atlas.c](../../apps/studio/atlas.c) eklendi (`STUDIO_ATLAS_MAX=16`,
`STUDIO_ATLAS_MAX_FRAMES=256`, [studio.h](../../apps/studio/studio.h)).
`mathot-atlas-v1` JSON biçimi ızgara üst verisini (`cell_w`, `cell_h`,
`margin`, `spacing`) ve kararlı kimlikli açık bölge kare kayıtlarını
(`id`, `x`, `y`, `w`, `h`, isteğe bağlı `pivot`) doğrular; kareler GPU
dokularına kesilir ve `mathot-anim-v2` içinde
`cframe|<idx>|<ns>|atlas|<atlas_path>|<frame_id>` satırıyla saklanır
([sim.c](../../apps/studio/sim.c)). `studio_atlas_import` atomik
kopyalama sonrasında mevcut `studio_reload_assets`
([library.c](../../apps/studio/library.c)) akışıyla hem medya rafını
(`s->media[]`) hem atlasları yeniler; aktif sekme, önceki PNG seçimi,
atlas seçimi ve reorder/reimport sırasında kararlı kare kimliği korunur.
`Anim` sekmesine `+Atlas`,
`A.Bağla`, `Atlas>`, `Kare>` ve `Yenile` düğmeleri eklendi
([view.c](../../apps/studio/view.c)); bağımsız
[mathot-player](../../apps/player/player.c) aynı sabit adımlı çözümleme ve
izleme biçimini (`studio_anim_resolve_node`,
`studio_anim_format_trace_line`) kullanır.

Doğrulama (Debug `build-gpu` ve grafiksiz `build`, Fedora NVIDIA GeForce
RTX 5070 Laptop, Vulkan `1.4.357`, `SDL_AUDIO_DRIVER=dummy`):

- Grafiksiz çekirdek CTest `44/44` geçti.
- Gerçek atlas testi: ilk varsayılan Wayland denemesi `VkResult 5`
  verdi; X11 (`SDL_VIDEODRIVER=x11`) tekrarı
  `python3 scripts/studyo-atlas-anim.py build-gpu/mathot-editor build-gpu/mathot-player --shots-dir /tmp/mathot-147-atlas-shots`
  geçti (`ATLAS_ANIM_ALL_OK shots_count=4`): iki pencere boyutunda
  (`1360×824`, `960×660`) ek reload olmadan import sonrası
  `assets/sheet.png` medya rafında görünür kart olarak doğrulandı,
  oynatmada `diag_count=0` ve `filter=4` korundu, `atlas_btns=5
  atlas_overlap=0 png_btns=3 png_overlap=0`, `play_guard=1`, `reload=1`,
  ayrı süreçte yeniden açma ve
  `studio_atlases_clear`/`studio_atlases_reload` kaynak temizliği
  doğrulandı.
- `atlas_format_ok`: `10` bozuk atlas JSON reddi, bozuk reimport'ta
  mevcut atlas korunumu, reorder/reimport sonrası kararlı kimliğin
  (`walk_1`) ve aktif sekmenin korunumu (`media_immediate=1
  sel_preserve=1`), ikinci atlas importunda yeni PNG'nin medya rafında
  hemen görünmesi, karma PNG+atlas v2 kayıt/yükleme, `4` bozuk v2 atlas
  satırı reddi, `save_fail_commit=4` atomik `.anim` korunumu ve kaynak
  temizliği geçti.
- Eksik atlas dosyası ve eksik kare kimliği (`walk_1`) tanıları geçti.
- Taşınmış boşluk/Unicode dizinde (`Temiz Sistem/Taşınmış Atlas Paketi-*`)
  bağımsız oyuncu `24` kare `trace_equal=1`: Döngü (`end_current=0`,
  `end_finished=0`, `(255,0,0,255) -> (0,255,0,255) -> (255,0,0,255)`),
  Tek (`end_current=1`, `end_finished=1`,
  `(255,0,0,255) -> (0,255,0,255) -> (0,255,0,255)`).
- 4 kabul ekran görüntüsü üretildi (`atlas-editor-1360x824.png`,
  `atlas-editor-960x660.png`, `atlas-player-loop-end.png`,
  `atlas-player-once-end.png`).
- Regresyon: X11 üzerinde `scripts/studyo-sprite-anim.py`
  (`SPRITE_ANIM_ALL_OK`) ve `44/44` çekirdek CTest geçti.

**Test-only durum atamaları ile gerçek UI eylemleri:**
[sprite_anim_test.c](../../tests/studio/sprite_anim_test.c) içindeki
`MATHOT_TEST_ATLAS=1` yolunda ilk sahne nesnelerinin eklenmesi, kamera
`home_zoom` hizalaması ve `s->save_fail_commit = 4` hata enjeksiyonu
test-only adımlardır (önceki `studio_reload_assets(s)` geçici adımı
kaldırıldı). Gerçek UI eylemleri `+Atlas`, `A.Bağla`, `Atlas>`,
`Kare>`, `Yenile`, `+ms`, `Tek`/`Döngü`, `Sil`, `S` ve `Space`
akışıdır.

**Bulgular / açık sınırlar:**
- Önceki `studio_atlas_import` kaynak PNG'sinin medya rafında hemen
  görünmeme kusuru `studio_reload_assets` entegrasyonuyla giderildi ve
  regresyon testi eklendi.
- `cell_w`/`cell_h`/`margin`/`spacing` üst veri olarak saklanır; boş
  `frames` dizisinden otomatik ızgara karesi üretilmez.
- İlk varsayılan Wayland denemesi `VkResult 5` verdi (X11 tekrarı
  geçti); Wayland oturumundaki bu sürücü/pencere hatası ayrıca izlenir.
- `81d5e08`, CI `52016720604` `8/8` geçti ve `#147` kapatıldı; fiziksel
  Windows GPU/hoparlör sınanmadı. 1.x C23 kaynak uyumluluğu korundu;
  geriye uyumlu özellik ve düzeltme birikimi henüz yayımlanmadığı için
  [sürüm politikasına](../SURUMLER.md) göre `VERSION` `1.42.0` kaldı
  (yayımda `1.43.0` artışı gerekir).

## Nesneye bağlı PNG sprite animasyonu · [#146](https://github.com/bigsidechannel/mathot/issues/146)

`#145` **Seçenek 3** kararına göre Faz 1 kapsamında nesne kimliğine
bağlı ortak klip modeli (`STUDIO_ANIM_CLIPS_MAX=16`,
`STUDIO_ANIM_CLIP_MAX_FRAMES=16`, [studio.h](../../apps/studio/studio.h))
ve tür etiketli kare kaynağı (`StudioAnimSourceKind`: `NONE`, `PNG_PATH`,
Faz 2 için ayrılmış `ATLAS_ID`) uygulandı. Yeni `mathot-anim-v2` metin
biçimi (`clips=`, `clip|<node_id>|<mode>|<count>`,
`cframe|<idx>|<ns>|png|<rel_path>`) `studio_save_bundle` atomik kayıt
paketindedir; sahnede nesneye bağlı klip yoksa `mathot-anim-v1` yazılır
ve mevcut v1 dosyaları geri dönüş/okuma yolu olarak korunur
([sim.c](../../apps/studio/sim.c)). `Anim` sekmesine `+PNG`, `Bağla`
ve `PNG>` düğmeleri eklendi ([view.c](../../apps/studio/view.c));
bağımsız [mathot-player](../../apps/player/player.c) aynı sabit adımlı
çalışma zamanını kullanır.

Şef doğrulaması (Debug `build-gpu`, Fedora NVIDIA GeForce RTX 5070
Laptop, Vulkan `1.4.357`):

- `python3 scripts/studyo-sprite-anim.py build-gpu/mathot-editor build-gpu/mathot-player --shots-dir /tmp/mathot-146-chief-shots`
  geçti; iki pencere boyutunda (`1360×824`, `960×660`) UI çakışma `0`,
  kayıt/yeniden açma, `24+24` sabit adım trace birebir eşleşme, döngü
  (`end_current=0`, `end_finished=0`), tek seferlik (`end_current=1`,
  `end_finished=1`) ve iki süreçte merkez RGBA
  `(253,0,0,255) -> (0,127,0,255)` doğrulandı.
- `restart`/`switch`/`restore`, `v1` okuma + `14` bozuk `v2` reddi ve
  atomik korunma, eksik kaynak tanısı ve boş klip güvenliği geçti.
- Şef 13 ekran görüntüsünü inceledi; eşlik (`state_diff=0`, `PAE=257`),
  efekt, eski anim ve `44/44` CTest geçti.

**Test-only durum atamaları ile gerçek UI eylemleri:**
[sprite_anim_test.c](../../tests/studio/sprite_anim_test.c) içinde
sahne nesnelerinin ön kurulumu, başlangıç ve `Bağla` öncesi
`s->selected_asset` seçimi, kamera `home_zoom` hizalaması,
`switch`/`restart` test kuralı/sahne kurulumu ve
`s->save_fail_commit = 4` hata enjeksiyonu test-only atamalardır.
`PNG>` iki pencere boyutunda da (`1360×824`, `960×660`) görünürdü ve
`next_fallback=0` ile tamamlandı. Gerçek UI eylemleri `+PNG`,
`Bağla`, `PNG>`, `+ms`, `Tek`/`Döngü`, `Sil`, `S` (kaydet) ve
`Space` (oynat/durdur) akışıdır.

Açık sınırlar: fiziksel Windows GPU/hoparlör sınanmadı. `#146` uzak
depoda kapatıldı: uygulama `2b5ac66`, biçim düzeltmesi `7b1bd57`;
ilk CI `51979774222` `7/8` (yalnız `clang-format` sürüm farkı
düzeltildi), son CI `51980151076` `8/8` geçti. `1.x` C23 kaynak
uyumluluğu korundu (API adları İngilizce, Doxygen açıklamaları Türkçe).
Geriye uyumlu özellik yayımlanmamış birikime alındı; sürüm `1.42.0`
yayımlanmamış birikim olarak kaldı.

## Özel düzende F11 sonrası başlık payı · [#144](https://github.com/bigsidechannel/mathot/issues/144)

Özel düzende `F11` kapatıldığında başlık araçları örtüyordu,
varsayılan `40 px` başlık payı korunarak düzeltildi.

`--test-shell` ve `--test-shell-compact` ile iki boyutta 19 karenin
her birinde başlık sınırı ile `F9`, `F10`, `F11`, `F12` geçişleri ve
`scripts/studyo-duzen.py` ile kayıt, yeniden açma ve bozuk düzen
geçti. 1.x C23 kaynak uyumluluğu korundu. Geriye uyumlu hata
düzeltmesi olduğundan sürüm `1.42.0` kaldı.

## Koyu tema editör kabuğu ve durum günlüğü · [#143](https://github.com/bigsidechannel/mathot/issues/143)

Koyu tema kabuğu, `23 px` `Dosya`/`Düzen`/`Görünüm` menü çubuğu,
`33 px` ikonlu araç çubuğu, merkezi oynatma kontrolleri, yarı saydam
düzenleme kontrolleri (sağ sürükleme ve `1`/`2`/`0.5` hız), gizmo ve
ızgara çizimi, `F9`/`F10` paneller, `F11` içerik alanı ve komut
çalıştırmayan `F7` son altı durum iletisi günlüğü eklendi.

Linux NVIDIA üzerinde gerçek uygulamada iki boyutta `--test-shell` ve
`--test-shell-compact` geçti, önce ve sonra görüntüler incelendi.
`scripts/studyo-{duzen,raf,erisim,efekt,anim,eslik}.py` ve `44/44`
çekirdek testi geçti (`state_diff=0`, `PAE=257`). Uzak kayıt kapalı
ve CI başarılı. Fiziksel Windows ve ses sınanmadı. 1.x uyumlu özellik
sonraki küçük sürüme biriktirildi, sürüm `1.42.0` korundu.

## Efekt sekmesinde varsayılana sıfırlama (Sıfırla / FX_RESET) · [#142](https://github.com/bigsidechannel/mathot/issues/142)

`Efekt` sekmesine parçacık ömrünü, ses seviyesini ve HUD hizalamasını
varsayılan değerlere (`500 ms`, `%80`, `Sol`, `Üst`) döndüren `Sıfırla`
(`FX_RESET`) düğmesi eklendi. Oynatma sırasında (`app.playing`) düğme
gizlenir ve işlem engellenir. Yerel değişiklik `<sahne>.fx` biçimini ve
1.x C23 kaynak uyumluluğunu korur.

Gerçek editörde hem `960×660` hem `1360×824` boyutlarında sıfırlama,
FX düğme çakışma kontrolü ve kayıt geçti. Her kayıt standart boyutta
ayrı ses aygıtsız süreçte açıldı. `scripts/studyo-raf.py` (2 boyut ×
2 ölçek, `overlap=0`) ve 44/44 çekirdek CTest geçti. CI bağlantısı
GitHub işinde takip edilir. Fiziksel Windows GPU/hoparlör sınanmadı.
Geriye uyumlu editör özelliği sonraki küçük sürüme biriktirildi, sürüm
`1.42.0` kaldı.

## Animasyon sekmesinde seçili kareyi silme (Sil / ANIM_DELETE) · [#141](https://github.com/bigsidechannel/mathot/issues/141)

`Anim` sekmesinde en az bir kare varken ve oynatma kapalıyken seçili
kareyi tek tıkla kaldıran `Sil` (`ANIM_DELETE`) düğmesi eklendi. Silme
sonrası `anim_selected` geçerli aralığa (`0..count-1` veya boşta `0`)
çekilir, oynatma sıfırlanır, `studio_dirty` tetiklenir ve değişiklik
`<sahne>.anim` dosyasına kaydedilir; oynatma sırasında (`app.playing`)
düğme gizlenir ve engellenir.

Fedora 45 X11 Vulkan, fiziksel **NVIDIA GeForce RTX 5070 Laptop GPU**
(`620.85.02`) üzerinde Debug `build-gpu` ile iki boyutta (`1360×824`,
`960×660`) `scripts/studyo-anim.py` geçti (`anim_save_ok frames=3 del=1
play_guard=1 mode=1`; `anim_save_detail size=... frames=3 del=1
empty_reset=1 clean_dirty=1 play_guard=1 mode=1`; ayrı süreçte
`anim_reload_ok frames=3 order=0,2,1 ms=150,200,100 samples=18`) ve
dört PNG çıktısı bizzat incelendi. Raf Wayland `1×`/`2×` iki boyutta
`overlap=0`, efekt testi iki boyutta ve ses aygıtsız yeniden açmayla,
grafiksiz build `44/44` CTest ile geçti. Önceki `eecd7d7` kaydında
(`git show eecd7d7:docs/DURUM.md`) Release (`build-gfx-release`), başsız
Mutter 51.2 Wayland, Mesa `llvmpipe` (sanal ses) ve NVIDIA RTX 5070
(Vulkan `1.4.357`) doğrulaması ile `eecd7d7` CI (`51104535552`, `8/8`)
geçmişti; güncel `fd526ec` commit'i için CI `51975432038` (ASan HTTP
indirme hatası sonrası tekrar) `8/8` geçti ve #141 uzak depoda kapatıldı.
Windows fiziksel sınanmadı. 1.x C23 uyumluluğu ve `<sahne>.anim` biçimi
korundu; `#138` ve `#141–#144` birikimi henüz yayımlanmadığı için
[sürüm](../SURUMLER.md) `1.42.0` kaldı.

## 3B çok odalı ölçek, görünürlük kırpma ve ışın sorgusu doğrulaması · [#140](https://github.com/bigsidechannel/mathot/issues/140)

`docs/EDITOR_HEDEFLERI.md` 3B karar sırası 5. basamağı (Ölçek) kapsamında
yeni mimari veya dosya biçimi eklemeden mevcut `math3`
(`mt_camera3_in_frustum`), `scene3`, `physics3` (`mt_raycast_aabb3`) ve
`render3` modülleriyle küçük (1 oda, 8 düğüm) ve çok odalı büyük (4 oda,
64 düğüm) 3B sahneleri sınayan `tests/scale3d.c`
(`core3d.scale3d`) eklendi. Görünürlük kesiti kırpması uzak odaları
eleyerek yalnızca kameranın gördüğü 16 düğümü çizer ve kırpmasız 64
düğümlü çizimle birebir aynı `64×64` RGBA8 çıktısını üretir; 3B ışın
sorgusu tüm odalar arasında en yakın görünür düğümü (`ray_idx=0`) seçer
(`scale3d_ok small=8 large=64 culled=16 cull_match=1 ray_idx=0`).

Fedora 45 üzerinde 44/44 CTest, ASan, UBSan, `clang-tidy` ve
`clang-format` geçti; 2D testleri, grafiksiz derleme, 1.x C23 API ve
dosya biçimleri korundu. Yalnız test eklendiği için [sürüm](../SURUMLER.md)
`1.42.0` kaldı.

## 3B oynanabilir oda deterministik eşlik ve çizim doğrulaması · [#139](https://github.com/bigsidechannel/mathot/issues/139)

`docs/EDITOR_HEDEFLERI.md` 3B karar sırası 4. basamağı (Oynanabilir
bölüm) kapsamında yeni mimari veya dosya biçimi eklemeden mevcut
`math3`, `scene3`, `physics3`, `render3`, `input` (`MtInput`/`MtStep`)
ve `audio_dsp` modüllerini tek 3B odada birleştiren
`tests/room3d.c` (`core3d.room3d`) eklendi. 70 sabit
karelik koşu ile aynı 70 adımı üreten 40 değişken süreli kare koşusu
3B AABB engel çarpışması, hedef teması, 3B uzamsal ses kazancı, puanlama
ve yeniden başlatma sonunda birebir eşleşir ve oda `64×64`
`MtRender3Target` üzerinde Z-buffer + PBR ile çizilir (`room3d_ok
ticks=70 blocked=11 score=10 restarts=1 parity=1 audio_r=0.15
rendered_px=347`).

Fedora 45 üzerinde 43/43 CTest ve `clang-format` geçti; 2D testleri,
grafiksiz derleme, 1.x C23 API ve dosya biçimleri korundu. Yalnız test
eklendiği için [sürüm](../SURUMLER.md) `1.42.0` kaldı.

## Kural satırında aşağı taşıma (v / RULE_MOVE_DOWN) · [#138](https://github.com/bigsidechannel/mathot/issues/138)

`Kural` sekmesinde son satır dışındaki satırlara `v` (`RULE_MOVE_DOWN`)
düğmesi eklendi (`^` yukarı taşımanın yanına). Kural sırası 16 adımlı
`RULE_UNDO` geçmişine yazılır, `studio_dirty` tetikler, `mathot-rules-v1`
biçimiyle kaydedilir ve oynatma sırasında gizlenip engellenir.

Fedora 45 X11 + başsız Mutter 51.2 Wayland Release (`build-gfx-release`),
fiziksel **NVIDIA GeForce RTX 5070 Laptop GPU** (`620.85.02`, Vulkan
`1.4.357`) ve Mesa `llvmpipe` (sanal ses) üzerinde
`scripts/studyo-kurallar.py` (`rules_ok speed=6 timer_ms=600 target=5
audio=tone2.wav del=1 move_up=1 move_down=1 undo=1 diag_errors=3`),
`scripts/studyo-raf.py` (4/4: `1×`/`2×` × `1360×824`/`960×660`,
`overlap=0`), `scripts/studyo-kural-izle-ui.py` ve 42/42 çekirdek CTest
geçti. `scripts/studyo-windows.cmd` güncellendi; Windows CI, fiziksel
Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API
ve `mathot-rules-v1` biçimi korundu; [geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.42.0` kaldı.

## Sürüm 1.42.0 yayını · [`v1.42.0`](https://github.com/bigsidechannel/mathot/releases/tag/v1.42.0)

#131–#137 ile eklenen geriye uyumlu 2D editör özellikleri (otomatik
kayıt kurtarma şeridi `Kurtar`/`Yoksay`, tuvalde `Alt+Sol Tık` üst üste
nesne seçimi, `Alt+R`/`Alt+B`/`Alt+H`/`Alt+V` çoklu hizalama,
`<sahne>.layers` atomik nesne kilidi kalıcılığı, `[` / `]` ızgara adım
boyutu seçimi, `Prefab'a dön` / `Ayır` ve çoklu seçimde toplu `H` /
`Ctrl+L`) [sürüm politikasına](../SURUMLER.md) göre orta sürüm artışıyla
(`1.42.0`, `c65909c`) yayımlandı. `c65909c` üzerinde Fedora 45 fiziksel
NVIDIA GeForce RTX 5070 Laptop GPU (`620.85.02`, Vulkan `1.4.357`) +
Mesa `llvmpipe`, 70/70 CTest, `studyo-teslim.py` (`delivery_ok
linux_app=mathot-1.42.0-Apps-Linux-x86_64.tar.gz nocode=matched
two_scales=ok`), Çekirdek CI (`51094162683`, 8/8) ve Windows Server 2022
`windows-gpu.yml` (`51094187598`, Mesa `llvmpipe`, `studyo-windows.cmd`
-> `WINDOWS_PROJECT_OK`) geçti. 1.x C23 API ve dosya biçimleri korundu.

## Çoklu seçimde toplu görünürlük (H) ve toplu kilitleme (Ctrl+L) · [#137](https://github.com/bigsidechannel/mathot/issues/137)

Birden çok nesne seçiliyken `H` tüm seçili (kilitsiz) nesneleri tek
`Ctrl+Z`/`Ctrl+Y` geçmiş adımında toplu gizler/gösterir ve açık projede
`.autosave` yazar; `Ctrl+L` tüm seçili nesneleri tek işlemde kilitleyip
çoklu seçimden çıkarır ve `studio_dirty` tetikler. Tekli seçimde mevcut
`H`, `Ctrl+L` ve ağaçtaki `K` düğmesi korundu; oynatma sırasında
engellenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-coklu-islem.py` (`multi_ops_ok
sel=2 move=1 hide=2 lock=2 play_guard=1 del=2 undo=1 redo=1 |
multi_ops_reopen_ok count=2`), `studyo-kilit.py`, `studyo-kisayol.py` ve
42/42 çekirdek CTest geçti. `scripts/studyo-windows.cmd` güncellendi;
Windows CI, fiziksel Windows GPU ve fiziksel hoparlör bu adımda ayrı
sınanmadı. 1.x C23 API ve dosya biçimleri korundu; [geriye uyumlu editör
özelliği](../SURUMLER.md) sonraki küçük sürüme biriktirildi, sürüm `1.41.0`
kaldı.

## Gerçek editörde Prefab'a dön (PREFAB_RESET) ve ayırma (PREFAB_DETACH) · [#136](https://github.com/bigsidechannel/mathot/issues/136)

Prefab'a bağlı seçili nesne için Özellikler paneline (`r.height >= 690`,
düzenleme kipinde) `Prefab'a dön` (`PREFAB_RESET`, `Ctrl+Shift+R`) ve
`Ayır` (`PREFAB_DETACH`) düğmeleri eklendi. `Prefab'a dön` kaynak
`.mtprefab` dosyasından ad, görsel ve ölçeği geri yükleyip
`override_mask = 0` yapar, `Z`/`Y` geçmişine yazar ve eksik kaynakta
`Tanı` sekmesini açar; `Ayır` nesnenin `StudioPrefabRef` bağlantısını
kaldırarak sonraki `Yay` işlemlerinden ayırır ve `<sahne>.prefabs`
içinde kalıcı saklanır. Oynatma sırasında her iki işlem de gizlenip
engellenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-prefab-ui.py` (`prefab_ui_ok
saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 redo=1 atomic=1 s2=1
| prefab_ui_reopen_ok count=3 refs=1 synced=2.40 kept=1.00 undo=1 redo=1
reset=2.40 detach=1 s2_sync=2.40 broken_jump=1`), `studyo-prefab.py`,
`studyo-kisayol.py` ve 42/42 çekirdek CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; fiziksel Windows GPU ve
fiziksel hoparlör bu adımda sınanmadı. 1.x C23 API ve dosya biçimleri
korundu; [geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük
sürüme biriktirildi, sürüm `1.41.0` kaldı.

## Gerçek editörde ızgara adım boyutu seçimi ([ / ]) · [#135](https://github.com/bigsidechannel/mathot/issues/135)

`[` ve `]` kısayollarıyla tuval ızgarası, sürükleme hizalaması ve
`Shift+Ok` taşımasında kullanılan `grid_size` değerini `0.25`, `0.50`,
`1.00` ve `2.00` birim arasında değiştirme (`step_grid_size`) eklendi.
Uç değerler güvenle sınırlanır; adım değişikliği sahne verisini
değiştirmez ve `studio_dirty` tetiklemez.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-izgara.py` (`grid_step_ok
sizes=0.50,1.00,2.00,0.25 nudge_1=1.00 nudge_025=0.25 clean=1`),
`studyo-coklu-islem.py`, `studyo-hizala.py` ve 42/42 çekirdek CTest
geçti. `scripts/studyo-windows.cmd` güncellendi; Windows CI, fiziksel
Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API
ve dosya biçimleri korundu; [geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.41.0` kaldı.

## Nesne kilitlerinin atomik kaydı ve yeni süreçte geri yüklenmesi · [#134](https://github.com/bigsidechannel/mathot/issues/134)

#121 ile eklenen nesne kilitleme (`Ctrl+L` / `K`) durumu artık mevcut
`<sahne>.layers` (`mathot-layers-v1`) yan dosyasında geriye uyumlu
isteğe bağlı `locked=<id>` satırlarıyla kalıcı saklanır. `locked_ids`
sıralı tutularak `studio_edit_hash` kirli durum özetine, `<sahne>.layers`
ise `studio_save_bundle` atomik paketine (`wbx` geçici yazma, yedek ve
hatada geri alma) alındı; proje ve sahne açılışlarında geri yüklenip
yeni projede/sahne geçişinde sızıntı yapmayacak biçimde temizlenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-kilit.py` (`lock_node_ok locked=1
guard_del=1 guard_move=1 guard_rot=1 play_guard=1 unlocked_move=1
dirty=1 atomic=1 | lock_node_reopen_ok locked=1 guard=1`),
`studyo-katman.py`, `studyo-koruma.py`, `studyo-prefab-ui.py` ve 42/42
çekirdek CTest geçti. `scripts/studyo-windows.cmd` güncellendi; Windows
CI, fiziksel Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı.
1.x C23 API ve mevcut `mathot-layers-v1` dosyalarıyla uyumluluk korundu;
[geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.41.0` kaldı.

## Gerçek editörde sağa, alta ve merkeze çoklu hizalama · [#133](https://github.com/bigsidechannel/mathot/issues/133)

`studio_align_selected` ve editör kısayolları `Alt+R` (sağ kenar),
`Alt+B` (alt kenar), `Alt+H` (yatay merkez) ve `Alt+V` (dikey merkez)
modlarıyla tamamlandı; mevcut `R`/`Shift+R`, `H` ve `B` kısayolları
`Alt` basılı değilken korundu. Her hizalama tek `Z`/`Y` geçmiş adımında
geri alınıp yinelenebilir, kilitli nesneleri korur, açık projede
`.autosave` günceller ve oynatma sırasında engellenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-hizala.py` (`marquee_align_ok box=2
drag=2 align_l=1 align_t=1 align_r=1 align_b=1 align_h=1 align_v=1
undo=1 redo=1 | marquee_align_reopen_ok aligned=1 locked_intact=1`),
`studyo-kisayol.py`, `studyo-coklu.py`, `studyo-ust-uste.py` ve 42/42
çekirdek CTest geçti. `scripts/studyo-windows.cmd` güncellendi; Windows
CI, fiziksel Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı.
1.x C23 API ve dosya biçimleri korundu; [geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.41.0` kaldı.

## Gerçek editörde Alt+Tık ile üst üste binen nesneleri sırayla seçme · [#132](https://github.com/bigsidechannel/mathot/issues/132)

Tuvalde aynı konumda üst üste duran görünür nesnelere `Alt+Sol Tık`
yapıldığında `studio_pick_overlap_next` üzerinden her tıklamada sıradaki
nesneyi seçip listenin sonunda başa dönen seçim döngüsü eklendi. Gizli
nesneler atlanır, boş alana `Alt+Tık` seçimi temizler, sürükleme
başlatılmaz ve `studio_dirty` tetiklenmez; oynatma sırasında engellenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-ust-uste.py` (`overlap_pick_ok
cycle=1,2,3,1 hidden_skip=1 play_guard=1 empty_clear=1 clean=1`),
`studyo-coklu-islem.py`, `studyo-hizala.py` ve 42/42 çekirdek CTest
geçti. `scripts/studyo-windows.cmd` güncellendi; Windows CI, fiziksel
Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API
ve dosya biçimleri korundu; [geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.41.0` kaldı.

## Gerçek editörde otomatik kayıt kurtarma şeridi (Kurtar / Yoksay) · [#131](https://github.com/bigsidechannel/mathot/issues/131)

Proje veya sahne (`open_project_scene`) açılışında geçerli
`<sahne>.autosave` dosyası bulunduğunda tuvalin alt kenarında `F1` HUD
ve `F4` kural izleyiciyle çakışmayan kurtarma şeridi (`[!] Otomatik
kayıt bulundu`, `Kurtar` / `RECOVERY_APPLY`, `Yoksay` /
`RECOVERY_DISCARD`) gösterilir. `Kurtar` otomatik kaydı sahneye
uygulayıp `Z`/`Y` geçmişine yazar ve `studio_dirty` etkinleştirir;
`Yoksay` mevcut sahneyi koruyup `.autosave` dosyasını siler. Oynatma
sırasında şerit gizlenir ve engellenir; kurtarma anında bozulmuş
`.autosave` dosyası mevcut sahneyi bozmaz.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-kurtarma.py` (`recovery_ok
discard=(0.00,0.00) apply=(4.25,-1.50) ui=1 compact=1 corrupt_guard=1
reopen=1 migrated=1.41.0 rollback=1.28.0`), `studyo-koruma.py`,
`studyo-coklu-sahne.py`, `studyo-prefab-ui.py` ve 42/42 çekirdek CTest
geçti. `scripts/studyo-windows.cmd` güncellendi; Windows CI, fiziksel
Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API
ve dosya biçimleri korundu; [geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.41.0` kaldı.

## Sürüm 1.41.0 yayını · [`v1.41.0`](https://github.com/bigsidechannel/mathot/releases/tag/v1.41.0)

#124–#130 ile eklenen geriye uyumlu 2D editör özellikleri (`F1`
performans HUD'u, Prefab kaydetme/yerleştirme/kalıcılık/iki sahneli
yayım/kopuk prefab tanı atlaması, `Shift+F` seçime odaklama, `F4`/`İzle`
canlı kural izleyici) ve `.prefabs` atomik kayıt düzeltmesi (#128)
[sürüm politikasına](../SURUMLER.md) göre orta sürüm artışıyla (`1.41.0`,
`d70f6e7`) yayımlandı. `d70f6e7` üzerinde Fedora 45 fiziksel NVIDIA
GeForce RTX 5070 Laptop GPU (`620.85.02`, Vulkan `1.4.357`) + Mesa
`llvmpipe`, 70/70 CTest, `studyo-teslim.py` (`delivery_ok
linux_app=mathot-1.41.0-Apps-Linux-x86_64.tar.gz nocode=matched
two_scales=ok`), Çekirdek CI (`50907855161`, 8/8) ve Windows Server 2022
`windows-gpu.yml` (`50907857137`, Mesa `llvmpipe`, `studyo-windows.cmd`
-> `WINDOWS_PROJECT_OK`) geçti. 1.x C23 API ve dosya biçimleri korundu.

## İki sahneli Prefab paylaşımı, boş sahnede +Prefab ve kopuk prefab tanı atlaması · [#130](https://github.com/bigsidechannel/mathot/issues/130)

Özellikler panelinde seçili nesne yokken (örneğin `+Sahne` ile açılan
boş ikinci sahnede) açık projede kayıtlı prefab varsa `+Prefab`
(`PREFAB_PLACE`) ve bağlı prefab varsa `Yay` (`PREFAB_SYNC`) düğmeleri
erişilebilir hâle getirildi. `PREFAB_SYNC` sırasında kopuk prefab veya
döngü hatası oluştuğunda `Tanı` sekmesi (`s->filter = 3`) otomatik açılır
ve kullanıcı satıra tıklayarak (`DIAG_JUMP`) doğrudan ilgili nesneye
gidebilir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-prefab-ui.py` (`prefab_ui_ok
saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 redo=1 atomic=1 s2=1
| prefab_ui_reopen_ok count=3 refs=2 synced=2.40 kept=1.00 undo=1 redo=1
s2_sync=2.40 broken_jump=1`), `studyo-prefab.py`, `studyo-tani.py`,
`studyo-coklu-sahne.py`, `studyo-panel.py`, `studyo-koruma.py` ve 70/70
CTest (`-E renderer.present`) geçti. `scripts/studyo-windows.cmd`
güncellendi; Windows CI, fiziksel Windows GPU ve fiziksel hoparlör bu
adımda ayrı sınanmadı. 1.x C23 API ve dosya biçimleri korundu; [geriye
uyumlu editör iyileştirmesi](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.40.0` kaldı.

## Gerçek editörde canlı kural izleyici (F4 / İzle) · [#129](https://github.com/bigsidechannel/mathot/issues/129)

`Kural` sekmesine `İzle` (`RULE_TRACE_TOGGLE`) düğmesi ve `F4` kısayolu
eklendi (`F2` yeniden adlandırma için korundu). İzleme açıkken
`studio_step_rules` tetiklenen hareket, temas sesi, puan ve sahne geçişi
kurallarını son 8 kayıtlık döngüsel tamponda adım numarası ve önceki/sonraki
değer özetiyle (`x:a->b`, `puan:0->10`, `ses:...`, `sahne:...`) tutar ve
tuval sol üstünde (`F1` performans HUD'u ile çakışmadan) gösterir. İzleme
açık ve kapalıyken simülasyon sonucu birebir aynı kalır; izleme `studio_dirty`
tetiklemez ve dosya biçimlerini değiştirmez.

Fedora 45 X11 + başsız Mutter Wayland Release (`build-gfx-release`),
fiziksel **NVIDIA GeForce RTX 5070 Laptop GPU** (`620.85.02`, Vulkan
`1.4.357`) ve Mesa `llvmpipe` (sanal ses) üzerinde
`scripts/studyo-kural-izle-ui.py` (`rule_trace_ui_ok parity=1 move=1
score=1 step=1 clean=1`), `scripts/studyo-perf-hud.py`,
`scripts/studyo-kurallar.py`, `scripts/studyo-raf.py` (4/4: `1×`/`2×` ×
`1360×824`/`960×660`, `overlap=0`) ve 42/42 çekirdek CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel Windows
GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API ve
`mathot-rules-v1` biçimi korundu; [geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.40.0` kaldı.

## .prefabs yan dosyasının atomik pakete ve kirli durum özetine katılması · [#128](https://github.com/bigsidechannel/mathot/issues/128)

#126 ile eklenen `<sahne>.prefabs` yan dosyası `studio_save_bundle`
içine 6. atomik dosya olarak alındı (açık projede prefab bağlantısı varsa
veya mevcut `.prefabs` dosyası bulunuyorsa); `studio_prefab_refs_save`
tekil çağrılarda da `wbx` geçici dosya yolunu (`begin_side`/`finish_side`)
kullanacak biçimde düzeltildi ve `prefab_refs` (`node_id`, `override_mask`,
`prefab_path`) `studio_edit_hash` özetine eklendi.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-prefab-ui.py` (`prefab_ui_ok
saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 redo=1 atomic=1 |
prefab_ui_reopen_ok count=3 refs=2 synced=2.40 kept=1.00 undo=1 redo=1`),
`scripts/studyo-prefab.py`, `scripts/studyo-koruma.py` ve 42/42 çekirdek
CTest geçti (`renderer.present` pencere yöneticisi küçültme adımı ayrı
sınanmadı). `scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel
Windows GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API ve
dosya biçimleri korundu; [yama düzeyindeki düzeltme](../SURUMLER.md) sonraki
yayına biriktirildi, sürüm `1.40.0` kaldı.

## Seçili nesneye kamera odaklama (Shift+F) · [#127](https://github.com/bigsidechannel/mathot/issues/127)

`Shift+F` kısayoluyla kamerayı tek veya çoklu seçili nesnelerin merkezine
odaklama ve seçimin boyutuna göre uygun yakınlaştırma (`frame_selection`)
eklendi. `F` tüm sahneyi sıfırlama davranışını korur; odaklama oynatma
sırasında da çalışır ve `studio_dirty` tetiklemez.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-kisayol.py` (`quick_keys_ok
visible=0 deg=0 scale=1.0 undo=1 redo=1 | quick_keys_reopen_ok visible=0
deg=0 scale=1.0 focus=1`), `scripts/studyo-prefab-ui.py`,
`scripts/studyo-coklu-islem.py` ve 45/45 çekirdek CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel Windows
GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API ve dosya
biçimleri korundu; [geriye uyumlu editör özelliği](../SURUMLER.md) sonraki
küçük sürüme biriktirildi, sürüm `1.40.0` kaldı.

## Gerçek editörde Prefab kalıcılığı ve sahneye yayımı · [#126](https://github.com/bigsidechannel/mathot/issues/126)

#125 ile eklenen Prefab akışı kalıcı ve senkronize hâle getirildi:
sahne kaydedilirken `prefab_refs` bağlantıları `<sahne>.prefabs`
(`mathot-prefab-refs-v1`) yan dosyasına yazılır, proje/sahne açılışında
geri yüklenir ve `last_prefab_path` güncellenir. Prefab'a bağlı bir
nesnenin adı, ölçeği veya görseli editörde yerelde değiştirildiğinde
ilgili `override_mask` biti otomatik işaretlenir. Özellikler panelindeki
`Yay` (`PREFAB_SYNC`, `Ctrl+Shift+U`) işlemi kaynak `.mtprefab`
değişikliklerini yerel farklılıkları koruyarak sahnedeki bağlı örneklere
yansıtır, `Z`/`Y` geri alma geçmişine yazar ve oynatma sırasında
engellenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-prefab-ui.py` (`prefab_ui_ok
saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 redo=1 |
prefab_ui_reopen_ok count=3 refs=2 synced=2.40 kept=1.00 undo=1 redo=1`),
`scripts/studyo-prefab.py`, `scripts/studyo-koruma.py` (atomik 5 dosya
koruması), `scripts/studyo-panel.py` ve 45/45 çekirdek CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel Windows
GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API,
`mathot-scene-v1`, `mathot-prefab-v1` ve `mathot-prefab-refs-v1`
biçimleri korundu; [geriye uyumlu editör özelliği](../SURUMLER.md) sonraki
küçük sürüme biriktirildi, sürüm `1.40.0` kaldı.

## Gerçek editörde Prefab kaydetme ve yerleştirme · [#125](https://github.com/bigsidechannel/mathot/issues/125)

Özellikler paneline (proje açıkken, `r.height >= 620`) `Prefab yaz`
(`PREFAB_SAVE`, `Ctrl+P`) ve `+Prefab` (`PREFAB_PLACE`, `Ctrl+Shift+P`)
eklendi. Seçili nesne açık projenin `prefabs/<ad>.mtprefab` dosyasına
(`mathot-prefab-v1`) kaydedilir; `+Prefab` bu şablonu yeni benzersiz
kimlik ve `StudioPrefabRef` bağlantısıyla sahneye ekler, `Z`/`Y` geri
alma geçmişine yazar ve oynatma sırasında engellenir.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (`620.85.02`, Vulkan `1.4.357`) ve Mesa `llvmpipe`
(sanal ses) üzerinde `scripts/studyo-prefab-ui.py` (`prefab_ui_ok
saved=1 placed=2 scale=1.80 undo=1 redo=1 | prefab_ui_reopen_ok count=2
scale=1.80`), `scripts/studyo-prefab.py` ve 44/44 CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel Windows
GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API,
`mathot-scene-v1` ve `mathot-prefab-v1` biçimleri korundu; [geriye
uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme biriktirildi,
sürüm `1.40.0` kaldı.

## Editörde F1 canlı performans HUD göstergesi ve fiziksel NVIDIA GPU doğrulaması · [#124](https://github.com/bigsidechannel/mathot/issues/124)

`F1` kısayoluyla tuvalin sağ üst köşesinde canlı kare süresi (ms), FPS
ve sahne nesne/varlık/kural sayısını gösteren performans HUD'u eklendi.
Gösterge oynatma sırasında da açılıp kapatılabilir, sahne verisini
değiştirmez ve `studio_dirty` tetiklemez.

Fedora 45 X11 Release (`build-gfx-release`), fiziksel **NVIDIA GeForce
RTX 5070 Laptop GPU** (sürücü `620.85.02`, Vulkan `1.4.357`) ve sanal
sesle:
- `scripts/studyo-perf-hud.py`: `perf_hud_ok toggle=1 play=1 clean=1`
  (hem NVIDIA hem Mesa `llvmpipe` üzerinde geçti).
- `scripts/studyo-performans.py`: `nodes=8` (`open=0.06ms`,
  `select=0.0001ms`, `save=0.06ms`, `p50=6.96ms`, `p95=13.36ms`,
  `rss=192.1MB`), `nodes=256` (`open=0.17ms`, `select=0.0014ms`,
  `save=0.10ms`, `p50=6.97ms`, `p95=13.14ms`, `rss=193.4MB`).
- `studyo-coklu-islem.py`, `studyo-hizala.py`, `studyo-kilit.py`,
  `studyo-duzen.py`, `studyo-kurallar.py`, `studyo-yeniden-bagla.py`,
  `studyo-paketle-editor.py` ve `studyo-teslim.py` (`delivery_ok
  linux_app=mathot-1.40.0-Apps-Linux-x86_64.tar.gz nocode=matched
  two_scales=ok`) geçti; 44/44 CTest geçti.

`scripts/studyo-windows.cmd` güncellendi; Windows fiziksel GPU ve
fiziksel hoparlör sınanmadı. 1.x C23 API ve dosya biçimleri korundu;
[geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.40.0` kaldı.

## Windows 10 VM doğrulaması · `ee1e0b8` (#118–#122)

`windows-gpu.yml` (`50875231313`) ile `ee1e0b8` commit'inden üretilen
`mathot-windows-studio.zip` + `mathot-windows-gpu.zip` arşivleri
`scripts/windows-test-diski.sh` ile sabit disk görüntüsüne yazılıp
Windows 10 19044.7943 sanal makinesinde (Mesa 26.3.2 `llvmpipe`, sanal
ses) `D:\studyo-windows.cmd` ile doğrulandı: `multi_ops_ok`,
`multi_ops_reopen_ok`, `marquee_align_ok`, `marquee_align_reopen_ok`,
`lock_node_ok`, `rules_ok`, `layout_reload_reset_ok`,
`WINDOWS_FRAMES_OK` (4/4) ve `WINDOWS_PROJECT_OK` geçti. Fiziksel GPU
ve fiziksel hoparlör sınanmadı.

## 3B render3 derinlik ve aydınlatma kalite doğrulaması · [#123](https://github.com/bigsidechannel/mathot/issues/123)

`docs/EDITOR_HEDEFLERI.md` 3B karar sırası 3. basamağı kapsamında yeni
mimari veya dosya biçimi eklemeden mevcut `render3` modülüyle
`tests/render3_quality.c`
(`render3.render3_quality`) eklendi. İki `128×128` hedef üzerinde
örtüşen ön/arka küplerin çizim sırasından bağımsız olarak birebir aynı
RGBA8 ve Z-buffer çıktısı ürettiği (`z_order_match=1`), yönlü PBR
aydınlatmanın ışığa bakan/arka yüzey farkını (`lit_ratio=6.67`) ve
geçersiz hedef reddini (`invalid_rejected=1`) doğruladığı saptandı.

Fedora 45 üzerinde 44/44 CTest ve `clang-tidy` geçti; 2D testleri,
grafiksiz derleme, 1.x C23 API ve dosya biçimleri korundu. Yalnız test
eklendiği için [sürüm](../SURUMLER.md) `1.39.0` kaldı.

## Panel kenar takası ve düzen kalıcılığı · [#122](https://github.com/bigsidechannel/mathot/issues/122)

`F12` kısayoluyla sol (Sahne ağacı) ve sağ (Özellikler) panellerin
kenar yerleşimini takas etme (`swap_sides`) eklendi. Takaslı düzende
sahne ağacı çizimi, ayırıcı sürükleme ve alt varlık rafı genişliği yeni
kenarlara uyarlanır; durum `mathot-layout-v1` dosyasında geriye uyumlu
isteğe bağlı `swap=0|1` satırıyla saklanır ve `F8` ile varsayılan
düzene sıfırlanır.

Fedora 45 X11 + başsız Mutter Wayland (Vulkan `llvmpipe`, sanal ses)
üzerinde `scripts/studyo-duzen.py` (`layout_save_ok ... |
layout_reload_reset_ok vw=519 vh=364 | layout_corrupt_reset_ok
vw=519 vh=364`), `studyo-raf.py` (4/4), `studyo-erisim.py` (1× ve 2×)
ve 43/43 CTest geçti. Windows VM, fiziksel GPU ve fiziksel hoparlör bu
adımda sınanmadı. 1.x C23 API ve mevcut `mathot-layout-v1` dosyalarıyla
uyumluluk korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki
küçük sürüme biriktirildi, sürüm `1.39.0` kaldı.

## Sahne ağacında nesne kilitleme · [#121](https://github.com/bigsidechannel/mathot/issues/121)

Sahne ağacındaki her satıra görünürlük düğmesinin soluna kilit düğmesi
(`LOCK_NODE`, `K` işareti) ve seçili nesne için `Ctrl+L` kısayolu
eklendi. Kilitli nesne tuval sürükleme, `Shift+Ok`, `Delete`, `R`, `0`
ve çoklu seçim (`Ctrl+A`, kutu seçimi) işlemlerinden korunur;
kilitlenirken çoklu seçimden çıkarılır ve oynatma sırasında kilit
değişimi engellenir.

Fedora 45 X11 + başsız Mutter Wayland (Vulkan `llvmpipe`, sanal ses)
üzerinde `scripts/studyo-kilit.py` (`lock_node_ok locked=1 guard_del=1
guard_move=1 guard_rot=1 play_guard=1 unlocked_move=1`),
`studyo-hizala.py`, `studyo-coklu-islem.py`, `studyo-erisim.py` (1× ve
2×) ve 43/43 CTest geçti. `scripts/studyo-windows.cmd` güncellendi;
Windows VM, fiziksel GPU ve fiziksel hoparlör bu adımda ayrı sınanmadı.
1.x C23 API ve `mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör
özelliği](../SURUMLER.md) sonraki küçük sürüme biriktirildi, sürüm
`1.39.0` kaldı.

## Kutuyla çoklu seçim, fareyle toplu sürükleme ve Alt+L/Alt+T hizalama · [#120](https://github.com/bigsidechannel/mathot/issues/120)

Tuvalde boş alandan sol tuşla sürükleyerek kutuyla çoklu seçim
(`studio_sel_box` ve seçim dikdörtgeni çizimi), çoklu seçili bir nesneyi
fareyle sürüklerken tüm seçili (kilitli olmayan) nesnelerin tek geçmiş
adımında birlikte taşınması ve `Alt+L` (sol kenar) / `Alt+T` (üst kenar)
hizalama kısayolları (`studio_align_selected`, tek geri alma adımı)
eklendi. Oynatma sırasında tüm bu işlemler engellenir.

Fedora 45 X11 (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-hizala.py` (`marquee_align_ok box=2 drag=2 align_l=1
align_t=1 undo=1 redo=1 | marquee_align_reopen_ok aligned=1
locked_intact=1`), `studyo-coklu-islem.py`, `studyo-coklu.py`,
`studyo-panel.py`, `studyo-kisayol.py` ve 43/43 CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel GPU ve
fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API ve
`mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.39.0` kaldı.

## Kural satırında kaynak nesne değiştirme · [#119](https://github.com/bigsidechannel/mathot/issues/119)

`Kural` sekmesinde hareket ve temas satırlarına `Kaynak`
(`RULE_NEXT_SOURCE`) düğmesi eklendi. Kullanıcı kaynak nesnesi silinmiş
(`[!] Eksik kaynak:`) veya başka karaktere atanmak istenen bir kuralı
doğrudan satırdan geçerli bir nesneye bağlayabilir (temas kuralında
kaynak hedefle çakışmaz). Değişiklik 16 adımlı `RULE_UNDO` geçmişine
yazılır, `studio_dirty` tetikler ve oynatma sırasında engellenir.

Fedora 45 X11 + başsız Mutter Wayland (Vulkan `llvmpipe`, sanal ses)
üzerinde `scripts/studyo-kurallar.py` (5/5 tekrar, kopuk kaynak onarımı
ve `RULE_UNDO` geri alma), `scripts/studyo-raf.py` (4/4: `1×`/`2×` ×
`1360×824`/`960×660`, `overlap=0`) ve 43/43 CTest geçti. Windows VM,
fiziksel GPU ve fiziksel hoparlör bu adımda sınanmadı. 1.x C23 API ve
`mathot-rules-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.39.0` kaldı.

## Gerçek editörde çoklu seçim, toplu taşıma ve toplu silme · [#118](https://github.com/bigsidechannel/mathot/issues/118)

Gerçek editör olay döngüsüne `Ctrl+A` (tüm görünür ve kilitli olmayan
nesneleri seçme), `Shift+Tık` (sahne ağacı ve tuvalde seçime ekleme/çıkarma),
`Shift+Ok` (seçili nesneleri tek geçmiş adımında toplu taşıma; ızgara
açıksa `grid_size`, kapalıysa `0.25` birim) ve çoklu `Delete` (seçili
tüm nesneleri tek geçmiş adımında silme, kalan çocukların `parent_id`
bağlantısını sıfırlama) eklendi. Çoklu seçili nesneler sahne ağacında
kenarlık ve seçili sayacıyla, tuvalde altın renkli çerçeveyle vurgulanır;
oynatma sırasında tüm çoklu düzenleme kısayolları engellenir.

Fedora 45 X11 + başsız Mutter Wayland (Vulkan `llvmpipe`, sanal ses)
üzerinde `scripts/studyo-coklu-islem.py` (`multi_ops_ok sel=2 move=1
play_guard=1 del=2 undo=1 redo=1 | multi_ops_reopen_ok count=2`),
`studyo-coklu.py`, `studyo-kisayol.py`, `studyo-panel.py`,
`studyo-sirala.py`, `studyo-cogalt.py`, `studyo-yeniden-bagla.py`,
`studyo-koruma.py`, `studyo-erisim.py` (1× ve 2×) ve 43/43 CTest geçti.
`scripts/studyo-windows.cmd` güncellendi; Windows VM, fiziksel GPU ve
fiziksel hoparlör bu adımda ayrı sınanmadı. 1.x C23 API ve
`mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.39.0` kaldı.

## Windows test diskinde sabit disk çıktı yolu · [#117](https://github.com/bigsidechannel/mathot/issues/117)

`scripts/windows-test-diski.sh` betiğine isteğe bağlı 4. argüman
(`[çıktı.img]`) ve `MATHOT_VM_DISK` ortam değişkeni eklendi. Böylece
321 MB boyutundaki test disk görüntüsü RAM tabanlı `/tmp` (`tmpfs`)
yerine disk üzerindeki tek sabit dosyaya yazılabilir ve `/dev/*`
fiziksel aygıt yolları reddedilir. Argüman verilmezse önceki `mktemp`
davranışı korunur.

Fedora 45 üzerinde `bash -n scripts/windows-test-diski.sh` ve
`scripts/belge-kontrol.py --canli` geçti. Yalnız test betiği güncellendiği
için [sürüm](../SURUMLER.md) `1.39.0` kaldı.

## Eksik görsel bağlantısını tek tıkla yeniden bağlama · [#116](https://github.com/bigsidechannel/mathot/issues/116)

Seçili nesnenin `asset` dosyası projede eksik veya bozuk olduğunda
Özellikler panelinde renk dışı `[!]` uyarısı (`non_color_error_drawn`)
ve `Görsel` başlığının sağında `Yeniden bağla` (`REBIND_ASSET`) düğmesi
görünür. Düğme nesneyi projedeki (yoksa yerleşik) ilk geçerli görsele
bağlar, `Ctrl+Z`/`Ctrl+Y` geçmişine yazar ve `studio_dirty` tetikler;
oynatma sırasında gizlenir ve engellenir.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-yeniden-bagla.py` (`rebind_ok asset=assets/red.png
undo=1 redo=1 | rebind_reopen_ok asset=assets/red.png`),
`scripts/studyo-panel.py` ve 43/43 CTest geçti. Windows 10 19044.7943
sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle
`studyo-windows.cmd` çıkış 0 ile `rebind_ok`, `rebind_reopen_ok` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API ve `mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör
özelliği](../SURUMLER.md) sonraki küçük sürüme biriktirildi, sürüm `1.38.0`
kaldı.

## 3B sahne hiyerarşisi ve GLB 2.0 doğrulaması · [#115](https://github.com/bigsidechannel/mathot/issues/115)

`docs/EDITOR_HEDEFLERI.md` 3B karar sırası 2. basamağı kapsamında yeni
mimari veya dosya biçimi eklemeden mevcut `scene3` modülüyle
`tests/scene3_glb.c` (`core3d.scene3_glb`)
eklendi. Bellek içi geçerli bir glTF 2.0 `.glb` belgesi (`mt_gltf_inspect`:
sürüm 2, JSON + 16 bayt BIN, `scenes`/`nodes`/`meshes`/`materials`)
ayrıştırılır, bozuk başlık ve kesik veri reddedilir; ebeveyn-çocuk 3B
düğüm hiyerarşisinde Y ekseninde +90° dönüş + 2× ölçek dünya matrisi
(`(2.00, 1.00, -2.00)`), PBR malzeme değerleri ve döngüsel ebeveyn
reddi doğrulanır (`scene3_glb_ok glb_v=2 bin=16
child_world=(2.00,1.00,-2.00) cycle_rejected=1`).

Fedora 45 üzerinde 43/43 CTest geçti; 2D testleri, grafiksiz derleme,
1.x C23 API ve dosya biçimleri korundu. Yalnız test eklendiği için
[sürüm](../SURUMLER.md) `1.38.0` kaldı.

## Kural satırında eksik hedef/kaynak/ses uyarısı · [#114](https://github.com/bigsidechannel/mathot/issues/114)

`Kural` sekmesinde kaynak/hedef nesnesi sahneden silinmiş veya ses
dosyası eksik/bozuk olan satırlarda doğrudan satır içinde renk dışı
`[!]` metin uyarısı (`[!] Eksik hedef:`, `[!] Eksik kaynak:`,
`[!] Eksik ses:`) ve kırmızı vurgu gösterilir (`non_color_error_drawn`).

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-kurallar.py` (`rules_ok ... diag_errors=3`),
`scripts/studyo-erisim.py` (1× ve 2× Wayland) ve 42/42 CTest geçti.
Windows 10 19044.7943 sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan
1.4.363) ve sanal sesle `studyo-windows.cmd` çıkış 0 ile `rules_ok` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API ve `mathot-rules-v1` biçimi korundu. [Geriye uyumlu editör
iyileştirmesi](../SURUMLER.md) sonraki sürüme biriktirildi, sürüm `1.38.0`
kaldı.

## Boşluk ve Türkçe karakterli dizinde oyun paketi · [#113](https://github.com/bigsidechannel/mathot/issues/113)

`docs/EDITOR_HEDEFLERI.md` dağıtım deneyine göre iki sahneli bağımsız
oyun paketi boşluk ve Türkçe karakter içeren dizine (`temiz sistem/Oyun
Paketi Şölen`, Windows'ta `Temiz Sistem\Oyun Paketi Test`) taşınıp
`VERSION.txt` ve `LICENSES/third_party.md` varlığıyla birlikte
`oyna.sh` / `oyna.bat --smoke-frames 20` üzerinden ikinci sahneye geçişle
doğrulandı.

Fedora 45 üzerinde `scripts/studyo-paketle-editor.py`
(`editor_export_game_ok moved_clean=1 unicode_space=1
multi_scene_export=1 PLAYER_PROJECT_OK`) geçti. Windows 10 19044.7943
sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle
`studyo-windows.cmd` çıkış 0 ile `Temiz Sistem\Oyun Paketi Test\oyna.bat`
üzerinden `PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0`,
`PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
Yalnız doğrulama betikleri güncellendiği için [sürüm](../SURUMLER.md)
`1.38.0` kaldı.

## Dönüşüm sıfırlama (0) · [#112](https://github.com/bigsidechannel/mathot/issues/112)

Seçili nesnenin dönüş açısını (`0°`) ve ölçeğini (`1.0, 1.0`) tek tuşla
(`0`) sıfırlama eklendi. Nesne zaten varsayılan değerdeyse gereksiz
geçmiş adımı eklenmez; işlem `Ctrl+Z`/`Ctrl+Y` geçmişiyle ve `studio_dirty`
korumasıyla uyumludur, oynatma sırasında engellenir.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-kisayol.py` (`quick_keys_ok visible=0 deg=0 scale=1.0
undo=1 redo=1 | quick_keys_reopen_ok visible=0 deg=0 scale=1.0`) ve
42/42 CTest geçti. Windows 10 19044.7943 sanal makinesinde Mesa 26.3.2
`llvmpipe` (Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd` çıkış 0
ile `quick_keys_ok ... deg=0 scale=1.0`, `quick_keys_reopen_ok` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API ve `mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör
özelliği](../SURUMLER.md) sonraki küçük sürüme biriktirildi, sürüm `1.37.0`
kaldı.

## Hızlı görünürlük (H) ve 15° döndürme (R / Shift+R) · [#111](https://github.com/bigsidechannel/mathot/issues/111)

Seçili nesne için `H` (görünürlük aç/kapa) ve `R` / `Shift+R` (±15°
döndürme) kısayolları eklendi. İki işlem de `Ctrl+Z`/`Ctrl+Y` geçmişiyle
ve `studio_dirty` kaydetme korumasıyla uyumludur, oynatma sırasında
engellenir ve `mathot-scene-v1` dosyasında korunur.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-kisayol.py` (`quick_keys_ok visible=0 deg=-15 undo=1
redo=1 | quick_keys_reopen_ok visible=0 deg=-15`), `studyo-sirala.py`,
`studyo-cogalt.py` ve 42/42 CTest geçti. Windows 10 19044.7943 sanal
makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle
`studyo-windows.cmd` çıkış 0 ile `quick_keys_ok`, `quick_keys_reopen_ok`
ve `WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör
sınanmadı. 1.x C23 API ve `mathot-scene-v1` biçimi korundu.
[Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.37.0` kaldı.

## İki sahneli bağımsız oyun paketleme doğrulaması · [#110](https://github.com/bigsidechannel/mathot/issues/110)

Boş projeden başlayan, iki sahneli (`main.mtscene` -> `scene2.mtscene`
geçiş kurallı) ve alt klasör varlıklı (`assets/sub/hero.png`) bir projenin
editörden tek tıkla (`Oyunu paketle`) dışa aktarılıp özgün proje silinerek
temiz dizine taşınması ve bağımsız oyuncuda ikinci sahneye geçişi
`scripts/studyo-paketle-editor.py` ve `scripts/studyo-windows.cmd` içine
eklendi.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-paketle-editor.py` (`editor_export_game_ok moved_clean=1
multi_scene_export=1 PLAYER_PROJECT_OK`) ve 42/42 CTest geçti. Windows 10
19044.7943 sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve
sanal sesle `studyo-windows.cmd` çıkış 0 ile `export-multi\oyna.bat
--smoke-frames 20` (`PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0`,
`PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2`) ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
Yalnız doğrulama betikleri güncellendiği için [sürüm](../SURUMLER.md)
`1.37.0` kaldı.

## Nesne çizim sırasını değiştirme · [#109](https://github.com/bigsidechannel/mathot/issues/109)

Seçili nesnenin sahne içindeki çizim sırasını `Alt+Yukarı` (bir adım
arkaya) ve `Alt+Aşağı` (bir adım öne) ile değiştirme eklendi. Seçim
taşınan nesneyi izler, işlem `Ctrl+Z`/`Ctrl+Y` geçmişine yazılır,
oynatma sırasında engellenir ve `mathot-scene-v1` dosyasında korunur.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-sirala.py` (`reorder_ok nodes=2 swapped=1 undo=1 redo=1
| reorder_reopen_ok nodes=2 swapped=1`), `scripts/studyo-cogalt.py` ve
42/42 CTest geçti. Windows 10 19044.7943 sanal makinesinde Mesa 26.3.2
`llvmpipe` (Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd` çıkış 0
ile `reorder_ok`, `reorder_reopen_ok` ve `WINDOWS_PROJECT_OK` verdi.
Fiziksel GPU ve fiziksel hoparlör sınanmadı. 1.x C23 API ve
`mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.37.0` kaldı.

## Seçili nesneyi çoğaltma · [#108](https://github.com/bigsidechannel/mathot/issues/108)

Özellikler panelindeki ad alanının yanına `2×` (`DUPLICATE_NODE`) düğmesi
ve `Ctrl+D` kısayolu eklendi. Seçili nesne yeni benzersiz kimlikle,
görsel bağlantısı, ölçeği, dönüşü ve üst nesnesiyle kopyalanır, konumu
`(+0.35, -0.25)` kaydırılır ve tek adımda geri alma/yineleme
(`Ctrl+Z`/`Ctrl+Y`) geçmişine yazılır; oynatma sırasında engellenir.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-cogalt.py` (`duplicate_ok nodes=2 unique_id=1 undo=1
redo=1 | duplicate_reopen_ok nodes=2 unique_id=1 asset_match=1`),
`scripts/studyo-panel.py`, `scripts/studyo-duzen.py` ve 42/42 CTest
geçti. Windows 10 19044.7943 sanal makinesinde Mesa 26.3.2 `llvmpipe`
(Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd` çıkış 0 ile
`duplicate_ok`, `duplicate_reopen_ok` ve `WINDOWS_PROJECT_OK` verdi.
Fiziksel GPU ve fiziksel hoparlör sınanmadı. 1.x C23 API ve
`mathot-scene-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.37.0` kaldı.

## Panel gizleme/gösterme ve düzen kalıcılığı · [#107](https://github.com/bigsidechannel/mathot/issues/107)

Sol (`F9`), sağ (`F10`) ve alt (`F11`) panelleri gizleyip geri getirme
eklendi. Panel gizlendiğinde tuval alanı otomatik genişler, gizli panelin
ayırıcısı etkileşim dışı kalır ve seçim/odak korunur. Gizleme durumu
`mathot-layout-v1` dosyasında geriye uyumlu isteğe bağlı `hide=L,R,B`
satırıyla saklanır; `F8` varsayılan düzene dönerek gizli panelleri de
geri açar.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-duzen.py` (`layout_save_ok ... | layout_reload_reset_ok
vw=519 vh=364 | layout_corrupt_reset_ok vw=519 vh=364`), `studyo-raf.py`
(4/4), `studyo-varlik-arama.py` ve 42/42 CTest geçti. Windows 10
19044.7943 sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve
sanal sesle `studyo-windows.cmd` çıkış 0 ile `layout_reload_reset_ok` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API ve mevcut `mathot-layout-v1` dosyalarıyla uyumluluk korundu.
[Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.36.0` kaldı.

## Varlık rafı araması ve göreli yol gösterimi · [#106](https://github.com/bigsidechannel/mathot/issues/106)

Alt varlık rafına (`Tümü`, `Görsel`, `Ses`) gerçek zamanlı ad/yol arama
kutusu (`ASSET_SEARCH`) ve temizleme düğmesi (`ASSET_SEARCH_CLEAR`, `×`,
`Esc`) eklendi. `studio_reload_assets` artık `assets/` alt klasörlerini
özyinelemeli tarar (`SDL_EnumerateDirectory`); aynı dosya adına sahip
varlıklar kart etiketinde göreli yollarıyla (`a/hero.png`, `b/hero.png`)
ayırt edilir. `1360×824` ve `960×660` görünümleri incelendi,
`docs/editor.png` ve `docs/editor-compact.png` güncellendi.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-varlik-arama.py` (`asset_search_ok matches=2 dup=relative
cleared=1`), `scripts/studyo-raf.py` (4/4: `1×`/`2×` × `1360×824`/`960×660`,
`overlap=0`), `scripts/studyo-agac.py`, `scripts/studyo-coklu-sahne.py`
ve 42/42 CTest geçti. Windows 10 19044.7943 sanal makinesinde Mesa 26.3.2
`llvmpipe` (Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd` çıkış 0
ile `asset_search_ok matches=2 dup=relative cleared=1` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API ve dosya biçimleri korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.36.0` kaldı.

## Kural ile proje içi sahne geçişi · [#105](https://github.com/bigsidechannel/mathot/issues/105)

`SR_ACT_SWITCH_SCENE` kuralı yalnızca `restart` yerine aynı projedeki
diğer sahnelere (`scenes/*.mtscene`) de geçiş yapacak biçimde genişletildi.
`Kural` sekmesinde zamanlayıcı sahne geçiş satırına `Sahne`
(`RULE_NEXT_SCENE`) düğmesi eklendi; seçim değişikliği 16 adımlı geri alma
geçmişine (`RULE_UNDO`) girer. Editör `Oynat` önizlemesinde süre dolunca
hedef sahne, karoları ve kuralları çalışma zamanında yüklenir; `Durdur`
basıldığında orijinal sahne ve kaydedilmemiş kurallar bozulmadan geri
gelir. Bağımsız `mathot-player --project` çalıştırıcısı da aynı sahne
geçişini yürütür ve geçersiz yollar güvenli biçimde yoksayılır.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-coklu-sahne.py` (`multi_scene_ok scenes=2 s1_nodes=1
s2_nodes=2 switch=scene2 | multi_scene_reopen_ok scenes=2 s1_nodes=1
s2_nodes=2 | player_switch_ok`), 42/42 CTest ve regresyon testleri
(`kurallar`, `paketle-editor`, `raf`) geçti. Windows 10 19044.7943
sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle
`studyo-windows.cmd` çıkış 0 ile `multi_scene_ok ... switch=scene2`,
`PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API, `mathot-rules-v1` ve `mathot-scene-v1` biçimleri korundu.
[Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.36.0` kaldı.

## Çoklu sahne oluşturma ve geçiş · [#104](https://github.com/bigsidechannel/mathot/issues/104)

Açık projede `scenes/*.mtscene` dosyalarını tarayan `studio_refresh_scenes`,
yeni sahne oluşturma (`+Sahne`, `SCENE_NEW`) ve sahneler arası geçiş
(`Sahne>`, `SCENE_NEXT`) eklendi. İki işlem de kaydedilmemiş değişiklik
korumasına (`PENDING_NEW_SCENE`, `PENDING_SWITCH_SCENE`) bağlıdır ve
bozuk sahne dosyasında mevcut çalışmayı korur.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-coklu-sahne.py` (`multi_scene_ok scenes=2 s1_nodes=1
s2_nodes=2 | multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2`),
42/42 CTest ve 7 regresyon testi (`coklu-sahne`, `koruma`, `raf`,
`duzen`, `kurallar`, `agac`, `paketle-editor`) geçti. Windows 10
19044.7943 sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve
sanal sesle `studyo-windows.cmd` çıkış 0 ile `multi_scene_ok`,
`multi_scene_reopen_ok` ve `WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve
fiziksel hoparlör sınanmadı. 1.x C23 API ve `mathot-scene-v1` biçimi
korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük
sürüme biriktirildi, sürüm `1.36.0` kaldı.

## Kural sıralama ve geri alma · [#103](https://github.com/bigsidechannel/mathot/issues/103)

`Kural` sekmesine 2. ve sonraki satırlarda yukarı taşıma (`^`,
`RULE_MOVE_UP`) ve 16 adımlı kural geçmişi geri alma (`Geri al`,
`RULE_UNDO`) düğmeleri eklendi. Hız/süre, hedef/ses, sıralama, tekil
silme ve temizleme işlemleri geri alınabilir; oynatma sırasında engellenir
ve yeni sıra `mathot-rules-v1` biçimiyle kaydedilir.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-kurallar.py` (`rules_ok speed=6 timer_ms=600 target=5
audio=tone2.wav del=1 move_up=1 undo=1 diag_errors=3`), 42/42 CTest ve
6 regresyon testi (`kurallar`, `koruma`, `raf`, `duzen`, `agac`,
`paketle-editor`) geçti. Windows 10 19044.7943 sanal makinesinde Mesa
26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd`
çıkış 0 ile `rules_ok ... del=1 move_up=1 undo=1` ve `WINDOWS_PROJECT_OK`
verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı. 1.x C23 API ve
`mathot-rules-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.36.0` kaldı.

## 3B ışınla seçme ve taşıma deneyi · [#102](https://github.com/bigsidechannel/mathot/issues/102)

Yeni mimari veya dosya biçimi eklemeden mevcut `math3`, `scene3` ve
`physics3` modülleriyle `tests/pick3d.c` (`core3d.pick3d`)
eklendi. Örtüşen iki küpte (`ArkaKup` `z=-3`, `OnKup` `z=0`) ışın
sorgusu (`mt_raycast_aabb3`) ekleme sırasından bağımsız olarak öndeki
küpü (`distance=4.5`) seçer; öndeki küp kenara taşındığında arka küpü
(`distance=7.5`) seçer; dönüşüm geri alınınca öndeki küp tekrar seçilir;
kamera yaklaştırılıp döndürüldüğünde dünya matrisi ve mesafe (`2.0`)
doğrulanır (`pick3d_ok front=1 back=0 undo=1 near_dist=2.00`).

Fedora 45 üzerinde 42/42 CTest geçti; 2D testleri, 1.x C23 API ve dosya
biçimleri korundu. Yeni test `CMakeLists.txt` üzerinden grafik kapalı
Linux/Windows CI profillerinde de çalışır. Yalnız test eklendiği için
[sürüm](../SURUMLER.md) `1.36.0` kaldı.

## Sahne ağacı araması · [#101](https://github.com/bigsidechannel/mathot/issues/101)

Sol paneldeki `Sahne ağacı` başlığının altına gerçek zamanlı ad arama
kutusu (`TREE_SEARCH`, `Ctrl+F`) ve temizleme düğmesi
(`TREE_SEARCH_CLEAR`, `×`, `Esc`) eklendi. Büyük/küçük harf duyarsız
filtreleme aynı adlı nesneleri kimlikleriyle koruyarak listeler;
satırlara sırayla tıklandığında tuval, ağaç ve Özellikler paneli aynı
kimliği izler. `1360×824` ve `960×660` görünümleri incelendi,
`docs/editor.png` ve `docs/editor-compact.png` güncellendi.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-agac.py` (`tree_search_ok matches=2 ids=8,9 cleared=9`),
41/41 CTest ve 6 regresyon testi (`erisim`, `raf`, `panel`, `koruma`,
`duzen`, `paketle-editor`) geçti. Windows 10 19044.7943 sanal makinesinde
Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd`
çıkış 0 ile `tree_search_ok matches=2 ids=8,9 cleared=9` ve
`WINDOWS_PROJECT_OK` verdi. Fiziksel GPU ve fiziksel hoparlör sınanmadı.
1.x C23 API ve dosya biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.36.0` kaldı.

## Editörden oyun paketleme · [#100](https://github.com/bigsidechannel/mathot/issues/100)

Önceki #54 paketlemesi yalnızca komut satırından (`scripts/oyun-paketle.py`)
çalışıyordu. Sağ panele `Oyunu paketle` (`960×660` dar pencerede `Paketle`,
`EXPORT_GAME`) düğmesi ve saf C23 + SDL3 `studio_export_game` eklendi.
Paketleme önce zorunlu bileşenleri denetler, geçici `.tmp` dizininde
hazırlayıp atomik taşır; eksik bağımlılıkta sorunu dosyasıyla bildirip
önceki sağlam paketi korur.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-paketle-editor.py` gerçek düğmeye tıklayarak paket
üretimi, eksik bağımlılık koruması, paketi özgün projeyi silerek temiz
dizine taşıma ve `oyna.sh --smoke-frames 5` ile çalıştırma
(`editor_export_game_ok moved_clean=1 PLAYER_PROJECT_OK`) geçti.
41/41 CTest ve 6 stüdyo regresyon testi (`paketle-editor`, `raf`,
`koruma`, `duzen`, `kurallar`, `ornek`) geçti. Windows 10 19044.7943
sanal makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle
`studyo-windows.cmd` çıkış 0 ile `export_game_ok files=6 guard=preserved`,
`oyna.bat --smoke-frames 5` (`PLAYER_PROJECT_OK nodes=2 rules=4 frames=5 score=0`)
ve `WINDOWS_PROJECT_OK` verdi. Fiziksel GPU, fiziksel hoparlör ve
çapraz platform (Linux editöründen Windows paketi üretme) bu adımda
sınanmadı. 1.x C23 API ve dosya biçimi korundu.
[Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.36.0` kaldı.

## Kural satırı düzenleme · [#99](https://github.com/bigsidechannel/mathot/issues/99)

Önceki kural sekmesinde temas hedefi ve ses dosyası satırdan
değiştirilemiyor, tek bir satır silinemiyordu. `RULE_NEXT_TARGET`
(`Hedef`), `RULE_NEXT_AUDIO` (`Ses`) ve `RULE_DELETE` (`×`) eklendi;
oynatma sırasında gizlenip engelleniyor, değişiklikler `dirty`
korumasına giriyor.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-kurallar.py` gerçek SDL fare tıklamalarıyla ikinci WAV
(`assets/tone2.wav`), hedef değiştirme (`Sandık`, `id=5`), oynatma
engeli, 50 adımlı temas/ses/yeniden başlatma, tekil satır silme,
kayıt ve diskten doğrulama (`rules_ok speed=6 timer_ms=600 target=5
audio=tone2.wav del=1 diag_errors=3`) geçti. 41/41 CTest, `studyo-ornek`,
`studyo-koruma` ve `studyo-raf` (4/4) geçti. Windows 10 19044.7943 sanal
makinesinde Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle
`studyo-windows.cmd` çıkış 0 ile `rules_ok speed=6 timer_ms=600 target=5
audio=tone2.wav del=1 diag_errors=3` ve `WINDOWS_PROJECT_OK` verdi.
Fiziksel GPU ve fiziksel hoparlör sınanmadı. Kamuya açık 1.x C23 API ve
`mathot-rules-v1` biçimi korundu. [Geriye uyumlu editör özelliği](../SURUMLER.md)
sonraki küçük sürüme biriktirildi, sürüm `1.36.0` kaldı.

## Panel ayırıcı sürükleme · [#98](https://github.com/bigsidechannel/mathot/issues/98)

Önceki #68 testi panel genişliklerini doğrudan atıyordu. Sol, sağ ve alt
panel ayırıcıları (`studio_splitter_hit`, `±4 px` tutma alanı, 3 px vurgu)
gerçek fare sürüklemesiyle boyutlandırılabilir hâle getirildi; bırakma
anında yeni düzen `studio_layout_save` ile kaydedilir, `F8` ile tek
işlemde varsayılana döner. Sürükleme sırasında tuval en az `240×180`
kalır; seçim, odak ve nesne konumları korunur.

Fedora 45 X11 + Wayland (Vulkan `llvmpipe`, sanal ses) üzerinde
`scripts/studyo-duzen.py` gerçek `SDL_BUTTON_LEFT` sürüklemeleriyle
`layout_save_ok lw=268 rw=312 bh=202 vw=780 vh=538 sel=2 focus=1`,
`960×660` yeni süreçte geri yükleme ve `F8` sıfırlama
(`layout_reload_reset_ok vw=519 vh=364`, `layout_corrupt_reset_ok`)
geçti. 41/41 CTest ve 6 stüdyo regresyon testi (`duzen`, `raf`, `erisim`,
`koruma`, `panel`, `ornek`) geçti. Windows 10 19044.7943 sanal makinesinde
Mesa 26.3.2 `llvmpipe` (Vulkan 1.4.363) ve sanal sesle `studyo-windows.cmd`
çıkış 0 ile `layout_save_ok lw=268 rw=312 bh=202 vw=780 vh=538 sel=2 focus=1`,
`layout_reload_reset_ok vw=519 vh=364` ve `WINDOWS_PROJECT_OK` verdi.
Fiziksel GPU ve paneli başka kenara yerleştirme (docking) bu adımda
sınanmadı. 1.x C23 API ve dosya biçimi korundu.
[Geriye uyumlu editör özelliği](../SURUMLER.md) sonraki küçük sürüme
biriktirildi, sürüm `1.36.0` kaldı.

## Varlık rafı çakışması · [#97](https://github.com/bigsidechannel/mathot/issues/97)

Önceki sürümde `apps/studio/view.c` içindeki PNG/WAV bırakma ipucu
`x=508` konumunda çizildiği için `1360×824` ve `960×660` pencerelerde
`Efekt` (`x=501`) ve `Kural` (`x=569`) sekmelerini örtüyordu. Geniş
rafta ipucu sekmelerin sağına (`x=644`), dar rafta (`960×660`) sekmelerin
altındaki ayrı satıra alındı; dosya bırakma iki boyutta da keşfedilebilir
kaldı. Önceki ve sonraki `1360×824` / `960×660` ekran görüntüleri
karşılaştırıldı ve `docs/editor.png` ile `docs/editor-compact.png`
güncellendi.

Fedora 45 Wayland (geçici Mutter 51.2) + Vulkan `llvmpipe` ve sanal
sesle `scripts/studyo-raf.py` 4/4 kombinasyonda geçti: `1×` (`1360×824`,
`960×660`) ve `2×` (`2720×1648`, `1920×1320`) ölçeklerde PNG+WAV
bırakma, `Efekt` ve `Kural` sekmelerine tıklama ve 7 sekme + oklar +
kartlar + ipucu arasında `overlap=0` doğrulandı. Windows ve fiziksel
GPU sınanmadı. Kamuya açık 1.x C23 API ve dosya biçimi korundu.
[Yama düzeyindeki düzeltme](../SURUMLER.md) sonraki yayına biriktirildi,
sürüm `1.36.0` kaldı.

## Çoklu dosya proje kaydı · [#95](https://github.com/bigsidechannel/mathot/issues/95)

Önceki kodda yalnız `.fx.tmp` engellendiğinde `.mtscene`, `.tiles` ve
`.anim` dosyaları değişip yarım kayıt bırakıyordu. `studio_save_bundle`
ile beş sahne dosyası önce ayrı geçici yollara yazılır (`wbx`, başka
çalışmaya ait `.tmp` dosyalarına dokunmadan), ardından mevcut dosyalar
benzersiz `.bak` yollarına yedeklenip hedefe taşınır; taşımada hata
çıkarsa önceki beş dosya geri alınır, başlangıçta olmayan yan dosyalar
silinir, geri alma da başarısızsa kurtarılabilir `.bak` kopyaları
korunup durum çubuğunda bildirilir.

Fedora 45 X11, Vulkan `llvmpipe` ve sanal sesle `1360×824` ve `960×660`
pencerelerde hazırlık hatası (`.fx.tmp` dizini), taşıma hatası (`.fx`
dizini), geri alma hatası (`.bak` koruması), başka çalışmaya ait
`.tiles.tmp` dosyasının korunması, engel kalkınca kayıt, yeni süreçte
yeniden açma ve 10 adımlı oynatma geçti (`scripts/studyo-koruma.py`).
41/41 CTest ve 12 stüdyo testi (`koruma`, `kurtarma`, `kurallar`,
`harita`, `anim`, `efekt`, `panel`, `duzen`, `ornek`, `proje`, `kalici`,
`paket`) geçti. Windows 10 19044.7943 sanal makinesinde Mesa 26.3.2
`llvmpipe` (Vulkan 1.4.363) ve sanal sesle `scripts/studyo-windows.cmd`
çıkış kodu 0 ile `guard_bundle_ok atomic=5`, `guard_bundle_reopen_ok`
ve `WINDOWS_PROJECT_OK` verdi. Fiziksel GPU, fiziksel hoparlör ve
Windows `960×660` ayrı sınanmadı. Ani kesinti (güç kaybı) ve aynı proje
dizinine eşzamanlı erişim sınırları [çalışma alanı belgesine](STUDIO_1X_NOTES.md#kaydedilmemiş-değişiklik-koruması)
eklendi. Kamuya açık 1.x C23 API ve dosya biçimleri korundu.
[Yama düzeyindeki düzeltme](../SURUMLER.md) sonraki yayına biriktirildi,
sürüm `1.36.0` kaldı.

## Üretim hedefleri · [#96](https://github.com/bigsidechannel/mathot/issues/96)

[Geçiş planı](../EDITOR_HEDEFLERI.md) sekiz aşamayı ve koşullu 3B
deneylerini tanımlar. #95 tamamlandı; sırada [#97](https://github.com/bigsidechannel/mathot/issues/97)
var. #54 komut satırından paketlemeyi doğruladı. Editörden
tek işlemle paketleme ve #73 dış kullanıcı oturumu açık. Plan değişikliği
çalışma zamanını etkilemediği için [sürüm](../SURUMLER.md) 1.36.0 kaldı.

## Animasyon ve efekt kaydı · [#94](https://github.com/bigsidechannel/mathot/issues/94)

Önceki kod [koruma testinde](STUDIO_1X_NOTES.md#kaydedilmemiş-değişiklik-koruması)
45. adımdan önce uyarısız kapandı. Fedora 45 X11 Release, Vulkan
llvmpipe ve sanal sesle 960×660 ve 1360×824 pencerelerde kapatma,
Esc, yükleme ve proje değişimi sınandı. İptal, Vazgeç, Kaydet,
ayrı yazma hataları ve tekrar kayıt geçti. Yeni süreçte kare sırası,
süre, döngü, ömür, ses ve hizalar korundu. Yan dosyasız proje
varsayılanlarla açıldı. Oynatıcı dokuz bozuk örneği reddetti.
18 animasyon örneği, ses aygıtsız yükleme, 40 çekirdek testi ve
iki platformun paket denetimleri geçti. 0c3dc37 için Windows 10 sanal
makinesinde llvmpipe ve sanal sesle `studyo-windows.cmd` çıkışı 0,
[CI 8/8](https://github.com/bigsidechannel/mathot/actions/runs/50820516005)
geçti. Fiziksel GPU ve hoparlör sınanmadı. 1.x C23 API ve biçimler
korundu. [Yama düzeyindeki değişiklik](../SURUMLER.md) sonraki yayına
biriktirildi. Sürüm 1.36.0 kaldı.

## Karo kaydı · [#93](https://github.com/bigsidechannel/mathot/issues/93)

7592bcd ile tek engel boyanınca pencere uyarısız kapanıyordu.
[Koruma testi](STUDIO_1X_NOTES.md#kaydedilmemiş-değişiklik-koruması)
düzeltme öncesinde 29. adımı beklerken çıktı. Fedora 45 X11 Release,
Vulkan llvmpipe ve sanal sesle 960×660 ve 1360×824 pencerelerde
arka plan, ön plan ve çarpışma boyama ve silme geçti. Kapatma, Esc ve
proje bırakmada İptal, Kaydet ve Vazgeç denendi. Geri alma ve aynı
hücreyi boyama uyarı üretmedi. Yazma engelinde eski dosyanın baytları
korundu. Tekrar kaydetme ve yeni süreçte üç katmanla çarpışma geçti.
Projesiz sahnede yazma hatası ve yan dosyasız yükleme de denendi.
40 çekirdek testi ve iki platformun paket denetimleri geçti.
Bu kontrol birden çok dosyayı birlikte değiştirme güvencesi vermez.
Biçim ve C23 API korunuyor. [Yama düzeyindeki düzeltme](../SURUMLER.md)
sonraki yayına biriktirildi, sürüm 1.36.0 kaldı.

## Kodsuz örneğin teslimi · [#86](https://github.com/bigsidechannel/mathot/issues/86)

7592bcd, Release, Fedora 45 X11 ve Windows 10 19044 sanal makine,
Vulkan llvmpipe, sanal ses. [Boş projeden kurulum](../../apps/studio/README.md)
komut satırından başladı. SDL olaylarıyla içe aktarma, sürükleme,
özellikler, engel, dört kural, kaydetme ve Oynat geçti. Dosyalar
yeniden açıldı. Durdurma tasarımı korudu. Aynı yön ve süreler testten
verildiğinde önizleme ve bağımsız oyunun 60 sabit ve 40 değişken süreli
karesi karşılaştırıldı. Her iki düzende 60 oyun adımı işlendi.

| Hız | En büyük X | Son X | Ses olayı | Puan | Yeniden başlatma |
|---|---|---|---|---|---|
| 4 birim/sn | 0,500 | −1,700 | 1 | 10 | 1 |
| 1 birim/sn | −1,717 | −2,300 | 0 | 0 | 1 |

Windows 10 sanal makinesinde `studyo-windows.cmd` dört karşılaştırmayı
geçti, çıkış 0. Gerçek sağ okla 1250 ms denemesinde ilk temasın 800 ms
sonrasındaki yeniden başlatmadan önce gerçekleşmesine göre 10 veya 20
puan gözlendi. Düşük hızda ikisi de 0 puandı. Elle verilen girdiler
kare düzeyinde eşzamanlanmadı. Fiziksel GPU ve hoparlör sınanmadı.
[Çekirdek CI](https://github.com/bigsidechannel/mathot/actions/runs/50733300213)
ve [Windows paket denetimi](https://github.com/bigsidechannel/mathot/actions/runs/50733303866)
aynı commit için geçti. Bu sonuç güncel kaynak derlemesine ait.
Yayımlanmış 1.36.0 Linux Apps arşivinde oynatıcı eksik. Kayıt koruması
üzerinde çalışma sürüyor. Geriye uyumlu editör özellikleri sonraki
küçük sürüm için [biriktiriliyor](../SURUMLER.md).

## Oyun zamanı · [#92](https://github.com/bigsidechannel/mathot/issues/92)

Fedora 45 X11 Release, Vulkan llvmpipe ve sanal sesle önceki sürümde
karelere 18 ms bekleme eklendiğinde bağımsız oyun temas puanını
kaçırıyordu. Yeni [ortak sabit adımla](../../apps/studio/README.md)
gerçek sağ ok denemesi normal ve yavaş sunumda iki uygulamada da hız
4 için 10, hız 1 için 0 puan verdi. İlk kareden yaklaşık 220 ms sonra
600 ms tuş girdisi gönderildi. İki uygulamanın gerçek kare süreleri farklı.

Testten verilen sürelerle 60 ve 40 görüntü karesi sonunda 60 oyun adımı
eşleşti. 20 turda çok uzun bekleme altı adımla sınırlandı. Duraklatma,
tek adım, durdurma, tekrar başlatma ve teslim denetimi geçti. Windows
sonucu yukarıdaki teslim kaydında. C23 API ve proje biçimi korunuyor. Zamanlama
düzeltmesi yama düzeyinde. Ayrı yayın yapılmadığı için sürüm 1.36.0 kaldı.

## Oynat döngüsünde karşılaştırma · #86

Fedora 45 X11 Release, Vulkan llvmpipe ve sanal ses ile gerçek Oynat
döngüsünde [iki hızın 60 karesi](../../apps/studio/README.md) kurulum,
yeni süreç ve Linux paketindeki bağımsız oyun arasında eşleşti. Yön ve
zaman testten geldi. Durdurma sonrasında tasarım korundu. Yanlış hız
beklentisi ve 500 kare istenirken 33. karede kapatma hata verdi. 40 CTest,
20 önizleme turu, sahne ve piksel eşliği, iki sahne, varlık, paket,
teslim ve iki ölçek denetimleri geçti.

Gerçek zamanlı denemede ilk kareden yaklaşık 220 ms sonra 600 ms sağ
okla iki tarafta da hız 4 için 10, hız 1 için 0 puan alındı. Başlangıçlar
hizalanmadan önce 10 ve 0 gözlendi. Hizalı başlangıçta her kareye 18 ms
bekleme eklenince hız 4 için editör 10, oynatıcı 0 puanda kaldı.
Windows sonuçları işte izlenir. Fiziksel ses ve donanım GPU sınanmadı.
Test araçları değişti, sürüm 1.36.0 kaldı.

## Kodsuz kurulum · #86

[Kurulum ve tekrar adımları](../../apps/studio/README.md) Fedora 45
X11 Release, Vulkan llvmpipe ve sanal sesle 1360×824 ve 960×660
pencerelerde geçti. Proje dizini komut satırından verildi. Dosyalar
bırakıldı. İki görsel sürüklendi, adlar ve ölçekler düzenlendi, engel
boyandı, dört kural eklendi ve kaydedildi. Yeni süreçte açılan projeler
bayt bayt aynı. Eksik WAV kurulumu, eksik engel de yeniden açma testini
beklenen adımda durdurdu. Dosya geri konduğunda test geçti.

40 CTest denetimi, panel, harita, kural, koruma, kalıcılık, proje,
varlık ve paket testleri geçti. 4d17d1c ile Windows 10 sanal makinesinde
Mesa 26.3.2 llvmpipe ve sanal sesle kurulum ve yeniden açma da geçti.
Bu aşamada test duraklatılmış önizlemeye sabit süre ve yön veriyordu.
Test kapsamı değiştiği için sürüm 1.36.0 kaldı.

## Hareket ve süre · [#91](https://github.com/bigsidechannel/mathot/issues/91)

Fedora 45 X11 Release, Vulkan llvmpipe ve sanal sesle
[değer düğmeleri](../../apps/studio/README.md) 960×660 ve 1360×824
pencerelerde sınandı. Hız 4 → 3, süre 800 → 700 ms değiştirildi.
Kaydedip yeni süreçte tekrar açınca değerler korundu. Artırıp tekrar
kaydedilen kural dosyası ilk hâliyle aynı. Oynat sırasında düzenleme
engellendi. Kaydırınca beşinci satırdaki değişiklik dördüncüyü etkilemedi.

Kural, koruma, kalıcılık, örnek, varlık denetimi, paket ve teslim
testleri geçti. Eski proje açıldı. Desteklenmeyen sürüm ve yazma hatası
önceki kaydı bozmadı. Windows sonucu iş kaydında izlenir. Kayıt biçimi
ve C23 API korundu. Geriye uyumlu editör özelliği bir sonraki küçük
sürüme biriktirildi. Yayın yapılmadığı için sürüm 1.36.0 kaldı.

## Ölçek denetimi · #89

Fedora 45 Mutter 51.2, Release ve Vulkan llvmpipe ile
[iki yoğunluk denetiminde](../../apps/studio/README.md) Wayland soketi
D-Bus hizmetinden önce açıldığında eski betik ServiceUnknown verdi.
Yeni betik aynı gecikmeyle ve ardından 15 normal çalıştırmada 1× ve 2×
denetimlerini geçti. Seçim sırası boş, 9, 8. Süre aşımı, hizmetin geç
başlaması ve süreç kapanması için birim testleri eklendi. Başarısız
editör komutu hata olarak döndü. Değişiklik Linux test altyapısıyla
sınırlı. Sürüm 1.36.0 kaldı.

## Temas puanı · [#90](https://github.com/bigsidechannel/mathot/issues/90)

Fedora 45 X11 Release, llvmpipe ve sanal ses ile 960×660 ve 1360×824
pencerelerde [temas düğmesi ve dördüncü satır](../../apps/studio/README.md)
doğrulandı. SDL fare olaylarıyla ekleme, S, süreci kapatıp yeniden açma,
Oynat ve sağ ok geçti. Boş seçim ve tek nesne reddedildi. Beşinci satıra
ve ilk satıra erişildi. Bağımsız oyunda aynı 60 adımda puan kuralı
olmadan 0, kural eklenince 10 puan alındı. Oturumluk B kuralı ayrı kaldı.
Kural, koruma, kalıcılık, örnek, oyun paketi ve teslim testleri geçti.
Windows sonuçları iş kaydında izlenir. Mevcut dosya biçimi ve C23 API
korundu. Geriye uyumlu editör özelliği sonraki küçük sürüme biriktirildi.
Yayın yapılmadığı için sürüm 1.36.0.

## Proje kurallarını koruma · #88

[Koruma testi](../../apps/studio/README.md) Fedora 45 X11 Release,
Vulkan llvmpipe ve sanal sesle geçti. Eski sürümde yalnız kural ekleyince
pencere uyarısız kapanıyordu. Artık ekleme ve temizleme kapatmada ve
proje geçişinde onay istiyor. 1360×824 ve 960×660 pencerelerde 16 deneme
geçti. Önce İptal, ardından Kaydet veya Vazgeç seçildi. Yeni süreçte
Kaydet için 5 veya 0, Vazgeç için başlangıçtaki 4 kural okundu. Oynat
ve durdur sonrasında gereksiz uyarı çıkmadı. Geçici kural dosyası
yazılamadığında düzenleme ve önceki geçerli kurallar korundu.

Kural, kalıcılık, kurtarma, proje, kodsuz örnek ve önizleme testleri geçti.
Teslim kontrolü [Mutter hizmeti hazır olmadığı için](https://github.com/bigsidechannel/mathot/issues/89)
aralıklı olarak kesildi, aynı ikiliyle tekrar geçti. Windows test sonucu
[iş kaydında](https://github.com/bigsidechannel/mathot/issues/88) izlenir.
API ve kayıt biçimi korunuyor. Yama düzeyindeki düzeltme için ayrı
yayın yapılmadı, sürüm 1.36.0 kaldı.

## Özellikler paneli · #87

Fedora 45 X11 Release, Vulkan llvmpipe ve sanal sesle 1360×824 ve
960×660 pencerelerde [sayaç karşılaştırması](../../apps/studio/README.md)
geçti. Dört kurallı proje test kipinde oluşturuldu. Gerçek editöre SDL
fare olayları ve X11 tuşları gönderildi. Açılış ve Oynat 4, hareket
ekleme ve yeni süreçte açma 5, yerleşik puan ekleme 6, temizleme 1,
kaydedip yeni süreçte açma 0. Panel, kurallar, kalıcılık ve düzen
testleri geçti. Windows görsel kontrolü bu aşamada sınanmadı. Yalnız
gösterim düzeltildi. Yama düzeyindeki değişiklik için ayrı yayın
yapılmadı, sürüm 1.36.0 kaldı.

## Windows proje kontrolü · #86

[260c76a Windows paketleri](https://github.com/bigsidechannel/mathot/actions/runs/50680312539)
Windows 10 x64 19044.7846 sanal makinesinde geçti. Release, SDL 3.4.22,
sanal ses, Mesa 26.3.2 llvmpipe (CPU), Vulkan 1.4.363. [Test diski ve
komutlar](../../apps/studio/README.md) ile iki kez WINDOWS_PROJECT_OK
görüldü. Son çıkış kodu 0. 60 adımda en büyük X 0,500, son X −1,700,
ses olayı 1, puan 10 ve yeniden başlatma 1. Windows Server CI ile aynı.

Aynı kayıtlı projeyi normal editörde açıp Boşluk ile başlattıktan sonra
sağ ok 1,25 s basılı tutuldu. Puan 20 oldu. Durdurunca X −2,50 ve
Y −0,50 geri geldi. Bağımsız oyunda aynı süreyle sağ ok 20 puan verdi.
Bu deneme kare sürelerinin eşitliğini ölçmez. #87 sayaç hatası görüldü.
Proje test kipinde oluşturuldu. Tamamen görsel kurulum, fiziksel GPU ve
ses çıkışı sınanmadı. Test aracı ve belge değişikliği sürümü etkilemedi
(1.36.0).

## Kaynak ağacı · #86


Fedora 45 X11 Release, Vulkan llvmpipe, SDL sanal ses. Eski oynatıcı
dört kuralı yüklüyor ancak çalıştırmıyordu. Yeni [teslim kontrolünde](../../apps/studio/README.md)
60 adımın sonuçları eşleşti. Kural, kalıcılık, kodsuz örnek ve 20 tur
önizleme testleri geçti. Normal pencerelere X11 ile Boşluk (editör) ve
600 ms sağ ok gönderildi. Her iki ekranda puan 10 oldu. Geçici kopyada
puan kuralını dosyadan kaldırınca iki ekranda da 0 kaldı. Durdurunca
oyuncu X −2,50 konumuna döndü. Panel sayacı yanlış
([#87](https://github.com/bigsidechannel/mathot/issues/87)). Görsel
kurulum, fiziksel ses ve Windows sınanmadı. Genel API ve dosya biçimi
korundu. Yama düzeyindeki düzeltme yayımlanmadığı için sürüm 1.36.0.

## Kaynak ağacı · [#85](https://github.com/bigsidechannel/mathot/issues/85)

Fedora 45 X11 Release, Vulkan llvmpipe, sanal ses. Eski paketleyici
oynatıcı eksikken arşiv üretti. Yeni teslim kontrolü eksik ve yürütme
izni olmayan dosyaları reddetti. Temiz arşivde iki uygulamanın bağımlılık
denetimi, iki ölçek ve [oynatıcı kontrolü](../../apps/studio/README.md)
geçti (2 nesne, 4 kural, 5 kare). Ayrı oyun paketinde eksik veri çıkış
kodu 3 oldu. Windows ve etkileşimli oyun eşliği sınanmadı. Paketleme
düzeltmesi yama düzeyinde. Yeni yayın olmadığı için sürüm 1.36.0 kaldı.

Yayımlanan v1.36.0 Linux Apps arşivinin SHA-256
özeti doğrulandı. Arşivde mathot-player yok ve --new-project denemesinde
proje oluşmadı. #67 teslim testi yeni kaynak ağacına aittir.

## Kaynak ağacı · #84

[5e9a01f ana dal kontrolleri](https://github.com/bigsidechannel/mathot/actions/runs/50677202462) geçti ve iş kapandı.

Fedora 45 X11 Release, Vulkan llvmpipe, sanal ses. e43bcbd temiz
derlemesinde proje paket altında oluşuyordu. Düzeltilen başlatıcıyla
[oluşturma ve iki ayrı süreçte açma](../../apps/studio/README.md)
geçti. İlk doğrudan açma X11 BadAccess verdi, tekrarda iki yolda da
sahne erişimi izlendi (strace openat, süreçler timeout ile durduruldu).
`python3 scripts/studyo-teslim.py <derleme>` geçti (nocode=matched,
two_scales=ok). Windows sınanmadı. Geriye uyumlu Linux paket düzeltmesi
yama düzeyinde, ayrı yayın yapılmadığı için VERSION 1.36.0 kaldı.

## Kaynak ağacı · #83

[Yayımlanan oyundan gelen hatayı yeniden üretme kontrolü](../../apps/studio/README.md)
Fedora 45 üzerinde geçti (`consent=enforced`, `pii=redacted`,
`mismatch=2`, `div=(step=4,node=1)`, `minimal_steps=5`). Kullanıcı
onaysız kayıt reddedildi, kişisel yol ve e-posta ayıklandı, sürüm ve
varlık uyuşmazlığı oynatmadan bildirildi, ilk farklı kare/nesne bulundu
ve en küçük tekrar otomatik gerileme testine dönüştürülüp çalıştırıldı.
Windows sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #82

[Oyun güncellemesi ve eski kayıt doğrulama kontrolü](../../apps/studio/README.md)
Fedora 45 üzerinde geçti (`slots=3 valid=3 corrupted=1
rollback=sha_match legacy_reopen=3`) ve Windows Server 2022
(`.github/workflows/windows-gpu.yml`) akışına eklendi. Genel C23 API
değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #81

[Büyük harita görünürlük ve yükleme ölçümü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. `32×32` ve `256×256` haritada sabit kamera rotası
(`small_p95=0.0003 ms`, `large_p95=0.0003 ms`), bölge sınırında
`missing=0 dup=0`, geri dönüşte bellek (`262144 -> 4096 bayt`) ve en
pahalı işlem kaydı (`top_op`) doğrulandı. Windows sınanmadı. Genel C23
API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #80

[Çoklu dil ve ekran arayüz kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. İki dil (`tr=Oyna`, `en=Play`), eksik çeviri bildirimi
(`AnaMenu / menu.credits`), uzun metin taşma işareti (`351>124`),
kumanda odağı (`0..3->0`) ve yazı ölçeği düğme sınırları (`34->51`)
doğrulandı. Fiziksel oyun kumandası ve Windows sınanmadı. Genel C23
API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #79

[Ses grupları, ducking ve bölüm geçişi kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Müzik/efekt grupları, solo (`solo_sfx=0.90`), diyalog ducking
(`0.20->0.80`) ve bölüm geçişinde eski ses temizliği
(`transition_voices=0`) sessiz aygıt (`device_ready=0`) ve `dummy`
çıkış (`device_ready=1`) ile ayrı doğrulandı. Fiziksel hoparlör ve
Windows sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #78

[Kural çalışmasını adım adım izleme kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Seçilen çarpışma olayında duraklatma, tetikleyen nesne ve koşul
değeri (`cond_dist=0.20`), tek eylemle değişen alan (`score:0->10`),
kök kaynağa kadar olay zinciri (`7->8->9`) ve izleme açık/kapalı
birebir eşlik (`parity_x=3.00`, `score=10`) doğrulandı. Windows
sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #77

[Bölüm kamerası ve sinematik geçiş kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Ölü bölge (`(0,0)->(2,1)`), harita kenar sınırı (`(4.0,3.5)`),
iki kamera arası süreli geçiş (`(3.0,1.0)`), yarıda kesince oyuncuya
dönüş (`(-2.0,0.5)`) ve `16:9` + `4:3` en boy oranlarında görünürlük
doğrulandı. Windows sınanmadı. Genel C23 API değişmediği için sürüm
`1.36.0` kaldı.

## Kaynak ağacı · #76

[Görsel atlası yeniden içe aktarma kontrolü](../../apps/studio/README.md)
Fedora 45 üzerinde geçti. `scripts/atlas-aktar.py` ile ızgara+boşluk
(`32×32`, `margin=2`, `spacing=4`), kare başına dönme merkezi, yeniden
sıralamada klip kare kimliği koruma (`yurume[2,1]`), silinen kareye
bağlı klip bildirimi (`ziplama[jump_0]`) ve hatalı aktarım/rollback
sonrası SHA-256 görüntü eşliği doğrulandı. Windows sınanmadı. Genel C23
API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #75

[Kalabalık sahnede katman ve seçim kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. 1000 nesnede ad+etiket araması (`search=777`), kilitli katmanda
taşıma/silme engeli (`locked_guard=1`), tek katman solo ve önceki
görünürlüğe dönüş (`1,1,0`), örtüşen nesneleri sırayla seçme
(`1,2,3,1`) ve yeni süreçte `.layers` sırası/kilitleri (`order=0,1,2`,
`locks=1,0,0`) doğrulandı. Windows sınanmadı. Genel C23 API değişmediği
için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #74

[Proje değişikliği karşılaştırma ve birleştirme kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. `scripts/sahne-birlestir.py` ile kimlik bazlı fark
(`changed=[1,2,3,4]`), ayrı nesnelerde otomatik birleştirme, aynı
alandaki çakışmanın yan yana gösterimi (`4.0 vs 5.0`), silme/düzenleme
çakışmasında `keep=4` / `del=3` kullanıcı seçimi, iptalde özgün
dosyaların bayt eşliği (`cancel_bytes=unchanged`) ve birleşik sahnenin
yeni süreçte editörde açılması doğrulandı. Windows sınanmadı. Genel C23
API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #72

[Varlık bağımlılık denetimi ve ikinci sistem taşıma kontrolü](../../apps/studio/README.md)
Fedora 45 X11 (NVIDIA RTX 5070 Laptop + Mesa llvmpipe) ve Windows
Server 2022 (`.github/workflows/windows-gpu.yml`, Mesa llvmpipe)
üzerinde geçti. Kullanılan, eksik (`missing=1`), yinelenen (`dup=1`),
kullanılmayan (`unused=2`, silinmeden) ve büyük/küçük harf uyuşmazlığı
(`case=2`) bağımlı sahneleriyle raporlandı; onarım sonrası
(`missing=0, case=0`) yeni süreçte görsel ve ses (`audio=1`) yolları
doğrulandı. Fiziksel Windows GPU ve gerçek ses çıkışı sınanmadı. Genel
C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #71

[Paylaşılan nesne grupları (Prefab) ve iki sahne kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Veri modeli kararı [MIMARI.md](../MIMARI.md) içine işlendi
(`mathot-prefab-v1` + `mathot-prefab-refs-v1`). Kaynak prefab
güncellenince Sahne 1 (`scale=1.50`, `asset=goal`) ve Sahne 2 yerel
farklılığı (`scale=2.50`, `asset=goal`) geri alma ve yeni süreçte
yeniden açma sonrası doğrulandı; kopuk prefab (`id=10`) ve prefab
döngüsü (`id=11`) `Tanı` sekmesine raporlandı. Windows sınanmadı.
Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #70

[Çoklu seçim ve hizalama kontrolü](../../apps/studio/README.md) Fedora
45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile geçti.
Kaydırılmış ve yakınlaştırılmış kamerada kutuyla seçim, ekleme/çıkarma,
kilitli (`id=4`) ve gizli (`id=5`) nesnelerin hariç tutulması, hizalama
ve grup taşımanın tek `Z`/`Y` adımıyla geri alınıp yinelenmesi ve yeni
süreçte kimlik (`1..5`), ebeveyn (`2->1`) ve aralık (`1.00`) korunumu
doğrulandı. Windows sınanmadı. Genel C23 API değişmediği için sürüm
`1.36.0` kaldı.

## Kaynak ağacı · #69

[Klavye erişimi ve ekran ölçeklendirme kontrolü](../../apps/studio/README.md)
Fedora 45 Wayland (geçici Mutter oturumu) üzerinde NVIDIA RTX 5070
Laptop ve Mesa llvmpipe ile geçti. Fare kullanmadan `Down` → `F2`
(`Şehir_Öncü`) → `F3` (`3.25`) → `Z` → `S` akışı her adımda görünür
odak çerçevesiyle (`212×30`) tamamlandı; `%100` (`1360×824`) ve `%200`
(`2720×1648`) ölçeklerde Türkçe glifler, tıklama sınırları (`hits=42`)
ve renk dışı `! Eksik` hata işareti (`non_color_err=1`) doğrulandı.
Windows sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #68

[Panel düzeni, saklama ve sıfırlama kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Dört panel iki boyutta yeniden düzenlendi (`lw=260 rw=310
vw=790 vh=530`), daraltmada seçili nesne (`sel=2`) ve odak (`focus=1`)
korundu; `960×660` küçültülmüş ekranda yeniden başlatma, taşan düzen ve
bozuk düzen dosyasında `F8` ile tek işlemde varsayılana dönüş
(`vw=519 vh=364`) doğrulandı. Windows sınanmadı. Genel C23 API
değişmediği için sürüm `1.36.0` kaldı.

## Karar ve ölçüm · #56 ve #57

- **#56:** Linux (NVIDIA RTX 5070 Laptop + Mesa llvmpipe) ve Windows
  Server 2022 (Mesa llvmpipe, CI `50662681239`) küçük (`8` nesne) ve
  büyük (`256` nesne) sahne ölçümleri tüm eşikleri geçti
  ([PERFORMANS.md](../PERFORMANS.md)). Fiziksel Windows GPU sınırı not
  edilerek kullanıcı onayıyla tamamlandı.
- **#57:** Kullanıcı onayıyla sonraki dönem için **2D üretim araçları
  (`#68`–`#73`)** seçildi; isteğe bağlı ECS, 3B editör ve eklenti desteği
  ertelendi. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #67

[Temiz kurulumdan editör teslim kontrolü](../../apps/studio/README.md)
Fedora 45 (NVIDIA RTX 5070 Laptop + Mesa llvmpipe) ve Windows Server
2022 (Mesa llvmpipe, koşu `50662681239`) üzerinde geçti. Linux
(`scripts/paketle-uygulamalar.sh`) ve Windows
(`scripts/paketle-windows-editor.py`) hazır editör arşivleri SDK ve GPU
testlerinden ayrı üretildi; `VERSION.txt`, `LICENSES/third_party.md`,
`editor-data/`, bağımlılıklar ve kaynak ağacı olmadan `#53` örneğini
oluşturma/kaydetme/kapatma/açma/oynatma akışı (`nocode=matched`,
`WIN_CLEAN_EDITOR_DELIVERY_OK`) doğrulandı. Linux'ta iki ekran ölçeği
(`1×` ve `2×`, `two_scales=ok`) temiz kurulum ikilisiyle geçti.
Fiziksel Windows GPU ve Windows `2×` ölçek sınanmadı. Genel C23 API
değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #55

[Otomatik kayıt, kurtarma ve eski proje geçişi kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Kaydetme sırasında yarım bırakılan `.tmp` dosyaları sonrası son geçerli
sürüm `(0.00, 0.00)` açıldı; `.autosave` kurtarma seçiminde `Yoksay`
`(0.00, 0.00)` durumunu korudu, `Kurtar` `(4.25, -1.50)` değişikliğini
geri getirdi. Eski proje (`engine=1.28.0`) yedeklenip `1.36.0` sürümüne
taşındı ve yedekten birebir SHA-256 eşleşmesiyle `1.28.0` sürümüne geri
dönüldü. Windows sınanmadı. Genel C23 API değişmediği için sürüm
`1.36.0` kaldı.

## Kaynak ağacı · #54

[Bağımsız oyun paketi kontrolü](../../apps/studio/README.md) Fedora 45
X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti. #53 örneği
`scripts/oyun-paketle.py` ile Linux (`.tar.gz` + `oyna.sh`) ve Windows
(`.zip` + `oyna.bat` + `SDL3.dll`) hedeflerinde paketlendi; `VERSION.txt`,
`LICENSES/third_party.md`, proje varlıkları, boş dizinde kaynak ağacı ve
editör olmadan çalıştırma (`PLAYER_PROJECT_OK nodes=2 rules=4 frames=5`)
ve eksik `editor-data` uyarısı (`missing_dep_rc=3`) doğrulandı. Windows
çalıştırması `.github/workflows/windows-gpu.yml` (`windows-2022` llvmpipe)
akışıyla sınanır; fiziksel Windows GPU sınanmadı. Genel C23 API
değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #53

[Boş projeden kodsuz örnek kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Yörünge Lab kaynakları kullanılmadan `red.png`, `green.png` ve
`tone.wav` ile boş projeden hareket, katı engel, hedefe temasla ses/puan
ve `800 ms` yeniden başlatma kuruldu; yeni süreçte `.mtproj` ile açılınca
aynı akış (`max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1`)
doğrulandı. Gerçek ses çıkışı ve Windows sınanmadı. Genel C23 API
değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #66

[Kalıcı proje kaydı ve sürüm koruma kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
`mathot-scene-v1` uyumluluğu korunarak `.tiles` ve `.rules` yan dosyaları
atomik kaydedildi; nesne+karo+çarpışma+kural projesi yeni süreçte aynı
oynatma sonucunu (`x=0.6667 score=10`) verdi. Yan dosyasız eski proje
veri kaybı olmadan açıldı; `mathot-rules-v99` reddedilip açık çalışma ve
kaynak korundu; salt okunur yazma hatasında `.tmp` artığı kalmadı.
Windows sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #52

[Kodsuz olay ve eylem kuralları kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Alt rafta `Kural` sekmesi ve `mathot-rules-v1` (FNV-1a) eklendi; girdiyle
hareket, temasla ses (`SDL_AUDIO_DRIVER=dummy`), `600 ms` sonunda
`restart` sahne geçişi ve 3 hatalı kuralın (kopuk bağlantı, geçersiz tür,
sıfır süreli döngü) `Tanı` sekmesine düşmesi doğrulandı. Gerçek ses
çıkışı ve Windows sınanmadı. Genel C23 API değişmediği için sürüm
`1.36.0` kaldı.

## Karar · #51

20 Aralık 2026 tarihinde kullanıcı onayıyla kodsuz etkileşimler için
**Olay ve Eylem Listesi (`mathot-rules-v1`)** seçildi; düğüm grafiği
ertelendi. Karar [MIMARI.md](../MIMARI.md) ve [EDITOR_PLANI.md](../EDITOR_PLANI.md)
içinde gerekçe, C23 sınırı ve geri dönüş ölçütüyle kaydedildi. Yalnız
belge güncellendiği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #50

[Parçacık, ses ve arayüz kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Alt rafta `Efekt` sekmesi ile parçacık ömrü (`800 ms`), ses seviyesi
(`0.40`) ve HUD hizalaması (`Sağ/Alt`) düzenlenip `<sahne>.fx` dosyasına
kaydedildi; `SDL_AUDIO_DRIVER=invalid_none` ile ses aygıtı olmadan yeni
süreçte açılıp #33 (`mt_particles2_stats`) ve #34 (`mt_ui_anchor_rect`,
`(954.0, 584.0)`) ile birebir doğrulandı. Gerçek ses çıkışı ve Windows
sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #49

[Harita boyama ve çarpışma kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Arka/Ön karo katmanı, silgi, karo geri al/yinele ve `<sahne>.tiles`
kalıcı kaydı eklendi; yeni süreçte yükleme sonrası `(7, 4)` hücre sınırı
#32 (`mt_tilemap_cell_bounds`) ile, oynatmada robot-duvar çarpışması
#31 (`mt_collide_aabb2`, `start_x=-1.970`, `stop_x=-1.720`, `overlap=0`)
ile doğrulandı. Windows sınanmadı. Genel C23 API değişmediği için sürüm
`1.36.0` kaldı.

## Kaynak ağacı · #48

[Animasyon zaman çizelgesi kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Alt rafta `Anim` sekmesi ile kare ekleme, sıralama (`0, 2, 1`), süre
değiştirme (`150/200/100 ms`), `Döngü`/`Tek` önizleme ve `<sahne>.anim`
kaydı eklendi; yeni süreçte yükleme sonrası 18 zaman örneğinde motor #30
ile birebir eşleşti. Windows sınanmadı. Genel C23 API değişmediği için
sürüm `1.36.0` kaldı.

## Kaynak ağacı · #47

[Önizleme ve bağımsız çalıştırma eşliği](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Bağımsız [mathot-player](../../apps/player/player.c) ile editör önizlemesi
60 sabit adımda sıfır durum farkı verdi; `850×528` kamera, katman ve
`Puan` metin çıktılarında en büyük kanal farkı `1/255`, MAE NVIDIA'da
`4.66e-08`, llvmpipe'da `1.01e-06` ölçüldü. Ses karşılaştırması ve
Windows sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #46

[Önizleme tanısı ve nesneye gitme kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Alt raftaki `Tanı` sekmesi 16 kayıtla sınırlı tutuldu; eksik doku (`id=2`)
ve geçersiz dönüşüm (`id=4`) satırlarına tıklanınca doğru nesne seçilip
kamera odaklandı; sorun giderilip yeniden oynatılınca `fixed_count=0`
oldu. Günlük mesajları ve manifest özel dizin yollarını sızdırmadı.
Windows sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0` kaldı.

## Kaynak ağacı · #45

[Önizleme izolasyonu ve 20 tur kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Masaüstü editörüne `Duraklat/Sürdür` (`P`) ve `Adım` (`.`) kontrolleri
eklendi. 20 ardışık turda düzenlenen sahne ilk halinde kaldı; pencere
(`1`), canlı doku (`361`), sanal ses akışı (`0`) ve girdi durumu sabit
kaldı. Gerçek ses çıkışı ve Windows sınanmadı. Genel C23 API değişmediği
için sürüm `1.36.0` olarak kaldı.

## Kaynak ağacı · #65

[Kaydedilmemiş değişiklik koruması](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Düzenleme sonrası pencere kapatma, `Esc`, `L` ile yükleme ve `.mtproj`
bırakarak proje değiştirmede `Kaydet / Vazgeç / İptal` onay kartı
doğrulandı. Geri alıp son kayıt durumuna dönünce gereksiz uyarı
oluşmadı. Salt okunur `scenes/` dizininde yazma hatasında kapatma
durdu, düzenleme açık kaldı (`count=2`, `dirty=1`). Windows dosya izni
yazma hatası sınanmadı. Genel C23 API değişmediği için sürüm `1.36.0`
olarak kaldı.

## Kaynak ağacı · #64

[Proje oluşturma, taşıma ve yeniden açma kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Örnek sahne ile boş proje ayrı açıldı; `Çalışma Alanı/İlk Proje` ve
`İkinci Proje` arasında geçişte sahneler ve varlıklar karışmadı; eksik,
bozuk `.mtproj` ve dolu klasör seçiminde açık çalışma korundu; klasör
`Taşınan Klasör/İlk Proje` altına taşındıktan sonra yeni süreçte
`.mtproj` ile açılıp görsel bağlantısı doğrulandı. 1360×824 ve 960×660
görünümleri incelendi. Sistem dosya seçici diyalogu ve Windows sınanmadı.
Genel C23 API değişmediği için sürüm `1.36.0` olarak kaldı.

## Kaynak ağacı · #44

[Geri alma ve yineleme kontrolü](../../apps/studio/README.md) Fedora 45
X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti. Aynı nesnedeki
iki ayrı sürükleme (serbest `(-1.537,-0.290)` ve ızgaralı `(-1.00,-1.00)`),
döndürme (`0.698 rad`) ve ölçekleme (`2.56`) dört ayrı adım olarak geri
alınıp yinelendi; silinen ebeveyn geri alınınca `parent_id = 3` ve varlık
bağlantıları korundu; yeni ekleme eski yineleme dalını temizledi.
`mt_editor_app_click` yeni sürükleme başlatırken önceki birleştirme
etiketini sıfırlayacak şekilde düzeltildi (`tests/editor_app.c` 6/6 geçti).
Fiziksel fare/klavye ve Windows sınanmadı. Genel C23 API değişmediği için
[sürüm politikasına](../SURUMLER.md) göre sürüm `1.36.0` olarak kaldı.

## Kaynak ağacı · #43

[Özellik paneli ve hiyerarşi kontrolü](../../apps/studio/README.md)
Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve llvmpipe ile geçti.
Panelden ad, konum, ölçek, açı ve üst nesne düzenlendi; `bozuk|ad`,
`abc`, `nan`, `inf`, `<= 0` ölçek ve döngü oluşturan üst nesne reddedildi.
Tuval ve ağaçta aynı kimlik (7) seçili kaldı. Sahne kaydedilip süreç
kapatıldı, yeni süreçte açılınca tüm alanlar ve `parent_id = 3` korundu.
1360×824 ve 960×660 görünümleri incelendi. Fiziksel klavye/fare ve
Windows sınanmadı. Genel C23 API değişmediği için
[sürüm politikasına](../SURUMLER.md) göre sürüm `1.36.0` olarak kaldı.

## Plan kapsamı · #74–#83

[Uzun vadeli plana](../UZUN_VADELI_PLAN.md) #73 sonrasına yönelik on
koşullu öneri ve toplam 50 kabul maddesi eklendi. Kullanıcı denemesi
önceliği belirleyecek. Güncel iş ve mimari kararlar korunuyor.
Yalnız plan değiştiği için sürüm 1.36.0 olarak kaldı.

## Kaynak ağacı · #42

[Yerleştirme testi ve ölçümler](../../apps/studio/README.md) Fedora
Wayland üzerinde NVIDIA ve llvmpipe ile 1× ve 2× yoğunlukta geçti.
Raftan bırakılan iki nesnede konum farkı 0,00000 piksel, seçim sırası
boş, 9, 8 oldu. SDL olayları otomatik üretildi. Windows ve kesirli ölçek
sınanmadı. Genel API ve normal pencere davranışı korunduğu için yalnız
test ve doğrulama ekleyen bu adımda yeni sürüm çıkarılmadı.

## Yayımlanan sürüm · 20 Aralık 2026

[1.36.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.36.0)
[5a26884](https://github.com/bigsidechannel/mathot/commit/5a26884)
üzerinden yayımlandı. Beş yeni yönlendirme işlevi orta sürüm artışını
gerektirdi. [Ana CI](https://github.com/bigsidechannel/mathot/actions/runs/50647498234)
8/8 geçti. Beş arşiv geri indirilip SHA-256 özetleri doğrulandı.
[Windows grafik kontrolü](https://github.com/bigsidechannel/mathot/actions/runs/50647511894)
yazılım sürücüsünde geçti. Fiziksel Windows kanıtı #27 ile 1.0.0'a aittir.

- **Mevcut.** [Linux editörü](../../apps/studio/README.md) örnek sahne,
  nesne düzenleme, PNG ve WAV rafı, görseli yeniden bağlama ve oynatma
  sunar. #61 ve #62 için 1360×824 ve 960×660 görüntüleri kaydedildi.
- **Sınırlar.** Çalışma dizini proje köküdür. Masaüstünde proje seçimi
  yoktur. Kayıt nesneleri saklar. Karo ve kurallar oturuma özeldir.
  Dışa aktarma varlık listesi üretir. Windows GPU arşivi bir test paketidir.
- **Kanıt.** X11 NVIDIA ve llvmpipe ile Debug 69/69, Release 68/68,
  Wayland alt kümesi 12/12 geçti. ASan ve UBSan ayrı ayrı 55/55 geçti.
  Linux Release ile 40 eski tüketici çalıştı. #41 için
  [masaüstü testi](../../tools/mathot_cli.py) iki sürücüde geçti.
  WAV sanal aygıtta sınandı. Kayıt turu aynı süreçte yapıldı.

## Plan değişikliği · #63

Proje bütünlüğü ve teslim için #64–#67 eklendi. #68–#73 yalnız #57
sonrasında değerlendirilecek öneriler. Bu belge ve kontrol değişikliği
motor davranışına, API'ye ve paketlere dokunmadığı için sürüm değişmedi.
[Plan denetimi](../GELISTIRME.md) canlı GitHub'da açık ve önkoşulu
tamamlanmış işi kabul etti. Geçici belgelerle kapalı iş, tamamlanmamış
önkoşul, yanlış bağlantı, eksik sıra ve erişim hatası ayrı ayrı reddedildi.

## Güncel oyun uyumluluğu

[Yörünge Lab f7d9744](https://github.com/bigsidechannel/yorunge-lab/commit/f7d9744)
mathot 1.31.0 kullanıyor. Bu commit'in geçici kopyalarında hem sabit
1.31.0 hem de [1.36.0 adayı a95e8cc](https://github.com/bigsidechannel/mathot/commit/a95e8cc)
ile Fedora X11 Release sınandı. Aday için yalnız CMake sürüm beklentileri
değiştirildi. NVIDIA ve llvmpipe üzerinde iki sürümle de 5/5 ve üç karelik
`--smoke` geçti. Oyun deposunun alt modülü ve C kaynakları korunuyor.
[Windows grafik kontrolü](https://github.com/bigsidechannel/mathot/actions/runs/50645098362)
aday için yazılım sürücüsünde çalıştı.

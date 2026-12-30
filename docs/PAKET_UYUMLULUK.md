# Temiz Paketleme, C23 SDK ve Geriye Uyumluluk Matrisi (#82 · Dalga 6 · D6.2)

Bu belge `mathot 1.43.0` için temiz Linux ve Windows paketleme sonuçlarını,
C23 SDK sürüm geçiş matrisini ve Dalga 1 öncesi eski kayıt / yan dosya
biçimlerinin gerçek C23 yükleyicilerle doğrulama özetini kaydeder.

## Dağıtılacak dosyaların bildirimlerini denetleme · D8.35

Önce [kaynak listesini](../third_party/README.md), ardından **üretilen**
klasörü veya arşivi denetle. Aşağıdaki örneklerde her kalıpla yalnız bir
arşiv eşleşmelidir. Her başarılı denetim sıfır çıkış kodu verir. CI için
`--json` seçeneği de kullanılabilir.

```sh
python3 scripts/lisans-kontrol.py --repo
python3 scripts/lisans-kontrol.py --package build-release/mathot-*.tar.gz --kind sdk
python3 scripts/lisans-kontrol.py --package dist/mathot-*-Apps-Linux-*.tar.gz --kind linux-apps
python3 scripts/lisans-kontrol.py --package build-windows-gpu/dist/mathot-*-Apps-Windows-*.zip --kind windows-apps
python3 scripts/lisans-kontrol.py --package ornek-proje/dist/linux --kind game --json
python3 scripts/lisans-kontrol.py --package build-windows-gpu/mathot-windows-gpu.zip --kind windows-gpu
```

| Çıktı | Beklenen içerik nasıl belirlenir? |
|---|---|
| SDK | `mathotTargets.cmake` içindeki dosya, ses ve grafik özellikleri ile statik kitaplıktaki Tracy işaretleri kullanılır. Liste `share/mathot/third_party.md` konumundadır. |
| Uygulama ve oyun | Çalışma zamanı için VMA, tomlc17, stb_image ve miniaudio metinleri bulunur. Dağıtılan SDL3.dll, yazı atlası ve Tracy için ilgili metinler eklenir. Liste `LICENSES/third_party.md` konumundadır. |
| Windows GPU test kiti | `licenses/` altındaki çalışma zamanı ve SDL3 metinleri, LLVM, Vulkan ve CMake dosyalarıyla birlikte denetlenir. |

[Denetleyici](../scripts/lisans-kontrol.py) dizin, ZIP, TAR.GZ ve TGZ
okur. Arşivi diske açmaz. Listedeki yollar ve sıra, eksik ya da fazladan
bildirimler ve depo kopyalarındaki baytlar karşılaştırılır. SDL3 metni
3.4.22 sürümüne sabitlenmiştir. GPU kitinin LLVM, Vulkan ve CMake
dosyaları [altı sabit SHA-256 değeriyle](../third_party/windows-gpu.sha256)
denetlenir. Araç sürümlerini değiştirirken [çapraz derlemenin](../scripts/windows-gpu.sh)
doğruladığı kaynak arşivlerindeki metinleri incele ve özetleri güncelle.

Taşınmış bir editörde de **File → Package Game** bildirimleri üretebilir.
Paketleyiciler ve olumsuz örnekler [paket testinde](../tests/license_audit.py),
eski çıktının korunması [editör testinde](../tests/export_notices.py)
denetlenir. Aşağıdaki D6.2 boyutları ve özetleri o dönemin paketlerine aittir.

## 1. Paketleme Özeti

| Paket | Boyut / Kapsam | SHA256 | Doğrulama |
|---|---|---|---|
| `mathot-1.43.0-Apps-Linux-x86_64.tar.gz` | `2 168 085` bayt (`mathot-editor`, `mathot-player`, `mathot-cube3d`, `mathot-arcade`, `editor-data/`, `LICENSES/`) | `321ceeee1d8ff8b94934864450197574f2561b5e0cf20a061cf6c3dc305e2023` | Geçici dizine açılıp `./mathot-player --project .../platformer-kanit` ile çalıştırıldı (`LINUX_APPS_CLEAN_OK`) |
| `mathot-1.43.0-Linux-x86_64.tar.gz` (C23 SDK) | CPack Release paketi (`MATHOT_FILES=ON`, `MATHOT_AUDIO=ON`, `MATHOT_GRAPHICS=OFF`) | `29084226135668ad0cf8456195fbff1d8d572e0b0eeca29b9678bcd306dd373d` | Yerel yol sızıntısı yok, `99.0.0` ve `0.9` reddedildi, `1.0` kabul edildi, `47/47` eski tüketici (`0.5.0`..`1.42.0` -> `1.43.0`) geçti |
| `mathot-1.43.0-Apps-Windows-x86_64.zip` | `3 441 669` bayt, `19` girdi (`mathot-editor.exe`, `mathot-player.exe`, `SDL3.dll`, `editor.bat`, `VERSION.txt`, `LICENSES/`, `editor-data/`) | `faca2db99b20a11d60473496626aab750b5e6b0b4a97efcdcc6209d5bfd5802b` | Linux üzerinde `llvm-mingw` ile `273/273` hedef derlendi ve arşiv içeriği doğrulandı |
| `mathot-windows-gpu.zip` | `12 989 672` bayt, `55` girdi (`15` GPU testi, `CTestTestfile.cmake`, `bin/ctest.exe`, `gpu-test.cmd`, `SDL3.dll`, `fixtures.pak`, `WINDOWS_GPU.md`) | `48ae46a41aa8ed997df75e92f68053835bf18d81b5156023631678948e557deb` | `scripts/gpu-paketi.py` `15` test listesiyle (`renderer.render_target` dahil) üretildi ve içeriği doğrulandı |

*Not:* Gerçek **fiziksel Windows GPU ve hoparlör** üzerinde çalıştırma bu
oturumda doğrulanmadı; [dalga kuyruğu](DALGA_KUYRUGU.md) içindeki
`BLOCKED_HUMAN` bölümünde ayrı izlenmeye devam eder.

## 2. Yakalanan Paketleme Eksikleri ve Giderilenler

- **`scripts/gpu-paketi.py` eski 14 test listesi:** D1.1'de eklenen
  `renderer.render_target` testi sabit 14'lük izin listesinde eksik olduğu
  için `scripts/windows-gpu.sh` paketleme adımında duruyordu. Test listesi,
  `.github/workflows/windows-gpu.yml` (`out of 15`) ve
  [Windows GPU kılavuzu](WINDOWS_GPU.md) `15` teste eşitlendi.
- **`scripts/tuketici-kontrol.py` eksik sürümler:** `1.36.0`..`1.42.0`
  arasındaki 7 etiket göç listesine eklenerek toplam doğrulanan eski C23
  tüketici sayısı **47** sürümüne çıkarıldı (`0.5.0`..`1.42.0` -> `1.43.0`).

## 3. Eski Kayıt ve Yan Dosya Geriye Uyumluluk Matrisi (#82)

`examples/studio/foundation_test.c` içindeki `check_legacy_compat_matrix_d62`
ve `scripts/studyo-guncelleme.py --player` gerçek C23 yükleyicilerini sınar:

| Biçim | Eski girdi | Sonuç |
|---|---|---|
| `.physics` | 14 sütun (D2.2 öncesi) | `STUDIO_CHAR_NONE`, `ccd=false`, `move_speed=5.5` varsayılanlarıyla yüklendi ve yükseltilip tekrar açıldı |
| `.timeline` | `event|` satırsız (D3.1 öncesi) | `events.count=0` ile yüklendi, olay eklenip tekrar açıldı |
| `.audio` | `duck=` satırsız (D3.2 öncesi) | `duck_music=false` ile yüklendi, `duck=1` yükseltmesi korundu |
| `.ui` | `locale=`/`text_scale=`/`loc=` yok (D3.3 öncesi) | `en` / `1.0` varsayılanlarıyla yüklendi, `tr` + `1.25` korundu |
| `.layers` | `meta|` satırsız (D5.3 öncesi) | `node_meta_count=0` ile yüklendi, etiket eklenip korundu |
| `.anim` | `mathot-anim-v1` | `2` kareyle yüklendi ve `v2` olarak kaydedilip tekrar açıldı |
| `.ai` | Dosya yok (D4.2 öncesi) | `0` döndü (hata sayılmadı) |
| `.rules` | `mathot-rules-v1` geçerli / bozuk sağlama / `v99` | Geçerli yüklendi; bozuk ve `v99` reddedildi (`-1`) |
| `StudioSaveSlot` & `MtSave` | `3` geçerli kayıt + `1` bozuk / `v99` | `3` kayıt birebir okundu; bozuk / `v99` reddedildi |
| `studyo-guncelleme.py --player` | Gerçek Dalga 1 öncesi proje (`14` sütun `.physics`, `.ai` yok) | `update_saves_ok ... legacy_player=1` |
| `studyo-paketle-editor.py` | Tek ve iki sahneli boşluk/Türkçe yollu dışa aktarım | `editor_export_game_ok moved_clean=1 unicode_space=1 multi_scene_export=1` |

Doğrulama satırları:

- `STUDIO_LEGACY_COMPAT_D62_OK physics14=1 timeline0=1 audio0=1 ui0=1 layers0=1 anim1=1 ai_absent=1 rules1=1 saves=3 corrupt_rejected=1`
- `build-gpu` `48/48`, `build-night-normal` `71/71` (`0` uyarı),
  `build-night-sanitize` `71/71` (`0` sızıntı), görsel `2/2` birebir,
  `studyo-teslim.py` `delivery_ok` (`clipped=0`).

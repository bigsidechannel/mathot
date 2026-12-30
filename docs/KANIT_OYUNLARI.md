# Çok Türlü Kanıt Oyunları (Dalga 6 · D6.1)

Bu belge, `mathot` oyun motoru deposunun **dışında** geliştirilen ve
çalıştırılan üç farklı türdeki kanıt oyununun kapsamını, kullanılan alt
sistemleri, doğrulama sonuçlarını ve gerçek üretim sırasında yakalanan
motor pürüzlerini kaydeder.

## 1. Üç Türlü Kanıt Matrisi

| Tür | Proje | Konum | Sahne | Çalıştırma |
|---|---|---|---|---|
| Fizik / Bulmaca | `yorunge-lab` (`2.1.0`) | Ayrı depo (`~/Projects/yorunge-lab`) | 12 görev + atölye | `mathot 1.43.0` (`63af0a5`), 3/3 CI yeşil, RTX 5070 medyan `6,94 ms` |
| 2B Platformer | `platformer-kanit` | `~/Projects/mathot-kanit-oyunlari/platformer-kanit` | `stage1.mtscene` -> `stage2.mtscene` | `build-gpu` + `ASan/LSan` + Linux paket OK |
| Üstten Görünüm Aksiyon / Keşif | `topdown-kanit` | `~/Projects/mathot-kanit-oyunlari/topdown-kanit` | `dungeon.mtscene` -> `vault.mtscene` | `build-gpu` + `ASan/LSan` + Linux paket OK |

## 2. Sınanan Alt Sistemler

| Alt sistem | `yorunge-lab` | `platformer-kanit` | `topdown-kanit` |
|---|---|---|---|
| Fizik / CCD / karakter denetçisi | Özel RK2 çekim kuyusu | `STUDIO_CHAR_PLATFORMER` + CCD + boşluklu tilemap | `STUDIO_CHAR_TOPDOWN` + CCD + sütunlu tilemap |
| Kurallar / değişkenler / FSM | `MtEventBus` + profil | `ADD_SCORE`, `SET_VAR`, `FSM_TRIGGER`, `IF_VAR_SCENE` | `ADD_SCORE`, `SET_VAR`, `FSM_TRIGGER`, `IF_VAR_SCENE` |
| AI / yol bulma | — | — | `CHASE` (A* sütun dolaşma), `PATROL`, `FLEE` |
| GPU 2B ışık / gölge / efekt | `MtLight2` + `MtParticlePool2` | Nokta ışıkları + `Vignette` + GPU parçacık | Karanlık ortam (`0.18`) + `Bloom` + meşale parçacığı |
| Kamera | `MtCameraRig2` + `MtTween` | Takip + ölü bölge + sınır | Takip + ölü bölge + sınır |
| Ses mikseri | `MtAudioMixer` (`miniaudio`) | `duck=1`, 4 veriyolu, `Jump`/`Coin`/`Key`/döngü müzik | `duck=1`, 4 veriyolu, `Relic`/döngü müzik |
| Oyun içi UI ve dil | Özel HUD / atölye | `MtI18n` (`tr`, `@menu.*`) | `MtI18n` (`en`, `@menu.*`) |
| Zaman çizelgesi ve betik | `MtReplayLog` tekrar kaydı | Keyframe + `400 ms` olay + `scripts/scene.mtvm` | `scripts/scene.mtvm` + 4 katman (`.layers`) |
| Bağımsız paket | Release `.tar.gz` | `oyun-paketle.py` Linux paketi | `oyun-paketle.py` Linux paketi |

## 3. Doğrulama Sonuçları

Üretim ve doğrulama betikleri motor deposunun dışındaki
`~/Projects/mathot-kanit-oyunlari/` klasöründedir (`generate_proof_games.py`,
`verify_all.py`, `README.md`):

- `platformer-kanit`: `build-gpu/mathot-player` üzerinde `100` karede
  (`--test-right --test-jump-at 18`) `score=10`, `audio=2`,
  `PLAYER_SCENE_SWITCH target=scenes/stage2.mtscene count=1 nodes=3` doğrulandı.
- `topdown-kanit`: `build-gpu/mathot-player` üzerinde `100` karede
  (`--test-right`) `score=10`, `audio=1`,
  `PLAYER_SCENE_SWITCH target=scenes/vault.mtscene count=1 nodes=4` doğrulandı.
- Toplu doğrulama (`python3 ~/Projects/mathot-kanit-oyunlari/verify_all.py`):
  `PROOF_GAMES_D61_OK platformer=1 topdown=1 asan_clean=2 packaged=2`.
  - Hem `build-night-sanitize/mathot-player` (`ASan/UBSan + LSan`) sıfır
    sızıntıyla geçti.
  - Hem de `scripts/oyun-paketle.py --target linux` ile üretilen her iki
    bağımsız arşiv geçici dizine açılıp editörsüz çalıştırıldı.
- Görsel inceleme: dört ara/son kare (`/tmp/d61_plat_mid.png`,
  `/tmp/d61_plat_end.png`, `/tmp/d61_td_mid.png`, `/tmp/d61_td_end.png`)
  incelendi; HUD konumu ve gizli düğüm düzeltmesinin ardından çakışma veya
  bozuk glif görülmedi.

## 4. Yakalanan Motor Pürüzleri

### D6.1 içinde giderilenler (`apps/player/player.c`)

- `--test-right` daha önce yalnız kural hareketini (`dx=1`) sürüyordu,
  `s.input_map` içine `SDL_SCANCODE_RIGHT` yazmadığı için
  `STUDIO_CHAR_PLATFORMER` ve `STUDIO_CHAR_TOPDOWN` karakterleri test
  sırasında sabit kalıyordu. Artık `--smoke-frames > 0` ile birlikte
  `SDL_SCANCODE_RIGHT` de besleniyor.
- Deterministik zıplama ve görüntü doğrulaması için geriye uyumlu
  `--test-jump-at <kare>` ve `--shot <dosya>` seçenekleri eklendi.
- `player_init` içinde eksik olan `studio_replay_init(&s->replay)` ve
  `s->active_layer_filter = -1` başlatmaları eklendi; canlı hata ayıklayıcıya
  sabit `0U` yerine `studio_estimate_memory_kb(&s)` gönderiliyor.

### Dalga 7 adayları (kaydedildi, D6.1 kapsamı dışında bırakıldı)

- **Yerleşik `Score` HUD çakışması:** Oyuncunun sol üstte `(18, 14)` civarına
  çizdiği yerleşik `Score` hapı, aynı köşeye konan kullanıcı `StudioGameUiBank`
  panellerinin üstüne binebiliyor (`platformer-kanit` ve `topdown-kanit`
  panelleri `y=58` konumuna alınarak temizlendi).
- **Çalışma zamanı `.layers` görünürlüğü:** `studio_layers_load` şu an yalnız
  editör tarafındaki `selection.c` içinde bulunuyor; `mathot-player` editör
  sembollerinden arındırılmış tutulduğu için `.layers` gizli katman bilgisi
  oynatıcıda uygulanmıyor (`HiddenNote` düğümü sahnede `visible=0` olarak
  işaretlendi).

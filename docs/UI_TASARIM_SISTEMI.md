# mathot 2D Editör UI Tasarım Sistemi · Obsidian Dark

[Görsel örnekler ve inceleme yöntemi](UI_REFERANSLARI.md) · [Kabul listesi](KABUL_KRITERLERI.md)

[#148](https://github.com/bigsidechannel/mathot/issues/148) (Adım 1, `a1cf303`,
CI `52020243940` `8/8`),
[#149](https://github.com/bigsidechannel/mathot/issues/149) (Adım 2, `33c1e70`,
CI `52023362263` `8/8`) ve
[#150](https://github.com/bigsidechannel/mathot/issues/150) (Adım 3, `2c97667`,
CI `52025466484` `8/8`) kapsamında
mathot 2D editörünün bütün arayüz renkleri, boşluk ölçekleri, köşe
yarıçapları, çizgi ikon boyutları, tek araç çubuğu yerleşimi, yüzer viewport
kapsülü, Outliner/Inspector düzeni, 2 sütunlu Content Drawer, Console
sekmesi ve sade Status Bar tek bir merkezi C23 yapısında
([theme.h](../apps/studio/theme.h), [theme.c](../src/game_runtime/theme.c))
toplanmıştır.

Oyun sahnesi çizim renkleri (`valley`, sprite dokuları, karo boyama ve oyun
önizleme HUD renkleri) ve bağımsız [mathot-player](../apps/player/player.c)
eşliği bu tasarım sisteminden ayrı tutulur ve korunur. 1.x C23 genel API
sözleşmesi, dosya biçimleri ve mevcut test kimlikleri değişmez.

## 1. Merkezi Token Tablosu (`StudioTheme`)

Tüm editör arayüz renkleri sRGB `0xRRGGBB` sabitleri olarak `StudioTheme`
yapısında tanımlanır ve `studio_theme_color()` ile Vulkan doğrusal renk
uzayına çevrilir.

### Yüzey, Kenarlık ve Metin Tokenları

| Token alanı | Hex (sRGB) | Rol |
|---|---|---|
| `background` | `#111111` | Ana pencere zemini, üst menü şeridi, durum çubuğu, boş tuval arka planı |
| `panel` | `#191919` | Outliner, Inspector, Content Drawer, Console, açılır menü ve iletişim kartı zemini |
| `surface` | `#232323` | Araç çubuğu, panel başlık şeridi, varsayılan düğme, kart ve kural satırı yüzeyi |
| `hover` | `#2D2D2D` | İşaretçi altındaki etkileşimli yüzey (düğme, girdi, satır, kart) |
| `active` | `#282828` | Basılı (pressed) varsayılan düğme yüzeyi |
| `disabled` | `#1D1D1D` | Devre dışı bileşen yüzeyi |
| `border` | `#2C2C2C` | Standart `1 px` bileşen ve kart kenarlığı |
| `border_disabled` | `#222222` | Devre dışı bileşen `1 px` kenarlığı |
| `separator` | `#252525` | Panel, araç çubuğu, başlık ve menü grup ayırıcı çizgisi |
| `text_primary` | `#E6E6E6` | Birincil başlık, düğme, değer ve etkin metin |
| `text_secondary` | `#9E9E9E` | İkincil metin, alan etiketleri, alt bilgiler ve etkin olmayan sekmeler |
| `text_muted` | `#686868` | Yer tutucu (placeholder), devre dışı metin, tooltip ve menü kısayolları |
| `text_on_accent` | `#FFFFFF` | Dolu vurgu ve taşıma düğmeleri üzerindeki yüksek kontrastlı metin/ikon |

### Odak, Taşıma ve Dönüşüm Ekseni Tokenları

| Token alanı | Hex (sRGB) | Rol |
|---|---|---|
| `focus` | `#2D7FF9` | `2 px` odak halkası, `2 px` sol seçim vurgu çizgisi, etkin sekme/araç kenarlığı |
| `focus_tint` | `#1C304D` | Seçili Outliner satırı, etkin sekme ve seçili kart yumuşak dolgu tonu |
| `focus_hover` | `#243E66` | Seçili öğe üzerine gelindiğindeki dolgu tonu |
| `focus_active` | `#256CE0` | Basılı birincil vurgu düğmesi dolgusu |
| `play` / `play_hover` / `play_tint` | `#2EA043` / `#39B44F` / `#1B2E20` | Oynat (`Play`) düğmesi ve çalışan önizleme göstergesi |
| `pause` / `pause_hover` / `pause_tint` | `#D29922` / `#E1A832` / `#2E2718` | Duraklat (`Pause`), kurtarma/kayıt uyarıları |
| `stop` / `stop_hover` / `stop_tint` | `#D94A4A` / `#E65D5D` / `#321D1D` | Durdur (`Stop`) düğmesi, hata satırları ve `[!]` eksik varlık kenarlıkları |
| `axis_x` | `#E05252` | Inspector `Transform` `X` ekseni sol şeridi ve etiketi |
| `axis_y` | `#4BB543` | Inspector `Transform` `Y` ekseni sol şeridi ve etiketi |
| `axis_rotation` | `#4C8BF5` | Inspector `Transform` `Rotation` (`°`) sol şeridi ve etiketi |

### Ölçü, Köşe Yarıçapı ve İkon Tokenları

| Token alanı | Değer | Kullanım |
|---|---|---|
| `space_xs` | `4 px` | Sıkı düğme/sekme arası, girdi içi vurgu kenarı |
| `space_sm` | `8 px` | Standart kontrol ve satır arası boşluk |
| `space_md` | `12 px` | Panel iç kenar boşluğu ve bölüm grupları |
| `radius_control` | `4 px` | Tüm düğmeler, sekmeler, metin/sayı girdileri ve liste satırları |
| `radius_card` | `6 px` | Varlık/animasyon kartları, yüzer tuval kapsülü, açılır menü, HUD ve iletişim kutusu |
| `icon_md` | `16 px` | Üst araç çubuğu, panel başlıkları ve büyük düğmeler (`>= 26 px`) |
| `icon_sm` | `14 px` | Outliner satır ikonları, kompakt düğmeler, bölüm başlıkları ve Content Drawer başlığı |
| `border_width` | `1 px` | Tüm kenarlık ve ayırıcı çizgiler |
| `accent_bar_width` | `2 px` | Seçili satır, etkin sekme, kart ve kural satırı sol vurgu çizgisi |
| `focus_ring_width` | `2 px` | Klavye veya metin düzenleme odağındaki alan dış halkası |
| `overlay_alpha` | `0.86` | Perf HUD ve Rule Trace zemini |
| `scrim_alpha` | `0.62` | `Unsaved changes` iletişim kutusu arka plan perdesi |
| `grid_alpha` | `0.085` | Tuval düzenleme ızgarası çizgileri |

## 2. Kontrast ve Yerleşim Oranları

### Kontrast Hedefleri (WCAG 2.1)

| Kombinasyon | Yaklaşık Oran | Kullanım |
|---|---|---|
| `#E6E6E6` üzerinde `#111111` (`text_primary` / `background`) | `~15.1:1` (AAA) | Üst menü başlığı, birincil metin |
| `#E6E6E6` üzerinde `#191919` (`text_primary` / `panel`) | `~14.1:1` (AAA) | Panel içeriği, liste satırları |
| `#E6E6E6` üzerinde `#232323` (`text_primary` / `surface`) | `~12.6:1` (AAA) | Düğme ve başlık metinleri |
| `#E6E6E6` üzerinde `#1C304D` (`text_primary` / `focus_tint`) | `~10.7:1` (AAA) | Seçili satır, etkin sekme ve seçili kart |
| `#9E9E9E` üzerinde `#191919` (`text_secondary` / `panel`) | `~6.6:1` (AA) | Alan etiketleri ve ikincil bilgiler |
| `#9E9E9E` üzerinde `#232323` (`text_secondary` / `surface`) | `~5.9:1` (AA) | Etkin olmayan sekmeler, durum metni |
| `#686868` üzerinde `#191919` (`text_muted` / `panel`) | `~3.2:1` | Yer tutucular, menü kısayolları ve devre dışı durum |

### Pencere Bütçeleri ve Sayısal Hizalama

- Üst araç çubuğu `40 px`, durum çubuğu `28 px`. Açılışta ve `F8` ile
  sıfırlamada alt panel yalnızca `30 px` sekme şeridi gösterir. Sekmeyi
  tıklamak paneli açar, açık sekmeye yeniden tıklamak paneli katlar.
  Tanılar gerektiğinde konsolu otomatik açabilir.
- `1360 × 824` pencerede tuval `850 × 726 px`, `960 × 660` pencerede
  `519 × 562 px` olur. Varsayılan `172 px` çekmece açıldığında yükseklikler
  sırasıyla `584` ve `420 px` olur. Özel panel ölçüleri korunur.
- [#154](https://github.com/bigsidechannel/mathot/issues/154)
  ile `Rules` satır sütunları `th->space_xs` (`4 px`) aralığı, `50 px`
  tetikleyici (`Input`/`Collide`/`Timer`/`Invalid`), `68 px` eylem
  (`Move`/`Audio`/`Scene`/`+10 Score`/`Invalid`) ve `row_r.x + 152 px`
  detay başlangıcıyla düzenlenerek iki boyutta da `Rules` sekmesinde
  `ui_clipped_count == 0` ve çakışmasız tıklama alanları sağlanmıştır.
  Son doğrulama görselleri (`#154`, `ccaff60`, CI `52087807994` `8/8`
  kapalı; `v1.43.0` sürümüne dahil):
  `/tmp/mathot-154-shots/rules-1360x824.png` ve
  `/tmp/mathot-154-shots/rules-960x660.png`.
- **Düzenleme alanı**
  - **Üst sıra** solda beş menü, kaydetme, geri alma, yineleme ve nesne
    araçlarını, ortada oynatma grubunu, sağda sahne, `Snap` ve arka plan
    kontrollerini taşır. Proje oluşturma ve açma `File` menüsündedir.
    Birden fazla sahne varsa sahne adı sonraki sahneye geçer.
  - **Tuval** üzerinde tek, opak, ortalanmış araç grubu yer alır.
    Seçim modunda `Move`, `Rotate`, `Scale` çizgi ikonları görünür.
    Hız, sahneyi çerçeveleyen yakınlaştırma yüzdesi, gizmo ve ızgara
    anahtarları aynı sıradadır. Fareyle üzerine gelince durum çubuğu
    eylemi ve varsa kısayolunu açıklar.
  - **Çizim sırası** normalde yalnız Inspector'dadır. Inspector kapalıyken
    seçim modunda Outliner altına geçer. Çoklu seçimde altı hizalama
    ikonu yatay ve dikey iki grup halinde aynı satırda yer alır.
  - **Outliner**: Gerçek ağaç hiyerarşisi (dal çizgileri ve açma/kapama
    `TREE_TOGGLE` oku), arama (`Search...`), `focus_tint` + `2 px` sol vurgu
    çizgili seçim, işlevli kilit (`LOCK_NODE`) ve görünürlük (`VISIBLE`)
    ikonları ile kaydırma göstergesi.
  - **Inspector**: 4 açılır kapanır bölüm (`Transform`, `Sprite`, `Animation`,
    `Rules`), hizalı etiket/değer ızgarası, renk kodlu eksenler (`X` kırmızı,
    `Y` yeşil, `Rotation` mavi), dar veya takaslı (`F12`) panel boyutlarında
    dikey kaydırma (`INSPECTOR_SCROLL` + fare tekerleği) ve kart daraltma
    (`INSPECTOR_CARD`).
- **2 Sütunlu Content Drawer, Console Sekmesi ve Sade Status Bar (#150 Adım 3)**:
  - **Alt Panel Gerçek İki Sekme (`30 px` başlık)**: Solda `Content Drawer`
    (`BOTTOM_TAB, 0`) ve `Console` (`BOTTOM_TAB, 1`) sekmeleri; `F7` ve `F11`
    mevcut açma/kapama ve sekme geçiş davranışı korunur.
  - **Content Drawer Sol Sütunu (`196 px` / dar `176 px`)**: Üstte 6 kategori (`All`,
    `Sprites`, `Audio`, `Animations`, `Effects`, `Rules`), altta gerçek klasör
    ağacı (`All Folders`, `assets/` ve özyinelemeli alt klasörler ile
    `sprites/`, `FOLDER_TOGGLE` daraltma/genişletme, `FOLDER_SELECT`
    filtreleme, `FOLDER_SCROLL` + fare tekerleği kaydırması). Dağıtılan
    `editor-data/` içindeki dosyalarla bayt-bayt özdeş `assets/editor/`
    kopyaları ve yalnız bu dosyaları içeren `assets/editor` klasörü
    gizlenir; farklı içerikli dosyalar ve karışık klasörler korunur.
  - **Panel Ayırıcıları ve Güvenli Sınırlar (#160)**: Sol (`STUDIO_LEFT_MIN_W=152`),
    sağ (`STUDIO_RIGHT_MIN_W=204`) ve alt (`STUDIO_BOTTOM_MIN_H=154`,
    `STUDIO_BOTTOM_MIN_W=608`) panel ayırıcıları Obsidian Dark görünür
    tutamaçlar ve `EW`/`NS` sistem imleciyle çalışır; viewport en az
    `320 × 180 px` korunur. Dar `152 px` Outliner'da Tile bar 2 satırda
    kırpmasız çizilir. Tuvalin yedi aracı en dar genişlikte de tek satıra sığar. Düzen dosyası
    (`mathot-layout-v1`) atomik `wbx` yazımla `console=0/1` bilgisini de
    saklar; küçültme/geri yüklemede kullanıcı `panel_*` tercihleri
    korunur.
  - **Content Drawer Sağ Sütunu**: Varlık kategorilerinde üst şeritte arama
    kutusu (`ASSET_SEARCH` / `ASSET_SEARCH_CLEAR`), bırakma ipucu ve satır
    kaydırma okları (`BROWSER_PREV`/`BROWSER_NEXT`), gövdede düzenli **çok
    satırlı kart ızgarası** (`1360×824`'te 6×2, `960×660`'da 4×2 görünür
    kartlar, seçim, ses önizleme ve viewport/Inspector'a sürükle-bırak).
    `Animations` görünümünde tüm 3 PNG ve 5 Atlas düğmesi duyarlı satır akışı
    (`FlowRow`) ve iç kaydırma (`ANIM_SCROLL`) ile hem `960×660` hem
    `1360×824`'te taşmasız erişilebilir; `Effects` ve `Rules` tüm düzenleme
    işlevlerini korur.
  - **Console Sekmesi**: `Output` (`CONSOLE_VIEW, 0`, son 6 durum iletisi) ve
    `Diagnostics N` (`FILTER, 3`, tıklanabilir `DIAG_JUMP` satırları) alt
    görünümlerini içerir; oynatma/prefab tanısı oluştuğunda otomatik açılır.
  - **Sade Status Bar (`28 px`)**: Solda fare altı bağlamsal ipucu veya aktif
    seçim + durum özeti, sağda canlı fare dünya koordinatı (viewport içinde)
    veya kamera konumu + yakınlaştırma yüzdesi + ızgara adımı (`Camera/Mouse
    ... · Zoom ...% · Grid ...`). Alt yardımcı dışa aktarım veya yedek panel
    düğmesi yoktur.
- **Sayısal hizalama**: `Transform` (`Position`, `Scale`, `Rotation`), `Outliner` nesne sayacı, animasyon kare süreleri (`ms`),
  kural hız/süre değerleri ve performans HUD'u sabit rakam hücreli
  (`label_numeric`) sağa hizalı düzen kullanır.

## 3. Bileşen Durumları

| Durum | Yüzey | Kenarlık | Ek Gösterge | Metin / İkon |
|---|---|---|---|---|
| **Araç ve liste** | Saydam | Yok | Üzerine gelince `hover` | `text_secondary` |
| **Basılı araç** | `active` | Yok | Seçili araçta `focus_active` | `text_primary` |
| **Seçim** | `focus_tint` | Yok | Listede solda, sekmede altta `2 px` çizgi | `text_primary` |
| **Focus Ring** | `background` (`#111111`) | `focus` (`#2D7FF9`) | `2 px` dış odak halkası (`focus_framed`) | `text_primary` (`#E6E6E6`) |
| **Disabled** | `disabled` (`#1D1D1D`) | `border_disabled` (`#222222`) | Tıklama kaydı (`Hit`) eklenmez | `text_muted` (`#686868`) |
| **Play / Pause / Stop** | `play` / `pause` / `stop` | Kendi vurgu rengi | Çalışırken `Play` `play_tint` + `play` kenarlık | `text_on_accent` (`#FFFFFF`) |
| **Error / Warning** | `stop_tint` / `pause_tint` | `stop` / `pause` | `[!]` renk dışı metin işareti + `2 px` sol çizgi | `text_primary` / `stop` |

## 4. İngilizce Editör Terim Sözlüğü

Tüm editör arayüz metinleri İngilizce olarak standartlaştırılmıştır.
Kullanıcı verileri (proje adları, sahne nesne adları, dosya yolları, UTF-8
Türkçe karakterler) ve dosya biçimleri değiştirilmez.

| Alan | Standart İngilizce Terimler |
|---|---|
| Üst Menü | `File`, `Edit`, `View`, `Tools`, `Help` |
| Paneller | `Outliner`, `Inspector`, `Content Drawer`, `Console` |
| Inspector Bölümleri | `Parent` (`Root`), açılır kapanır kartlar: `Transform` (`Position`, `Scale`, `Rotation`), `Sprite`, `Animation`, `Rules` |
| Alt Panel Sekmeleri | `Content Drawer`, `Console` (`Output`, `Diagnostics`) |
| Content Drawer Kategorileri ve Ağaç | `All`, `Sprites`, `Audio`, `Animations`, `Effects`, `Rules`, `Folders`, `All Folders` |
| Araç Çubuğu ve Taşıma | `Save`, `Object`, `Play`, `Pause`, `Stop`, `Step`, `Snap`, `Grid`, `Gizmo`, `Speed 1x/2x/0.5x` |
| Animasyon ve Atlas | `+ Frame`, `- ms`, `+ ms`, `Loop`, `Once`, `Play`, `Stop`, `Delete`, `+ PNG`, `Bind PNG`, `Next PNG`, `+ Atlas`, `Bind Atlas`, `Next Atlas`, `Next Frame`, `Reload` |
| Kurallar ve Efektler | `+ Move`, `+ Audio`, `+ Score`, `+ Collect`, `+ Restart`, `Clear`, `Undo`, `Trace`, `Source`, `Target`, `Audio`, `Scene`, `Burst`, `Reset` |
| Prefab ve Çıktı | `Prefab`, `+ Prefab`, `Sync`, `Reset Prefab`, `Detach`, `Rebind`, `Package Game`, `Export Manifest` |
| 2D Gizmo ve Kamera Sınırları | `Move`, `Rotate`, `Scale`, `Camera Bounds`, `Camera 960x600`, `X`, `Y` (yalnız `StudioTheme` tokenları: `axis_x`, `axis_y`, `axis_rotation`, `focus`, `text_secondary`, `text_primary`; kısayollar yalnız menü ve tooltip alanında) |

## 5. Yasaklar

1. **Dağınık UI rengi yasağı:** Editör arayüzünde `StudioTheme` dışında
   sabit hex/RGB renk sabiti tanımlanmaz.
2. **Oyun sahnesi rengini değiştirme yasağı:** `viewport_scene` ve `game_hud`
   içindeki oyun sahnesi renkleri ile oynatma temizleme rengi
   (`mathot-player` piksel eşliği) değiştirilmez.
3. **Karma dil yasağı:** Editör arayüz etiketlerinde, menülerde, tanılarda veya
   durum iletilerinde Türkçe metin bırakılmaz; kullanıcı verisi ise
   değiştirilmez.
4. **Satır içi kısayol yasağı:** Düğme, sekme, girdi yer tutucusu ve panel
   başlıklarına `(Ctrl+F)`, `F9`, `F11` gibi kısayol etiketleri yazılmaz.
   Kısayollar yalnız açılır menülerin sağ sütununda ve alt tooltip alanında
   gösterilir.
5. **Kırpılmış metin ve anlamsız kısaltma yasağı:** Sabit UI etiketleri
   kutusundan taşamaz (`ui_clipped_count == 0`); `A.Bağla`, `Sol F9`, `K`,
   `Cop`, `Proj`, `2 f` gibi anlamsız veya kesilmiş kısaltmalar kullanılmaz.
6. **Biçim dizgesi güvenliği:** Tüm `SDL_snprintf`/`printf`/`fprintf`
   çağrılarında sabit string literal biçim dizgeleri ve tür uyumlu argümanlar
   kullanılır; `mathot-editor` ve `mathot-player` `-Wformat=2` ile uyarısız
   derlenir.

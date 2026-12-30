# mathot 2D editörü

## Kodun sorumlulukları · 27 Aralık 2026

- [Başlangıç ve ana döngü](../editor.c) uygulamanın ömrünü yönetir.
  [Girdi](input_events.c) işlemi seçer. [Komutlar](commands.c) sahneye
  uygular. [Çalışma alanı](workspace.c) proje geçişlerini yönetir.
- [Pencere düzeni](layout.c), [ortak araçlar](widgets.c) ve
  [kabuk](view.c) editöre aittir. [Nesne ağacı](hierarchy_panel.c),
  [özellikler](inspector_panel.c) ve [çekmece](drawer.c) aynı
  [panel arayüzü](panels.h) ve tema üzerinden çizilir.
- [Ağaç sırası](outliner.c) ile [seçim ve kilitler](selection.c) kimlik
  kullanır. Seçim, kilit, daraltma ve ağaç tamponlarının sahibi Studio'dur.
  Bu verilere yazmadan önce kapasite ayır. Studio'yu yüzeysel kopyalama.
  Belleği [kapanışta](library.c) bırak. Kutu seçiminde -1 tahsis hatasıdır.
- [Düzenleme deposu](edit_storage.c) yalnız editörde oluşturulur. Döşeme
  ve kural geçmişini burada ayır. Katman, prefab bağlantısı ve düğüm etiketi
  yazmadan önce ilgili studio_reserve işlevini çağır. Kısmi başlangıçta da
  studio_edit_free çalışır. Oyuncu bu depoyu başlatmaz.
- [Kayıt](persistence.c) ve [paketleme](package.c) editöre aittir.
  [Simülasyon](sim.c), [sahne çizimi](world.c), [çizim işlevleri](draw.c)
  ve [kare ölçümü](frame_metrics.c) oyuncu ile paylaşılır.
  Ölçüm işlevine editör çizimini çağıran taraf verir.
- Yeni paneli oyuncunun kaynak listesine ekleme. Yeni düzenleme aracı
  için [mimari sınırları](../../docs/MIMARI.md) koru. Önizleme ve player
  aynı sahneyi kullandığında sonuçlarını karşılaştır.

[1.43.0 sürümünden](https://github.com/bigsidechannel/mathot/releases/tag/v1.43.0)
`mathot-1.43.0-Apps-Linux-x86_64.tar.gz` (veya Windows için
`mathot-1.43.0-Apps-Windows-x64.zip`) arşivini yazılabilir bir dizine
aç. Fedora x86-64 üzerinde SDL3 3.4.22 ve Vulkan 1.3 ile sınandı.
`editor-data` dizinini ikilinin yanında tut. `./editor.sh` aynı dizinde
çalışır. Küçük ekran için `./editor.sh --compact` kullan.

![Gün batımı sahnesi](../../docs/editor.png)

[960 × 660 görünümü](../../docs/editor-compact.png) · [1.35.0 görünümü](../../docs/editor-before.png)

## Kaynak ağacından üretilen Linux paketi

Linux Apps derlemesinde mathot-editor, mathot-player ve mathot-arcade
ve mathot-arcade çalıştırılabilir olmalı. Paket dizininde
`./mathot-player --project "/tam/yol/İlk Proje"` ile kayıtlı projeyi aç.
`python3 scripts/studyo-teslim.py build-gpu` eksik oynatıcıyı ve
çalıştırma iznini sınar. Temiz arşivde editörün test kipinde ürettiği
projeyi ayrı oynatıcı sürecinde 60 ve 40 karelik iki düzenle çalıştırır.

### Windows sanal makinesinde proje kontrolü

[Windows iş akışından](../../.github/workflows/windows-gpu.yml) aynı commit
için üretilen `mathot-windows-studio.zip` dosyasını aç. Normal masaüstü
oturumunda Vulkan 1.3 destekleyen bir sürücüyle arşiv kökünden
[studyo-windows.cmd](../../scripts/studyo-windows.cmd) çalıştır.
Sanal ekran kartı Vulkan sunmuyorsa test dizinine uyumlu x64 Vulkan
yükleyicisi, Mesa lavapipe DLL ve bağımlılıkları ile göreli DLL yolunu
içeren `lvp_icd.x86_64.json` eklenebilir. Betik bu dosyayı yalnız test
sürecinde seçer. Yönetici yetkisi gerekmez.

Betik geçici bir klasörde iki hız için ayrı projeler oluşturur. Kurulum,
yeni süreçte Oynat ve bağımsız oyunun 60 karelik çıktıları `fc /b` ile
karşılaştırılır. Değişken süreli 40 kare için önizleme ve oyun tekrar
karşılaştırılır. Başarı için `WINDOWS_FRAMES_OK` satırlarında `fast` ve
`slow` için hem 60 hem 40, sonunda `WINDOWS_PROJECT_OK` ve çıkış kodu 0
aranır. Günlükler ekranda belirtilen klasörde kalır. Varsa
`mathot_device_test.exe` aygıtı raporlar. Yazılım sürücüsüyle yapılan
kontrol fiziksel GPU, ses çıkışı veya performans kanıtı sağlamaz.

#### Linux üzerinde geçici test diski hazırlama

Aynı Windows CI çalışmasının açılmış Studio ve GPU paketlerini kullan.
Örnekte MSYS2 UCRT64 Mesa 26.3.2 ve Vulkan Loader 1.4.370.0 için
`build-windows-gpu/vm-runtime` altında yalnız testte kullanılan DLL'ler
ve `library_path` alanı `.\vulkan_lvp.dll` olan JSON gerekir.
Bu dizin ve disk görüntüsü dağıtım paketine girmez.

```sh
work=$(mktemp -d)
gh run download 50680312539 -n mathot-windows-studio.zip -n mathot-windows-gpu.zip -D "$work"
image=$(bash scripts/windows-test-diski.sh "$work/mathot-windows-studio.zip" "$work/mathot-windows-gpu.zip" build-windows-gpu/vm-runtime)
```

[Test diski betiği](../../scripts/windows-test-diski.sh) iki COMMIT
kaydını karşılaştırır. `sfdisk`, `mkfs.fat` ve `mcopy` ile yeni bir
geçici dosyada 320 MiB FAT32 bölümü oluşturur. Görüntüyü sanal makineye
salt okunur USB disk olarak yalnız çalışan oturum için bağla.
Windows komut isteminde disk harfini doğrula. Örneğin D sürücüsünde
`D:\studyo-windows.cmd` çalıştırıp hemen ardından `echo %errorlevel%`
ile sonucu oku. Pencereleri kapatıp diski ayır.

### Proje kurallarının eşliği · #86

Oynat ve bağımsız oyun geçen süreyi biriktirir. `studio_project_advance`
16.666.667 ns dolduğunda `studio_project_step` ile önce sahneyi, sonra
proje kurallarını işler. Aynı çizim karesinde birden çok adım gerekirse
o karenin yön girdisi kullanılır. Bir adımdan kalan süre sonraki kareye
taşınır. Uzun bir bekleme sonrasında en fazla altı adım (yaklaşık 100 ms)
işlenir. Fazlası atılır. Duraklatmada zaman birikmez. Tek adım yalnız
bir adım ilerler. Durdurma ve yeniden oynatma kalan süreyi sıfırlar.

Sabit adım testi için paket dizininde
`./mathot-player --project "/tam/yol/Kodsuz Örnek" --smoke-frames 60 --test-right`
çalıştır. Test sağ yönü doğrudan verir ve ilk nesnenin konumunu izler.
Teslim testi [örneği](nocode_test.c) editörde oluşturup yeni süreçte
açar. Kurulumda komut satırından boş proje başlatılır. Dosya bırakma,
sürükleme, alan düzenleme, karo boyama, kural ekleme ve kaydetme için
[SDL olayları](test_input.c) kullanılır. Oynat ve Durdur düğmelerine basılır.
Test, Oynat döngüsüne 60 kare boyunca 16.666.667 ns ve sağ yön girdisi
verir. Duraklatma veya geçici kural alanlarını sıfırlama yapmaz.
Her adımda süre, oyuncu konumu, ses olayı, puan ve yeniden başlatma
sayısı karşılaştırılır. Hedef sabit kalmalı. Durdurunca tasarım ve kayıt
durumu korunmalı.

| Hız | İlk temas | En büyük X | Son X | Ses olayı | Puan | Yeniden başlatma |
|---|---|---|---|---|---|---|
| 4 birim/sn | 23. adım | 0,500 | −1,700 | 1 | 10 | 48. adım |
| 1 birim/sn | Yok | −1,717 | −2,300 | 0 | 0 | 48. adım |

İkinci proje için editörün `--test-nocode-build` ve `--test-nocode-play`
komutlarının sonuna `--slow` ekle. Bu seçenek yalnız hareket kuralının
hızını düğmelerden değiştirir. Hızlı örnekte 45–47. adımlarda engel
oyuncuyu X = 0,5 noktasında tutar. Oynatıcı süre dolmadan kapanırsa
kare sayısı istenen test hata verir. Ses sayacı fiziksel çıkışı ölçmez.
Değişken süre denetimi için editörde `--test-nocode-paced <proje>`,
oynatıcıda `--project <proje> --smoke-frames 40 --test-right-paced`
kullan. Testte 40 kare boyunca sağ yön ve tekrarlanan dört süre verilir.
Süreler sırasıyla yarım, iki buçuk, iki ve bir adım uzunluğundadır.
Kalan süreyle birlikte her dört karede 0, 3, 2 ve 1 adım ilerlenir.
İki farklı kare düzeni toplam 60 adımda aynı sonuca ulaşmalı.
[Önizleme denetimi](preview_test.c) ayrıca çok uzun bir beklemeyi,
sıfır süreyi ve duraklatma sırasındaki adım sayısını sınar.

Aşağıdaki proje komutları için güncel kaynaktan üretilen Apps paketini
kullan. Yayımlanmış v1.36.0 Linux Apps paketinde bağımsız oynatıcı yok.
Yeni pakette göreli yollar komutu çalıştırdığın dizinden başlar.
Boş bir çalışma dizininde her komuttan sonra editörü kapat.

```sh
/paket/editor.sh --new-project "İlk Proje" "Oyun Adı"
/paket/editor.sh "İlk Proje/project.mtproj"
/paket/editor.sh --project "İlk Proje/project.mtproj"
```

İki açılışta da çalışma dizinindeki `İlk Proje/scenes/main.mtscene`
okunur. Başlatıcı uygulama verilerini paket dizininden yükler.

## İlk sahnen

1. Gezgin'i tuvalde sürükle. Ağacın göz simgesi nesneyi gizler.
   Özelliklerde ada veya sayı alanlarına tıklayıp düzenle ve Enter'a bas;
   sayıları yatay sürükleyerek de değiştirebilirsin (Shift hassas adıma
   geçer). `Üst` kutusuna tıklayıp sahne ağacından bir üst nesne seç,
   `×` ile tekrar `Kök` yap. Geçersiz sayılar ve döngü oluşturan üst
   nesneler reddedilir, önceki değer korunur.
2. Dosya yöneticisinden bir PNG veya WAV bırak. Editör dosyayı
   `assets/` altına kopyalar. Aynı adlı dosyayı korur. Alt rafta
   Görsel veya Ses'i seç. WAV kartına tıklayınca ses çalar.
3. Görseli tuvale sürükleyerek yeni bir nesne oluştur. Mevcut bir
   nesnenin görselini değiştirmek için kartı sağ panele bırak.
   Eksik görseller pembe kutuyla, bozuk dosyalar kırmızıyla gösterilir.
   Dışarıda taşınan dosyalar için uygulamayı yeniden aç, L ile yükle,
   görseli yeniden bağla ve S ile kaydet.
4. Oynat'a bas. Oklarla robotları hareket ettir. Durdurunca tasarım
   geri gelir. Bu örnek hareket ve puan önizlemesi fizik içermez.

| Tuş | İşlem |
|---|---|
| Sağ sürükleme, tekerlek, F, Shift+F | Kaydır, imleçte yakınlaş, kamerayı sıfırla, seçime odaklan |
| 1, 2, 3, G, [ / ] | Seç, karo/çarpışma çiz, ızgara hizalamayı aç/kapa ve adımı (0.25–2.0) değiştir |
| N, Delete, Z, Y | Nesne ekle, sil (çoklu seçimde toplu sil), geri al, yinele |
| Tab / Shift+Tab, ↓ / ↑ | Ağaçta sıradaki veya önceki satıra geç |
| Ctrl+↓ / Ctrl+↑ | Sıradaki veya önceki uygun nesneyi gruba ekle |
| Ctrl+A, Shift+Tık, Shift+Ok | Listelenen uygun nesneleri seç, gruba ekle/çıkar, seçilileri taşı |
| Alt+Tık (tuval) | Üst üste binen görünür nesneler arasında sırayla geçiş yap |
| Boş alandan sürükle, Alt+L/R/T/B/H/V | Kutuyla çoklu seç, seçilileri sola/sağa/üste/alta/merkeze hizala |
| Ctrl+L, H | Seçili nesne(ler)i kilitle (kalıcı, `.layers`) veya gizle/göster (çoklu seçimde toplu) |
| F8, F9/F10/F11, F12 | Düzeni sıfırla, panelleri gizle/göster, sol/sağ panelleri takas et |
| F1 | Canlı performans ve sahne istatistik göstergesini (HUD) aç/kapa |
| F4 | Canlı kural izleyiciyi (`Kural` sekmesindeki `İzle` düğmesiyle aynı) aç/kapa |
| Ctrl+P, Ctrl+Shift+P, Ctrl+Shift+U, Ctrl+Shift+R | Prefab kaydet, ekle, yay ve yerel değişiklikleri Prefab'a döndür |
| Boşluk, P, . , B | Oynat/durdur, duraklat/sürdür, tek adım, puan kuralı ekle |
| S, L, E | Kaydet, diskten aç, varlık listesini yaz |

## Kayıt ve sınırlar

Her açılışta örnek sahne gelir. Var olan kaydı değiştirmeden önce L ile
aç. Çıkışta otomatik kayıt yoktur. `editor_scene.mtscene` yalnız nesneleri
saklar. Dosyayı taşırken `assets/` dizinini de taşı. Karo ve kurallar
oturuma özeldir. E bağımsız bir oyun üretmez. Raf altı hazır görsel
dahil 64 öğe alır. WAV önizlenebilir. Sahneye ses bağlama henüz yoktur.

[Uygulama](../editor.c) SDL olaylarını işler. [Çizim](view.c) Vulkan
üzerinde panel ve tuvali oluşturur. [Kütüphane](library.c) açılışta
etkin projenin `assets/` dizinini tarar. Sahne çubuğundaki `Yeni` ile
boş klasörde proje oluşturabilir, `Aç` ile veya `.mtproj` / proje
klasörünü pencereye bırakarak mevcut projeyi açabilirsin. Komut satırından
`mathot-editor --new-project <dizin> [ad]` veya
`mathot-editor <dizin/project.mtproj>` ile doğrudan açılır.

Grafik etkin derlemede aşağıdaki kontroller seçim, sürükleme, geri alma,
önizleme ve geçici projede gerçek dosya çözme, filtre, sanal ses aygıtı,
eksik bağlantıyı düzeltme ve kayıt turunu sınar.

```sh
build-gpu/mathot-editor --test
python3 scripts/studyo-kontrol.py build-gpu/mathot-editor
```

## Kamera ve yerleştirme kontrolü

#42 ile eklenen bu kontrol kaynak ağacından derlenmiş editör gerektirir.
Fedora'da Python 3, PyGObject (Gio), dbus-run-session ve Mutter 51.2
ile çalıştırıldı. Bir Vulkan sürücüsü seçip depo kökünden çalıştır.

```sh
python3 scripts/studyo-olcek.py build-gpu/mathot-editor
```

[Denetim](../../scripts/studyo-olcek.py) geçici bir dizinde ayrı D-Bus
ve Wayland oturumu açar. Wayland soketi ile Mutter DisplayConfig hizmeti
için 10 saniyelik ortak süre tanır. Süreç kapanırsa çıkış kodunu, süre
dolarsa hangi bileşenin beklediğini bildirir. Beklemeyi grafik sunucusu
olmadan `python3 tests/studio_display.py` ile sınayabilirsin.
Hazır olduğunda 3840×2160 sanal ekranı sırasıyla %100 ve
%200 ölçeğe getirir. Açık masaüstünün ayarlarını değiştirmez.
İki yoğunluk ayrı ayrı da sınanabilir. Uygun ekranda
`mathot-editor --test-placement 1` veya `mathot-editor --test-placement 2`
çalıştır. İstenen yoğunluk ve gerçek piksel boyutu uyuşmazsa test durur.
Yüksek yoğunluklu pencere yalnız bu testte istenir.

[Yerleştirme testi](placement.c) SDL kuyruğuna fare olayları ekler.
Kamerayı sağ tuşla kaydırır, tekerlekle yakınlaştırır, raftaki robot
ve çamı aynı noktaya bırakır. Yeni nesnelerin konumunu
[#29 kamera dönüşümü](../../src/math/README.md) ile yüzeye geri
yansıtır. Bırakma noktasıyla fark en fazla yarım piksel olmalı.
Boş alana tıklayınca seçim kalkmalı, üst üste gelenlerden son eklenen
seçilmeli, göz simgesiyle gizlenince alttaki seçilmeli.

### Fedora Wayland sonuçları · 20 Aralık 2026

Pencere iki koşulda da 1360×824 birim. RTX 5070 Laptop (620.85.02)
ve llvmpipe (Mesa 26.2.8) aynı sonucu verdi. Konumlar yüzeyin sol
üstünden ölçüldü. Kamera koordinatları dünya biriminde.

| Yoğunluk | Yüzey | Kamera (X, Y) | Yakınlık | Bırakma (px) | Fark (px) |
|---|---|---|---|---|---|
| 1 | 1360×824 | −0.6275, −0.3137 | 63.750 | 583, 250 | 0.00000 |
| 2 | 2720×1648 | −0.5000, −0.2500 | 160.000 | 1193, 552 | 0.00000 |

Her iki yoğunlukta beklenen ve gözlenen seçim sırası boş, 9, 8.
X11'de yoğunluğu 1 olan pencerede 2 isteyen deneme ilk adımda reddedildi.
Test gerçek Vulkan penceresini ve uygulama olay döngüsünü kullanır.
Fiziksel fare, kesirli ölçek, Windows ve görüntüden piksel okuma kapsam dışıdır.

## Özellik paneli ve hiyerarşi kontrolü

#43 ile eklenen kontrol, gerçek editör penceresinde panelden ad, konum,
ölçek, açı ve üst nesne değişikliklerini, geçersiz sayı ve döngü reddini
ve sahnenin süreci kapatıp yeni süreçte yeniden açılmasını doğrular.

```sh
python3 scripts/studyo-panel.py build-gpu/mathot-editor
```

[Panel testi](inspector.c) ilk süreçte `Gezgin` (kimlik 7) için adı
`Öncü`, konumu `(1.25, -0.75)`, ölçeği `(2.40, 1.20)` ve açıyı `35°`
yapar; `bozuk|ad`, `abc`, `nan`, `inf`, `0` ve `-2` girdilerini
reddedip önceki değerin korunduğunu denetler. Tuvalde yeni konumdan
tıklayınca aynı kimliğin (7) seçildiğini doğrular. Üst nesneyi `Ana ada`
(kimlik 3) yapar, ağaçta alt sırada girintilendiğini denetler, ardından
`Ana ada` için `Öncü`'yü üst nesne yapma (döngü) denemesini reddeder ve
sahneyi kaydeder. İkinci süreç aynı dizinde `L` ile kaydı açıp tüm
değerlerin, `parent_id = 3` bağlantısının ve tuval seçiminin korunduğunu
doğrular.

Fedora 45 X11 üzerinde RTX 5070 Laptop (620.85.02) ve llvmpipe
(Mesa 26.2.8) ile geçti. 1360×824 ve 960×660 görünümleri karşılaştırıldı.
Fiziksel klavye/fare girişi ve Windows sınanmadı.

## Geri alma ve yineleme kontrolü

#44 ile eklenen kontrol, gerçek editör penceresinde aynı nesnedeki iki
ayrı sürüklemenin (serbest ve ızgaraya hizalı), döndürme ve ölçekleme
sürüklemelerinin ayrı tek adımlar olarak geri alınıp yinelendiğini,
ebeveyn silme + geri alma sonrasında varlık ve `parent_id` bağlantılarının
korunduğunu ve yeni değişiklikte eski yineleme dalının temizlendiğini
doğrular.

```sh
build-gpu/mathot-editor --test-history
```

[Geçmiş testi](history.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
llvmpipe ile geçti (`free=(-1.537,-0.290)`, `snap=(-1.00,-1.00)`,
`rad=0.698`, `scale=2.56`, `restored_parent=3`, `count=8`).
Fiziksel fare/klavye ve Windows sınanmadı.

## Proje oluşturma, taşıma ve yeniden açma kontrolü

#64 ile eklenen kontrol, örnek sahne ile boş projenin ayrı açıldığını,
Türkçe ve boşluk içeren dizinlerde (`Çalışma Alanı/İlk Proje` ve
`İkinci Proje`) iki proje arasında geçişte kayıtların ve varlıkların
karışmadığını, eksik/bozuk `.mtproj` veya dolu klasör seçiminde açık
çalışmanın korunduğunu ve klasör fiziksel olarak taşındıktan sonra yeni
süreçte `.mtproj` ile açıldığını doğrular.

```sh
python3 scripts/studyo-proje.py build-gpu/mathot-editor
```

[Proje akışı testi](project_flow.c) Fedora 45 X11 üzerinde RTX 5070
Laptop ve llvmpipe ile geçti. 1360×824 ve 960×660 görünümleri incelendi.
Sistem dosya seçici penceresi ve Windows sınanmadı.

## Proje içinde çoklu sahne oluşturma ve geçiş · #104

Üst sıradaki artı ikonu sahne oluşturur (`SCENE_NEW`). Birden fazla sahne
varsa etkin sahne adına tıklamak sonraki sahneye geçer (`SCENE_NEXT`). Etkin sahnede
kaydedilmemiş değişiklik varken oluşturma, geçiş ve silme işlemleri
`Save / Discard / Cancel` kartını açar. `Save` sahneyi seçim dahil tüm
yan dosyalarıyla birlikte kaydeder.

`File > Delete Scene` son sahneyi silmez. [Çalışma alanı](workspace.c)
önce kalan sahneyi, katmanlarını ve prefab bağlantılarını yükler.
[Kayıt kodu](persistence.c) silinecek dosyaları geçici yedeklere taşır.
Başlangıç sahnesi değişecekse proje kaydını en son yazar. Taşıma veya
kayıt hatasında değişiklikleri ters sırada geri alır. Geri alma ya da
yedek temizliği tamamlanamazsa durum çubuğu `.bak` dosyalarını bildirir.
İşlem sırasında güç kesilmesi bu korumanın dışında kalır.

Diğer sahnelerin kuralları da denetlenir. Silinecek sahneye giden bir
`Sahne` geçiş kuralı varsa silme durur ve durum çubuğu kural sırasını söyler
(`Delete blocked: change rule #1 in scene2.mtscene`). Kural dosyası bozuk
veya okunamıyorsa silme yine durur. Kısa ad, dosya adı ve `./` içeren yollar
oyuncunun çözdüğü hedefle aynı sayılır. Kural dosyası artık yarım okunmaz:
okuma hatası, NUL bayt ve sınırı aşan kural sayısı bozuk dosya sayılır.

```sh
python3 scripts/studyo-coklu-sahne.py build-gpu/mathot-editor
```

## Seçili nesneyi çoğaltma, sıralama ve hızlı kısayollar · #108, #109 ve #111

Özellikler panelindeki ad alanının yanındaki `2×` düğmesiyle veya
`Ctrl+D` kısayoluyla seçili nesne yeni benzersiz kimlikle çoğaltılır.
Görsel bağlantısı, ölçek, dönüş ve üst nesne bağlantısı kopyalanır,
konumu `(+0.35, -0.25)` kaydırılır ve işlem tek adımda `Ctrl+Z` / `Ctrl+Y`
geri alma geçmişine kaydedilir; oynatma sırasında engellenir.

`Alt+Yukarı` ve `Alt+Aşağı` kısayollarıyla seçili nesnenin sahne içi
çizim sırası bir adım arkaya veya öne alınır; seçim taşınan nesneyi
izler, işlem geri alma/yineleme geçmişine yazılır ve sahne dosyasında
korunur.

`H` tuşu seçili nesnenin görünürlüğünü açar/kapatır; `R` ve `Shift+R`
seçili nesneyi ±15° döndürür; `0` tuşu dönüş açısını `0°` ve ölçeği
`(1.0, 1.0)` olarak sıfırlar (#112). Bu işlemler geri alma/yineleme
geçmişiyle ve kaydetme korumasıyla uyumludur, oynatma sırasında engellenir.

```sh
python3 scripts/studyo-cogalt.py build-gpu/mathot-editor
python3 scripts/studyo-sirala.py build-gpu/mathot-editor
python3 scripts/studyo-kisayol.py build-gpu/mathot-editor
```

## Sahne ağacında ad araması · #101

Sol paneldeki `Sahne ağacı` başlığının altındaki arama kutusuna
tıklayarak veya `Ctrl+F` ile ad, etiket (`#boss`, `tag:boss`), katman
(`@Enemy`, `layer:Enemy`) veya kilit (`locked:`) filtresi girilebilir.
Eşleşen/toplam sayı başlıkta gösterilir; aynı adlı nesneler kimlikleri
karışmadan listelenir ve sırayla seçilebilir. `Enter` ilk eşleşeni
seçer, `×` düğmesi veya `Esc` filtreyi temizleyip etkin seçimi korur.

```sh
python3 scripts/studyo-agac.py build-gpu/mathot-editor
```

## Editörden tek işlemle oyun paketleme · #100

Kayıtlı bir proje açıkken **File → Package Game** veya **Tools → Package
Game** ile kullandığın platform için bağımsız bir oyun dizini oluştur.
`studio_export_game` Python veya kaynak ağacı gerektirmez. Çıktıya
şu bileşenleri ekler.
oynatıcı (`mathot-player` / `mathot-player.exe`), Windows'ta `SDL3.dll`,
`editor-data/`, `project/` (`dist/` hariç), `VERSION.txt`,
`game.pak`, `LICENSES/third_party.md`, listedeki `LICENSES/licenses/`
metinleri ve başlatıcı (`oyna.sh` / `oyna.bat`).

Zorunlu oynatıcı, `editor-data`, `project.mtproj` veya Windows'ta `SDL3.dll`
eksikse editör eksik bileşeni bildirir. Paketleme geçici `.tmp` dizininde
tamamlanır. Hedefte önceki oyun paketi varsa değişim sırasında `.bak`
olarak saklanır. Başka bir klasörün veya önceden kalmış bir `.tmp` ya da
`.bak` dizininin üzerine yazılmaz.

Editör, üçüncü taraf metinlerini kendi içinden çıkarır. Taşınmış bir
kurulumda üst dizinlerden lisans toplamaz. Eksik `editor-data/OFL.txt`
pakete eklenir. Kurulumdaki kopya farklıysa dışa aktarım durur ve önceki
paket korunur. [Bildirim denetimi](../../docs/PAKET_UYUMLULUK.md)
hem klasörü hem de dağıtılacak arşivi okuyabilir.

```sh
python3 scripts/studyo-paketle-editor.py build-gpu/mathot-editor
python3 tests/export_notices.py build-gpu/mathot-editor build-gpu/mathot-player
```

## Kural satırı düzenleme, sıralama ve geri alma · #99, #103 ve #105

`Kural` sekmesinde oynatma kapalıyken her satırın sağında tekil silme
(`×`), 2. ve sonraki satırlarda yukarı taşıma (`^`, `RULE_MOVE_UP`) ve
üst çubukta `Geri al` (`RULE_UNDO`, 16 adımlı geçmiş) düğmeleri bulunur;
temas kurallarında `Hedef` (`RULE_NEXT_TARGET`) düğmesi hedef nesneyi
sahnedeki kaynak dışındaki nesneler arasında değiştirir, temas sesi
kurallarında `Ses` (`RULE_NEXT_AUDIO`) düğmesi projedeki WAV dosyaları
arasında geçiş yapar, zamanlayıcı sahne geçiş kurallarında `Sahne`
(`RULE_NEXT_SCENE`) düğmesi hedefi `restart` ile projedeki diğer
sahneler (`scenes/*.mtscene`) arasında döndürür. Oynatma sırasında hedef
bir proje sahnesiyse o sahne çalışma zamanında yüklenir (`Durdur` ile
orijinal sahne ve kaydedilmemiş kurallar bozulmadan geri gelir); aynı
kural bağımsız `mathot-player --project` çalıştırıcısında da ikinci
sahneye geçer. Oynatma sırasında düzenleme düğmeleri gizlenir ve
engellenir. Değişiklikler `studio_dirty` karşılaştırmasına girer ve
`mathot-rules-v1` biçimi korunarak kaydedilir.

```sh
python3 scripts/studyo-kurallar.py build-gpu/mathot-editor
python3 scripts/studyo-coklu-sahne.py build-gpu/mathot-editor
```

## Panel ayırıcılarını boyutlandırma ve gizleme/gösterme · #98 ve #107

Sol panel (`Sahne ağacı`), sağ panel (`Özellikler`) ve alt varlık rafı
arasındaki ayırıcı çizgiler (`±4 px` tutma alanı) fareyle sürüklenebilir.
Üzerine gelindiğinde veya sürüklenirken ayırıcı 3 px vurgu rengiyle
gösterilir. Sürükleme sırasında tuval en az `240×180` boyutunda tutulur,
seçili nesne, odak ve nesne konumları korunur; fare bırakıldığında yeni
düzen `studio_layout_save` ile kaydedilir. `F9` sol paneli, `F10` sağ
paneli, `F11` alt varlık rafını gizleyip geri getirir ve tuvali otomatik
genişletir; gizleme durumu `mathot-layout-v1` dosyasında isteğe bağlı
`hide=L,R,B` satırıyla saklanır ve `F8` tüm panelleri geri açarak
varsayılan düzene döner.

```sh
python3 scripts/studyo-duzen.py build-gpu/mathot-editor
```

## Özel düzende F11 sonrası başlık payı · #144

Özel düzende `F11` kapatıldığında başlık araçları örtüyordu,
varsayılan `40 px` başlık payı korunarak düzeltildi. `--test-shell` ve
`--test-shell-compact` ile iki boyutta 19 karenin her birinde başlık
sınırı ile `F9`, `F10`, `F11`, `F12` geçişleri ve
`scripts/studyo-duzen.py` ile kayıt, yeniden açma ve bozuk düzen
geçti. 1.x C23 kaynak uyumluluğu korundu, geriye uyumlu hata
düzeltmesi olarak sürüm `1.42.0` kaldı.

## Obsidian Dark tasarım sistemi (Adım 1) · #148

27 Aralık 2026 onayıyla editör kabuğu
[UI tasarım sisteminde](../../docs/UI_TASARIM_SISTEMI.md) belgelenen
merkezi C23 `StudioTheme` yapısına ([theme.h](theme.h),
[theme.c](theme.c)) geçirildi. Tüm editör UI renkleri merkezi yapıdan
okunur; oyun sahnesi renkleri ve `mathot-player` piksel eşliği korunur.
Üst menü `File / Edit / View / Tools / Help` olarak 5 menüye tamamlandı,
bütün editör UI metinleri İngilizce sözlüğe taşındı ve kısayol etiketleri
yalnız açılır menülerin sağ sütunu ile alt tooltip alanına sınırlandı.
`4/8/12 px` boşluk, `4/6 px` köşe yarıçapı, `16/14 px` tutarlı çizgi
ikonları, sayısal hizalama (`label_numeric`), `2 px` odak halkası ve
`hover / active / disabled` bileşen durumları [view.c](view.c) içinde
uygulandı.

Tema tokenları, 5 menü, 7 sekme, odak/devre dışı/taşıma durumları ve
taşmasız metin çizimi (`ui_clipped_count == 0`) iki boyutta
[theme_test.c](theme_test.c) ile sınanır:

```sh
./build-gpu/mathot-editor --test-theme
./build-gpu/mathot-editor --test-theme-compact
./build-gpu/mathot-editor --test-shell
./build-gpu/mathot-editor --test-shell-compact
```

## Koyu tema kabuğu ve kısayollar · #143

Koyu tema kabuğu tek `40 px` araç çubuğu, merkezi oynatma kontrolleri
ve tuval üzerinde düzenleme araçları (sağ sürükleme ve `1`/`2`/`0.5` hız), gizmo ve ızgara
çizimi sunar. `F9` ve `F10` yan panelleri, `F11` içerik alanını
değiştirir, `F7` ise komut çalıştırmadan son altı durum iletisi
günlüğünü açıp kapatır.

Linux NVIDIA üzerinde gerçek uygulamada iki boyutta `--test-shell` ve
`--test-shell-compact` geçti, önce ve sonra görüntüler incelendi.
`scripts/studyo-{duzen,raf,erisim,efekt,anim,eslik}.py` ve `44/44`
çekirdek testi geçti (`state_diff=0`, `PAE=257`). CI bağlantısı
GitHub işinde takip edilir. Fiziksel Windows ve ses sınanmadı. 1.x C23
kaynak uyumluluğu korundu, özellik sonraki küçük sürüme (`1.42.0`
sonrası) bırakıldı.

## Varlık rafı düzeni, arama ve çakışma koruması · #97 ve #106

Alt varlık rafında 7 sekme (`Tümü`, `Görsel`, `Ses`, `Tanı`, `Anim`, `Efekt`,
`Kural`) solda sabit genişlikte dizilir. Varlık sekmelerinde (`Tümü`, `Görsel`,
`Ses`) gerçek zamanlı ad/yol arama kutusu (`ASSET_SEARCH`) ve temizleme
düğmesi (`ASSET_SEARCH_CLEAR`, `×`, `Esc`) bulunur; `assets/` altındaki alt
klasörler özyinelemeli taranır ve aynı dosya adına sahip varlıklar kart
etiketinde göreli yollarıyla (`a/hero.png`, `b/hero.png`) ayırt edilir. Geniş
pencerede (`1360×824`) arama kutusu ve dosya bırakma ipucu sekmelerin sağına
yerleştirilir; dar pencerede (`960×660`) veya oklar alanı daralttığında arama
kutusu ile bırakma ipucu sekmelerin hemen altındaki ikinci satıra taşınır ve
kartlar aşağı kaydırılır. Böylece iki boyutta ve iki ekran ölçeğinde (`%100`,
`%200`) sekmeler, arama kutusu, oklar, ipucu ve kartlar kesişmez; dosya
bırakma keşfedilebilir kalır.

```sh
python3 scripts/studyo-varlik-arama.py build-gpu/mathot-editor
python3 scripts/studyo-raf.py build-gpu/mathot-editor
```

```sh
python3 scripts/studyo-raf.py build-gpu/mathot-editor
```

## Kaydedilmemiş değişiklik koruması

#94 ile Anim sekmesinde kare ekleme, sıra, süre ve kip değişiklikleri,
Efekt sekmesinde parçacık ömrü, ses ve HUD hizası izlenir. Kare seçmek,
oynatmak ve parçacık patlatmak kaydetme uyarısı üretmez. Yazma hatasında
`.anim.tmp` veya `.fx.tmp` yolunu ve izinleri denetleyip `S` ile yeniden
dene. İlgili dosya ancak yazma ve kapatma başarılı olunca değiştirilir.

Eski projede bu dosyalar yoksa zaman çizelgesi boş, ömür 500 ms,
ses %80 ve HUD sol üsttedir. Bozuk dosyada editör açık çalışmayı korur,
oynatıcı projeyi reddeder. Aşağıdaki koruma testi iki ayrı süreçte
iki karenin sırasını, 150 ms süreyi, döngü kipini, 600 ms ömrü,
%70 sesi ve iki eksende orta hizayı denetler. Windows betiğinde
`guard_settings_ok` satırı bu kontrolün sonucudur.


#65, #88 ve #93 ile sahne nesneleri, proje kuralları ve üç karo
katmanının FNV-1a parmak izi son kayıtla karşılaştırılır. Kural sırası, türü, kaynak ve hedefi, hız,
zaman aralığı ve içerik değişiklikleri izlenir. Önizlemede geçen süre
ve temas durumu bu karşılaştırmaya girmez. Değişiklik varken pencere kapatma, `Esc`, `L`
ile yükleme veya proje değiştirmede `Kaydet / Vazgeç / İptal` onay
kartı açılır. Geri alıp son kayıt durumuna dönünce gereksiz uyarı
oluşmaz. Yazma hatasında pencere kapanmaz ve düzenleme açık kalır.

`2` ile arka veya ön planı, `3` ile çarpışma hücresini boya. Silmek için
Fırça düğmesine basıp Silgi'ye geç. Aynı hücrede bir katman diğerini
örtse de her birinin içeriği ayrı izlenir. Aynı değeri yeniden sürmek
geçmişe adım eklemez. `Z` ile son kayda dönüldüğünde uyarı kalkar.
Başarısız kayıtta `.tiles.tmp` yolunu ve yazma iznini denetleyip
`S` ile yeniden dene. Proje dışında `L` ile yüklemede de karo geçmişi
sıfırlanır. Yan dosya yoksa boş ızgarayla başlanır.

```sh
python3 scripts/studyo-koruma.py build-gpu/mathot-editor
```

[Koruma testi](guard.c) Kural sekmesini doğrudan seçip SDL olaylarıyla
süre kuralı ekler. Kapatmayı iptal eder, diğer projeye geçerken kaydeder
ve geri döner. Geçici alanları ve zaman aralığını doğrudan değiştirerek
karşılaştırmayı sınar. Temizleme sonrasında `.rules.tmp` yolunu bir
dizinle engeller.

#95 ile beş sahne dosyası (`.mtscene`, `.tiles`, `.rules`, `.anim`, `.fx`)
ve #128 ile açık projede prefab bağlantısı varsa `.prefabs` yan dosyası
`studio_save_bundle` üzerinden iki aşamalı kaydedilir: önce tümü hedefe
dokunmadan ayrı geçici dosyalara (`wbx`, başka çalışmaya ait mevcut `.tmp`
dosyalarına dokunmadan) yazılır; hazırlık geçince mevcut hedefler
benzersiz `.bak` yollarına yedeklenip yeni dosyalar `SDL_RenamePath` ile
yerleştirilir. Hazırlıkta veya taşımada hata oluşursa önceki dosyalar
bayt bayt korunur, başlangıçta bulunmayan yan dosyalar silinir ve düzenleme
kirli (`dirty`) kalır. Geri alma da başarısız olursa kurtarılabilir `.bak`
kopyaları silinmeden bırakılır ve durum çubuğunda bildirilir.

**Kesinti ve eşzamanlı erişim sınırları:** İşletim sistemi birden çok dosya
üzerinde tek çekirdek işlemi (multi-file transaction) ve proje dizini kilidi
sunmaz. Taşıma sırasında güç kesintisi veya ani süreç sonlanması olursa
kalan `.bak` dosyalarından önceki kayıt elle geri yüklenebilir; aynı proje
dizinine eşzamanlı kaydeden iki ayrı editör süreci desteklenmez.

Windows betiğinde `guard_bundle_ok atomic=5` ve
`guard_bundle_reopen_ok nodes=2 col=1 rules=2 frames=1 life=600 play=ok`
satırları bu kontrolün sonucudur.

Karo deneyi arka ve ön planı aynı hücreye boyar. Çarpışmayı ekleyip
`.tiles.tmp` yolunu bir dizinle engeller. Eski iki katmanı diskten
okur, engeli kaldırıp tekrar kaydeder ve silme işleminden vazgeçer.
İkinci süreçte `--test-guard-reopen` ile üç katmanı ve katı hücrede
çarpışmayı denetler. Windows denemesi aynı iki süreci çalıştırır.

#65 kapsamındaki ilk test Fedora 45 X11 üzerinde RTX 5070 Laptop ve
llvmpipe ile geçti. Windows dosya izni yazma hatası sınanmadı.

## Önizleme izolasyonu ve 20 tur kaynak kontrolü

#45 ile eklenen kontrol, gerçek editör penceresinde 20 ardışık turda
oynat (`Space`), duraklat (`P`), tek sabit adım (`.`, `16,666,667 ns`),
sürdür (`P`) ve durdur (`Space`) adımlarını uygular. Her turda düzenlenen
sahnenin parmak izinin değişmediğini, pencere sayısının (`1`), canlı doku
sayısının (`361`), sanal aygıtta açılan ses akışının kapanmasının (`0`) ve
girdi durumunun sabit kaldığını doğrular.

```sh
python3 scripts/studyo-onizleme.py build-gpu/mathot-editor
```

[Önizleme testi](preview_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop
ve llvmpipe ile geçti (`rounds=20 windows=1 textures=361 audio=0 dirty=0`).
Gerçek ses çıkışı ve Windows sınanmadı.

## Önizleme tanısı ve nesneye gitme kontrolü

#46 ile eklenen kontrol, önizleme başlangıcında eksik doku, bozuk varlık
ve geçersiz dönüşüm verisini alt raftaki `Tanı` sekmesinde (en fazla 16
kayıt) toplar. Günlük satırına tıklayınca önizleme durur, ilgili nesne
seçilir ve kamera nesneye odaklanır; sorun giderilip yeniden oynatılınca
tanı sayısı sıfırlanır. Günlük mesajları ve dışa aktarılan manifest
yalnız göreli yolları içerir, mutlak/özel dizin yollarını sızdırmaz.

```sh
python3 scripts/studyo-tani.py build-gpu/mathot-editor
```

[Tanı testi](diag_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
llvmpipe ile geçti (`cap=16 fixed_count=0`). Windows sınanmadı.

### Tanıdan düzenlemeye klavyeyle dönme · D8.34

1. `Shift+F7` veya **Tools → Diagnostics** ile tanı listesini aç.
   `↑` ve `↓` ya da `Shift+Tab` ve `Tab` ile kayıtlar arasında dolaş.
   Odaktaki satır görünür kalır. Son kayıttan tekrar ilkine geçebilirsin.
   Tanı odağı açıkken bu tuşlar oyundaki karakteri hareket ettirmez.
2. `Enter` ile önizlemeyi durdur ve sorunun bağlı olduğu nesneyi seç.
   Gizli sahne ağacı ve kapalı üst dallar açılır. Hedefi gizleyen
   filtreler temizlenir. Nesnesi olmayan bir tanıda başka bir nesne
   seçilmez. `Esc` ile de doğrudan düzenlemeye dönebilirsin.
3. `F2` ile adı, `F3` ile X konumunu düzenle. `Tab` ve `Shift+Tab` ad
   ve beş dönüşüm alanı arasında geçer. Boş geçilen alan değişmez.
   `Enter` değeri uygular, `Esc` o alandaki girişi iptal eder.
4. Kayıp veya bozuk bir görseli mevcut bir görselle yeniden bağlamak
   için `Shift+F3` kullan. Sağlam görseller korunur. Kilitli nesne veya
   katman için önce kilidi aç. `Z` ile geri al, `Y` ile yinele.
   `S` ile kaydet ve tanıları tekrar aç.

[Klavye testi](../../scripts/studyo-tani-klavye.py) 1360×824 ve 960×660
pencerelerde tanı satırının, ölçek alanının ve boş listenin odak
çerçevelerini denetler. Altı PNG'yi saklamak için henüz var olmayan bir
dizin ver. Parametreyi çıkarırsan görüntüler geçici dizinde kalır.

```sh
python3 scripts/studyo-tani-klavye.py build-gpu/mathot-editor --shots-dir build-gpu/tani-odak
```

## Önizleme ve bağımsız çalıştırma eşliği

#47 ile bağımsız [mathot-player](../player.c) hedefi ve eşlik kontrolü
eklendi. Aynı sahne ve 60 adımlık kaydedilmiş girdiyle (`16,666,667 ns`)
editör önizlemesi ve bağımsız çalıştırıcı karşılaştırılır; sabit adım
durumları ve `850×528` kamera, katman ve `Puan` metin çıktıları aynı
sürücüde ölçülür.

```sh
python3 scripts/studyo-eslik.py build-gpu/mathot-editor build-gpu/mathot-player
```

| Sürücü (Fedora 45 X11) | Durum farkı | En büyük kanal farkı (PAE) | Ortalama hata (MAE) |
|---|---|---|---|
| NVIDIA RTX 5070 Laptop | `0` | `1/255` (`0.00392`) | `4.66e-08` |
| llvmpipe (Mesa 26.2.8) | `0` | `1/255` (`0.00392`) | `1.01e-06` |

Kabul sınırı kanal başına en fazla `1/255` yuvarlama farkıdır. Ses
karşılaştırması ve Windows sınanmadı.

## Animasyon zaman çizelgesi kontrolü

#48 ile alt raftaki `Anim` sekmesine kare ekleme (`+ Kare`), sıralama
(`<`, `>`), süre değiştirme (`-ms`, `+ms`), kip seçimi (`Döngü`/`Tek`) ve
önizleme eklendi; #141 ile oynatma kapalıyken seçili kareyi kaldıran `Sil`
(`ANIM_DELETE`) düğmesi eklendi. Sahne kaydıyla birlikte `<sahne>.anim`
dosyasına yazılır ve yeni süreçte yeniden açılır.

```sh
python3 scripts/studyo-anim.py build-gpu/mathot-editor
```

[Animasyon testi](anim_test.c) Fedora 45 X11 Vulkan, NVIDIA GeForce
RTX 5070 (`620.85.02`), Debug `build-gpu` ile iki boyutta (`1360×824`,
`960×660`) geçti (`anim_save_ok frames=3 del=1 play_guard=1 mode=1`;
`anim_save_detail size=... frames=3 del=1 empty_reset=1 clean_dirty=1
play_guard=1 mode=1`; ayrı süreçte `anim_reload_ok frames=3
order=0,2,1 ms=150,200,100 samples=18`) ve dört PNG çıktısı bizzat
incelendi. Raf Wayland `1×`/`2×` iki boyutta `overlap=0`, efekt iki
boyutta ve ses aygıtsız yeniden açmayla, grafiksiz build `44/44` geçti.
Önceki `eecd7d7` kaydında (`git show eecd7d7:examples/studio/README.md`
ve `git show eecd7d7:docs/DURUM.md`) Release (`build-gfx-release`), başsız
Mutter 51.2 Wayland, Mesa `llvmpipe` (sanal ses) ve NVIDIA RTX 5070
(Vulkan `1.4.357`) kanıtı ile `eecd7d7` CI (`51104535552`, `8/8`)
geçmişti; yeni Debug `build-gpu` kanıtıyla ayrı tutulur. Güncel
`fd526ec` commit'i için CI `51975432038` (ASan HTTP indirme hatası
sonrası tekrar) `8/8` geçti ve #141 uzak depoda kapatıldı. Windows
fiziksel sınanmadı. 1.x C23 uyumluluğu korundu.

## Nesneye bağlı PNG sprite animasyonu · #146

`#145` **Seçenek 3** kararıyla Faz 1 kapsamında nesne kimliğine bağlı
ortak klip modeli ([studio.h](studio.h): `STUDIO_ANIM_CLIPS_MAX=16`,
`STUDIO_ANIM_CLIP_MAX_FRAMES=16`) eklendi. `StudioAnimSourceKind`
etiketli kare kaynağı şu an proje içi göreli PNG yollarını
(`STUDIO_ANIM_SRC_PNG_PATH`) destekler; `STUDIO_ANIM_SRC_ATLAS_ID`
gelecekteki `#147` Faz 2 atlas çalışması için ayrılmıştır.

`Anim` sekmesinde bir nesne seçiliyken ve oynatma kapalıyken:

- `+PNG` (`ANIM_ADD_PNG`): seçili PNG varlığını klibe yeni kare olarak ekler.
- `Bağla` (`ANIM_BIND_PNG`): seçili kareyi etkin PNG varlığına yeniden bağlar.
- `PNG>` (`ANIM_NEXT_PNG`): geçerli PNG varlıkları arasında geçiş yapar.
- `+ms` / `-ms`, `Tek` / `Döngü`, `Sil` (`ANIM_DELETE`) ve `S` ile kayıt
  mevcut zaman çizelgesiyle aynı akışı kullanır. Oynatma sırasında
  düzenleme düğmeleri gizlenir ve engellenir.

**Biçim ve geri dönüş (`mathot-anim-v2` / `mathot-anim-v1`):**
Sahnede en az bir nesneye bağlı klip varsa `<sahne>.anim` dosyası
`mathot-anim-v2` başlığıyla yazılır (`clips=<n>`,
`clip|<node_id>|<mode>|<count>`,
`cframe|<idx>|<duration_ns>|png|<rel_path>`). Sahnede hiç klip yoksa
geriye dönük uyumlu `mathot-anim-v1` yazılır; mevcut v1 dosyaları
okunmaya devam eder ([sim.c](sim.c)). Yalnız göreli `.png` yolları
kabul edilir; `..`, mutlak yol, ters eğik çizgi, `|`, `:`, sıfır süre,
yinelenen `node_id` veya bilinmeyen kaynak türü hedef yapıyı bozmadan
reddedilir. Kayıt `studio_save_bundle` atomik paketi içindedir.

```sh
python3 scripts/studyo-sprite-anim.py build-gpu/mathot-editor build-gpu/mathot-player \
  --shots-dir /tmp/mathot-146-chief-shots
```

Şef doğrulaması (Debug `build-gpu`, NVIDIA RTX 5070 Laptop, Vulkan
`1.4.357`):

- İki pencere boyutunda (`1360×824`, `960×660`) UI çakışma `0`,
  kayıt/yeniden açma, `24+24` sabit adım trace birebir eşleşme, döngü
  (`end_current=0`, `end_finished=0`), tek (`end_current=1`,
  `end_finished=1`) ve iki süreçte merkez RGBA
  `(253,0,0,255) -> (0,127,0,255)` geçti.
- `restart`/`switch`/`restore`, `v1` + `14` bozuk `v2` reddi ve atomik
  korunma, eksik kaynak tanısı ve boş klip geçti.
- 13 ekran görüntüsü incelendi; eşlik (`state_diff=0`, `PAE=257`), efekt,
  eski anim ve `44/44` CTest geçti.

**Test-only durum atamaları ve sınırlar:**
[sprite_anim_test.c](sprite_anim_test.c) içinde ilk sahne nesnelerinin
eklenmesi, başlangıç ve `Bağla` öncesi `s->selected_asset` seçimi,
kamera `home_zoom` hizalaması, `switch`/`restart` sahne/kural kurulumu
ve `s->save_fail_commit = 4` hata enjeksiyonu test-only atamalardır.
`PNG>` iki pencere boyutunda da (`1360×824`, `960×660`) görünürdü ve
`next_fallback=0` ile tamamlandı; gerçek UI eylemleri `+PNG`, `Bağla`,
`PNG>`, `+ms`, `Tek`/`Döngü`, `Sil`, `S` ve `Space` üzerinden sınanır.
`#146` kapatıldı: uygulama `2b5ac66`, biçim düzeltmesi `7b1bd57`; ilk
CI `51979774222` `7/8` (yalnız biçim sürümü farkı düzeltildi), son CI
`51980151076` `8/8` geçti. Sıradaki iş beklemede —
[#147](https://github.com/bigsidechannel/mathot/issues/147) atlas fazı
kullanıcı kapsam onayı bekler; `#96` açıktır. Fiziksel Windows
GPU/hoparlör sınanmadı. 1.x C23 uyumluluğu korundu (API İngilizce,
Doxygen Türkçe); sürüm `1.42.0` yayımlanmamış birikim olarak kaldı.

## Atlas ve kararlı kare kimlikleri (Faz 2) · #147

`#145` **Seçenek 3** kapsamında Faz 2 olarak [atlas.c](atlas.c)
eklendi (`STUDIO_ATLAS_MAX=16`, `STUDIO_ATLAS_MAX_FRAMES=256`).
`mathot-atlas-v1` JSON dosyası ızgara üst verisini (`cell_w`,
`cell_h`, `margin`, `spacing`) ve kararlı kimlikli açık bölge kare
kayıtlarını (`id`, `x`, `y`, `w`, `h`, isteğe bağlı `pivot`) doğrular;
boş `frames` dizisinden otomatik ızgara karesi üretilmez. Klipler
`mathot-anim-v2` içinde
`cframe|<idx>|<ns>|atlas|<atlas_path>|<frame_id>` satırıyla saklanır.
`studio_atlas_import` atomik kopyalama sonrası mevcut
`studio_reload_assets` ([library.c](library.c)) akışıyla kaynak PNG'yi
medya rafına (`s->media[]`) hemen yansıtır ve aktif sekme, önceki PNG
seçimi ile kararlı atlas kare kimliğini korur.

`Anim` sekmesindeki kontroller (`+Atlas`, `A.Bağla`, `Atlas>`,
`Kare>`, `Yenile`) oynatma kapalıyken görünür ve etkindir; oynatma
sırasında gizlenir ve engellenir.

```sh
SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy \
  python3 scripts/studyo-atlas-anim.py build-gpu/mathot-editor build-gpu/mathot-player \
  --shots-dir /tmp/mathot-147-atlas-shots
```

Doğrulama (Debug `build-gpu` ve grafiksiz `build`, Fedora NVIDIA GeForce
RTX 5070 Laptop, Vulkan `1.4.357`, `SDL_AUDIO_DRIVER=dummy`):

- Grafiksiz çekirdek CTest `44/44` geçti.
- İlk varsayılan Wayland atlas denemesi `VkResult 5` verdi; X11
  (`SDL_VIDEODRIVER=x11`) tekrarı `ATLAS_ANIM_ALL_OK` (`shots_count=4`)
  ile geçti: iki boyutta (`1360×824`, `960×660`) ek reload olmadan
  import sonrası `assets/sheet.png` medya rafında görünür kart olarak
  doğrulandı, oynatmada `diag_count=0` ve `filter=4` korundu,
  `atlas_btns=5 atlas_overlap=0 png_btns=3 png_overlap=0`, yeniden açma
  ve `studio_atlases_clear`/`studio_atlases_reload` kaynak temizliği
  geçti.
- `atlas_format_ok`: `10` bozuk atlas JSON reddi, bozuk reimport
  korunumu, reorder/reimport kararlı kimlik (`walk_1`) ve sekme korunumu
  (`media_immediate=1 sel_preserve=1`), ikinci atlas importunda yeni
  PNG'nin medya rafında hemen görünmesi, karma PNG+atlas v2
  kayıt/yükleme, `4` bozuk v2 atlas satırı reddi, `save_fail_commit=4`
  atomik `.anim` korunumu ve kaynak temizliği geçti.
- Eksik atlas dosyası ve eksik kare kimliği tanıları geçti.
- Taşınmış boşluk/Unicode dizinde bağımsız oyuncu `24` kare
  `trace_equal=1`: Döngü `(255,0,0,255) -> (0,255,0,255) -> (255,0,0,255)`
  ve Tek `(255,0,0,255) -> (0,255,0,255) -> (0,255,0,255)`; 4 ekran
  görüntüsü (`shots_count=4`) üretildi.
- Regresyon: X11 üzerinde `scripts/studyo-sprite-anim.py`
  (`SPRITE_ANIM_ALL_OK`) ve `44/44` çekirdek CTest geçti.

**Test-only atamalar vs gerçek UI:**
[sprite_anim_test.c](sprite_anim_test.c) içindeki `MATHOT_TEST_ATLAS=1`
yolunda ilk sahne nesnelerinin eklenmesi, kamera `home_zoom` hizalaması
ve `s->save_fail_commit = 4` test-only adımlardır (önceki
`studio_reload_assets(s)` geçici adımı kaldırıldı); `+Atlas`,
`A.Bağla`, `Atlas>`, `Kare>`, `Yenile`, `+ms`, `Tek`/`Döngü`, `Sil`,
`S` ve `Space` gerçek UI eylemleridir. CI henüz bekliyor; fiziksel
Windows GPU/hoparlör sınanmadı. 1.x C23 uyumluluğu korundu; geriye
uyumlu birikim henüz yayımlanmadığından `VERSION` `1.42.0` kaldı
(yayımda `1.43.0`).

## Harita boyama ve çarpışma kontrolü

#49 ile karo boyama aracına `Katman: Arka / Ön` ve `Fırça / Silgi`
seçimi, karo geçmişinde geri al/yinele (`Z`/`Y`), `<sahne>.tiles`
kalıcı kaydı ve oynatmada katı çarpışma karolarıyla #31 (`mt_collide_aabb2`)
temas çözümü eklendi.

```sh
python3 scripts/studyo-harita.py build-gpu/mathot-editor
```

[Harita testi](tile_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
llvmpipe ile geçti: iki katmanda boyama/silme/geri alma/yineleme,
yeni süreçte yükleme, `(7, 4)` hücre sınırının #32 (`mt_tilemap_cell_bounds`,
`[-1, 0] × [-1, 0]`) ile eşleşmesi ve oynatmada robotun katı karoya
çarparak durması (`start_x=-1.970`, `stop_x=-1.720`, `overlap=0`)
doğrulandı. Windows sınanmadı.

## Parçacık, ses ve arayüz kontrolü

#50 ile alt raftaki `Efekt` sekmesine parçacık ömrü (`100–5000 ms`),
ses seviyesi (`%0–%100`), HUD yatay/dikey hizalama (`Sol/Orta/Sağ`,
`Üst/Orta/Alt`) ve `Patlat` önizlemesi eklendi. #142 ile oynatma
kapalıyken ayarları varsayılanlara (`500 ms`, `%80`, `Sol`, `Üst`)
döndüren `Sıfırla` (`FX_RESET`) düğmesi eklendi (oynatmada gizlenir ve
engellenir). Ayarlar `<sahne>.fx` dosyasına kaydedilir ve ses aygıtı
olmadan da açılır.

```sh
python3 scripts/studyo-efekt.py build-gpu/mathot-editor
```

[Efekt testi](fx_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
llvmpipe ile geçti: `life=800 ms`, `vol=0.40`, `hud=(Sağ, Alt)` kaydı
`SDL_AUDIO_DRIVER=invalid_none` ile yeni süreçte açıldı; önizleme #33
(`mt_particles2_burst`/`step`/`stats`, 8 canlı -> 0 canlı/8 expired) ve
#34 (`mt_ui_anchor_rect`, `(954.0, 584.0)`) ile birebir eşleşti. #142
için gerçek editörde hem `960×660` hem `1360×824` boyutlarında
sıfırlama, FX düğme çakışma kontrolü ve kayıt geçti. Her kayıt standart
boyutta ayrı ses aygıtsız süreçte açıldı. `scripts/studyo-raf.py`
(2 boyut × 2 ölçek, `overlap=0`) ve 44/44 çekirdek CTest geçti. CI
bağlantısı GitHub işinde takip edilir. Fiziksel Windows GPU/hoparlör
sınanmadı. 1.x C23 kaynak uyumluluğu korundu.

## Kodsuz olay ve eylem kuralları kontrolü

### Özellikler panelinde kural sayıları

Bir nesne seçtiğinde **Kurallar** başlığı tüm sahnedeki toplamı gösterir.
**Proje** alt raftaki Kural sekmesinde düzenlenen kuralları, **Yerleşik**
ise B veya **Puan kuralı ekle** ile eklenen oturum kurallarını sayar.
**Temizle** yalnız proje kurallarını kaldırır. **S** ile kaydet veya
kapatırken onay kartından **Kaydet** seç.

![Normal ve dar pencerede kural sayacı](../../docs/editor-kural-sayaci.png)

Solda 1360×824, sağda 960×660 pencereden alınan kesitler bulunur.
Yukarıdan aşağıya eski görünüm, düzeltilmiş açılış, Oynat, hareket
ekleme, kaydedip yeniden açma, yerleşik puan ekleme, temizleme ve
tekrar kaydedip yeniden açma gösteriliyor.

### Proje kuralları

Alt raftaki **Kural** sekmesini aç. İki nesneli bir projede oyuncuyu
seç ve **+ Temas Puanı** düğmesine bas. Hedefle temas başladığında
10 puan eklenir. Temas sürerken puan artmaz. Ayrılıp tekrar dokunmak
yeni bir temas sayılır. **S** ile kaydedince kural projede kalır.
**+ Temas Sesi** için önceden bir WAV dosyası ekle.

![Temas puanı ve diğer üç proje kuralı](../../docs/editor-temas-puani.png)

Hedef, sahnedeki seçili nesne dışındaki son nesnedir. Listede kaynak
ve hedef adlarını kontrol et. Nesne veya hedef yoksa yeni temas kuralı
oluşturulmaz. Dört satırdan uzun listelerde okları veya tekerleği kullan.
**+ Hareket** yön tuşlarına, **+ Collect** (`SR_ACT_COLLECT`) temas anında hedef nesneyi adım sonunda gizleyip katı çarpışmasını kapatmaya (`restart` ve `Stop` ile geri gelir), **+ Yeniden Başlat** zamanlayıcıya bağlıdır.
Hareket satırındaki **−** ve **+** düğmeleri hızı 1 birim/sn, sahne
satırındakiler süreyi 100 ms değiştirir. Başlangıç değerleri 3 birim/sn
ve 200 ms. Örnekteki 4 birim/sn ve 800 ms için ilk satırda bir kez,
son satırda altı kez **+** düğmesine bas. Değer sıfıra veya altına
inemez. Oynat sırasında değerler görünür, düğmeler durdurunca geri gelir.

Kurallar adım başına 64 tetikleme
bütçesiyle çalışır ve sürümlü `<sahne>.rules` (`mathot-rules-v1`, FNV-1a)
dosyasına kaydedilir. Kopuk kaynak/hedef nesne, kopuk ses varlığı,
geçersiz tür ve sıfır süreli sonsuz döngü `Tanı` sekmesine raporlanır.

```sh
python3 scripts/studyo-kurallar.py build-gpu/mathot-editor
```

[Kural testi](rules_test.c) alt sınırı, oynatma sırasında bekleyen
tıklamaları ve değişen değerleri sınar. Örnek sahnedeki Sandık hedefi
ve hatalı kurallar test tarafından atanır.

Önceki kural denetimi Fedora 45 X11 üzerinde RTX 5070 Laptop ve
llvmpipe ile geçti: girdiyle hareket, `Sandık` ile temasla WAV
tetikleme (`SDL_AUDIO_DRIVER=dummy`), `600 ms` sonunda `restart` sahne
geçişi ve 3 hatalı kuralın (`Kopuk`, `Geçersiz`, `döngü`) editörü
dondurmadan raporlanması doğrulandı. Gerçek ses çıkışı ve Windows
sınanmadı.

## Kalıcı proje kaydı ve sürüm koruma kontrolü

#66 ile karo, çarpışma ve kural yan dosyaları (`.tiles`, `.rules`)
atomik `.tmp` + `rename` ile kaydedilir ve proje açılışında sahne
değiştirilmeden önce doğrulanır. Eski `mathot-scene-v1` dosyaları yan
dosya olmadan açılır; desteklenmeyen sürüm (`mathot-rules-v99`) açık
çalışmayı ve kaynağı korur; yazma hatasında mevcut proje bozulmaz ve
`.tmp` artığı kalmaz.

```sh
python3 scripts/studyo-kalici.py build-gpu/mathot-editor
```

[Kalıcılık testi](persist_test.c) Fedora 45 X11 üzerinde RTX 5070
Laptop ve llvmpipe ile geçti (`x=0.6667 score=10`, eski proje, yeni
süreç eşliği, sürüm reddi ve salt okunur yazma hatası). Windows sınanmadı.

## Boş projeden kodsuz örnek kontrolü

Boş projede [kırmızı](../../tests/fixtures/images/red.png) ve
[yeşil](../../tests/fixtures/images/green.png) test görsellerini ve
[örnek sesi](../../tests/fixtures/audio/tone.wav) kullan.

1. `red.png`, `green.png` ve `tone.wav` dosyalarını editöre bırak. G ile
   yarım birimlik ızgara hizalamasını aç.
2. Raftan kırmızıyı (−2,5, −0,5) noktasına, yeşili (0, −0,5) noktasına
   sürükle. Özellikler panelinde adlarını Oyuncu ve Hedef yap. İki
   görselin de Ölçek X değerini 1 yap. Yükseklik zaten 1.
3. 3 ile çarpışma aracını seç. Hedefin sağında (1,5, −0,5) noktasına
   tıkla. 1 ile seçim aracına dön. Ağaçtan Oyuncu nesnesini seç.
4. Kural sekmesinden sırasıyla hareket, temas sesi, temas puanı ve yeniden
   başlatma ekle. Hızı 4 birim/sn, süreyi 800 ms yap. S ile kaydet,
   Oynat düğmesine ve sağ oka bas. Durdurunca tasarım konumunu denetle.
5. Pencereyi kapat. `project.mtproj` dosyasını yeniden açıp oynat.

```sh
python3 scripts/studyo-ornek.py build-gpu/mathot-editor
```

[Denetim](../../scripts/studyo-ornek.py) 1360×824 ve 960×660 pencerelerde
oluşturulan projeleri dosya dosya karşılaştırır. İki projeyi de yeni
süreçte açar. Durdurma sonrasında sahneyi, kuralları ve engeli kontrol
eder. Fedora 45 X11 Release, llvmpipe ve sanal sesle iki boyut geçti.
Windows 10 sanal makinesinde 1360×824 ile iki hızın yeniden açma ve
oynatma denetimleri geçti. [Teslim kaydı](../../docs/DURUM.md) ilgili
commit ve platform sınırlarını içerir.

## Bağımsız oyun paketi kontrolü

#54 ile [paketleyici](../../scripts/oyun-paketle.py) bir kullanıcı
projesini Linux (`.tar.gz` + `oyna.sh`) ve Windows (`.zip` + `oyna.bat`
+ `SDL3.dll`) için bağımsız arşive dönüştürür; [mathot-player](../player.c)
`--project <dizin>` kipiyle projeyi kaynak ağacı ve editör olmadan
çalıştırır. Her pakette `VERSION.txt`, `LICENSES/third_party.md`,
`editor-data/`, `project/` ve `.sha256` bulunur; eksik bağımlılıkta
kullanıcıya Türkçe düzeltme mesajı verilir.

```sh
python3 scripts/studyo-paket.py build-gpu/mathot-editor build-gpu/mathot-player \
  --win-player build-windows-gpu/cross/mathot-player.exe \
  --win-sdl-dll build-windows-gpu/SDL3-3.4.22/lib/x64/SDL3.dll
```

[Paket kontrolü](../../scripts/studyo-paket.py) Fedora 45 X11 üzerinde
RTX 5070 Laptop ve llvmpipe ile geçti (`PLAYER_PROJECT_OK nodes=2
rules=4 frames=5 score=0 missing_dep_rc=3`, Windows `.zip` içeriği ve
`.sha256` doğrulandı). Fiziksel Windows GPU makinesi sınanmadı; Windows
temiz sistem çalıştırması `.github/workflows/windows-gpu.yml` içindeki
`windows-2022` (llvmpipe) akışıyla doğrulanır.

## Otomatik kayıt, kurtarma ve eski proje geçişi kontrolü

#55 ile proje açıkken yapılan her düzenleme `<sahne>.autosave` olarak
atomik kaydedilir; normal kayıt sonrası otomatik kayıt temizlenir.
Kaydetme sırasında yarım bırakılan `.tmp` dosyaları asıl sahneyi
bozmaz; yeni süreçte proje veya sahne açıldığında son geçerli sürüm
yüklenir ve #131 ile tuvalin alt kenarında `[!] Otomatik kayıt bulundu`
şeridi üzerinden tıklanabilir `Kurtar` / `Yoksay` seçimi sunulur.
Kurtarma işlemi `Ctrl+Z`/`Ctrl+Y` geçmişine yazılır, oynatma sırasında
şerit gizlenip engellenir ve kurtarma anında bozulmuş `.autosave`
mevcut sahneyi korur.

```sh
python3 scripts/studyo-kurtarma.py build-gpu/mathot-editor
```

[Kurtarma testi](recovery_test.c) Fedora 45 X11 üzerinde RTX 5070
Laptop ve llvmpipe ile `1360×824` ve `960×660` pencerelerde geçti
(`discard=(0.00,0.00)`, `apply=(4.25,-1.50)`, `ui=1`, `compact=1`,
`corrupt_guard=1`, `reopen=1`, `rollback=1.28.0`). Windows
sınanmadı.

## Editör performans kontrolü

#56 ile [performans testi](perf_test.c) ve
[ölçüm betiği](../../scripts/studyo-performans.py) küçük (`8` nesne) ve
büyük (`256` nesne) sahnelerde açılış, seçim, kaydetme, 60 kare
`p50`/`p95` ve bellek (`RSS`/`WorkingSet`) değerlerini önceden
tanımlanan sınırlarla karşılaştırır.

```sh
python3 scripts/studyo-performans.py build-gpu/mathot-editor
```

Ayrıntılı tablo ve sınırlar [PERFORMANS.md](../../docs/PERFORMANS.md)
içindedir. Windows 2022 yazılım sürücüsü (llvmpipe) ölçümü
`.github/workflows/windows-gpu.yml` akışında yürütülür; fiziksel
Windows GPU sınanmadı.

## Temiz kurulumdan editör teslim kontrolü

#67 ile Linux ([paketle-uygulamalar.sh](../../scripts/paketle-uygulamalar.sh))
ve Windows ([paketle-windows-editor.py](../../scripts/paketle-windows-editor.py))
hazır editör arşivi SDK başlıkları ve GPU testlerinden ayrı üretilir;
`VERSION.txt`, `LICENSES/third_party.md`, `editor-data/` ve platform
başlatıcısı (`editor.sh` / `editor.bat`) içerir.

```sh
python3 scripts/studyo-teslim.py build-gpu \
  --win-cross-dir build-windows-gpu/cross \
  --win-sdl-dll build-windows-gpu/SDL3-3.4.22/lib/x64/SDL3.dll
```

[Teslim kontrolü](../../scripts/studyo-teslim.py) Fedora 45 üzerinde
NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile geçti: temiz dizinde
`ldd` bağımlılık ve lisans denetimi, `#53` örneğini oluşturma,
kaydetme, kapatıp yeni süreçte açıp oynatma (`nocode=matched`) ve iki
ekran ölçeği (`1×` ve `2×`, `two_scales=ok`, görseller:
[1360×824](../../docs/editor.png) ve
[960×660](../../docs/editor-compact.png)) doğrulandı. `#152` ile aynı
betik tek boş projeden iki pencere boyutunda (`1360×824`, `960×660`)
yeni sahne, aynı sahnede PNG ve kararlı ID Atlas animasyon klipleri,
WAV ve kurallar kurup ayrı süreçte yeniden açma + gerçek `File`/`Tools`
`Package Game` dışa aktarma, boşluk/Unicode dizine taşınmış paketi
kaynak proje olmadan `oyna.sh` ile oynatıp tek koşuda 24 kare
animasyon/kural/ses eşliği (`audio_stream=1`, `audio_fires=1`, `score=10`)
ile görünür piksel kanıtını ve 5 eksik kaynak + atomik kayıt hatası
korumalarını da doğrular (`DELIVERY_BUILD_OK ... tab=rules
rules_hits_ok=1 clipped=0`, `DELIVERY_INTEGRATED_OK`, `integrated=ok`;
isteğe bağlı `--shots-dir` ile en fazla 4 kabul PNG'si üretir; `#154`
kural satırı kırpma regresyonu `studyo-kurallar.py` ile iki boyutta
`--shots-dir` üzerinden 2 gerçek `Rules` PNG'siyle de sınanabilir). Windows
temiz kurulum akışı `.github/workflows/windows-gpu.yml` (`windows-2022`
Mesa llvmpipe) ile doğrulanır; fiziksel Windows GPU ve Windows `2×`
ölçek sınanmadı.

## Panel düzeni, saklama ve sıfırlama kontrolü

#68 ile sol ağaç, sağ özellikler, orta sahne ve alt raf panelleri iki
boyutta yeniden düzenlenebilir, `mathot-layout-v1` biçiminde atomik
saklanır ve yeniden başlatmada yüklenir; daraltmada seçili nesne ve
odak korunur, pencere dışına taşan veya bozuk düzen `F8` ile tek
işlemde erişilebilir varsayılana döner.

```sh
python3 scripts/studyo-duzen.py build-gpu/mathot-editor
```

[Düzen testi](layout_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
Mesa llvmpipe ile geçti (`lw=260 rw=310 vw=790 vh=530 sel=2 focus=1`,
`960×660` taşma ve bozuk dosyada `F8` ile `vw=519 vh=364` varsayılana
dönüş). Windows sınanmadı.

## Klavye erişimi ve ekran ölçeklendirme kontrolü

`Tab` ve `↓` listelenen satırları yukarıdan aşağıya izler. `Shift+Tab` ve
`↑` ters yönde ilerler. Listenin sonunda başa, başında sona geçilir.
Seçili satır panelin dışındaysa panel o satıra kayar. Filtre yokken
kapatılan dalların çocukları atlanır. Filtre varken eşleşen çocuklar
listelenir ve `Enter` ilk sonucu seçer.

Önce bir nesne seç. `Ctrl+↓` veya `Ctrl+↑` ile gruba yeni bir nesne ekle.
Grup üyesine geri dönmek onu gruptan çıkarmaz. Gizli veya kilitli nesneler
ve bu durumdaki katmanlar gruba alınmaz. `Ctrl+A` listeden aynı kuralla
seçer. `Alt+L` ile sola hizala, `Z` ile tek adımda geri al. `Y` aynı
hizalamayı yineler. Geri aldıktan sonra `Alt+R` sağa hizalar ve eski
yineleme dalını kapatır. `S` ile kaydedilen grup yeniden açılışta korunur.

#69 ile fare kullanmadan `Down`/`Up`/`Tab` ile nesne seçme, `F2` ile
yeniden adlandırma, `F3` ile sayısal özellik düzenleme, `Z` ile geri
alma ve `S` ile kaydetme desteklenir; her adımda yüksek kontrastlı odak
çerçevesi görünür kalır ve eksik varlıklar renkten bağımsız `! Eksik`
işaretiyle gösterilir.

```sh
python3 scripts/studyo-erisim.py build-gpu/mathot-editor
python3 scripts/studyo-klavye.py build-gpu/mathot-editor
```

[`editor.keyboard`](../../scripts/studyo-klavye.py) aynı 24 nesneli
sahneyi 1360×824 ve 960×660 boyutlarında kurar. [26 adımlık
deney](keyboard_test.c) her karede seçili kimliği, odak çerçevesinin
satırla çakışmasını, grup sırasını ve nesne konumlarını denetler. İki
yeni süreç kaydedilen sahneleri açar ve son seçimi doğrular. Deney için
grafik, dosya, örnekler ve `MATHOT_GPU_TESTS` seçeneklerini aç.

[Erişilebilirlik testi](a11y_test.c) Fedora 45 Wayland (geçici Mutter
oturumu) üzerinde RTX 5070 Laptop ve Mesa llvmpipe ile `%100`
(`1360×824`) ve `%200` (`2720×1648`) ölçeklerinde geçti (`name=Şehir_Öncü`,
`focus=212×30`, `non_color_err=1`, `hits=42`). Windows sınanmadı.

## Çoklu seçim ve hizalama kontrolü

Proje sahnesini **S** ile kaydettiğinde editör, birincil nesneyi ve
çoklu seçim sırasını sahne yanındaki `.selection` dosyasına yazar.
Seçim değişikliği tek başına kaydetme uyarısı oluşturmaz. Sahneyi veya
projeyi yeniden açtığında son kayıt geçerlidir. Eski projeler ek dosya
gerektirmez. [Biçim ve hata davranışı](../../docs/kararlar/002-secim.md).

[Çizim sırası deneyi](../../scripts/studyo-zorder-hizala.py) iki pencere
boyutunda kaydeder, editörü kapatır ve yeni süreçte seçim kimlikleri ile
çizim sırasını ayrı ayrı karşılaştırır. [Kabul komutları](../../docs/KABUL_KRITERLERI.md).

#70 ile kaydırılmış ve yakınlaştırılmış kamerada kutuyla çoklu seçim,
seçime ekleme/çıkarma, kilitli ve gizli nesnelerin seçim/taşıma/hizalama
dışında tutulması, hizalama ve grup taşımanın tek geçmiş adımı olarak
geri alınıp yinelenmesi desteklenir.

```sh
python3 scripts/studyo-coklu.py build-gpu/mathot-editor
```

[Çoklu seçim testi](multi_test.c) Fedora 45 X11 üzerinde RTX 5070
Laptop ve Mesa llvmpipe ile geçti (`count=3`, `ids=1..5`, `parent=2->1`,
`x=0.25`, `gap=1.00`, `locked_x=0.50`, `hidden_x=0.50`). Windows
sınanmadı.

## Paylaşılan nesne grupları (Prefab) ve iki sahne kontrolü

#71 ile paylaşılan nesne grupları `prefabs/<ad>.mtprefab`
(`mathot-prefab-v1`) ve sahne örnek referansları `<sahne>.prefabs`
(`mathot-prefab-refs-v1`) biçiminde saklanır (karar:
[MIMARI.md](../../docs/MIMARI.md)). Kaynak prefab değiştiğinde
`override_mask` içindeki yerel farklılıklar korunur; kopuk prefab ve
prefab döngüsü (`A -> B -> A`) `Tanı` sekmesine kaynak kimliğiyle
düşer.

```sh
python3 scripts/studyo-prefab.py build-gpu/mathot-editor
```

[Prefab testi](prefab_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
Mesa llvmpipe ile geçti (`errs=2 diag0=10 diag1=11`, yeni süreçte
Sahne 1 `scale=1.50` ve Sahne 2 yerel `scale=2.50`, ortak
`asset=sprites/goal.png`). Windows sınanmadı.

## Varlık bağımlılık denetimi ve ikinci sistem taşıma kontrolü

#72 ile [varlik-denetle.py](../../scripts/varlik-denetle.py) bir
projedeki kullanılan, eksik, yinelenen (SHA-256), kullanılmayan
varlıkları ve büyük/küçük harf çakışmalarını silme yapmadan bağımlı
sahneleriyle listeler; `--repair` ve `--remap` ile sahne/kural
yollarını atomik onarır.

```sh
python3 scripts/studyo-varlik-denetimi.py build-gpu/mathot-editor
```

[Varlık denetim testi](../../scripts/studyo-varlik-denetimi.py) Fedora
45 X11 üzerinde RTX 5070 Laptop ve Mesa llvmpipe ile geçti
(`before=(missing=1,dup=1,unused=2,case=2)`, `after=(missing=0,case=0)`,
onarım sonrası yeni süreçte `audio=1`). İkinci işletim sistemi (Windows
Server 2022, Mesa llvmpipe) doğrulaması `.github/workflows/windows-gpu.yml`
akışında çalışır; fiziksel Windows GPU ve gerçek ses çıkışı sınanmadı.

## İki sahneli örnek rehberi ve dış kullanıcı doğrulama hazırlığı (#73)

Yeni bir kullanıcının yalnız bu rehberle menü (`scenes/main.mtscene`),
bölüm (`scenes/level2.mtscene`), kayıt ve yeniden başlatma içeren iki
sahneli örneği üretmesi için adımlar:

1. `./editor.sh` (veya Windows'ta `editor.bat`) ile editörü aç, `Yeni`
   düğmesiyle boş bir klasörde proje oluştur.
2. İki görsel (`PNG`) ve bir ses (`WAV`) dosyasını pencereye sürükle;
   `assets/` altına kopyalandığını alt raftan doğrula.
3. `scenes/main.mtscene` içinde başlangıç nesnelerini yerleştir, `Kural`
   sekmesinde hareket, hedefe temasla ses/puan ve yeniden başlatma/sahne
   geçişi kurallarını ekle, `S` ile kaydet.
4. İkinci sahneyi (`scenes/level2.mtscene`) oluşturup kaydet;
   `python3 scripts/varlik-denetle.py <proje>` ile eksik veya harf
   uyuşmazlığı olmadığını doğrula.
5. `python3 scripts/oyun-paketle.py` ile Linux ve Windows paketlerini
   üretip temiz dizinde `./oyna.sh` ve `oyna.bat` ile çalıştır.

Önceden belirlenen başarı ölçütleri (dış kullanıcı oturumu için):
- Toplam tamamlama süresi `<= 45 dakika`.
- Kritik veri kaybı veya çökme `0`.
- Geliştirici müdahalesi gerektiren engel sayısı `<= 2`.

Teknik hazırlık duman testi (`scripts/studyo-iki-sahne.py`) Fedora 45
X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile geçti; gerçek
**dış kullanıcı denemesi** henüz yapılmadığı için #73 ve önkoşulu #73
olan #74–#83 açık bırakıldı.

## Proje değişikliği karşılaştırma ve birleştirme kontrolü

#74 ile [sahne-birlestir.py](../../scripts/sahne-birlestir.py) iki sahne
kopyasını kimlikle karşılaştırır, ayrı nesnelerdeki değişiklikleri
birleştirir, aynı alandaki çakışmaları yan yana (`base`, `left`, `right`)
gösterir, silme/düzenleme çakışmasında seçimi kullanıcıya (`--choose`)
bırakır ve iptalde özgün dosyalara dokunmaz.

```sh
python3 scripts/studyo-birlestir.py build-gpu/mathot-editor
```

[Birleştirme testi](../../scripts/studyo-birlestir.py) Fedora 45 X11
üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile geçti
(`changed=[1,2,3,4]`, `field_conflict=(4.0 vs 5.0)`, `keep=4`, `del=3`,
`cancel_bytes=unchanged`, birleşik sahneler yeni süreçte editörde
açıldı). Windows sınanmadı.

## Kalabalık sahnede katman ve seçim kontrolü

#75 ile 1000 nesneli sahnede ad ve etiketle arama, kilitli katmanda
taşıma/silme engeli, tek katman (`solo`) ve önceki görünürlüğe dönüş,
örtüşen nesneleri sırayla seçme ve `<sahne>.layers` (`mathot-layers-v1`)
kalıcı katman kaydı desteklenir.

```sh
python3 scripts/studyo-katman.py build-gpu/mathot-editor
```

[Katman testi](layers_test.c) Fedora 45 X11 üzerinde RTX 5070 Laptop ve
Mesa llvmpipe ile geçti (`count=1000`, `search=777`, `locked_guard=1`,
`solo=ok`, `overlap=1,2,3,1`, yeni süreçte `order=0,1,2`, `locks=1,0,0`,
`vis=1,1,0`). Windows sınanmadı.

## Görsel atlası yeniden içe aktarma kontrolü

#76 ile [atlas-aktar.py](../../scripts/atlas-aktar.py) PNG atlasını
ızgara + kenar boşluğu (`margin`, `spacing`) ile dilimler, kare başına
dönme merkezi (`pivot`) tutar, yeniden sıralamada animasyon klibi kare
kimliklerini korur, silinen kareye bağlı klipleri listeler ve hatalı
aktarımda yedekten önceki görüntüyü geri yükler.

```sh
python3 scripts/studyo-atlas.py
```

[Atlas testi](../../scripts/studyo-atlas.py) Fedora 45 üzerinde geçti
(`grid=32x32+m2s4`, `reorder=yurume[2,1]`, `broken=ziplama[jump_0]`,
`bad_rollback=sha_match`). Windows sınanmadı.

## Bölüm kamerası ve sinematik geçiş kontrolü

#77 ile [kamera testi](camera_test.c) ve
[studyo-kamera.py](../../scripts/studyo-kamera.py) takip hedefi + ölü
bölge, harita kenar sınırlaması, iki kamera arası süreli geçiş, geçişi
yarıda kesince kontrolün oyuncuya dönmesi ve `16:9` ile `4:3` en boy
oranlarında hedefin görünür kalmasını doğrular.

```sh
python3 scripts/studyo-kamera.py build-gpu/mathot-editor
```

Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti (`deadzone=(0,0)->(2,1)`, `clamp=(4.0,3.5)`, `blend=(3.0,1.0)`,
`abort=(-2.0,0.5)`, `aspects=16:9+4:3`). Windows sınanmadı.

## Kural çalışmasını adım adım izleme kontrolü

#78 ile [kural izleme testi](rule_debug_test.c) ve
[studyo-kural-izle.py](../../scripts/studyo-kural-izle.py) seçilen
olayda duraklatmayı, tetikleyen nesne ve koşul değerini, tek eylemle
değişen alan vurgusunu (`score:0->10`), olay zincirinin kök kaynağına
kadar izlenmesini (`7->8->9`) ve izleme açık/kapalı determinizm
eşliğini doğrular.

```sh
python3 scripts/studyo-kural-izle.py build-gpu/mathot-editor
```

Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti (`parity_x=3.00`, `score=10`, `cond_dist=0.20`). Windows
sınanmadı.

## Ses grupları, ducking ve bölüm geçişi kontrolü

#79 ile [ses grubu testi](audio_group_test.c) ve
[studyo-ses-grup.py](../../scripts/studyo-ses-grup.py) müzik/efekt ayrı
gruplarını, tek grup solo dinlemeyi (`solo_sfx=0.90`), diyalog sırasında
müzik azaltmayı (`duck_music=0.20->0.80`) ve bölüm geçişinde eski
seslerin sonlandırılmasını (`transition_voices=0`) sessiz aygıt
(`SDL_AUDIO_DRIVER=invalid_none`, `device_ready=0`) ve sanal çıkış
(`SDL_AUDIO_DRIVER=dummy`, `device_ready=1`) ile ayrı doğrular.

```sh
python3 scripts/studyo-ses-grup.py build-gpu/mathot-editor
```

Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Fiziksel hoparlör çıkışı ve Windows sınanmadı.

## Çoklu dil ve ekran arayüz kontrolü

#80 ile [dil/arayüz testi](i18n_ui_test.c) ve
[studyo-dil-arayuz.py](../../scripts/studyo-dil-arayuz.py) anahtar
üzerinden iki dil (`tr=Oyna`, `en=Play`), eksik çeviri ekran/anahtar
bildirimi (`screen=AnaMenu key=menu.credits lang=en`), uzun metin taşma
işaretlemesi (`351>124 px`), kumanda odağının baştan sona dolaşması
(`0..3->0`) ve yazı ölçeğinde (`1.0× -> 1.5×`, `34 -> 51 px`) düğme
sınırlarını doğrular.

```sh
python3 scripts/studyo-dil-arayuz.py build-gpu/mathot-editor
```

Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti. Fiziksel oyun kumandası ve Windows sınanmadı.

## Büyük harita görünürlük ve yükleme ölçümü

#81 ile [harita ölçüm testi](map_perf_test.c) ve
[studyo-harita-olcum.py](../../scripts/studyo-harita-olcum.py) küçük
(`32×32`) ve büyük (`256×256`) haritalarda sabit 60 adımlı kamera
rotasında `mt_tilemap_visible_bounds` ile kare `p95` süresini, `32×32`
bölge sınırlarında kayıp/çift karo sayısını (`missing=0 dup=0`), geri
dönüşte bellek düşüşünü (`262144 -> 4096 bayt`) ve bütçe aşımında en
pahalı işlemi (`top_op`) ölçer.

```sh
python3 scripts/studyo-harita-olcum.py build-gpu/mathot-editor
```

Fedora 45 X11 üzerinde NVIDIA RTX 5070 Laptop ve Mesa llvmpipe ile
geçti (`small_p95=0.0003 ms`, `large_p95=0.0003 ms`). Windows sınanmadı.

## Oyun güncellemesi ve eski kayıt doğrulama kontrolü

#82 ile [studyo-guncelleme.py](../../scripts/studyo-guncelleme.py)
önceki sürüm (`v1`) biçiminde 3 farklı ilerleme kaydı (bölüm, puan,
envanter) üretir, yeni pakette eşliğini doğrular, bozuk kaydı sağlam
kayıtlardan ayırır (`valid=3 corrupted=1`), yarım kalan geçişten `.bak`
yedeğiyle SHA-256 eşleşmesiyle döner ve eski sürüm okuyucunun özgün
kayıtları açtığını doğrular.

```sh
python3 scripts/studyo-guncelleme.py
```

Fedora 45 Linux üzerinde geçti (`os=Linux slots=3 valid=3 corrupted=1
rollback=sha_match legacy_reopen=3`); Windows Server 2022 doğrulaması
`.github/workflows/windows-gpu.yml` akışında yürütülür.

## Yayımlanan oyundan gelen hatayı yeniden üretme kontrolü

#83 ile [hata-tekrar.py](../../scripts/hata-tekrar.py) ve
[studyo-hata-tekrar.py](../../scripts/studyo-hata-tekrar.py) kullanıcı
onaylı (`consent=True`) kısa girdi kaydı almayı, paylaşmadan önce
kişisel yol ve e-posta/not metinlerini ayıklamayı, oynatmadan önce
sürüm/varlık uyuşmazlıklarını bildirmeyi, ilk farklı kare ve nesneyi
(`step=4, node=1`) bulmayı ve en küçük tekrarı (`5` adım) otomatik
gerileme testine dönüştürmeyi doğrular.

```sh
python3 scripts/studyo-hata-tekrar.py
```

Fedora 45 Linux üzerinde geçti (`consent=enforced`, `pii=redacted`,
`mismatch=2`, `div=(step=4,node=1)`, `minimal_steps=5`). Windows
sınanmadı.

## Obsidian Dark tasarım sistemi, kabuk ve Content Drawer (#148 / #149 / #150)

Editör arayüzü tek merkezi `StudioTheme` yapısını ([theme.h](theme.h),
[theme.c](theme.c), [UI_TASARIM_SISTEMI.md](../../docs/UI_TASARIM_SISTEMI.md))
kullanır. `#149` Adım 2 (`33c1e70`, CI `52023362263` `8/8`) ile çift üst
şerit kaldırıldı; `#150` Adım 3 ile alt panel ve durum çubuğu tamamlandı:

- **Tek üst sıra**: Proje açma ve oluşturma `File` menüsünde. Kaydetme,
  geri alma, yineleme, araçlar, oynatma, sahne, `Snap` ve arka plan aynı sırada.
- **Tuval**: Dönüşüm, hız, yakınlaştırma, gizmo ve ızgara tek grupta.
  Açılışta ve `F8` sonrasında alt panel katlıdır. Etkin sekmeye tıklamak
  paneli katlar. Çizim sırası Inspector kapalıyken Outliner'a geçer.
- **Outliner ve Inspector**: Outliner gerçek ağaç dal çizgileri,
  açma/kapama oku (`TREE_TOGGLE`), arama, `focus_tint` + `2 px` sol çizgi
  seçimi ve işlevli kilit/görünürlük ikonları sunar. Inspector 4 açılır
  kapanır kart (`Transform`, `Sprite`, `Animation`, `Rules`), eksen
  renkleri (`X` kırmızı, `Y` yeşil, `Rotation` mavi) ve dar/takaslı
  paneller için dikey kaydırma (`INSPECTOR_SCROLL` + fare tekerleği) içerir.
- **Alt panel (`Content Drawer` | `Console`) ve sade Status Bar**: Alt
  panel başlığında gerçek iki sekme (`Content Drawer` ve `Console`; `F11`
  ve `F7` mevcut davranışı korur) yer alır. `Content Drawer` 2 sütunludur:
  solda 6 kategori (`All`, `Sprites`, `Audio`, `Animations`, `Effects`,
  `Rules`) ve gerçek proje/yerleşik klasör ağacı (`All Folders`, `assets/`
  alt klasörleri, `sprites/`, daraltma/genişletme ve kaydırma), sağda
  arama kutusu ve düzenli çok satırlı kart ızgarası (kategori/klasör
  filtreleme, kaydırma, seçim, WAV önizleme ve sürükle-bırak). `Animations`
  tüm PNG/Atlas düğmelerini iki boyutta da (`1360×824` ve `960×660`)
  duyarlı akış ve iç kaydırmayla çakışmasız sunar. `Console` sekmesi
  `Output` ve `Diagnostics` (`DIAG_JUMP`) görünümlerini birleştirir.
  Sade `Status Bar` solda bağlamsal ipucu/seçim, sağda kamera/fare
  koordinat ve yakınlaştırma/ızgara özetini gösterir.

```sh
./build-gpu/mathot-editor --test-shell
./build-gpu/mathot-editor --test-shell-compact
./build-gpu/mathot-editor --test-theme
./build-gpu/mathot-editor --test-theme-compact
python3 scripts/studyo-cekmece.py build-gpu/mathot-editor --shots-dir /tmp/mathot-150-shots
```

## Seçme, çoğaltma, silme, koruma ve Snap/ızgara ergonomisi (#151)

`#150` (`2c97667`, CI `52025466484` `8/8`) üzerine açık `#151`
kapsamında [ergonomy_test.c](ergonomy_test.c) ve
[studyo-ergonomi.py](../../scripts/studyo-ergonomi.py) eklendi:
- Gerçek Outliner ve Viewport seçimi, `Ctrl+D`, `Edit` menüsü
  `Duplicate`/`Delete Object`, Inspector `Copy`/`Delete` ve `Delete`
  tuşu;
- Düğüm kilidi, katman kilidi ve oynatma koruması;
- Snap açık/kapalı, `0.25/0.5/1/2` ızgara adımları, negatif ve off-grid
  başlangıç konumlarında nudge ve sürükleme;
- Çoklu göreli düzen (`Ctrl+A` + `Shift+Right`), üst/çocuk silme ve geri
  alma, kimlik/asset/rotation/scale eşliği, tek adım undo/redo, redo dalı
  iptali ve yeni süreçte kaydet/aç (`--test-ergonomy-reopen`).

Başlangıç sahne düğümleri (`ParentA`, `ChildB`, `LayerLockedC`), kilitli
katman ataması (`s->layers[0]`, `s->node_meta[0]`) ve `s->saved_hash`
test-only kurulumdur ve kodda `TEST-ONLY` yorumuyla işaretlidir.

```sh
python3 scripts/studyo-ergonomi.py build-gpu/mathot-editor --shots-dir /tmp/mathot-151-shots
```

## Etkileşimli 2D Gizmo ve Camera Bounds (#159)

`#159` Aşama 1 (`1.44.0` aday birikimi) kapsamında
[gizmo.h](gizmo.h), [gizmo.c](gizmo.c), [gizmo_test.c](gizmo_test.c) ve
[studyo-gizmo.py](../../scripts/studyo-gizmo.py) eklendi:
- `W` **Move**: kırmızı `X` ve yeşil `Y` eksen okları ile merkez serbest
  taşıma; Snap açıkken yalnız hareket eden eksen snaplenir, sabit
  off-grid eksen korunur.
- `E` **Rotate**: mavi döndürme halkası, açı yayı, `15°` snap ve canlı
  açı rozeti.
- `R` **Scale**: yerel dönüşe hizalı `X`/`Y` ölçek tutamaçları ve 4
  orantılı köşe tutamacı (`0.1..1000.0` sınır koruması).
- Her işlem tam tek atomik undo/redo kaydı üretir; no-op geçmişe
  yazılmaz, `Esc` ve sağ tık sürüklemeyi geri alır. Düğüm/katman kilidi,
  `Play`, `hide_gizmo`, `Tile`/`Collision` aracı ve `Shift`/`Alt`/UI
  öncelikleri korunur. Parent ile alt düğümler ve çoklu seçim birlikte
  dönüşür; prefab örneklerinde `PREFAB_OVR_POS` / `PREFAB_OVR_SCALE`
  işaretlenir.
- **Camera Bounds** (`View -> Camera Bounds`): gerçek `mathot-player`
  kamerasının (`960×600`, `zoom=60`, `16×10` dünya birimi, oran `1.6`)
  sınırlarını yalnız düzenleme kipinde viewport kırpmasıyla gösterir.
- Güncellenen kısayollar: `Export Manifest` -> `Ctrl+E`, `+15°`
  döndürme -> `Ctrl+R` (`Shift+R`, `Alt+R`, `Ctrl+Shift+R` korundu).

```sh
python3 scripts/studyo-gizmo.py build-gpu/mathot-editor --shots-dir /tmp/mathot-159-shots
```

## Panel ayırıcıları ve temiz Content Drawer (#160)

`#160` (`1.44.0` aday birikimi) kapsamında üç panel ayırıcısı için
güvenli min/max sınırları (`STUDIO_LEFT_MIN_W=152`,
`STUDIO_RIGHT_MIN_W=204`, `STUDIO_BOTTOM_MIN_H=154`,
`STUDIO_VIEWPORT_MIN_W=320`, `STUDIO_VIEWPORT_MIN_H=180`,
`STUDIO_BOTTOM_MIN_W=608`), `EW`/`NS` sistem imleçleri, atomik `wbx`
`console=0/1` düzen kaydı, `NaN`/`Inf`/negatif/dizin reddi,
küçültme/geri yüklemede tercih korunumu ve `assets/editor/` bayt-bayt
dahili kopya ayrımı eklendi. Gerçek SDL kabul testi iki boyutta
(`1360×824`, `960×660`) [layout_test.c](layout_test.c) içindeki
`--test-panels-160` ve `--test-panels-160-compact` girişleriyle
[studyo-ayirici.py](../../scripts/studyo-ayirici.py) üzerinden
çalıştırılır (`PANELS_160_OK ... clipped=0 overlap=0`).

```sh
python3 scripts/studyo-ayirici.py build-gpu/mathot-editor
```

## 7 sayfalı Obsidian Dark çalışma tezgahı ve canlı C23 SDK

Alt çekmecedeki `Effects -> Systems` görünümü 7 sayfalık bir çalışma tezgahı
sunar (tema belirteçleri dışında ham hex kullanmaz):
- **Input:** büyük/küçük harf ve `_` duyarsız girdi eylem haritası, canlı tuş
  yeniden atama ve analog ölü bölge (`deadzone`) ayarı.
- **HUD:** anchor seçimi, `bind:score` veri bağı, düzenleme kipi önizlemesi ve
  oyun içi tıklanabilir/odaklanabilir (`Tab`/`Enter`/fare) widget yönetimi.
- **Audio:** 4 kanal (`Master`/`Music`/`SFX`/`UI`) ses seviyesi, mute/solo,
  fade ve 2D uzamsal stereo pan testi.
- **Cam:** hedef takibi, yumuşatma (`damping`), sınırlar, sarsıntı,
  `pixel-perfect` tam sayı ölçek (`MT_FILTER_NEAREST`) ve paralaks temizleme.
- **AI/Feel:** fizik materyali (`Default`/`Ice`/`Bouncy`/`Sticky`),
  `coyote time`/`jump buffer`, A* yol bulma, 2D FK iskelet ekleme ve hızlı
  kayıt/yükleme (`F5`/`F6`).
- **C23:** harici bağımsız [mathot_sdk2d.h](mathot_sdk2d.h) şablonunu
  `scripts/game_module.c` olarak başlatma, `SDL_CreateProcessWithProperties`
  ile derleme ve aynı `.so`/`.dll` yolundan `dlopen` önbelleğini aşan canlı
  durum korumalı yeniden yükleme (`STUDIO_C23_SDK_OK`).
- **Debug:** duraklatma, kare-kare ilerletme (`step-frame`), görsel röntgen
  katmanları ve 32 örnekli canlı kare süresi çubuk grafiği (`p50`/`p95`).

Sistem düzeyindeki tüm değişiklikler 32 adımlı `StudioSysSnap` Undo/Redo
yığınında tutulur; `Play` başlangıcında tam yedek alınıp `Stop` ile geri
yüklenir (`STUDIO_UNDO_RESTORE_OK`). Bağımsız tek dosya paketleme ve oynatma
için:

```sh
./mathot-editor --pack-pak /yol/proje /yol/game.pak
./mathot-player --pak /yol/game.pak
```

`mathot-player` yanında `game.pak` bulunduğunda ek argüman gerektirmeden
arşivi doğrudan açar; bozuk payload veya yol geçişi (`..`) içeren arşivler
FNV-1a doğrulamasıyla Türkçe hata verip reddedilir (`STUDIO_PAK_SECURITY_OK`).

## Gerçek GPU 2D ışık haritası ve post-process (Dalga 1 · D1.2)

- 2D ışıklandırma açıldığında editör ve bağımsız `mathot-player` artık
  prosedürel 64×64 radyal ışık dokusunu `MtRenderTarget` ışık haritasına
  `MT_BLEND_ADDITIVE` ile toplar ve sahne üzerine tek bir
  `MT_BLEND_MULTIPLY` geçişiyle bindirir.
- `GPU FX` (`mt_renderer_post_process`) artık eski tek-renk test efekti
  yerine gömülü `post2d.frag` gölgelendiricisini (`Vignette`, `Sunset`,
  `Night`, `Sepia`, `Noir`, `Bloom`, `CRT`) editörde yalnız sahne
  görünümüne, `mathot-player` içinde tam ekrana uygular.
- GPU doğrulama girişi: `./mathot-editor --test-lighting-gpu`.

## Tek-sayfa GPU atlas UV ve etkileşimli ızgara dilimleyici (#76 · D1.3)

- `StudioAtlas` artık kaynak PNG'yi tek GPU dokusu (`sheet_texture`)
  olarak yükler; her kare normalize `uv_min`/`uv_max` alt-bölgesiyle
  `mt_renderer_sprite_regions` üzerinden tek draw-call yığınında çizilir.
- `Animation` sekmesindeki `Slice` düğmesi `Slice PNG`, `CW -/+`,
  `CH -/+`, `Mrg -/+` ve `Spc -/+` araçlarını açar. Yeniden dilimleme
  mevcut kare kimliklerini korur; geçersiz boyut/kenar boşluğu durumunda
  mevcut `.atlas.json` bayt-bayt korunur.

## Canlı parçacık önizleme ve 2D kamera ölü bölgesi (#77 · D1.4)

- `Particles` sekmesindeki `Preview` düğmesi düzenleme kipinde emitörleri
  bağlı nesneyi takip ederek canlı çalıştırır; `Rate`, `Life`, `Spd`,
  `Grav` ve `Size` düğmeleri tek Undo/Redo adımı üretip `.particles` ile
  kaydedilir.
- `Effects -> Systems -> Cam` sayfası `DZ -/+` ile ölü bölge ayarlar ve
  sahne görünümünde ölü bölge çerçevesini gösterir; `+ Parallax` seçili
  proje görselini artan kaydırma hızıyla (`0.25`, `0.50`, `0.75`) bağlar.

## Tilemap otomatik çarpışma, A* yenileme ve atlas karo çizimi (#81 · D2.1)

- Tile aracındaki `Auto Col` düğmesi ön plan karolarından (Su=5 hariç)
  tek Undo adımlı otomatik çarpışma üretir ve etkinse A* yolunu yeniler.
- `Atlas` düğmesi arka/ön plan karolarını yüklü atlasın UV alt-bölgeleriyle
  `mt_renderer_sprite_regions` üzerinden tek toplu geçişte çizer.
- Ön plan ve çarpışma katmanları artık arka planla aynı görünür chunk
  aralığına kırpılır ve 4 dış kenarda auto-tile kabartması gösterir.

## Süpürmeli CCD ve hazır 2D karakter kontrolcüleri (D2.2)

- Denetçideki `Physics` kartı artık dinamik gövdeler için tek tıkla
  `Off`, `Platf` (yerçekimi, coyote time, zıplama, `CCD` açık) ve
  `TopDn` (yerçekimsiz normalize 8 yönlü hareket, `CCD` açık) kiplerini,
  tüm collider'lar için `CCD` ve `Fr-`/`Fr+` sürtünme kontrollerini sunar.
- Hızlı gövdeler (`step_dist > min_dim * 0.45` veya `ccd` etkin) ince
  duvar ve katı karolarda tünel oluşmaması için 8 alt adıma kadar
  süpürmeli olarak çözülür; `.physics` (14/17 alan) ve `.mtprefab`
  (13/16 alan) eski dosyalarla geriye uyumludur.

## Play kipinde canlı fizik hata çizimi (D2.3)

- `Colliders` açıkken oynatma kipinde ve `mathot-player` içinde gövdeler
  role göre renklendirilir (`Static` yeşil, `Dynamic` camgöbeği veya
  temasta turuncu, `Kinematic` mor, `Trigger` altın); daireler 24 noktalı
  gerçek çoklu çizgiyle gösterilir.
- Dinamik gövdeler sarı hız vektörü oku, katı ve tetikleyici temaslar ise
  `+` işaretiyle birlikte 18 px normal oku çizer; durdurulduğunda temas
  listesi sıfırlanır.

## Zaman çizelgesi olay işaretçileri ve `mathot-player` eşliği (D3.1)

- `Timeline` görünümündeki `+ Evt` düğmesi oynatma başlığına olay
  işaretçisi ekler (yakınında işaretçi varsa kaldırır); işaretçiler zaman
  cetvelinde vurgulanır.
- Olay işaretçileri `.timeline` (`event|<ms>|<ad>|<veri>`) dosyasına
  kaydedilir, eski olay içermeyen dosyalarla uyumludur ve hem editörde
  hem `mathot-player` içinde sabit ve değişken kare süreleriyle birebir
  milisaniyede tetiklenir.

## Görsel ses mikseri, ducking ve döngü (#79 · D3.2)

- `Systems -> Audio` sayfası `Mst`, `Mus`, `SFX` ve `UI` veriyollarını
  tıklanabilir canlı seviye çubuklarıyla gösterir; `Vol-`/`Vol+`, `Mute`,
  `Solo`, `Fade` ve `Duck` (SFX/UI aktifken müziği `0.35x` kısar) seçili
  veriyoluna uygulanır.
- `Cue:<ad>` ile `Jump`/`Hit`/`Music`/`Click`/`Step` seçilip `Bind` ve
  `Loop` ile kaydedilir; `.audio` biçimi eski `duck=` içermeyen v1
  dosyalarıyla geriye uyumludur.

## Çapa tabanlı HUD, `MtI18n` ve tuş yeniden atama (#80 · D3.3)

- `Systems -> UI` sayfası `EN`/`TR` dil anahtarı, `1.0x`/`1.25x`/`1.5x`
  metin ölçeği ve `Auto`/`16:9`/`4:3`/`9:16` önizleme çerçevesi sunar;
  `@menu.play` ve `@menu.score` gibi anahtarlar `MtI18n` üzerinden çözülür.
- `Systems -> Input` sayfası 9 aksiyona kadar bağlı tuş adını gösterir ve
  `+ Act` ile özel aksiyon (`Dash` / `ActN`) ekler.

## Kural değişkenleri, koşullu dallanma ve canlı breakpoint (#78 · D4.1)

- `Rules` sekmesine `+ Var` (`keys+=1`), `+ If` (`keys>=1:restart`) ve
  `+ FSM` (`Move` olayı) düğmeleri eklendi; `.rules` v1 biçimi korunur.
- `Trace` açıkken her kural satırında `BP` duraklatma düğmesi görünür;
  tetiklenen breakpoint oynatmayı simülasyon sonucunu değiştirmeden
  duraklatır.

## AI ajanları ve canlı `MtScriptVm` / C23 izleme (D4.2)

- `Systems -> AI/Feel` sayfasına `+ AI` ve `AI Mode` (`Chase` / `Patrol` /
  `Flee`) eklendi; çoklu ajan kayıtları `<sahne>.ai` (`mathot-ai-v1`)
  dosyasında saklanır ve A* yolları turuncu çizgiyle gösterilir.
- `Systems -> C23` sayfasına `Init VM`, `Run VM` ve `Watch` eklendi;
  `scripts/scene.mtvm` ve `scripts/game_module.c` değişiklikleri oyun
  sırasında `mt_hotreload_check` ile canlı izlenir, hatalı sözdizimi
  önceki geçerli baytkodu bozmaz.

## Varlık kimliği taşıma ve tek tıkla onarım (D5.1)

- `project.meta` yeniden taramasında taşınan dosyalar benzersiz içerik özetiyle
  eski `asset_id` kimliğini korur; sahne nesneleri, animasyon kareleri, ses
  kuralları ve UI görselleri otomatik güncellenir.
- `Diagnostics` çubuğunda `Refs`/`Broken` bağımlılık özeti ve eksik
  referansları dosya adı eşleşmesi önceliğiyle onaran `Repair All` düğmesi
  gösterilir.

## Canlı profiler, konsol nesne atlama ve `MtReplayLog` (#83 · D5.2)

- `Perf HUD` ve `Systems -> Debug` sayfası `p50`/`p95` kare süresi yanında
  gerçek çizim çağrısı (`Draws`) ve tahmini bellek (`Mem`) bilgisini gösterir.
- `Output` sekmesinde `#id` içeren satırlara tıklamak ilgili sahne nesnesine
  gider; `Rec`, `Replay` ve `Exp Test` düğmeleri deterministik `.mtrply`
  kaydı ve `mathot-replay-test-v1` regresyon çıktısı üretir.

## Büyük sahne ölçeklenebilirliği ve katman/etiket süzgeci (#75 · D5.3)

- `Outliner` arama kutusu düz ad yanında `tag:`/`#`, `layer:`/`@` ve
  `locked:` öneklerini destekler; sahnede en az bir katman varken
  `L:` süzgeci, `Lk`, `V` ve `S` (solo) şeridi açılır.
- `Systems -> Debug` sayfasında `+ Layer`, `Layer>` ve `Tag` düğmeleri
  sunulur; gizli katmanlar ve görüş alanı dışındaki nesneler çizim
  döngüsünde elenir.

## Poligon collider, katman/maske eşliği ve prefab yeniden aktarımı (D8.8–D8.10)

- `Inspector -> Physics` kartındaki `Shape` satırı `None`, `Box`, `Circle`
  ve `Poly` (`STUDIO_COLLIDER_POLYGON`, en çok 8 köşe) seçeneklerini sunar;
  sağ panel `< 236 px` olduğunda şekil satırı kırpmasız 2×2 ızgaraya sarılır.
- Tuvaldeki poligon köşeleri sürüklenirken dışbükeylik (`studio_polygon_is_convex`)
  korunur; içbükey adaylar ve eksik/bozuk `poly|` veya `poly=` satırları
  mevcut veriyi bozmadan reddedilir. `Escape` etkin sürüklemeyi iptal eder;
  bırakılan değişiklik tek adımda `Ctrl+Z` / `Ctrl+Y` ile geri alınıp yinelenir.
- `PREFAB_SYNC` ve alan düzenlemeleri sahne geçmişiyle sistem geçmişini
  (`studio_sys_hist_matches_undo`/`redo`) eşzamanlı tutar; yerel ad, konum,
  ölçek, dönüş ve fizik değişiklikleri yeniden aktarımda korunur.
- `mathot-player --project <proje> --smoke-frames N --state-out <dosya>`
  (veya `--pak <game.pak>`) çalışma anı düğüm ve fizik durumunu yazar.
  `scripts/studyo-carpisma-prefab.py` (`editor.collider_prefab`) editör,
  `--project` ve `--pak` çıktılarını bayt bayt karşılaştırır.

## Saydamlık oranı, tam piksel kamera ve çizim bütçesi (D8.11–D8.13)

- `world.c` içinde `pixel_perfect` açıkken kamera konumu (`camera2d.pos` +
  `shake_offset`) etkin tam piksel ölçeğinde tek aşamada `roundf` ile
  yuvarlanır; tek boyutlu sprite'lar yarım piksel merkeze hizalanarak çift ve
  tek boyutlu nesnelerde `0 px` boyut titreşimi ve `0,000 px` göreli kayma
  sağlar (`studio_camera2d_measure_jitter`).
- `StudioLiveDebugger` (`studio_debug_set_draw_budget`) ve Perf HUD etkin
  çizim çağrısı bütçesini (`Draws:avg/limit!`) ve aşım uyarısını tema
  belirteçleriyle (`th->stop`/`th->focus`) gösterir.
- `mathot-player --project|--pak` artık `--width <w>`, `--height <h>` ve
  `--draw-budget <N>` seçeneklerini pencere öncesi doğrulamayla kabul eder;
  bütçe aşımında `PLAYER_DRAW_BUDGET limit=N max=M exceeded=K` yazar ve
  sıfır dışı kodla çıkar.
- `scripts/studyo-cizim2d.py` (`editor.render2d`, `eae7850` Colab Xvfb
  llvmpipe 3,94 sn) 24 karelik tam piksel hareketini (`move_px=114`), 64
  sprite tek çağrı bütçesini (`crowd_draws=1`), sıkı bütçe yakalamasını
  (`tight_draws=6 tight_exceeded=2`), dört pencere oranında saydam katman
  eşliğini ve `--project`/`--pak` piksel eşitliğini doğrular.

## Harita katman eşliği, dinamik A* yenileme, kamera sınırı ve büyük harita (D8.14–D8.17)

- Çok katmanlı (`bg`/`fg`/`col`) ve çok paletli karolar iki ayrı editör
  sürecinde, `mathot-player --project` ve `mathot-player --pak` üzerinde
  bayt bayt eşleşir; bozuk ve `mathot-tiles-v2` dosyaları mevcut veriyi
  bozmadan reddedilir (`MAP_WORLD_REOPEN_OK bg=4 fg=3 col=3 hero_x=0.5500
  bad_rejected=1`, `ed_pae=1`, `PLAYER_EDITOR_SYMS=0`).
- `tile_col_rev` sayacı karo boyama, doldurma, dikdörtgen, temizleme,
  otomatik çarpışma, Undo/Redo ve canlı Play sırasında çarpışma katmanı
  değişikliklerinde hem `nav_path` hem `ai_bank` A* yolunu beklemeden
  yeniler (`MAP_WORLD_NAV_OK blocked=0 opened=8 undo=0 redo=8 detour=16
  shortcut=8 live_replan_ticks=1 crossed_x=3.500`).
- `studio_camera2d_step_clamped` ve `studio_camera2d_measure_boundary`
  etkin görünüm yarı boyutları ve trauma sarsıntısı dahil harita sınırında
  sıfır taşma/sıfır sekme doğrulaması sağlar (`MAP_WORLD_CAM_OK aspects=4
  overshoot=0.0000 reversals=0 clamped_frames=254 max_step=0.4049
  shake_clamped=1 zone_settle=0.0000`).
- `studio_measure_large_map` (`32×32`..`512×512`) disk I/O yükleme süresi,
  FNV-1a doğrulaması, yığın/RSS belleği ve görünür alan kırpmasını ölçer
  (`512×512`: `load_ms=4.214`, `p95=0.0004ms`, `vis_pct=0.065`,
  `bad_rejected=1 after_free=0`).
- `scripts/studyo-harita-dunya.py` (`editor.map_world`, `c0a5cdd` Colab
  Xvfb llvmpipe 7,55 sn) tüm Alan 05 (`05.04`–`05.07`) akışlarını uçtan
  uca doğrular.

## Animasyon geçiş olayları, eğri yeniden açma ve eşzamanlı efektler (D8.18–D8.20)

- `studio_anim_events_collect_cycle` zaman çizelgesindeki olayları döngü
  maskesi (`event_fired_mask`) ve aynı karede olay adı tekilleştirmesiyle
  yalnız bir kez üretir; `.timeline` ayrıştırıcısı fazladan karakter ve
  yinelenen `node|` satırlarını mevcut bankayı bozmadan reddeder.
- Olay yükleri (`shake=<0..1>`, `burst=<yayıcı>:<adet>` veya `burst=<adet>`)
  aynı simülasyon adımında kamera sarsıntısı ve parçacık patlaması başlatır;
  düğüm kanalları olay yönlendirmesinden önce uygulanır. Çalışma anı
  durumu (`.state`) bu telemetri etkinse `anim_fx` satırını ekler.
- `scripts/studyo-anim-ileri.py` (`editor.anim_adv`, `d02610f` Colab Xvfb
  llvmpipe 6,50 sn) iki süreçte 17 anahtar kare ve 5 eğrinin 102 yoğun
  örneğini (`max_err=0.000001 bad_rejected=1`), çekirdek `mt_anim_transition`
  tek-tetiklemesini (`trans_once=1`) ve f11/f12/f48 editör, `--project` ve
  `--pak` durum/piksel eşliğini doğrular (`frame_delta=0 particles=12
  shake_px=9.94 fsm_final=Done ed_pae=1`).

## Aygıtsız ses karışımı, solo susturma, hareketli stereo ve sahne kapanışı (D8.21–D8.24)

- `studio_audio_mix_add_stereo` ve `studio_audio_mix_stats` (`audio_mixer.c`)
  aygıtsız stereo PCM karışımını, `-0.0f` normalize edilmiş FNV-1a özetini,
  RMS ve stereo denge hesabını deterministik olarak ölçer.
- `.audio` ayrıştırıcısı fazladan karakterleri, aralık dışı `bus=`/`cue=`
  düzeylerini ve geçersiz bayrakları mevcut mikseri bozmadan reddeder.
- `studio_audio_stop_all` sahne açılış/değişim, `studio_unload`, `restart`
  ve Play durdurma yollarında açık `SDL_AudioStream` kaynağını kapatır ve
  veri yolu etkinliğini sıfırlar; `sim.c` zaman çizelgesindeki uzamsal
  olaylara düğümün anlık konumunu iletir ve çalışma anı durumuna `audio_rt`
  satırını ekler.
- `scripts/studyo-ses-ileri.py` (`editor.audio_adv`, `9917859` Colab Xvfb
  llvmpipe 10,95 sn) aygıtsız karışım determinizmini
  (`AUDIO_ADV_OFFLINE_OK hash=1c9f5451d4084d55 diff=0.000000
  scale_ratio=0.5000 superpose_diff=0.000000`), solo susturma ve bozuk
  `.audio` reddini (`AUDIO_ADV_SOLO_OK solo_diff=0.000000 others_rms=0.0000
  bad_rejected=1`), hareketli stereo taramasını (`AUDIO_ADV_SPATIAL_OK
  bal_left=-0.7143 bal_center=0.0000 bal_right=0.7143 out_of_range=0`),
  sahne kapanışında ses bırakmayı (`AUDIO_ADV_SCENE_RELEASE_OK`) ve
  f6/f24/f42/f60 `mathot-editor`, `--project` ve `--pak` bayt eşliğini
  doğrular (`audio_adv_ok offline=1 solo=1 spatial=1 scene_release=1
  pak_parity=1`).

## Yeniden atanan tuş, fare-klavye odak devri, dar UTF-8 ve renksiz menü (D8.25–D8.28)

- `input_actions.c` ve `engine_systems.h` birincil/ikincil tuş takibini
  (`key_prim_down`/`key_sec_down`), `SDL_SCANCODE_COUNT` doğrulamasını, sıkı
  `.input` ayrıştırıcısını ve yalnız atanmış eylem tuşlarını okuyan
  `studio_input_map_axis2d_kb` yardımcısını sağlar.
- `game_ui.c`, `world.c`, `sim.c` ve `input_events.c` sıkı `.ui`
  ayrıştırıcısını, `Tab`/`Shift+Tab`/`↓`/`↑` odak devrini, dar ekranda
  kapsayıcı/UTF-8 sarma ve üç nokta kırpmasını (`input_ui_rt`
  `ui_overflow=0`), renk dışı üçlü geometrik odak çerçevesini (dış halka,
  iç çerçeve, `0xF5FAFF` sol çubuk ve `>` öneki) uygular.
- `mathot-player --test-input-script <dosya>` (`--smoke-frames` zorunlu)
  en çok 128 `key_down`/`key_up`/`mouse_move`/`mouse_click` olayını
  pencere açmadan önce doğrular.
- `scripts/studyo-girdi-arayuz.py` (`editor.input_ui_adv`, `6f9e546` Colab
  Xvfb llvmpipe 8,75 sn) `MoveRight` `D -> L` atamasını ve Undo/Redo'yu
  (`INPUT_UI_REBIND_OK ... bad_rejected=5`), 10 karelik
  fare→boş alan→klavye→FSM üçlü eşliğini (`INPUT_UI_FOCUS_OK`),
  `320x480`/`360x640` editör ve `320x480` `--project`/`--pak` sıfır taşma
  ile RGB8 piksel eşliğini (`INPUT_UI_UTF8_NARROW_OK overflow=0`) ve saf
  gri tonlamada 3 odak hedefinin kör ayrışmasını (`INPUT_UI_NOCOLOR_OK
  classified=3/3 min_margin=0.783`) doğrular (`input_ui_adv_ok rebind=1
  focus_handoff=1 utf8_narrow=1 nocolor_menu=1 pak_parity=1`).

## Kimlik korumalı yeniden adlandırma, güvenli reimport ve önbellek temizliği (D8.29–D8.31)

- `asset_pipeline.c` (`studio_asset_reg_load`, `studio_asset_reg_relocate`,
  `studio_asset_reg_remove_path`, `studio_asset_reg_prune_missing`) kesik
  satır, yinelenen kimlik/yol, `aid=0`, geçersiz tür, `..` ve çöp sonekleri
  reddeder; budama sonrasında `next_id` monoton kalır.
- `library.c` ve `atlas.c` içinde `studio_rename_asset` dosya ve tüm sahne,
  animasyon, kural, ses mikseri ve UI başvurularını kalıcı `asset_id` ile
  doku kimliğini koruyarak günceller. `studio_reimport_asset` yeni dosyayı
  diske yazmadan önce çözer ve atomik değiştirir; bozuk yerinde yeniden
  yüklemede önceki geçerli görsel (`stale_preview=true`) ve atlas dokusu
  korunur (`drawer.c` üzerinde `"Stale · Reimport err"` etiketi).
- `studio_delete_asset` ve `studio_asset_prune_missing_cache` silinen
  kaynağın GPU dokusunu ve `project.meta` kaydını temizler.
- `scripts/studyo-varlik-ileri.py` (`editor.asset_adv`, `5c0fa0f` Colab
  Xvfb llvmpipe 1,95 sn) yeniden adlandırma ve kapalıyken diskte taşımayı
  (`ASSET_ADV_RENAME_OK hero_id=1001 sfx_id=1006 refs=6
  bad_meta_rejected=4`), bozuk reimport ve atlas korumasını
  (`ASSET_ADV_REIMPORT_OK bad_diff=0 stale_preserved=1 atlas_preserved=1
  recovered_g=225.0`), silinen 3 dokunun GPU temizliğini
  (`ASSET_ADV_CACHE_CLEAN_OK pruned=1 live_delta=-3 destroyed_delta=4`) ve
  `mathot-editor`/`--project`/`--pak` üçlü eşliğini doğrular
  (`asset_adv_ok rename_id=1 bad_reimport_preserve=1 delete_cache_clean=1
  pak_parity=1`).

## Kayıt sürümü göçü ve C23 tekrar oynatma (D8.32–D8.33)

- `fsm_save.c` ve `engine_systems.h` `STUDIO_SAVE_VERSION_V1`/`V2`,
  `studio_save_slot_remove`, `studio_save_slot_write_versioned` (v2 FNV-1a
  sağlama toplamlı atomik kayıt) ve `studio_save_slot_read_migrated`
  (`v1 -> v2`: `points->score`, `collected->vis_<id>=0`) işlevlerini sağlar.
- `sim.c` ve `live_debug.c` `studio_save_slot_capture`/`apply`,
  `STUDIO_REPLAY_ACT_JUMP`/`INTERACT`, `studio_replay_record_frame`,
  `studio_replay_step_frame`, `studio_replay_apply_to_input` ve `logic_rt`
  telemetrisini ekler; `package.c` geçici `.so.hot.`/`.dll.hot.` kopyalarını
  arşivden dışlar.
- `mathot-player --load-save <dosya.mtsave>` ve `--replay <dosya.mtrply>`
  (`--smoke-frames` zorunlu) pencere açmadan önce dosyaları doğrular;
  `scripts/game_module.so` (`.dll`) varsa otomatik yükler.
- `scripts/studyo-oyun-mantigi.py` (`editor.logic_adv`, `4226738` Colab
  Xvfb llvmpipe 7,65 sn) `v1->v2` kayıt göçü ve doğrudan `v2` devam
  koşularının durum/piksel eşliğini (`LOGIC_ADV_SAVE_VER_OK v1_src=1 v2_src=2
  score=25 hash=029125213f73e14b px_diff=0 bad_rejected=3`), gerçek C23 oyun
  modülüyle 45 karelik deterministik tekrar oynatma ve üçlü eşliğini
  (`LOGIC_ADV_REPLAY_OK score=29 keys=1 fsm=Boosted hash=24adda191edb66f0`,
  `logic_adv_ok save_ver_parity=1 c23_replay_parity=1 pak_parity=1
  bad_rejected=1`) doğrular.

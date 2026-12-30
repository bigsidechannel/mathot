# Mathot 1.x Lessons Archive

Archived from `docs/DERSLER.md` on 2026-12-30 during the 2.0.0 architecture cleanup.

# Tekrarı önleme

## Paket bildirimlerini taşınmış kurulumda doğrula · D8.35

Geliştirme dizinindeki editör üst klasördeki `third_party` dizinini
bulabiliyordu. İkililer ve `editor-data` başka yere taşınınca aynı işlem
dört bildirim dosyasını atlayıp başarı bildiriyordu. Hedefte önceki
çıktı kaldığında yalnız dosya varlığına bakan deneme de bu hatayı
gizleyebiliyordu.

[Dışa aktarım testi](../../tests/export_notices.py) komşu dizine ilgisiz bir
lisans bırakır. Üretilen dosyaları ve dizini denetler, bir bildirimi
bozar ve tekrar paketlemenin onu yenilemesini bekler. Sonraki hatalı
girdilerde hem komutun başarısız olması hem de önceki paketteki her
dosyanın özetinin aynı kalması gerekir. En son oyun başka bir dizine
taşınır ve kendi oynatıcısıyla açılır.

`MATHOT_TRACY=ON` ile de gerçek çıktıyı denetle. Debug SDK arşivindeki
Tracy nesnesi konsola başvurmayan oynatıcıya bağlanmaz. Aynı bayrakla
derlenen SDK ile dışa aktarılan oyuna aynı bildirimi eklemek bu nedenle
yanlıştı. Windows stüdyo kitinde ayrıca PNG ve bildirim yardımcılarını
tam göreli yollarıyla arşive koy ve kaynakla karşılaştır.

## Test verisi üretecinde ortak PNG doğrulaması · D7.33

[test-verisi.sh](../../scripts/test-verisi.sh) içindeki gömülü Python
doğrulama bloğu PNG çıktılarında yalnız 24 bayt uzunluk, PNG imzası,
`IHDR` etiketi ve `16x12` boyutuna bakıyordu; `CRC32`, parça sırası,
tek zlib akışı, satır filtreleri ve indeksli/geçişli biçim hatalarını
yakalamıyordu. [build_sync_fixtures.py](../../tests/build_sync_fixtures.py)
içindeki yapay `ffmpeg` betiği de `IDAT` ve `IEND` içermeyen, sıfır
CRC'li başlık örnekleri üretiyordu.

Doğrulama yolu `read_png(..., expected_size=(16, 12))` ile
[ortak PNG okuyucusuna](../../scripts/studio_png.py) taşındı ve betik
başlamadan önce `studio_png.py` dosyasının mevcut, boş olmayan ve
sembolik bağlantı olmayan normal bir dosya olduğu denetleniyor. Mevcut
geçici sahneleme, `fsync`, yedekleme ve atomik geri alma mantığı ile
diğer medya denetimleri korundu.

[Fikstür testi](../../tests/build_sync_fixtures.py) artık gerçek RGB8 PNG
üretir; başlık-yalnız dosya, bozuk `CRC32`, ek/çift/kesik akış,
bölünmüş `IDAT`, yinelenen `IHDR`, `IEND` sonrası veri, geçersiz satır
filtresi, indeksli/geçişli biçim, yanlış boyut ve eksik/sembolik
bağlantılı `studio_png.py` durumlarında önceki sentinel dosyalarının
korunduğunu sınar. [Akış testi](../../tests/studio_png_stream.py) de
`test-verisi.sh` içinde satır içi PNG/zlib kontrolü kalmadığını ve
depo fikstür PNG'lerinin (`red.png`, `green.png`) `16x12` RGB8 olarak
doğrulandığını kontrol eder.

## Son iki PNG doğrulayıcısı ortak modülde · D7.32

Depo genelinde kalan son iki doğrulayıcıdan `tools/editor_art.py`
sınırsız `zlib.decompress` ile `IDAT` açıyor ve parça sırası, tek
zlib akışı ile satır filtrelerini tam doğrulamıyordu;
`scripts/kalite-kontrol.py` içindeki `_validate_png_bytes` ise yalnız
24 bayttan uzunluk ve PNG imzasına bakıyordu. Ayrıca
`tests/docs_quality_pack.py` testindeki `VALID_PNG` sabiti `IDAT` ve
`IEND` içermeyen 29 baytlık bir başlık parçasıydı.

Her iki araç da `read_png(..., rgb8=True, allow_interlace=True,
expected_size=...)` ile [ortak PNG okuyucusuna](../../scripts/studio_png.py)
taşındı; `tools/editor_art.py` ve `scripts/kalite-kontrol.py`,
`runpy.run_path` altında da `studio_png` bulabilmek için `scripts/`
dizinini `sys.path` içine ekler. `scripts/kalite-kontrol.py` görsel
karşılaştırmada `VISUAL_SPECS` (`1360x824` ve `960x660`) boyutlarını
açma öncesi doğrular ve hata durumunda `ValueError` fırlatır (CLI
katmanı bunu `Hata: ...` çıkışına çevirir).

[Akış testi](../../tests/studio_png_stream.py) artık hem `scripts/*.py`
hem `tools/*.py` içinde AST taramasıyla `zlib.decompress` dönüşünü
engeller ve iki yeni okuyucuyu da sınar.
[Belge/kalite/paket testi](../../tests/docs_quality_pack.py) gerçek
`1360x824` ve `960x660` PNG örnekleri ile başlık-yalnız, `IEND` sonrası
veri, ek zlib akışı, bölünmüş `IDAT`, boyut uyuşmazlığı ve bozuk çıktı
reddini doğrular. [Görev/sanat/sıralama testi](../../tests/task_art_zorder.py)
ise bozuk `icons.png` çıktılarında dokuz işaret dosyasının korunduğunu
ve geçici sahne klasörü kalmadığını sınar.

## Son üç betikte ortak PNG okuyucu ve `max_dim` sınırı · D7.31

Kalan son üç betik (`studyo-paket.py`, `studyo-varlik-denetimi.py`,
`atlas-aktar.py`) satır içi `zlib.decompress` tabanlı PNG doğrulama
yapıyordu; bu yollar parça sırasını, tek zlib akışını, filtre
baytlarını, palet sınırlarını ve 160 MiB boyut sınırını ortak kuralla
denetlemiyordu. Ayrıca `tests/studio_pack_audit.py` içindeki
`runpy.run_path(str(PAKET_PY))` çağrısı `scripts/` dizinini
`sys.path` içine almıyordu.

[Ortak PNG okuyucu](../../scripts/studio_png.py) içindeki `_parse_png`
ve `read_png` işlevlerine açma öncesi `max_dim` denetimi eklendi;
böylece `atlas-aktar.py` için `16385x1` gibi aşırı boyutlu PNG'ler
hiç `IDAT` açılmadan reddediliyor. Üç betik ortak modüle taşındı ve
`scripts/` altında `zlib.decompress` çağrısı kalmadı
(`studyo-paket.py` ZIP hata yakalaması için yalnız `import zlib`
korur).

[Akış testi](../../tests/studio_png_stream.py) üç okuyucuyu, `max_dim`
sınırını ve `scripts/*.py` genelinde `zlib.decompress` dönüşünü
engelleyen AST denetimini sınar. [Paket/denetim](../../tests/studio_pack_audit.py)
ve [birleştirme/atlas](../../tests/merge_atlas.py) testleri ek akış,
bölünmüş `IDAT`, palet taşması ve aşırı boyutta önceki çıktı ile
`.bak` dosyalarının korunduğunu doğrular;
[ayırıcı/eşlik/atlas](../../tests/studio_splitter_parity_atlas.py)
testi yapay depo düzenine `scripts/studio_png.py` dosyasını ekler.

## Kalan beş stüdyo aracında ortak PNG okuyucu · D7.30

Beş stüdyo aracı (`studyo-anim.py`, `studyo-kare-olcum.py`,
`studyo-guncelleme.py`, `studyo-zorder-hizala.py`,
`studyo-paketle-editor.py`) satır içi `zlib.decompress` tabanlı PNG
okuyucuları koruyordu. Bu yollar parça sırasını, tek zlib akışını,
satır filtre baytlarını, indeksli palet sınırlarını ve 160 MiB boyut
sınırını denetlemiyordu. Ayrıca `.github/workflows/windows-gpu.yml`
`$studio\scripts\studyo-guncelleme.py` için `scripts/studio_png.py`
dosyasını paketlemiyordu ve testlerde `runpy.run_path` / `load_module`
çağrıları `scripts/` dizinini `sys.path` içine almıyordu.

[Ortak PNG okuyucu](../../scripts/studio_png.py) içindeki `read_png`
işlevine `expected_size` eklendi ve boyut uyuşmazlığı açmadan önce
reddediliyor. Beş araç ortak modüle taşındı (`studyo-anim.py`
`read_rgb_rows` ile `tRNS` saydamlığını da piksel özetine katar;
`studyo-guncelleme.py` yalnız yazıcıda `zlib.compress`/`zlib.crc32`
korur). `windows-gpu.yml` paketine `scripts/studio_png.py` eklendi.

[Akış testi](../../tests/studio_png_stream.py) beş yeni okuyucuyu, `anim`
için `tRNS` ve beş filtre eşliğini, `paketle-editor` için indeksli
palet sınırlarını ve `read_png(..., expected_size=...)` reddini sınar.
[Kare/güncelleme](../../tests/frame_scale_update.py),
[animasyon](../../tests/studio_merge_anim_perf.py),
[sıralama/hizalama](../../tests/task_art_zorder.py) ve
[editör paketleme](../../tests/studio_pack_audit.py) testleri ek akış,
bölünmüş `IDAT`, palet taşması, `$studio` bağımsız düzeni ve çıktı
korumayı doğrular.

## Eşlik aracında alan bazlı RGB dönüşümü · D7.29

[Eşlik aracı](../../scripts/studyo-eslik.py) daha önce editör önizleme
görüntüsünün ve oynatıcı görüntüsünün tamamını bellekte 8-bit RGB'ye
çevirip ardından kırpıyordu. Geniş 1-bit veya düşük bit derinlikli
tuvalde küçük bir viewport karşılaştırılırken bile tam RGB dönüşümü
160 MiB sınırını aşarak gereksiz bellek tüketiyordu.

[Ortak PNG okuyucu](../../scripts/studio_png.py) içine `region` ve
`expected_size` parametreli `read_rgb8_rows` eklendi. Tüm görüntünün
CRC, parça sırası, tek zlib akışı, filtre baytları ve palet sınır
denetimleri korunurken yalnız karşılaştırılan satır aralığı RGB8'e
dönüştürülüyor. [Eşlik aracı](../../scripts/studyo-eslik.py) kırpılmış
PNG kodlamasını (`_encode_png_rgb8_rows`) ve PAE/MAE hesabını
(`_compute_pae_mae_rows`) satır akışıyla yapıyor; oynatıcı boyutu
uyuşmazlığı RGB dönüşümünden önce reddediliyor.

[Akış testi](../../tests/studio_png_stream.py) 5 filtre ve tüm desteklenen
PNG biçimlerinde hizasız kırpma eşliğini, çıktı sınırı davranışını,
boyut uyuşmazlığını ve kırpma dışı bozuk verilerin reddini doğrular.
[Eşlik testi](../../tests/studio_splitter_parity_atlas.py) 8192×8192
1-bit editör tuvalinde 320×200 alan karşılaştırmasını, büyük boyut
uyuşmazlığını ve eski PNG/JSON çıktılarının korunmasını sınar.

## PNG dönüşümünde çıktı boyutu · D7.28

Bir bitlik gri görüntü RGB8 biçimine çevrilince piksel başına 24 bit
gerektirir. 8192 × 8192 örneğinde filtreli veri yaklaşık 8 MiB iken
sonuç 192 MiB olur. [Okuyucu](../../scripts/studio_png.py) artık satırları
açmadan önce hedef biçimin boyutunu da denetler. Filtreli veri ve
dönüştürülmüş görüntü ayrı ayrı 160 MiB ile sınırlıdır. Bu değer
işlemin toplam bellek sınırı değildir. Satırdaki örnekler tamsayı
listeleri oluşturmadan sırayla işlenir.

[Akış testi](../../tests/studio_png_stream.py) tam sınırı, bir bayt aşımı,
paletli ve gri görüntüleri, saydam renk nedeniyle eklenen alfa kanalını
sınar. [Eşlik testi](../../tests/studio_splitter_parity_atlas.py) 192 MiB
çıktının boyut gerekçesiyle reddini ve eski PNG ile JSON'un korunmasını
denetler.

## İndeksli PNG palet ve tRNS sınırları · D7.27

Önceki ortak [PNG okuyucu](../../scripts/studio_png.py) `PLTE` uzunluğunu
denetliyor ancak piksel indekslerinin palet sayısını aşıp aşmadığını,
filtre sonrası değerleri ve `tRNS` sırası/uzunluğunu doğrulamıyordu.
Özellikle Sub filtreli 8 bit indeksli veride ham baytlar sınır içinde
görünürken çözülen piksel palet dışına çıkabilir; 1/2/4 bit satır sonu
dolgu bitleri ise geçerli görüntülerde sıfır dışı olabilir.
`_check_palette_indices` filtreleri ve Adam7 geçişlerini çözerek yalnızca
gerçek piksel yuvalarını `palette_entries` ile karşılaştırır; `tRNS`
parçası renk türüne ve `PLTE` sayısına göre sınırlandırılır.
[Akış testi](../../tests/studio_png_stream.py) geçerli 1/2/4/8 bit,
dolgu bitli, `tRNS`'li, Adam7 geçişli ve depodaki indeksli örneği;
eksik/bozuk `PLTE`/`tRNS` ve filtreli/geçişli sınır taşmalarını sınar.

RGB8 dosyasında tRNS bir rengi saydam yapabilir. Teslim, sprite ve atlas
araçları daha önce bu piksele 255 alfa veriyordu. Böylece görünmeyen
kırmızı bir piksel renk kontrolünü geçebiliyordu. [Regresyon](../../tests/studio_png_stream.py)
filtreli iki komşu kırmızı tonda yalnız eşleşenin alfa değerinin sıfır
olduğunu doğrular. Kurallar aracında aynı görüntünün RGB8 + tRNS ve
RGBA8 sürümlerinin piksel özetleri eşleşmelidir.
[Animasyon testi](../../tests/studio_anim_recovery.py) yapay oynatıcının
saydam kırmızı karesini sprite ve atlas araçlarına verir. İki araç da
merkezde sıfır alfa bildirmeli ve eski PNG ile JSON çıktılarını korumalı.

## PNG parçalarının sırası ve filtreler · D7.25 ve D7.26

Beş araçta altı ayrı okuma yolu, tek tek CRC denetimlerinden sonra
tüm IDAT içeriklerini birleştiriyordu. Bu yüzden yinelenen IHDR ve
araya açıklama giren IDAT dizisi kabul ediliyordu. Ortak
[PNG okuyucu](../../scripts/studio_png.py) başlığın yalnız bir kez,
paletin görüntü verisinden önce ve IDAT parçalarının art arda
gelmesini denetler. Sıfır uzunluklu bir IDAT da bu dizinin parçasıdır.
[Akış testi](../../tests/studio_png_stream.py) geçerli bölünmüş veriyi ve
beş filtreyle aynı RGB görüntüsünün merkez pikselini, özetini ve RGBA
dönüşümünü karşılaştırır. [Editör araç testi](../../tests/studio_gizmo_ergonomy_drawer.py)
ikinci boyuttaki hatada önceki PNG ve JSON dosyalarını karşılaştırır.

## PNG piksel akışı ve test süreleri · D7.23 ve D7.24

PNG parçasının CRC değeri doğru olsa da sıkıştırılmış akışın sonuna
ikinci bir akış eklenebilir. Tek çağrıda açma bu veriyi göz ardı eder.
[Ortak okuyucu](../../scripts/studio_png.py) filtre baytları dahil beklenen
uzunluğu başlıktan hesaplar. Adam7 geçişlerinde boş satırları saymaz.
Açılmış satır verisi için üst sınır 160 MiB. Bu sınır motorun dosya
biçimini değiştirmez. [Regresyon](../../tests/studio_png_stream.py) tek akışın
birkaç IDAT parçasına bölünebildiğini de denetler.

D7.22'de iki CTest grubu 30 saniyeden 90 saniyeye çıkarıldı. Bu,
alt işlemlerin 30 saniyelik sınırını değiştirmedi. Her adımı görmek için
`MATHOT_TEST_TIMINGS=1 ctest --test-dir build-debug -V -j1 -R 'studio_(delivery_scenes|anim_recovery)' --no-tests=error`
kullan. Yapay sürücülerde yalnız standart kitaplık gerekiyor. Tek renkli
deney görüntüsünü satır tekrarıyla oluşturmak piksel başına Python döngüsünü
kaldırıyor. Gerçek uygulamanın başlangıcı veya görüntü üretimi değişmiyor.

## Gizmo, ergonomi ve çekmece çıktılarının korunması · D7.22

Önceki araçlar bağlantıyı çözerek hedefi çalıştırıyor ve ilk boyutun
PNG dosyalarını ikinci deney bitmeden kullanıcının dizinine yazıyordu.
[Ortak denetim](../../scripts/studio_ui_check.py) editörü çalıştırmadan önce
yolları denetler. İki boyutun sonuçlarını geçici dizinlerde doğrular.
Her PNG ve JSON ayrı ayrı atomik yazılır. Yazım hatasında eski içerikler
geri yüklenir. Bu yöntem süreç kesintisinde tüm grubun birlikte
değişmesini garanti etmez. [Regresyon](../../tests/studio_gizmo_ergonomy_drawer.py)
ikinci boyuttaki bozuk görüntüyü ve JSON değişiminden sonraki hatayı da sınar.

Colab'da sahne teslimi ve animasyon kurtarma grupları çok sayıda
alt süreç başlattığı için toplam 30 saniyeyi aşabiliyor. CTest grup
sınırı 90 saniyeye çıkarıldı. Alt süreçlerin kendi sınırları korunuyor.

## Kalıcılık, kural editörü ve hata tekrar araçlarında doğrulama ile atomik çıktı koruması · D7.21

[studyo-kalici.py](../../scripts/studyo-kalici.py) daha önce ELF64/PE64/kardeş `SDL3.dll`/`editor-data` ön doğrulaması, üretilen `project.mtproj`/`scenes/main.mtscene`/`scenes/main.mtscene.rules` FNV-1a sağlama toplamı, `scenes/main.mtscene.tiles` (`mathot-tiles-v1`) hücre sırası denetimi, sıkı `persist_save`/`persist_reload` ayrıştırması ve `chmod 0555` hatasında güvenli dizin izni geri alması olmadan çalışıyordu; [studyo-kurallar.py](../../scripts/studyo-kurallar.py) düzenleyiciyi çalıştırmadan önce `--shots-dir` içindeki mevcut PNG'leri siliyor, WAV fikstürü ile içe aktarılan `assets/tone*.wav`, `editor_scene.mtscene*` FNV-1a ve tam PNG CRC32/piksel bütünlüğünü denetlemiyordu; [studyo-hata-tekrar.py](../../scripts/studyo-hata-tekrar.py) ise `--repo-root`/`--json-out` desteği, `hata-tekrar.py` sembolik bağlantı ve işlev denetimi, bozuk paket reddi, CLI onay reddi ve `export_minimal_regression` sembolik bağlantı/AST doğrulamasından yoksundu. Üç araç da sıkı ön doğrulama, aygıt/FIFO/sembolik bağlantı ve korumalı depo yolu reddi ve önceki çıktıyı koruyan `fsync` destekli atomik `--json-out` yazımıyla, [studyo-kurallar.py](../../scripts/studyo-kurallar.py) ayrıca `$studio/fixtures` uyumu ve atomik `--shots-dir` yazımıyla güçlendirildi; Linux CTest üzerindeki [studio_persist_rules_repro.py](../../tests/studio_persist_rules_repro.py) (`tools.studio_persist_rules_repro`) tüm pozitif, `$studio/fixtures`, PE64/ELF64, geri alma ve bozuk/saldırgan girdi senaryolarını doğrular.

## Panel ayırıcı, sabit adım/piksel eşliği ve atlas araçlarında doğrulama ile atomik çıktı koruması · D7.20

[studyo-ayirici.py](../../scripts/studyo-ayirici.py) daha önce ELF64/PE64/kardeş `SDL3.dll`/`editor-data`, fikstür PNG/WAV bütünlüğü, üretilen `project.mtproj`/`scenes/main.mtscene` FNV-1a sağlama toplamı ve `layout_*.cfg` sıfırlama değişmezleri olmadan ekran görüntüsünü doğrudan hedefe yazıyordu; [studyo-eslik.py](../../scripts/studyo-eslik.py) kırpma ve PAE/MAE hesabı için harici `magick`/`compare` çağrısına ve zaman aşımsız satır okumasına dayanıyor, `parity.mtscene` FNV-1a ile durum dosyası biçimini denetlemiyor ve SDL3 uyumlu `SDL_VIDEO_DRIVER=x11` ortamını kurmuyordu; [studyo-atlas.py](../../scripts/studyo-atlas.py) ise arka arkaya iki `v2` yeniden içe aktarımı yüzünden `rollback` adımında gerçek `v2 -> v1` dönüşünü değil `v2 -> v2` durumunu sınayıp PNG piksel eşliği ile `strict_clips` reddi denetlemiyor, [atlas-aktar.py](../../scripts/atlas-aktar.py) ise `init_atlas`/`reimport` kaynak PNG girdisinde sembolik bağlantı reddi yapmıyordu. Üç araç da sıkı ön doğrulama, aygıt/FIFO/sembolik bağlantı ve korumalı depo yolu reddi, saf Python PNG çözümleme/kırpma/PAE-MAE doğrulaması, gerçek `v2 -> v1` geri alma kanıtı ve önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir`/`--json-out` yazımıyla güçlendirildi; Linux CTest üzerindeki [studio_splitter_parity_atlas.py](../../tests/studio_splitter_parity_atlas.py) (`tools.studio_splitter_parity_atlas`) tüm pozitif, `$studio/fixtures`, PE64/ELF64, indeksli PNG ve bozuk/saldırgan girdi senaryolarını doğrular.

## Sahne birleştirme, animasyon çizelgesi ve performans araçlarında doğrulama ile atomik çıktı koruması · D7.19

[studyo-birlestir.py](../../scripts/studyo-birlestir.py) daha önce girdi/ikili/FNV-1a doğrulaması ve çözülmemiş çakışmada mevcut çıktı koruma denetimi olmadan çalışıyor, [studyo-anim.py](../../scripts/studyo-anim.py) ekran görüntülerini doğrudan hedef dizine yazıp PNG CRC32/piksel çözümü ve `mathot-anim-v1` içerik doğrulamasını atlıyor, [studyo-performans.py](../../scripts/studyo-performans.py) ise ELF64/PE64/kardeş `SDL3.dll`/`editor-data` denetimi, `nodes`/ondalık/`p50<=p95`/`rss>0` tutarlılığı ve üretilen `.mtproj`/`.mtscene`/`.tiles`/`.rules` doğrulaması yapmıyordu. Üç araç da sıkı ön doğrulama, aygıt/FIFO/sembolik bağlantı ve korumalı depo yolu reddi, `windows-gpu.yml` `$studio` düzeni uyumu ve önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir`/`--json-out` yazımıyla güçlendirildi; Linux CTest üzerindeki [studio_merge_anim_perf.py](../../tests/studio_merge_anim_perf.py) (`tools.studio_merge_anim_perf`) tüm pozitif, çapraz platform PE64 ve bozuk girdi senaryolarını doğrular.

## Sprite animasyon, atlas animasyon ve kurtarma araçlarında bütünlük doğrulaması ile atomik çıktı koruması · D7.18

[studyo-atlas-anim.py](../../scripts/studyo-atlas-anim.py) daha önce koşunun başında `--shots-dir` altındaki mevcut PNG dosyalarını siliyordu; [studyo-sprite-anim.py](../../scripts/studyo-sprite-anim.py) ve [studyo-atlas-anim.py](../../scripts/studyo-atlas-anim.py) çıktıları ara aşamada sahnelemeden doğrudan hedefe yazıyor, PNG dosyalarında tam CRC32/`IEND`/satır uzunluğu bütünlüğü, yürütülebilir ELF64/PE64 imzası, FNV-1a sağlama toplamı ve aygıt/FIFO/sembolik bağlantı reddi uygulamıyordu. [studyo-kurtarma.py](../../scripts/studyo-kurtarma.py) ise CLI/ELF64/PE64 ve FNV-1a doğrulaması olmadan çalışıyor, eski sağlama toplamı biçimini taşıyan ölü `write_v1_scene` yardımcısını barındırıyordu. Üç araç da sıkı ön doğrulama, tam PNG/piksel ve FNV-1a denetimi, aygıt/FIFO/sembolik bağlantı ve korumalı depo yolu reddi, hata durumunda önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir` ve `--json-out` yazımıyla güçlendirildi; Linux CTest üzerindeki [studio_anim_recovery.py](../../tests/studio_anim_recovery.py) (`tools.studio_anim_recovery`) tüm pozitif ve bozuk/saldırgan girdi senaryolarını doğrular.

## Teslim, çoklu sahne ve iki sahne araçlarında arşiv doğrulaması ile atomik çıktı koruması · D7.17

[studyo-teslim.py](../../scripts/studyo-teslim.py) daha önce `--shots-dir` altındaki mevcut PNG dosyalarını koşunun başında siliyor, Linux `.tar.gz` arşivini `tarfile.extractall` ile üye türü ve dizin geçişi denetimi yapmadan açıyor, `.sha256` yan dosyalarını, ELF64/PE64 başlıklarını, Windows ZIP CRC32/üye güvenliğini ve ekran görüntüsü PNG CRC32/uzunluğunu doğrulamıyordu. [studyo-coklu-sahne.py](../../scripts/studyo-coklu-sahne.py) ile [studyo-iki-sahne.py](../../scripts/studyo-iki-sahne.py) ise eksik `win_player` girdisini sessizce atlıyor, `shutil.unpack_archive`/`tarfile.extractall` kullanıyor, FNV-1a ve `.sha256` özetlerini doğrulamıyor, `windows-gpu.yml` içindeki Windows paketleme dalını kapsamıyor ve korumalı atomik `--json-out` çıktısı sunmuyordu. Üç araç da sıkı ön doğrulama, güvenli çapraz platform arşiv açma, PNG/WAV/FNV-1a bütünlük denetimi ve hata durumunda önceki çıktıyı koruyan `fsync` destekli atomik `--shots-dir` ile `--json-out` yazımıyla güçlendirildi; Linux CTest üzerindeki [studio_delivery_scenes.py](../../tests/studio_delivery_scenes.py) (`tools.studio_delivery_scenes`) tüm pozitif ve bozuk/saldırgan girdi senaryolarını doğrular.

## Paketleme, editör dışa aktarımı ve varlık denetimi araçlarında arşiv doğrulaması ile atomik JSON koruması · D7.16

[studyo-paket.py](../../scripts/studyo-paket.py) daha önce Linux
`.tar.gz` arşivini `tarfile.extractall` ile üye türü veya dizin geçişi
denetimi yapmadan açıyor, `.sha256` yan dosyalarını ve Windows PE64
başlıklarını/ZIP CRC32 bütünlüğünü doğrulamıyordu.
[studyo-paketle-editor.py](../../scripts/studyo-paketle-editor.py) ile
[studyo-varlik-denetimi.py](../../scripts/studyo-varlik-denetimi.py) ise
sembolik bağlantı/FIFO/aygıt yollarını, bozuk PNG/WAV fikstürlerini,
dışa aktarılan paket ağacındaki yasak dosya türlerini ve onarım sonrası
FNV-1a sağlama toplamlarını denetlemeden ilerliyor, korumalı atomik
`--json-out` raporu sunmuyordu. Üç araç da sıkı ön doğrulama, güvenli
arşiv açma ve önceki çıktıyı koruyan `fsync` destekli atomik JSON
yazımıyla güçlendirildi; `windows-gpu.yml` içindeki `$studio/fixtures`
ve `scripts/varlik-denetle.py` düzeni korundu ve Linux CTest üzerindeki
[studio_pack_audit.py](../../tests/studio_pack_audit.py)
(`tools.studio_pack_audit`) tüm senaryoları doğrular.

## Kare ölçümü, HiDPI ölçek ve kayıt güncelleme araçlarında ölçüm doğrulaması ile atomik JSON koruması · D7.15

[studyo-kare-olcum.py](../../scripts/studyo-kare-olcum.py) daha önce
`--shots-dir` içindeki tüm `*.png` dosyalarını körlemesine siliyor,
referans ve JSON çıktılarını atomik olmayan biçimde yazıyor,
`libmathot_alloc_probe.so` ELF başlığını ve `FRAME_PERF_OK` içindeki
`NaN`/`Inf`/`p50>p95` değerlerini veya `magick compare` çıkış kodunu
denetlemiyordu. [studyo-olcek.py](../../scripts/studyo-olcek.py)
boş veya hatalı `--test-placement` çıktılarını doğrulamadan kabul
edebiliyor, `dbus-run-session`/`mutter` ön kontrolü ve atomik JSON
çıktısı sunmuyordu. [studyo-guncelleme.py](../../scripts/studyo-guncelleme.py)
ise satır sonu kesilmiş `.mtsave` dosyalarını yeniden eklenen `\n` ile
geçerli sayabiliyor, sembolik/FIFO kayıt dosyalarını reddetmiyor ve
`PLAYER_PROJECT_OK` alanlarını sıkı denetlemiyordu. Üç araç da sıkı ön
doğrulama, ELF `ET_DYN` prob kontrolü, aygıt/FIFO/sembolik bağlantı
reddi, ölçüm/PNG bütünlük denetimi ve önceki çıktıları koruyan
`fsync`/yedek geri almalı atomik JSON/PNG/referans yayınıyla
güçlendirildi; Linux CTest üzerindeki
[frame_scale_update.py](../../tests/frame_scale_update.py)
(`tools.frame_scale_update`) tüm senaryoları doğrular. Gerçek çalıştırma
sırasında ayrıca [frame_metrics.c](../../apps/studio/frame_metrics.c)
içindeki `studio_count_live_textures` işlevinin D1.3 tek yaprak atlas
(`sheet_texture`) ve D1.2 ışık (`light_radial_tex`, `lightmap_rt`)
dokuları yerine her atlas karesini ayrı sayarak `375/370` sahte ömür
uyuşmazlığı ürettiği yakalandı ve `studio_unload` ile hizalandı.

## Görev seçici, editör çizim üreticisi ve Z-Order hizalama aracında ön doğrulama ile atomik PNG koruması · D7.14

[gorev.py](../../scripts/gorev.py) daha önce boş sorguları, `--grafik`
enjeksiyon/yol kaçışı karakterlerini, sembolik dizin/FIFO kaynaklarını ve
eksik `DURUM.md` bölümünü denetlemiyordu.
[editor_art.py](../../tools/editor_art.py) doğrudan `assets/editor/` içine
çizim yazıp yarıda kesilen bir çalışmada veya hatalı Cairo çıktısında
dosyaları yarım bırakabiliyordu.
[studyo-zorder-hizala.py](../../scripts/studyo-zorder-hizala.py) ise başlangıçta
`--shots-dir` içindeki tüm `*.png` dosyalarını siliyor, korumalı depo
dizinlerini, tam PNG bütünlüğünü ve `NaN`/`Inf` piksel değerlerini
denetlemiyordu. Üç araç da sıkı ön doğrulama, aygıt/FIFO/sembolik bağlantı
reddi, tam PNG (`IHDR`/`CRC32`/`IDAT`/`IEND`) kontrolü ve `fsync`/yedek
geri almalı atomik PNG yayınıyla güçlendirildi; Linux CTest üzerindeki
[task_art_zorder.py](../../tests/task_art_zorder.py)
(`tools.task_art_zorder`) tüm senaryoları doğrular.
Uzak CI'da (`52448475919`) yakalanan 2 saniyelik DOS ZIP zaman sınırı
sapması nedeniyle [gpu-paketi.py](../../scripts/gpu-paketi.py) içindeki arşiv
kayıt zaman damgaları ve izinleri sabit döneme bağlandı; böylece
`mathot-windows-gpu.zip` SHA-256 özeti `tools.build_sync_fixtures` sıcak
önbellek koşusunda deterministik kalır.

## Belge, kalite ve .pak v1 üreticisinde bağlantı, sembolik bağlantı ve fsync destekli atomik çıktı koruması · D7.13

[belge-kontrol.py](../../scripts/belge-kontrol.py) daha önce boş etiket veya
yinelenen sürüm başlıklarını atlıyor, `#başlık` çapalarını, HTTPS dışı
bağlantıları, depo dışına çıkan göreli yolları ve sembolik/FIFO dosyaları
denetlemiyordu. [kalite-kontrol.py](../../scripts/kalite-kontrol.py) sembolik
beceri klasörlerini, hedef silinmelerini, `--durum` eksik bölümünü ve
`--gorsel` yürütülebilir/PNG imzasını doğrulamıyordu.
[pack.py](../../tools/pack.py) ise çıktı öncesi aygıt/FIFO/bozuk UTF-8
girdilerini, üzerine yazmama garantili atomik yayını ve dosya ile üst dizin
`fsync` çağrılarını uygulamıyordu. Üç araç da sıkı ön doğrulama,
sembolik bağlantı/aygıt/FIFO reddi, başlık çapası kontrolü ve `fsync`
destekli atomik yayınla güçlendirildi; Linux CTest üzerindeki
[docs_quality_pack.py](../../tests/docs_quality_pack.py)
(`tools.docs_quality_pack`) tüm senaryoları doğrular.

## Çapraz GPU derleyicisi, dal eşitleme ve test verisi araçlarında ön doğrulama ile atomik çıktı koruması · D7.12

[windows-gpu.sh](../../scripts/windows-gpu.sh) daha önce araç varlığını ve hedef
yolları indirme öncesinde doğrulamıyor, sabit `.part` adı kullanıyor,
`tar`/`unzip` arşiv üyelerini denetlemiyor ve `libvulkan-1.dll.a` ile
`SHA256SUMS` çıktılarını doğrudan hedefe yazıyordu.
[senkron-kontrol.sh](../../scripts/senkron-kontrol.sh) yarım kalmış Git
işlemlerini/kilit dosyalarını, izlenmeyen alt dizin dosyalarını ve bozuk
veya çok satırlı `ls-remote` çıktılarını ayıklamıyordu.
[test-verisi.sh](../../scripts/test-verisi.sh) ise `ffmpeg` çıktılarını
doğrudan `tests/fixtures/` içine yazıp altı dosyadan biri başarısız olursa
yarım güncellenmiş veri bırakabiliyordu. Üç betik de ön doğrulama,
arşiv/biçim/SHA-256 ve sembolik bağlantı reddi ile geri almalı atomik
değiştirmeyle güçlendirildi; Linux CTest üzerindeki
[build_sync_fixtures.py](../../tests/build_sync_fixtures.py)
(`tools.build_sync_fixtures`) tüm senaryoları doğrular.

## Tüketici doğrulaması ve Colab araçlarında yerel yol sızıntısı, kirli ağaç ve atomik çıktı koruması · D7.11

[tuketici-kontrol.py](../../scripts/tuketici-kontrol.py) daha önce arşiv içeriğini
`shutil.unpack_archive` ile üye denetimi yapmadan açıyor, yerel yol sızıntısını
yalnız `package/*.cmake` içinde depo kökü ve `_deps/` ile sınırlıyor ve
`shutil.copy2` ile önceki arşivi doğrudan ezebiliyordu.
[colab_cpu.py](../../scripts/colab_cpu.py) `cmake -E capabilities` JSON hatasında
ham istisna veriyor, sıfır Git kimliğini ve `https://` dışı ya da kirli kaynak
depoları reddetmiyordu. [colab.sh](../../scripts/colab.sh) ise `colab_cpu.py`
varlığını, günlük dosyası sembolik bağlantı/aygıt yolu güvenliğini ve
`MATHOT_CPU_OK` işaretinden önce çıktı yazımını atomik korumaya almıyordu.
Üç araç da ön doğrulama, güvenli arşiv çıkarma, genişletilmiş sızıntı taraması,
kirli çalışma ağacı reddi ve atomik değiştirmeyle güçlendirildi; Linux CTest
üzerindeki [consumer_colab.py](../../tests/consumer_colab.py) (`tools.consumer_colab`)
tüm senaryoları doğrular.

## GPU paketi, Windows test diski ve API belgesinde aygıt yolu ile atomik çıktı koruması · D7.10

[gpu-paketi.py](../../scripts/gpu-paketi.py) daha önce eksik argümanda
`IndexError` veriyor, `CTestTestfile.cmake` yokluğunu ve PE ikili biçimini
denetlemiyor ve öngörülebilir `.part` yoluyla yazıyordu.
[windows-test-diski.sh](../../scripts/windows-test-diski.sh) yalnız metinsel
`/dev/*` önekini elediği için `/tmp/../dev/null` veya sembolik bağlantı
hedeflerini kaçırabiliyor, yeni görüntü üretmeden önce `rm -f` ile eski
`çıktı.img` dosyasını silebiliyordu.
[api-belgesi.py](../../scripts/api-belgesi.py) ise `OUTPUT_DIRECTORY` alanını
tırnak/satır sonu temizliği olmadan `Doxyfile` içine ekleyip mevcut `html/`
dizinini yerinde güncelliyordu. Üç araç da ön doğrulama, `realpath` tabanlı
aygıt/sembolik bağlantı reddi, PE kontrolü ve geri almalı atomik değiştirmeyle
güçlendirildi; Linux CTest üzerindeki [gpu_disk_api.py](../../tests/gpu_disk_api.py)
(`tools.gpu_disk_api`) tüm senaryoları doğrular.

## Uygulama paketleyicileri ve Tracy CSV denetiminde atomik çıktı ile bozuk girdi koruması · D7.9

[paketle-windows-editor.py](../../scripts/paketle-windows-editor.py) daha önce
boş yol dizgelerini `Path("")` ile çalışma dizinine çevirebiliyor, çıktı
klasöründeki mevcut paket alt dizinini `rmtree` ile silebiliyor, ikili
biçimi (PE) doğrulamadan doğrudan nihai `.zip` ve `.sha256` yollarına
yazabiliyordu. [paketle-uygulamalar.sh](../../scripts/paketle-uygulamalar.sh)
boş argümanları `${1:-...}` ile sessizce varsayılana döndürüp ELF olmayan
dosyaları ve kırık `editor-data` bağlantılarını doğrudan nihai `.tar.gz`
üzerine yazabiliyordu. [tracy-kontrol.py](../../scripts/tracy-kontrol.py)
ise `DictReader` ile eksik sütun, `NaN`/`Inf`, boş/ondalık `exec_time_ns`
ve kesik satırlarda ham istisna veriyordu. Üç araç da ön doğrulama, geçici
sahneleme, `fsync`/atomik değiştirme, ELF/PE ve sıkı CSV şema denetimleriyle
güçlendirildi; Linux CTest üzerindeki
[packaging_tracy.py](../../tests/packaging_tracy.py)
(`tools.packaging_tracy`) tüm senaryoları doğrular.

## Hata tekrarı paketinde sıkı onay, kişisel veri ve kod enjeksiyonu koruması · D7.8

[hata-tekrar.py](../../scripts/hata-tekrar.py) daha önce `consent` alanı için
yalnız doğruluk kontrolü yaptığından `"false"` veya `1` gibi `bool` dışı
değerleri onaylı kabul edebiliyor, yalnız `user_note`/`local_path` alanlarını
sildiği için yabancı kişisel alanları sızdırabiliyor, `zip` ile kesik kareleri
ve `NaN` koordinatlarını sessizce atlayabiliyor ve `export_minimal_regression`
içinde doğrulanmamış şablon değerlerini atomik olmayan yazımla diske
bırakabiliyordu. Onay `is True` ile sınırlandı, izin listesi ve genişletilmiş
yol/URL kimlik maskelemesi eklendi, sapma kontrolü eksik/fazla kare ve düğümleri
denetleyecek biçimde güncellendi ve üretim `ast.parse` ile atomik değiştirmeye
alındı. Linux CTest üzerindeki [crash_repro.py](../../tests/crash_repro.py)
(`tools.crash_repro`) tüm bu senaryoları doğrular.

## Sahne birleştirme ve atlas aktarımında çakışma ile yedek koruması · D7.7

[sahne-birlestir.py](../../scripts/sahne-birlestir.py) daha önce `checksum=`
FNV-1a değerini, bozuk alan/UTF-8 verisini ve birleşik sahnedeki ebeveyn
döngülerini veya eksik ebeveynleri doğrulamıyor, yanlış `--choose` değerini
sessizce varsayılana çevirebiliyordu; ayrıca [studyo-birlestir.py](../../scripts/studyo-birlestir.py)
ile birlikte küçük uçlu (`<f`) float hex kullandığından `src/editor/scene.c`
büyük uçlu (`>f`, `1.0f = 3f800000`, `NaN = 7fc00000`, `Inf = 7f800000`)
sahneleriyle uyuşmuyordu. [atlas-aktar.py](../../scripts/atlas-aktar.py)
ise yalnız ilk 24 bayt PNG başlığına bakıyor ve doğrulamadan önce `.bak`
yedeğinin üzerine yazıyordu. İki betik de ön doğrulama, `>f` hex float uyumu
ve atomik değiştirme ile güncellendi; Linux CTest üzerindeki
[merge_atlas.py](../../tests/merge_atlas.py) (`tools.merge_atlas`) çakışma,
bozuk girdi, `.bak` koruma ve bayt düzeyinde geri alma senaryolarını doğrular.

## Paketleme ve varlık denetiminde bozuk girdi ile önceki çıktı koruması · D7.6

[oyun-paketle.py](../../scripts/oyun-paketle.py) daha önce proje, sahne ve kural
sağlama toplamlarını, eksik/harf uyumsuz varlıkları ve çalıştırılabilirlik
koşulunu doğrulamadan doğrudan hedef klasörde geçici dizin açıyordu;
[varlik-denetle.py](../../scripts/varlik-denetle.py) ise bozuk UTF-8, yanlış
sağlama toplamı ve geçersiz `--remap` girdilerini sessizce atlayabiliyordu.
İki betik de bağımsız tek dosya yapısını koruyarak sıkı FNV-1a ve göreli yol
denetimi ile güncellendi; paketleme yalnız geçerli girdide geçici dizinden
atomik olarak arşive ve `.sha256` dosyasına taşınıyor. Linux CTest üzerindeki
[packager_audit.py](../../tests/packager_audit.py) (`tools.packager_audit`)
eksik varlık, harf çakışması, bozuk girdi ve önceki çıktı koruma
senaryolarını doğrular.

## Bağımsız oyuncuda pencere öncesi argüman ve yol doğrulaması · D7.5

[player.c](../../apps/player/player.c) daha önce `--smoke-frames` olmadan verilen
test seçeneklerini sessizce temizleyip etkileşimli döngüye düşüyor, 6 argümanlı
kipte pencere boyutlarını `(uint32_t)atoi` ile taşmaya açık çeviriyor ve
proje/sahne/girdi doğrulamasından önce SDL penceresi ile Vulkan çizicisini
açıyordu. `parse_int_range`, `is_regular_file` ve `is_valid_output_path`
yardımcıları ile tüm giriş doğrulamaları `mt_window_create` öncesine taşındı;
[player_args.cmake](../../tests/player_args.cmake) (`player.invalid_args`)
geçersiz çağrıların video başlatmadan çıkış kodu 1 ile reddedildiğini ve
geçerli girdilerin video aşamasına ulaştığını CTest üzerinde sınar.

## Wayland küçültme sırasında bekleyen etkinleştirme yapılandırması · D7.4

Wayland `xdg_toplevel` durumunda küçültme bayrağı bulunmadığından SDL3
`SDL_MinimizeWindow` isteği eşzamansız yollar ve `SDL_WINDOW_MINIMIZED`
bayrağını yerel olarak kurar. İlk haritalama hemen sonrasında uçuşta kalan
bir `ACTIVATED` `configure` olayı bu bayrağı sıfırlayıp sahte
`SDL_EVENT_WINDOW_RESTORED` üretebilir; pencere kısa süre sonra odak
kaybettiğinde bayrak tekrar kurulmadığı için `renderer.present` aşama 2'de
zaman aşımına düşer. [window.c](../../src/platform/window.c) küçültme öncesi
ve sonrası `SDL_SyncWindow` ile bekleyen yapılandırmaları tüketir, gecikmiş
ilk haritalama etkinleştirmesinde küçültmeyi yeniler ve ara sahte olayları
süzer. [window_repeat.c](../../tests/window_repeat.c) geçersiz pencere
çağrılarını ve olay süzme sırasını doğrular.

## Sahneyi silmeden önce geçişi doğrula · #163

[Silme akışında](../../apps/studio/workspace.c) önceki hata, kalan sahne
yüklenemediğinde ana dosyayı ve beş yan dosyayı kaybettiriyordu.
Geçiş verisini ayrı yükle. Kaynakları geri alınabilir biçimde taşı ve en
son başlangıç kaydını değiştir. Mevcut geçici dosyayı açma veya silme.
[Deney](../../scripts/studyo-coklu-sahne.py) her hata için bütün proje ağacını
önceki haliyle, dosya içerikleri dahil karşılaştırır.

## Windows GPU testlerini paketle birlikte güncelle · #162

`renderer.resize` eklenince CTest listesi değişti, Windows arşivinin
izin listesi eski kaldı. [Paketleyicide](../../scripts/gpu-paketi.py)
her testin komutunu ayrı tut, ortak ikiliyi yalnız bir kez ekle.
[Windows deneyi](../../.github/workflows/windows-gpu.yml) yazılım sürücüsünde
boyutlandırma ve sunumun geçtiğini, yalnız donanım koşulunun reddedildiğini
denetler. Test sayısı değişirse bu deneyi ve [rehberi](../WINDOWS_GPU.md) incele.

## Seçim ile çizim sırasını ayrı doğrula · #161

Proje açılırken ilk nesne seçiliyor ve grup temizleniyordu. Eski deney
yalnızca sıra, ebeveyn ve görünürlüğü karşılaştırdığı için seçim kaybını
yakalayamıyordu. [Yeni süreç deneyi](../../scripts/studyo-zorder-hizala.py)
ilk sırada olmayan birincil kimliği ve sahne sırasından farklı bir grubu
karşılaştırır. Hedefe taşıma sırasında oluşturulan hata sonrasında önceki
sahne ve seçimin birlikte kaldığını da denetler.

## Wayland `xdg-shell` programatik pencere geri açma sınırı ve `libdecor-gtk` · 27 Aralık 2026

Wayland `xdg_toplevel` protokolünde `set_minimized` vardır ancak `unset_minimized`
isteği yoktur; SDL3 `SDL_RestoreWindow` çağrısı küçültülmüş Wayland penceresini
geri açamadığı halde `true` döndürür ve `renderer.present` aşama 4'te zaman
aşımına düşer. [window.c](../../src/platform/window.c) içinde Wayland sürücüsünde
küçültülmüş pencereyi geri açma isteği dürüstçe `MT_ERROR_UNSUPPORTED` döndürür;
[clear.c](../../examples/clear.c) küçültme sırasında çizimin durduğunu doğrulayıp
temiz sonlanır, X11 üzerinde tam geri yükleme döngüsü çalışmaya devam eder.
Ayrıca çok pencereli Wayland LSan koşusunda `libdecor-gtk.so` içindeki tekil
8 baytlık dış tahsis [lsan.supp](../../cmake/lsan.supp) içine dar biçimde eklendi.

## 27 Aralık 2026 · Sahne listesini ve sürümü koru

Dizin taraması 16 girişten sonra başarıyla kesiliyor, hedef seçici aynı
sınırı ayrı bir dizide tekrarlıyordu. [Çoklu sahne deneyi](../../scripts/studyo-coklu-sahne.py)
65 sahneyi açıp 66. dosyayı oluşturur. Okuyucunun sürümü reddetmesi tek
başına yeterli değildir. [Kayıt testi](../../tests/editor_scene.c) daha yeni
şemayla yazma girişiminden sonra önceki v1 belgesini tekrar açar.

## 27 Aralık 2026 · Yan dosyaları eksiksiz aç

Eski yazıcı adsız katmanı boş son alanla kaydedebiliyor. Okuyucu bu
alanı zorunlu sayınca katmanlar kayboluyordu. [Gizmo testi](../../tests/studio/gizmo_test.c)
yeniden açılan adsız katmanın görünürlüğünü denetler. Ayrıca prefab
okumasının kapasiteye gelince başarıyla kesilmesi eksik kayda yol açıyordu.
[Katman testi](../../tests/studio/layers_test.c) 17 katman ve 129 bağlantıyı
geri okur. Bozuk son satırda önceki veri korunmalıdır.

## 27 Aralık 2026 · Sahne ile aynı boyutta çalışma alanı

Nesne sayısı dinamikken ağaç gezinmesindeki sabit 256 elemanlı ziyaret
dizisi, üst düzeyde az sayıda kök bulunan büyük sahnelerde sınır dışı
erişime açıktı. Yalnız çizilecek satır sayısını sınırlamak yeterli olmaz.
Dizinleri gerçek sahne boyutuna göre ayır. [Ölçek deneyi](../../tests/studio/foundation_test.c)
geniş ve derin ağaç, daraltma, çoklu seçim ve kilitleri birlikte doğrular.

## `#160` bağımsız kabul regresyonları: `2×` ayırıcı tutma payı ve `--parity-preview` harici `F1` olayı · #160

`#160` bağımsız kabulünde iki gerçek regresyon yakalandı ve kök nedenleri
ayrıştırıldı:
(1) **Wayland `2×` `studyo-olcek.py` (`step=5 picked=9`, beklenen `0`)**:
[sim.c](../../apps/studio/sim.c) `studio_splitter_hit` tutma paylarını
`layout_window_density(s)` ile çarptığında (`v_pad = 5.0f * d`,
`h_pad_down = 3.5f * d`), tüm UI yerleşimi ham piksel uzayında sabit
ölçülü olduğu için `2×` (`2720×1648`) yoğunlukta `v_pad = 10 px` oldu ve
[placement.c](../../apps/studio/placement.c) adım 4'teki `(v.x + 8, v.y + 8)`
boş alan tıklaması Outliner ayırıcısı (`split = 1`) tarafından yutuldu
(`h_pad_down = 7 px` de `split_y + 4` alt panel sekmelerine taşıyordu).
`2×`'te `zoom=160.000` ise 20 Aralık 2026 [README.md](../../apps/studio/README.md)
kayıtlı orijinal davranışıdır (`2210/16 * 1.2` -> `fminf(160.0f, ...)`).
`layout_window_density` kaldırılarak `studio_splitter_hit` sabit piksel
paylarına (`v_pad = 5.0f`, `h_pad_up = 5.0f`, `h_pad_down = 3.5f`) alındı.
(2) **X11 `studyo-eslik.py` (`state_diff=0`, `PAE=51400..61937`)**:
Piksel farkı yalnızca F1 Performance HUD dikdörtgenindeydi
(`240×44+598+44`); bu alan dışındaki tüm `850×568` piksellerinde
`max_outside_hud = 1` (`PAE = 257`, `#160` layout/ayırıcı/viewport
geometrisinden `0` regresyon). Saf `libSDL3.so.0` probu ve `gdb` ile
X11/XWayland oturumunda yeni pencereye harici `SDL_EVENT_KEY_DOWN`
(`SDLK_F1`, `scancode=58`, `raw=67`) geldiği ve
[editor.c](../../apps/studio/editor.c) `--parity-preview` döngüsünün bunu
işleyip `s->show_perf_hud = true` yaptığı kanıtlandı. `--parity-preview`
olay döngüsü [player.c](../../apps/player/player.c) ile simetrik biçimde
yalnızca `SDL_EVENT_QUIT` / `SDL_EVENT_WINDOW_CLOSE_REQUESTED` işleyecek
şekilde yalıtıldı (`--test-perf-hud` oynatma içi F1 davranışı korundu).
Regresyon kontrolü: `env -u SDL_VIDEODRIVER -u SDL_VIDEO_DRIVER
SDL_AUDIO_DRIVER=dummy python3 scripts/studyo-olcek.py
build-gpu/mathot-editor` (`1×`/`2×` `step=5 picked=0`),
`SDL_VIDEO_DRIVER=x11 SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy python3
scripts/studyo-eslik.py build-gpu/mathot-editor build-gpu/mathot-player`
(`state_diff=0 PAE=257`), `studyo-perf-hud.py` ve `studyo-ayirici.py`.

## `#160` panel/Content Drawer SDL testi: metin odağı, `F11` ve opak geçmiş API · #160

Yeni `--test-panels-160` (`tests/studio/layout_test.c`) kabul testi
yazılırken üç test düzeneği noktası doğrulandı:
(1) `s->editing == true` iken `SDLK_2` göndermek aracı `Tile` moduna
çevirmek yerine metin kutusuna yazdı (beklenen odak koruması); araç
değişikliği `focus`/`history` undo-redo doğrulaması tamamlandıktan sonra
`TOOL, 1` tıklamasıyla yapıldı.
(2) `Console` sekmesi açıkken (`s->show_log == true`) ilk `F11` alt
paneli gizlemek yerine `Content Drawer`'a geçirir; alt paneli gizlemek
için ikinci `F11` gerekir (`editor.c` belgeli davranışı).
(3) `MtEditorHistory` opak yapı olduğu için iç `count` alanı yerine
`mt_editor_history_push` / `mt_editor_history_undo` /
`mt_editor_history_redo` genel C23 API'siyle (`bool *out_applied`) üç
ayırıcı sürükleme sonrası gerçek geri alma/yineleme bütünlüğü doğrulandı.
Regresyon kontrolü: `SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy
build-gpu/mathot-editor --test-panels-160 ...` ve
`--test-panels-160-compact ...` (`clipped=0 overlap=0`).

## Test içi `gizmo` sürükleme noktası, tarihçe başlangıç kaydı ve `layer_count` · #159

Yeni [gizmo_test.c](../../tests/studio/gizmo_test.c) kabul testi
yazılırken üç test düzeneği hatası yakalandı:
(1) İki ekran noktası arasında doğrusal ara nokta alınırken
`(a + b) * 0.55f` yazmak `a + (b - a) * 0.55f` yerine yanlış piksele
isabet ediyordu.
(2) `mt_editor_history_push` ile kurulum sonrası 2. kez `SDLK_Z`
göndermek başlangıçtaki boş sahneye (`count=0`) dönüp `find_node(s, 1)`
sonucunu `NULL` yaptı; hem `NULL` koruması hem de tam tek atomik kayıt
doğrulaması (`1× Z` tam başlangıç, `1× Y` tam son konum) kullanıldı.
(3) Katman kilidi sınamasında `s->layers[0].locked = true` yanında
`s->layer_count >= 1` ayarlanmadığında `studio_node_layer_locked` `false`
döndü.
Regresyon kontrolü: `python3 scripts/studyo-gizmo.py build-gpu/mathot-editor --shots-dir /tmp/mathot-159-shots`
(`1360×824` ve `960×660`, `clipped=0`, `bounds_ratio=1.600`, yeni süreç
`gizmo_reopen_ok`).

## `studyo-windows.cmd` `--test-anim-save` ve `editor_scene.mtscene` koruması · #158

Windows GPU CI `52088674565` koşusunda `--test-anim-save` adım 8'de
başarısız oldu. Kök neden `scripts/studyo-windows.cmd` içinde daha önce
aynı `%run%` çalışma dizininde koşan `--test-rules` adımının
`editor_scene.mtscene` (ve yan dosyalarını) yazması ve
[editor.c](../../apps/studio/editor.c) `save_current` yolunun proje dışı örnek
sahnede `!s->opened` iken var olan `editor_scene.mtscene` dosyasını
bilinçli olarak korumasıdır. Kayıt koruması değiştirilmedi;
[studyo-windows.cmd](../../scripts/studyo-windows.cmd) içinde
`--test-anim-save` ve `--test-anim-reload` aynı yeni ayrı alt dizine
(`%run%\anim`) taşındı ve loglar mevcut `%run%` altında bırakıldı.
Regresyon kontrolü: aynı temiz dizinde `--test-rules` sonra
`--test-anim-save` adım 8'de başarısız olur (`editor_scene.*` SHA256
korunur); ayrı alt dizinde `anim-save` ve `anim-reload` geçer, önceki
dosyalar korunur; ayrıca CTest.

## Windows `psapi.h` başlık sırası · #157

`apps/studio/frame_perf_test.c` içinde `_WIN32` dalında `<psapi.h>`,
`<windows.h>` öncesinde eklendiği için Windows GPU CI `52088355883`
koşusunda `HANDLE`/`DWORD` tanımsız kaldı. [perf_test.c](../../tests/studio/perf_test.c)
içindeki doğru sıra (`<windows.h>` önce, `<psapi.h>` sonra) uygulandı;
`.clang-format` `SortIncludes: Never` ayarlıdır ve ek bağlama bayrağı
(`CMakeLists.txt`) gerekmedi. Regresyon kontrolü:
`bash scripts/windows-gpu.sh` (`240/240` çapraz derleme + `mathot-windows-gpu.zip`)
ve Linux CTest (`build` `44/44`, `build-gpu` `46/46`).

## Kare başına Vulkan tanımlayıcı tahsisi, doku arama ve test probu tuzakları · #155

Çok nesneli ve çok animasyonlu 2D sahnede (`128` nesne, `16` klip) gerçek
kare başı tahsis ölçümü üç kök bulgu ortaya çıkardı:
(1) [sprites.c](../../src/renderer/vulkan/sprites.c) `bind_textures` her
karede `vkResetDescriptorPool` + draw başına
`vkAllocateDescriptorSets`/`vkUpdateDescriptorSets` çağırdığı için Mesa
`llvmpipe` üzerinde `editor_edit` için kare başına `3298` (`395.760` /
120 kare) tahsis üretiyordu; her `MtGpuTexture` için `256`'lık serbest
bırakılabilir havuz parçalarından kalıcı `VkDescriptorSet` önbelleğine
geçilerek bu maliyet `18/kare` düzeyine (-%99.5) düşürüldü ve
`destroy_texture` slot geri kazanımı [sprites.c](../../tests/sprites.c)
`check_descriptor_churn` (`300` doku) ile güvenceye alındı.
(2) `mt_vk_texture` içindeki doğrusal bağlı liste taraması (~375 doku)
ve `view.c` tekil sprite/çizgi çağrıları CPU `draw` süresini `1.0–1.35 ms`
düzeyine çıkarıyordu; O(1) açık adresli doku tablosu ve birebir sıralı
yığın gönderimiyle CPU `draw` süresi `0.14–0.18 ms` düzeyine (5.6–8.5×
hızlanma) indirildi (`PAE=0`).
(3) Ölçüm düzeneğinde iki tuzak yakalandı: (a) Linux PIE yürütülebilirinde
`__attribute__((weak))` sembolü `LD_PRELOAD` probuna bağlanmadan `NULL`
çözümlendi; `dlsym(RTLD_DEFAULT, ...)` kullanıp betikte `probe == 1`
doğrulaması zorunlu kılındı. (b) `mathot-atlas-v1` JSON'ında `"image"`
alanı atlas dosyasının dizinine göreli olduğundan `"assets/sheet_a.png"`
yazmak atlasları sessizce bozuk işaretleyip `! Missing` yedek metniyle
draw sayısını şişirdi; testte `!s->non_color_error_drawn` ve
`!s->atlases[i].broken` zorunlu kontrolü eklendi. Regresyon kontrolü:
`scripts/studyo-kare-olcum.py`, `renderer.sprites` (`check_descriptor_churn`),
ASan/UBSan/LSan `67/67` (NVIDIA ve `llvmpipe`) ve `#36`/`#56`/`#81`/`#124`
performans testleridir.

## Linux LSan GPU testlerinde `dlclose` unmap ve dar dış bastırma · #153

Birleşik ASan/UBSan/LSan tam GPU koşusunda 13 GPU testinin tamamı
sızıntı bildirdi (`llvmpipe` `50184–50296 B`, NVIDIA `77880–89048 B`,
Wayland `312950–335114 B`) ve yığın izlerinin çoğu `<unknown module>`
göründü. Kök neden iki parçalıdır: (1) `SDL_QuitSubSystem` ve
`vkDestroyInstance` çıkıştan önce `dlopen` ile yüklenen `libX11.so.6`,
`libvulkan_lvp.so`, `libvulkan_radeon.so`, `libnvidia-glcore.so` ve
`libnvidia-glsi.so` kitaplıklarını `dlclose` ile bellekten kaldırır; bu
hem `libX11`/Mesa'nın global `.bss`/`.data` köklerini LSan taramasından
düşürerek sahte sızıntı üretir hem de NVIDIA yığın çerçevelerini
`<unknown module>` yapar. (2) NVIDIA `620.85.02` (`libnvidia-glcore.so`,
`libnvidia-glsi.so`, `libdbus-1.so`) ve Wayland dekorasyon yığını
(`libfontconfig.so`) `dlclose` engellense bile iç tahsisleri serbest
bırakmaz; bu motoru bağlamayan bağımsız SDL3+Vulkan denemesiyle bayt bayt
kanıtlandı. Genel `<unknown module>`, `libSDL3`, `libvulkan` veya motor
bastırması kullanmak gerçek motor sızıntılarını maskeleyeceğinden
yasaktır. Kalıcı çözüm olarak [cmake/Sanitizer.cmake](../../cmake/Sanitizer.cmake)
yalnızca Linux ASan/LSan GPU test hedeflerine
[tests/lsan_nodelete.c](../../tests/lsan_nodelete.c) bağlar (`libmathot.a`
ve normal derleme etkilenmez) ve 13 GPU testine dar
[cmake/lsan.supp](../../cmake/lsan.supp) dosyasını ekler. Regresyon
kontrolü: NVIDIA X11 `67/67`, Mesa `llvmpipe` X11 `67/67` (`0` bastırma),
grafiksiz `60/60`, hata yolları ve `cmake/lsan.supp` etkinken gerçek bir
motor tahsis sızıntısının (`mt_renderer_capture` / `malloc`) LSan ile
yakalanmasıdır.

## Birleşik teslimde `Rules` etiket kırpması ve `SDL_VIDEODRIVER` yalıtımı · #152 / #154

`#152` birleşik teslim kurulum testi (`tests/studio/delivery_test.c`)
son adımda `Rules` sekmesinde kalıp `s->ui_clipped_count == 0` denetlediğinde
`clipped=1` raporladı. Kök neden `apps/studio/view.c` (`rule_browser`)
satır düzeninde `"+10 Score"` metninin (`font=0`, `65 px`) `64.0f` genişlik
sınırını `1 px` aşmasıydı (`#152` sırasında `FILTER, 4` sekmesine geçiş
kırpmayı gizlemişti). `#154` ile `rule_browser` sütunları `th->space_xs`
(`4 px`) aralığı, `trig_w = 50.0f` (`"Collide"` `48 px`), `act_w = 68.0f`
(`"+10 Score"` `65 px`) ve `detail_x = act_x + act_w + col_gap`
(`row_r.x + 152.0f`) olarak düzeltildi; `delivery_test.c` sekme değişimi
olmadan `Rules` görünümünde (`tab=rules rules_hits_ok=1 clipped=0`) hem
kayıt öncesi hem kayıt sonrası kırpma/çakışma denetler, `rules_test.c` ve
`scripts/studyo-kurallar.py` ise iki boyutta (`1360×824`, `960×660`) tüm
4 kural türünü (`Input/Move`, `Collide/Audio`, `Collide/+10 Score`,
`Timer/Scene`) ve `+10 Score` satır tıklama davranışını doğrular. Ayrıca
`scripts/studyo-teslim.py` X11 ortamında (`SDL_VIDEODRIVER=x11`) çalıştırılırken
içindeki `studyo-olcek.py` başsız Mutter Wayland oturumunun çakışmaması için
ölçek alt sürecinde `SDL_VIDEODRIVER`/`SDL_VIDEO_DRIVER` temizlenmelidir.
Regresyon kontrolü: `SDL_VIDEODRIVER=x11 SDL_AUDIO_DRIVER=dummy python3
scripts/studyo-teslim.py build-gpu` ve `SDL_VIDEODRIVER=x11
SDL_AUDIO_DRIVER=dummy python3 scripts/studyo-kurallar.py
build-gpu/mathot-editor --shots-dir /tmp/mathot-154-shots` iki pencere
boyutunda (`1360×824`, `960×660`) gerçek `Rules` görünümünde `clipped=0`,
sıfır tıklama çakışması, ayrı süreç yeniden açma + `File`/`Tools` paketleme,
taşınan Unicode paket başlatıcısında tek koşuda 24 kare kural/ses/animasyon
eşliği + piksel kanıtı, 5 eksik kaynak tanısı, atomik kayıt hatası koruması
ve `two_scales=ok` denetimini birlikte sınar.

## Seçim/geçmiş tutarlılığı, katman kilidi ve negatif/off-grid Snap · #151

Önceki `apps/studio/editor.c` ve `apps/studio/sim.c` yollarında
`studio_node_layer_locked` yalnız bazı noktalarda denetleniyor,
`Undo`/`Redo` veya silme sonrası `multi_sel` ile `selected` dizinleri
uyumsuz kalabiliyor ve `snap_step_pos` olmadan off-grid/negatif başlangıçta
`nudge`/çoğaltma ızgara dışına düşebiliyordu. Düzeltme olarak `node_locked`
tüm seçim/hizalama/taşıma/silme yollarına bağlandı, sahne değiştiren
işlemler atomik sonraki sahne kopyasıyla `mt_editor_history_push`
kullandı ve `reconcile_selection` eklendi. Regresyon kontrolü:
[ergonomy_test.c](../../tests/studio/ergonomy_test.c) ve
[studyo-ergonomi.py](../../tools/mathot_cli.py) (`--test-ergonomy`,
`--test-ergonomy-compact`, `--test-ergonomy-reopen`) gerçek UI/klavye
girdileriyle tüm koruma, Snap (`0.25/0.5/1/2`), undo/redo dal iptali ve
yeniden açma eşliğini sınar; test-only kurulumlar (`ParentA`/`ChildB`/
`LayerLockedC` ve `s->layers[0]` ataması) yorumla ayrılır.

## `-Wformat=2` sabit biçim dizgeleri ve Content Drawer ağaç düzeni · #150

`mathot-editor` ve `mathot-player` hedeflerine `-Wformat=2` eklendiğinde
[sim.c](../../apps/studio/sim.c) içindeki `resolve_runtime_scene_path`
biçim dizgesi dizisi (`fmts[i]`) `-Wformat-nonliteral` uyarısı üretti ve
[editor.c](../../apps/studio/editor.c) içindeki koşullu biçim dizgesi sabit
literal biçimine çevrildi. Ayrıca 2 sütunlu Content Drawer klasör
ağacında `FOLDER_TOGGLE` tıklama kutusu `FOLDER_SELECT` kutusunun içine
bindiğinde çakışma denetimi (`studyo-raf.py`) bunu örtüşme sayabilirdi;
`FOLDER_TOGGLE` ve `FOLDER_SELECT` kutuları yatay olarak ayrıldı ve sol
sütun yüksekliği varsayılan `172 px` alt panelde 3 tam klasör satırı
gösterecek biçimde dengelendi. Regresyon kontrolü: `-Wformat=2` ile
uyarısız derleme, `44/44` CTest, iki boyutta
`scripts/studyo-cekmece.py`, `--test-theme`/`--test-theme-compact` ve
Wayland `scripts/studyo-raf.py` (`overlap=0`).

## Inspector sayaç biçimi · #149

Copy etiketi 1 px tolerans yüzünden kesildi. Katı metin ölçümü ve
14 px kopya ikonu eklendi. Tekil/çoğul sayaç biçiminde yanlış
variadik argüman dizisi Atlas çiziminde SIGSEGV üretti. Sabit biçim
dizgesi ve tür uyumlu argümanlar kullan; `-Wformat=2` ve bağlı klip
ile zaman çizelgesinde bir/iki kareyi gerçek editörde iki boyutta sına.
- #147 sırasında `studio_atlas_import` kaynak PNG dosyasını `assets/`
  altına kopyalayıp yalnız `studio_atlases_reload(s)` çağırdı ancak
  `studio_reload_assets(s)` çağırmadı; bu nedenle yeni aktarılan atlas
  PNG'si medya rafında (`s->media[]`) hemen görünmedi ve bu PNG'yi
  kullanan nesnede oynatmaya geçildiğinde `diagnose_scene` `Eksik doku`
  tanısı üretip `s->filter = 3` (`Tanı`) sekmesine geçti. Ayrıca aynı
  karede `studio_test_click_at` ile çoklu tıklama ve
  `studio_test_key(SDLK_SPACE)` kuyruğa atıldığında oynatma durumu
  beklenenden erken değişebildi. Kalıcı düzeltme olarak
  `studio_atlas_import` ([atlas.c](../../apps/studio/atlas.c)) mevcut
  `studio_reload_assets(s)` ([library.c](../../apps/studio/library.c))
  akışını çağıracak ve aktif sekme, PNG seçimi ile kararlı atlas kare
  kimliğini koruyacak biçimde güncellendi;
  [sprite_anim_test.c](../../tests/studio/sprite_anim_test.c) içindeki
  geçici `studio_reload_assets(s)` adımı kaldırılarak iki pencere
  boyutunda (`1360×824`, `960×660`) import sonrası anlık medya rafı
  kartı görünürlüğü (`ASSET`) ile `atlas_format_ok` içinde
  `media_immediate=1 sel_preserve=1` regresyonları eklendi. İlk
  varsayılan Wayland atlas denemesi `VkResult 5` verdi, X11
  (`SDL_VIDEODRIVER=x11`) tekrarı geçti; grafik doğrulamasında video
  sürücüsü ve hata kodu her zaman ayrı kaydedilmelidir. Regresyon
  kontrolü `44/44` çekirdek CTest ile X11 üzerinde
  `scripts/studyo-atlas-anim.py` ve `scripts/studyo-sprite-anim.py`
  koşusudur. Teslimden önce değişen C/H dosyalarında CI `clang-format`
  18 kontrolü unutulmamalıdır.

- #146 ilk CI (`51979774222`, `7/8`) biçim kontrolünde
  `apps/studio/studio.h:25` satırındaki `STUDIO_ANIM_SRC_NONE`
  Doxygen yorumu `clang-format` 18.1.8 ile hizalama hatası verdi. Kök
  neden yerel `clang-format` sürümünün (23.1.8) CI'daki sürümle
  (18.1.8) farklı yorum hizalama kuralı uygulamasıdır. Satır `7b1bd57`
  ile `clang-format` 18.1.8'e göre düzeltildi ve son CI `51980151076`
  `8/8` geçti (`2b5ac66` uygulama). Tekrarını önlemek için teslimden
  önce değişen tüm C/H dosyalarında `clang-format` sürüm 18
  (`--dry-run --Werror`) kontrolü çalıştır.

- #146 sırasında `tests/studio/sprite_anim_test.c` içinde sahne
  nesnelerinin ön kurulumu, başlangıç ve `Bağla` öncesi
  `s->selected_asset` seçimi, kamera `home_zoom` hizalaması,
  `switch`/`restart` kurulumu ve `save_fail_commit` hata enjeksiyonu
  gibi test-only atamalar gerçek UI eylemleriyle (`+PNG`, `Bağla`,
  `PNG>`, `+ms`, `Tek`/`Döngü`, `Sil`, `S`, `Space`) aynı akışta yer
  aldı. Önceki kayıttaki kompakt modda `PNG>` düğmesinin gizli olduğu
  ifadesi yanlıştı: `PNG>` iki boyutta da (`1360×824`, `960×660`)
  görünürdü ve `next_fallback=0` ile tamamlandı. Test-only atamaları
  yorum ve raporda gerçek UI adımlarından açıkça ayır; teslimden önce
  değişen tüm C dosyalarında `clang-format --dry-run --Werror` ve
  `python3 scripts/studyo-sprite-anim.py` doğrulaması çalıştır.

- #141 sırasında `apps/studio/editor.c` içindeki eski `frames < 11` çıkış
  koşulu `14` adımlık animasyon kabul testinin eksik tamamlanmasını
  kabul edebilirdi. Tek `anim_limit` değişkeniyle
  (`anim_reload ? 2 : STUDIO_ANIM_SAVE_STEPS`) giderildi; regresyon
  kontrolü olarak iki boyutta (`1360×824`, `960×660`) `anim_save_ok`
  ve ayrı süreçte `anim_reload_ok` çıktıları doğrulanır.

- #144 sırasında özel düzende `F11` kapatıldığında başlık araçları
  örtüyordu. Varsayılan `40 px` başlık payı korunarak düzeltildi.
  Regresyon kontrolü olarak `--test-shell` ve `--test-shell-compact`
  ile iki boyutta 19 karenin her birinde başlık sınırı ile `F9`, `F10`,
  `F11`, `F12` geçişleri ve `scripts/studyo-duzen.py` ile kayıt,
  yeniden açma ve bozuk düzen sınanır.

- #143 sırasında editör katmanı oynatma sırasındaki oyun görüntüsüne
  karıştı. Editör katmanını `!playing` koşuluyla oyundan ayır, editör
  ve oynatıcı hedeflerini birlikte derle ve regresyon için
  `scripts/studyo-eslik.py build-gpu/mathot-editor build-gpu/mathot-player`
  (`state_diff=0`, `PAE=257`) ile doğrula.

- #128 sırasında `<sahne>.prefabs` yan dosyası `apps/studio/editor.c` içinde
  `studio_save_bundle` dışında ve dönüş değeri yoksayılarak yazıldığı,
  `studio_prefab_refs_save` sabit `.tmp` kullandığı ve `studio_edit_hash`
  `prefab_refs` alanlarını kapsamadığı için `.prefabs` yazım engelinde
  `.mtscene` güncellenmiş kalıyordu. `.prefabs` 6. atomik paket dosyası
  olarak `studio_save_bundle` içine, `prefab_refs` de `studio_edit_hash`
  içine alındı; `scripts/studyo-prefab-ui.py` (`atomic=1`) `.prefabs`
  dizin engeliyle geri almayı sınar.

- #97 sırasında varlık rafındaki PNG/WAV bırakma ipucu sabit `x=508`
  konumuna çizildiği için `Efekt` (`x=501`) ve `Kural` (`x=569`)
  sekmelerinin üzerine biniyordu; dar pencerede gizlemek ise keşfedilebilirliği
  bozuyordu. İpucu geniş alanda sekmelerin sağına (`x=644`), dar alanda
  sekmelerin alt satırına alındı ve `scripts/studyo-raf.py` iki boyutta ve
  iki ölçekte (`1×`, `2×`) tüm raf sınırlarının kesişmediğini denetler.

- #95 sırasında beş sahne dosyası (`.mtscene`, `.tiles`, `.rules`, `.anim`,
  `.fx`) sırayla hedefe taşındığından son dosyada oluşan yazma engeli
  önceki dosyaları değiştirilmiş bırakıyordu. Tüm dosyaları önce ayrı
  geçici yollara yazıp (`wbx`, başkasının `.tmp` dosyasına dokunmadan)
  ardından yedekleyerek taşıyan ve hatada geri alan `studio_save_bundle`
  eklendi; geri alma hatasında kurtarılabilir `.bak` kopyaları korunur.
  İki boyutlu Linux (`scripts/studyo-koruma.py`) ve Windows 10 VM
  (`scripts/studyo-windows.cmd`) kontrolleri regresyon kontrolüdür.

- #94 sırasında zaman çizelgesi ve efektler kayıt karşılaştırmasının
  dışında kalıyor, yazma sonucu denetlenmiyordu. Her kalıcı alanı tek
  başına değiştir. Geçici oynatma durumunu dışarıda tut. Her yan dosyayı
  ayrı engelle ve yeni süreçte kayıtlı değerleri karşılaştır. İşaretsiz
  süre okurken eksi işaretini ve taşmayı dönüşümden önce denetle.

- #93 için yalnız nesne ve kuralları karşılaştırmak karo düzenlemesini
  görünmez kılıyordu. Birleşik hücre iki katmandaki farkı gizleyebilir.
  Kaydedilen katmanları ayrı karşılaştır. Aynı hücreyi üst üste boya,
  eski haline dön, yazmayı engelle ve yeni süreçte çarpışmayı denetle.

- #92 bağımsız oyunda her çizim karesine bir adım düşmesi nedeniyle
  yavaş sunumda zaman kayboldu. İki uygulamada da geçen süreyi biriktir.
  Kesirli süreyi, çok adımlı kareyi ve uzun beklemeyi ayrı sına. Aynı
  oyun adımlarının farklı sunum hızlarındaki konum ve olaylarını karşılaştır.

- #86 sırasında duraklatılmış önizlemeye doğrudan adım vererek normal
  Oynat döngüsündeki hataların kaçabildiği görüldü. Her iki uygulamada
  aynı süreyi ve yönü ver, her karede sonucu ölç. #92 için ayrıca ilk
  oynatma karesini referans alıp yavaş sunumla gerçek zamanı sına.

- #86 için doğrudan kurulan nesneler gerçek sürüklemedeki en boy
  oranını ve raf görünürlüğünü sınamıyordu. Aynı varlıkları dar ve
  normal pencerede bırak, sürükle ve Özellikler panelinden düzenle.
  Yeniden açılan projelerin dosyalarını ve oynatmayı birlikte karşılaştır.

- #91 öncesinde hız ve süre testte doğrudan atanıyordu. Kuralları
  satır düğmeleriyle düzenle. Alt sınırı, oynatmaya geçilirken bekleyen
  tıklamaları ve yeni süreçteki değerleri ayrı denetle. Başarılı
  oynatmanın sayaçlarını ikinci oynatmada sıfırlanmadan önce yazdır.

- #90 ile örnek testinin kural dizisine doğrudan puan eklediği, kullanıcının
  ise yalnız geçici zamanlayıcıya erişebildiği görüldü. Kuralı düğmeyle
  ekle, yeni süreçte ilk ve sürekli temas puanlarını karşılaştır. Dördüncü
  ve sonraki kuralları dar pencerede de görünürlük denetimine kat.

- #88 için son kayıt karşılaştırması proje kuralı alanlarını da içerir.
  Kural sayısı değişmeden süreyi değiştir, geçici oynatma verisini ayrı
  sına ve yalnız kural yazımı başarısız olduğunda eski dosyayı tekrar oku.
- #89 sırasında Wayland soketi hazırken Mutter DisplayConfig hizmeti
  henüz bulunamadı. İki koşulu aynı süre sınırında ayrı denetle.
  [Gecikme ve hata testini](../../tests/studio_display.py) CI içinde çalıştır.
  Ölçek ve yerleştirme hatalarını yeniden deneyerek gizleme.

- #87 başlığı yalnız yerleşik kuralları sayıyordu. Proje ve yerleşik
  kurallarını birlikte ekleyip temizleme ve yeniden açma sonrası ayrı doğrula.
  #88 için sahne özeti tek başına yeterli değil. Yalnız kural değiştirip
  kapatmayı ve yeni süreçte saklanan sayıyı da denetle.

- #86 denemesinde Windows 10 bölümsüz FAT görüntüsüne sürücü harfi vermedi. MBR üzerinde FAT32 bölümünü 2048. sektörde başlat. Betiği çalıştırmadan önce konukta disk etiketini ve iki paketin commit kaydını doğrula.

- #86 sırasında git diff --check C biçim hatalarını yakalamadı. Göndermeden önce değişen C dosyalarında clang-format --dry-run --Werror çalıştır.
- #86 ile dosyadan okunan kural sayısının yürütmeyi kanıtlamadığı görüldü.
  İki uygulamada aynı proje adımını kullan. Sabit girdiyle hareket, temas,
  puan ve yeniden başlatma sonuçlarını sınayıp kural kaldırılınca sonucu karşılaştır.

- #85 kapsamında paketleyici ve teslim testi aynı zorunlu dosyayı atlıyordu. Derleme dizininden bir uygulamayı eksilterek paketlemeyi sına ve temiz arşivdeki ikiliyi ayrı süreçte çalıştır.

- Başlatıcı dizin değiştirmeden göreli proje yolunu çözmelidir. Mutlak yollarla çalışan teslim testi bu hatayı gizledi. Başka dizinden boşluklu yol ve ayrı proje adıyla argümanları denetle (#84).

- Yapılandırma ile gerçek erişimi ayır. GitHub erişimini ve yerel Git
  yazma iznini komutun çalışacağı ortamda ayrı doğrula.
- Grafik denemelerinde işletim sistemini, SDL video sürücüsünü ve Vulkan
  aygıtını kaydet. Yazılımsal çizim sonucu fiziksel GPU testinin yerini tutmaz.

- #4 kapsamında SDL3 isteğe bağlı olduğundan tüm izlenen C dosyalarını
  clang-tidy aracına vermek SDL3 kurulu olmayan ortamda eksik başlık
  hatasına yol açar. Her yapılandırmayı kendi derleme veritabanıyla
  denetle. [Analiz komutları](../KALITE.md).

Yeni ders için ilgili issue, belirti, kanıtlanmış neden, düzeltme ve
regresyon kontrolünü ekle.

- #7 için yüzey desteği sorgusu başarılı olsa da sunum zincirinin
  kurulumu sürücüde başarısız olabilir. Sonucu denetle, başarısız
  çağrının çıktısını sahiplenme. Aygıt adı ve sürücü ile hatayı kaydet.
  [Ayrı ICD denemeleri](../GRAFIK.md) regresyon kontrolüdür.

- #13 ilk karıştırma denemesinde son ses durunca MT_ERROR_IO oluştu.
  miniaudio 0.11.26 başarılı okumada kalan tamponu sessizlikle doldurup
  daha az etkin kare bildirebilir. Başarılı durum kodunu esas al.
  [Regresyon testi](../../tests/audio.c) hem oynatmadan önce hem de son
  durdurmadan sonra sessiz PCM bekler.

- #15 menü kodunda NULL tanımı grafik başlıklarından dolaylı gelebiliyordu.
  Grafik kapalı derleme eksik bağımlılığı gösterdi. Kullanılan standart
  tanımın başlığını doğrudan ekle. [Menü testini](../../tests/menu.c)
  varsayılan profilde de derle.

- #16 örneğinde fiziksel harf kodlarını doğrudan İngilizce tuş dizisine
  eşlemek Türkçe düzende `night` sözcüğünü `nght` yaptı. Komut harfini
  SDL'nin etkin düzeninden al. Oyun eylemlerini fiziksel tuşlarda tut.
  Pencere denemesinde F1 ile `scene night` girip etkin sahneyi doğrula.
- Çok yapılandırmalı CMake üreticisinde yalnız nesne eklemeyi koşullamak
  Release arşivini temiz tuttu ama Tracy kaynağını yine derledi. Kaynak
  listesini de koşullandır. Temiz Release derleme günlüğünü ve simgeleri
  denetle.

- #16 [ilk CI denemesinde](https://github.com/bigsidechannel/mathot/actions/runs/50544667276)
  clang-tidy 18, iki karakterden birini seçen koşullu ifadenin `int`
  sonucunu `char` alanına daraltmayı reddetti. Yerel sürüm 23 bu uyarıyı
  vermedi. Dönüşüm gerektirmeyen ayrı atama kullan. [Konsol testi](../../tests/console.c)
  satır sonu ve sekmeyi boşluğa çevirirken UTF-8 baytlarını korumalı.

- #20 [CI biçim denemesinde](https://github.com/bigsidechannel/mathot/actions/runs/50551760612)
  yapı alanı yanındaki 80 sütuna yakın UTF-8 Türkçe Doxygen yorumu yerel
  clang-format 23 ile CI clang-format 18 arasında hizalama farkı üretti.
  Satır içi alan yorumlarını 70 sütunun altında tut; uzun açıklamaları
  yapının üstündeki Doxygen bloğuna yaz.

- 0.7.0 sürüm hazırlığında `VERSION` güncellenince bağımsız tüketici
  örneğindeki `required_version` alanı eski sürümde kaldığı için
  `scripts/tuketici-kontrol.py` reddetti. Sürüm artışında
  `examples/consumer/CMakeLists.txt` dosyasını birlikte güncelle ve
  tüketici betiğini yerelde sına. `scripts/belge-kontrol.py` artık
  örnekteki sürümü de denetler.

- #22 Windows paketinde MSYS2 SDL3.dll ilk denemede libiconv-2.dll
  aradığı için pencere açılmadan süreç sonlandı. Test ZIP'inde sabit
  VC arşivinin x64 SDL3.dll dosyasını kullan. Paketi derleme dizini
  dışında açıp CTest ile doğrula. Wine, SDL platformunu Windows olarak
  bildirebildiğinden raporu yorumlarken işletim sistemini ayrıca doğrula.

- #22 [İlk Windows koşusunda](https://github.com/bigsidechannel/mathot/actions/runs/50585758713)
  yalnız `VK_DRIVER_FILES` ayarlandığında SDL tüm testlerde
  `VK_KHR_surface` eksikliği bildirdi. Windows Vulkan yükleyicisinin
  ayrıntılı günlüğü yükseltilmiş oturumda bu değişkeni yok saydığını
  gösterdi. CI'da Mesa bildirimini geçici koşucunun Vulkan sürücü
  kaydına ekle, bir kare sunulduğunu doğrula ve çıkışta kaydı kaldır.
  Bu adımı kullanıcının test paketine taşıma.

- #22 CTest özetinde `1 tests failed` araması `11 tests failed` ile de
  eşleşir. Yazılım sürücüsü denemesinde özet satırının tamamını, hatalı
  testin adını, CPU türünü ve CTest çıkış kodunu birlikte denetle.

- #28 Asenkron yükleme ile Threads bağımlılığı dosya modülüne de
  eklendi. Kurulu CMake yapılandırması yalnız ses veya Tracy için
  bağımlılığı aradığından ses kapalı tüketicide hedef bulunamadı.
  Modülün en küçük yapılandırmasını da paketleyip yeni dizinde bağımsız
  tüketiciyle sına. [Regresyon](../DAGITIM.md) CI'da Linux Release ile çalışır.

- #39 CI Doxygen denetiminde alt çizgi içeren başlık adı (`editor_project.h`)
  Doxygen tarafından `editor__project_8h.html` olarak üretildi;
  `scripts/api-belgesi.py` doğrudan `header.stem` aradığı için dosya
  bulunamadı. Betikte `header.stem.replace("_", "__")` ile Doxygen kaçış
  kuralı uygulandı.

## Editör ve yönlendirme denetimi · 20 Aralık 2026

- #58 Sabit geçici adın yazma kipinde açılması komşu dosyayı sıfırlıyordu.
  Dosyayı yalnız yoksa oluştur ve kayıt sonrasında önceden var olan
  işaret dosyasının özgün içeriğini doğrula.
- #59 Aynı oturumdaki yükleme testi başlangıç sayacının kayıtlı kimlikle
  çakışmasını saklıyordu. Sahneyi yeni bir oturumda açıp düğüm ekle.
- #60 Sonlu float değerlerin farkı veya karesi taşabiliyor. Sabit alt eşik
  de küçük kuvvet sınırını yok sayıyordu. Ara hesabı double ile yap,
  sonucu daraltmadan sınırla ve hata durumunda girdinin korunduğunu sına.
- #41–#57 Modül testlerinin geçmesi editör iş akışının çalıştığını tek
  başına göstermez. Her kabul ölçütünü ilgili işlem, ortam ve gözlenebilir
  sonuçla eşleştir. Örneğin varlık listesi testi bağımsız oyun dağıtımını
  doğrulamaz.

- #61 seçim sorgusunda yarı boyut sıfırdı. Önceki test sürüklemeyi
  doğrudan açtığından reddedilen tıklamayı kaçırdı. Kamera ile nesneyi
  ekrana taşı, tıkla, tut ve sonucu denetle. Döndürülmüş ince dikdörtgeni
  yerel eksenlerde sına. Dar pencerede tuvalin iki boyutu da pozitif kalmalı.
- #41 dosya imzası görüntünün çözülebildiğini göstermez.
  [Masaüstü kontrolü](../../tools/mathot_cli.py) PNG'nin yalnız başlık
  bölümünü bırakır. Editörün bunu reddetmesini ve yeniden bağlanan
  gerçek görselin kayıt turunu geçmesini bekler.

## Plan ve teslim hataları

- #63 kapanan #41 başka bir belgede sıradaki iş olarak kalmıştı.
  Güncel iş yalnız [durumda](../DURUM.md) seçilir. Teslimde açık kayıt,
  son yorum, önkoşul ve kilometre taşı birlikte kontrol edilir.
- #39–#40 proje ve sahne katmanını sınadı. Masaüstünde boş proje
  seçimi ve tekrar açma ayrıca #64 ile izlenir. Yeni süreçte açma
  testini aynı bellekteki geri yüklemeden ayır.
- #42 için iki pencere boyutu aynı piksel yoğunluğunda çalışabilir.
  Pencere ve yüzey ölçüsünü, oranı ve seçilen kimliği birlikte kaydet.
- #27 fiziksel GPU sonucu yalnız sınanan pakete aittir. Yeni sürümün
  yazılım sürücüsü sonucunu ayrı yaz. #54 için varlık listesinin
  oluşmasıyla oyunun temiz makinede açılmasını ayrı doğrula.

- #42 için sanal ekran %200 olsa bile varsayılan SDL penceresi 1360×824
  pikselde kaldı. [Yerleştirme kontrolü](../../apps/studio/README.md)
  yüksek yoğunluk ister. Pencere boyutu, piksel boyutu ve SDL yoğunluğu
  beklenen oranı vermeden sonuç kabul edilmez. Ayrı oturumda otomatik
  portal başlatmayı kapatmak geçici dizinde dosya sistemi bağlanmasını önler.
- #44 `mt_editor_app_drag` birleştirme etiketi olarak doğrudan `node->id`
  kullandığından aynı nesnedeki iki ayrı sürükleme tek geçmiş adımında
  birleşiyordu. Yeni sürükleme başlangıcında (`mt_editor_app_click`) son
  geçmiş kaydının birleştirme etiketi sıfırlandı; [oturum testi](../../tests/editor_app.c)
  aynı nesnede iki ayrı sürüklemenin iki ayrı geri alma adımı olduğunu sınar.
- #56 Windows 2022 koşusunda (`50662411543`) `studio_tiles_save` ve
  `studio_rules_save` içindeki standart C `rename(tmp, path)` çağrısı,
  hedef dosya zaten mevcut olduğunda Windows UCRT üzerinde `EEXIST` ile
  başarısız oldu. İki yerde de platformlar arası mevcut dosyanın üzerine
  yazan `SDL_RenamePath(tmp, path)` kullanıldı; `.github/workflows/windows-gpu.yml`
  aynı projeyi açıp yeniden kaydetmeyi (`--test-perf`) Windows 2022'de sınar.
- D8.1 katman filtreli 2D ışın sorgusunda (`mt_raycast_aabb2_filtered`),
  yalnız eşleşen hedefler doğrulansaydı geçersiz/ters/NaN AABB'ler
  katman maskesi değiştiğinde sessizce gizlenebilirdi; ayrıca çıktı
  belleği erken sıfırlansaydı hata yolunda sentinel değer bozulurdu.
  Tüm hedef kutuları ve ışın çıktı yazılmadan önce doğrulanır; eşit
  uzaklıklarda determinizm için katı `<` karşılaştırmasıyla en düşük
  dizi dizini seçilir (`tests/adv2d.c`). Çok kare hızlı fizik ve
  tetikleyici kabulünde `MtInput`+`MtStepper2` adımları tekil sabit
  adımlarla yürütülerek ara `ENTER`/`EXIT` geçişlerinin atlanmaması
  sağlanır (`tests/physics2.c`, `tests/physics2_ext.c`).
- D8.3 · Havuz sayacı bozuksa boş yığından indis okumadan önce
  kapasiteyi ve boş + canlı yuva toplamını denetle. İndisi doğrulamadan
  sayacı azaltma. Arena konumunu işaretçi oluşturmadan önce sınırla.
  `tests/pool.c` bozuk sayaç, geçersiz indis ve uzun süreli kullanımdan
  sonra tüm yuvaların geri alınmasını denetler.
- D8.4 · Kapatma bayrağını gören işçi bekleyen iş varken çıkarsa son
  gönderimler kaybolur. Kabul ve kapatma aynı kilitte sıralanır. İşçiyi
  yalnız kuyruk kapalı ve boşsa durdur. `tests/jobs.c` bekletilen bir iş,
  dolu tek yuva, işçiden kapatma ve dört üreticinin iş kayıtlarını kapsar.
- D8.5 · Eski örneğin başarıyla derlenmesi hata sözleşmesinin korunduğunu
  kanıtlamaz. Aynı C23 çağrılarının sayısal sonucunu ve adını iki sürümde
  karşılaştır. İki boş çıktının eşit sayılmasını önlemek için senaryo
  sayısını da denetle. Hatalı durumda önceki arşivi koru.
- D8.5 · 47 tüketici için sahte Git ve sonuç programlarında her seferinde
  Python başlatmak Colab'da 30 saniyelik test süresini tüketti. Sabit
  metin döndüren denemelerde kabuğu kullan. Gerçek kurulum ve 47 sürümün
  derlenmesi ayrı `--migration` koşusunda kalır.
- D8.6–7 · Klavye ham sahne dizininde, panel ise ebeveyn öncelikli ağaçta
  dolaşınca odak filtre dışına veya kapalı dala gidebiliyordu. Panel, arama
  ve klavye aynı satır üretimini kullanır. Kimliği, odak çerçevesini ve
  tek adımda geri almayı iki pencere boyutunda birlikte denetle.

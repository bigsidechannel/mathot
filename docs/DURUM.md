# mathot · Yeni oturuma devir

## Yeni modele verilecek mesaj

> mathot deposunda AGENTS.md ve docs/DURUM.md dosyalarını oku. Yerel Git durumunu ve GitHub'daki güncel işi doğrula. Onaylı sıradaki işin önkoşullarını doğrulayıp tek küçük adımla devam et. Onaylı hedefler bittiyse editör planındaki ilk kararı kullanıcıya sun. Testleri, belgeleri ve GitHub eşitlemesini tamamla.

[Gemini ve diğer asistanlar için başlangıç komutu](BASLANGIC.md)
ayrıntılı çalışma ve devir adımlarını içerir.

Bu mesajı mathot kökünde kullan. Bu bilgisayarda dizin `~/Projects/mathot`.
Başka cihazda özel depoya erişimi olan hesapla `git clone https://github.com/bigsidechannel/mathot.git`
çalıştırıp `mathot` dizinini aç. Eski sohbet gerekmez.

## Güncel durum · 20 Aralık 2026

[1.36.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.36.0)
[2D editör çalışma alanını](../examples/studio/README.md) içerir. [Yönlendirme](../src/steering/README.md)
beş yeni genel işlev sunduğu için orta sürüm artırıldı. [Editör](../src/editor/README.md)
kayıt ve kimlik düzeltmeleri #58–#59, sayısal sınırlar #60 ile izlenir.

1.35.0 GitHub sürümündeki dört arşivin SHA-256 özetleri doğrulandı.
1.36.0 adayı Linux Release ile 40 eski paket tüketicisini çalıştırdı.
Yeni kodda clang-tidy 18 denetimi için geçici adın sonlandırması
açıkça yazıldı ve çift duyarlıklı vektör bileşenleri birlikte taşındı.

Mevcut 47 test geçerken üç yeni sınır denemesi hataları yeniden üretti.
Düzeltme sonrası Fedora Debug 47/47, ASan ve UBSan ayrı ayrı 55/55,
X11 NVIDIA ve llvmpipe üzerinde Debug 69/69, Release 68/68, Wayland
alt kümesi 12/12 geçti. X11 Release ile iki sürücüde de editör, küp
ve arcade uygulamalarının `--test` çalıştırmaları 0 döndü. Bunlar
kısa açılış testleridir. Fiziksel Windows sonucu yalnız 1.0.0 için geçerli.

#61 ve #62 için 1360×824 ve 960×660 gerçek pencere görüntüleri
[kılavuzda](../examples/studio/README.md). #41 için X11 NVIDIA ve
llvmpipe ile geçici projede PNG ve WAV, iki filtre, sanal ses aygıtı,
başlığı geçerli kesik PNG, eksik görsel, yeniden bağlama, geri alma,
kaydetme ve tekrar yükleme geçti. Çalışma dizini proje köküdür.
Sahne kaydı nesnelerle sınırlıdır.

[Editör planında](EDITOR_PLANI.md) sıradaki iş
[#42](https://github.com/bigsidechannel/mathot/issues/42).
İki ekran ölçeğinde kamera ve raf sürüklemesini uçtan uca doğrula.
#42–#57 tam kabulü bekliyor.

## Güncel oyun uyumluluğu

[Yörünge Lab f7d9744](https://github.com/bigsidechannel/yorunge-lab/commit/f7d9744)
mathot 1.31.0 kullanıyor. Bu commit'in geçici kopyalarında hem sabit
1.31.0 hem de [1.36.0 adayı a95e8cc](https://github.com/bigsidechannel/mathot/commit/a95e8cc)
ile Fedora X11 Release sınandı. Aday için yalnız CMake sürüm beklentileri
değiştirildi. NVIDIA ve llvmpipe üzerinde iki sürümle de 5/5 ve üç karelik
`--smoke` geçti. Oyun deposunun alt modülü ve C kaynakları korunuyor.
[Windows grafik kontrolü](https://github.com/bigsidechannel/mathot/actions/runs/50645098362)
aday için yazılım sürücüsünde çalıştı.

## Geçmiş dönemler

[Yörünge Lab #9](https://github.com/bigsidechannel/yorunge-lab/issues/9)
ile [oyun 32db2ef](https://github.com/bigsidechannel/yorunge-lab/commit/32db2ef)
mathot 1.0.0 kullanıyordu. Fedora 45 X11 üzerinde NVIDIA ve llvmpipe için
Debug ve Release ayrı ayrı 5/5 ve üç karelik sunum geçti. Bağımsız
prototip 1/1 geçti. Windows oyun denemesi eski motor sürümüne ait.

[1.1.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.1.0)
ile [kamera dönüşümleri](../src/math/README.md) eklendi. Yeni işlevler
1.x sözleşmesine uyduğu için orta sürüm artırıldı. #29 için Fedora 45
X11 NVIDIA ve llvmpipe üzerinde ayrı ayrı Debug 39/39, Release 38/38,
Wayland alt kümesi 12/12 geçti. Yatay ve dikey Vulkan görüntüsünde
işaret merkezi her eksende yarım piksel toleransını karşıladı. ASan ve
UBSan 25/25 geçti. [Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/29).

[1.2.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.2.0)
ile [sprite animasyon zamanlaması](../src/animation/README.md) eklendi.
1.x sözleşmesi korunarak yeni işlevler eklendiği için orta sürüm artırıldı.
Tek seferlik ve döngüsel kiplerde farklı kare aralıkları, duraklatma,
yeniden başlatma ve geçersiz süre sınırları doğrulandı.
[Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/30).

[1.3.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.3.0)
ile [2D çarpışma ve sabit adımlı hareket](../src/physics/README.md) eklendi.
1.x sözleşmesi korunduğu için orta sürüm artırıldı. Ayrık, temas eden,
kesişen ve sınır durumları ile farklı kare aralıklarındaki hareket eşitliği
doğrulandı. [Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/31).

[1.4.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.4.0)
ile [dünya koordinatlı karo haritası](../src/tilemap/README.md) eklendi.
1.x sözleşmesi korunduğu için orta sürüm artırıldı. Hücre-dünya sınır
koordinatları ve farklı kamera konum/yakınlık/dönüşlerinde görünen karoların
referans görüntüyle eşleşmesi doğrulandı. [Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/32).

[1.5.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.5.0)
ile [2D parçacık efektleri](../src/particles/README.md) eklendi. 1.x
sözleşmesi korunduğu için orta sürüm artırıldı. Sabit başlangıç
koşullarında üretim, hareket, ömür bitişi, kapasite sınırında sabit bellek
ve sahne kapanışında sıfır bayt bırakma doğrulandı.
[Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/33).

[1.6.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.6.0)
ile [arayüz odak ve etkileşimleri](../src/ui/README.md) eklendi. 1.x
sözleşmesi korunduğu için orta sürüm artırıldı. Devre dışı denetimlerin
atlanması, onay/tıklama etkileşimi ve farklı ölçeklerde yazı ile etkileşim
alanları doğrulandı. [Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/34).

[1.7.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.7.0)
ile [kayıt/ayar deposu](../src/save/README.md) ve oyun kumandası desteği
eklendi. 1.x sözleşmesi korunduğu için orta sürüm artırıldı. Kayıt/ayar
gidiş-dönüşü, eksik ve bozuk dosya denetimi, kumanda bağlama/ayırma ve
klavye ile ortak eylem eşleme doğrulandı.
[Geçiş ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/35).

[1.8.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.8.0)
ile [performans profilleme ve fizik darboğazı iyileştirmesi](PERFORMANS.md)
tamamlandı. Karma 300 karelik iş yükünde medyan kare süresi 173,31 µs'den
27,54 µs'ye düştü, durum özeti bit düzeyinde korundu.
[Ölçüm ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/36).

[1.9.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.9.0)
ile [1.x kararlılık matrisi](KARARLILIK.md) ve 10.000 karelik uzun süreli
kararlılık testi (`stability.soak`) tamamlandı. Onaylı ikinci dönem
(`#29–#37`, `1.1.0–1.9.0`) eksiksiz kapandı.
[Doğrulama ve CI kanıtı](https://github.com/bigsidechannel/mathot/issues/37).

[1.14.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.14.0)
ile [uzun vadeli plan](UZUN_VADELI_PLAN.md) Aşama 7–8 (ileri 2D ışık,
iskelet, zengin metin, raycast, OBB SAT, A* ve davranış ağacı) tamamlandı.

[1.15.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.15.0)
ile [uzun vadeli plan](UZUN_VADELI_PLAN.md) Aşama 9–10 (adım sınırlı baytkod
betik VM, hot-reload, deterministik tekrar oynatma ve ağ benzetimi) tamamlandı.

[1.16.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.16.0)
ile [uzun vadeli plan](UZUN_VADELI_PLAN.md) Aşama 11 (3B matematik, 3B fizik
ve 3B sahne/PBR/glTF doğrulaması) tamamlandı.

[1.17.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.17.0)
ile [uzun vadeli plan](UZUN_VADELI_PLAN.md) Aşama 12 (uzamsal ses/DSP,
çoklu dil i18n ve erişilebilirlik) tamamlandı.

[1.18.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.18.0)
ile görsel 2D editör masaüstü uygulaması (`mathot-editor`, `examples/editor.c`)
ve grafikten bağımsız oturum API'si (`editor_app.h`) eklendi.

[1.19.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.19.0)
ile 3B çizim hattı (`render3.h`: PBR ışıklandırma, Z-buffer, arka yüz budaması)
ve Vulkan 3B PBR küp demosu (`mathot-cube3d`, `examples/cube3d.c`) eklendi.

[1.20.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.20.0)
ile `mathot-editor v2` stüdyo özellikleri (karo/çarpışma boyama, kodsuz kural
ekleme ve önizleme yürütme, ince ayar, tek tıkla manifest dışa aktarma) eklendi.

[1.21.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.21.0)
ile glTF 2.0 `.glb` 3B ağ yazma/yükleme (`gltf_mesh.h`), Vulkan 1.3 3B PBR
GLSL shader'ları (`shaders/mesh3d.vert`, `shaders/mesh3d.frag`) ve son
kullanıcı uygulama paketleyici (`scripts/paketle-uygulamalar.sh`) eklendi.

[1.22.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.22.0)
ile `mathot-editor v3` (sağ tık pan, `L` sahne yükleme, canlı kural/puan
göstergesi) ve ikinci oynanabilir 2D oyun örneği (`mathot-arcade`,
`examples/arcade.c`) eklendi.

[1.23.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.23.0)
ile donanım Vulkan 1.3 3B PBR grafik hattı (`mt_renderer_mesh3`,
`src/renderer/vulkan/mesh3.c`) eklendi ve `mathot-cube3d` doğrudan GPU 3B
çizimine geçirildi.

[1.24.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.24.0)
ile donanım Vulkan 1.3 GPU Z-buffer (`VK_FORMAT_D32_SFLOAT`) eklendi ve
`mathot-cube3d` çoklu 3B nesne derinlik testine geçirildi.

[1.25.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.25.0)
ile 3B yörünge kamerası (`MtOrbitCamera3`) ve 3B sahne grafiği çizicileri
(`mt_render3_draw_scene`, `mt_renderer_scene3`) eklendi.

[1.26.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.26.0)
ile 12 standart easing eğrisi, `MtTween` animasyon motoru ve yumuşak takip/
sarsıntılı `MtCameraRig2` (`tween.h`) eklendi.

[1.27.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.27.0)
ile deterministik 2D değer gürültüsü, çok katmanlı fBm ve prosedürel RGBA8
doku üreticileri (`noise.h`) eklendi.

[1.28.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.28.0)
ile 2D çarpışma katmanı/maskesi (`mt_layers_match`), Enter/Stay/Exit
tetikleyici bölgeleri (`MtTriggerZone2`) ve daire-doğru parçası çarpışması
(`mt_collide_circle_segment2`, `physics2_ext.h`) eklendi.

[1.29.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.29.0)
ile sabit kapasiteli, dinamik bellek ayırmayan 2D uzamsal hash ızgarası
(`MtSpatialGrid2`, `spatial2.h`) eklendi.

[1.30.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.30.0)
ile 2D kübik Bézier, 2D/3D Catmull-Rom eğrileri ve yay uzunluğu parametreli
2D yol takipçisi (`MtPath2`, `spline.h`) eklendi.

[1.31.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.31.0)
ile sabit kapasiteli pub/sub olay veri yolu (`MtEventBus`) ve deterministik
sonlu durum makinesi (`MtFsm`, `events.h`) eklendi.

[1.32.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.32.0)
ile PCG32 tabanlı deterministik rastgele sayı üreteci, ağırlıklı seçim ve
Fisher-Yates karıştırma (`MtRng`, `rng.h`) eklendi.

[1.33.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.33.0)
ile kuşaklı tutamaç havuzu (`MtHandlePool`) ve hizalı doğrusal bellek arenası
(`MtArena`, `pool.h`) eklendi.

[1.34.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.34.0)
ile sabit kapasiteli zamanlayıcı çizelgeleyici (`MtTimerScheduler`) ve
bekleme süresi sayacı (`MtCooldown`, `timers.h`) eklendi.

[1.35.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.35.0)
ile sabit kapasiteli yapay zekâ davranış ağacı (`MtBtTree`, `behavior.h`)
eklendi.

[#27](https://github.com/bigsidechannel/mathot/issues/27)
için 1.0.0 Windows x64 Release paketi fiziksel Intel Graphics üzerinde
13/13 geçti. CTest çıkış kodu 0. [Sürücü ve doğrulama](GRAFIK.md).
Bu kayıt yalnızca test kanıtı ekler. Motor sürümü 1.1.0 olarak kaldı.

## Doğrulanmış durum · 20 Aralık 2026

- [1.0.0](https://github.com/bigsidechannel/mathot/releases/tag/v1.0.0)
  [C23 kaynak uyumluluğu](API.md) taahhüdünü başlatır. Bu nedenle ana
  sürüm artırıldı. 0.9.0 genel başlıkları korundu. Fedora 45 üzerinde
  çekirdek 8/8, dosya 15/15, sesli paket 16/16, ASan ve UBSan ayrı ayrı
  25/25 geçti. X11 NVIDIA ve llvmpipe üzerinde Debug 39/39, Release
  38/38, Wayland alt kümesi 12/12 geçti. Dört eski örnek yalnızca
  CMake sürüm seçimi değiştirilerek yeni paketle çalıştı.
  [#24 geçiş sonuçları](https://github.com/bigsidechannel/mathot/issues/24)
  Linux ve Windows CI kanıtlarını içerir. Fiziksel GPU sonucu #27 ile kaydedildi.

- [0.9.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.9.0)
  platform denetimleri ve isteğe bağlı tuş tekrarını kapsar. #22, #23,
  #25, #26 ve #28 kapalı. [Dağıtım](DAGITIM.md) ve [ölçümler](GRAFIK.md)
  güncel.

- [v0.8.0](https://github.com/bigsidechannel/mathot/tree/v0.8.0)
  `97bf44c` ile etiketlendi (#21 kapalı). Sıkıştırılmamış 2D RGBA8 KTX2 çözücüsü,
  asenkron varlık yükleme/iptal (`pthread` + Win32) ve CPU bellek sayaçları
  eklendi. Fedora 45 GCC Debug, ASan ve UBSan 17/17; CI 8/8 geçti.
  [Varlık ve ölçüm kanıtları](VARLIKLAR.md).

- [v0.7.0](https://github.com/bigsidechannel/mathot/tree/v0.7.0)
  `a607157` ile etiketlendi (#20 kapalı). 2D çizgi, çoklu doğru, kuadratik
  Bézier eğrisi, Türkçe UTF-8 yazı ve hizalı panel API'leri eklendi.
  Fedora 45 X11 NVIDIA RTX 5070 Laptop Debug 35/35, Release 34/34 ve
  llvmpipe Debug 35/35 geçti. CI 8/8 geçti. [GPU kanıtları](GRAFIK.md).

- [v0.5.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.5.0)
  `0db8e70` ile yayımlandı. #1–#17 ve beş kilometre taşı kapalı.
  İlk plan tamamlandı. Yeni [0.6.0–1.0.0 planı](YOL_HARITASI.md) onaylandı.
  [Sürüm CI sonuçları](https://github.com/bigsidechannel/mathot/actions/runs/50545291433)
  8/8 geçti. [Platform sonuçları ve paketler](DAGITIM.md).

- [v0.4.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.4.0)
  `27ff182` ile yayımlandı. #11–#14 ve dördüncü kilometre taşı kapalı.
  [CI](https://github.com/bigsidechannel/mathot/actions/runs/50519950042)
  Linux 11/11, Windows 18/18. [Paket ve görüntü eşitliği](PAK.md).

- [v0.3.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.3.0)
  `a37a493` ile yayımlandı. #7–#10 kapalı. [GPU kanıtları](GRAFIK.md).

- [v0.2.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.2.0)
  `b94ff1b` ile yayımlandı. #4–#6 ve ikinci kilometre taşı kapalı.

- [v0.1.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.1.0)
  sürüm commit'i `ab6a13c`. [İlk kilometre taşı](https://github.com/bigsidechannel/mathot/milestone/1)
  kapalı. #1 statik kütüphane, #2 günlükleme ve #3 platform testleri tamamlandı.
- [Genel C23 API](../src/core/README.md) sürüm, MtResult ve günlükleme sunar.
  [Sekiz kontrol](https://github.com/bigsidechannel/mathot/actions/runs/50495887452)
  geçti. Linux GCC ve Windows Clang Debug/Release doğrulandı. ASan ve
  UBSan yalnızca Linux'ta sınandı. [Profil kapsamı](KALITE.md).
- Açık ve kapalı kayıtları GitHub üzerinden doğrula.
- [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab) ayrı özel
  depoda. Bu bilgisayarda `~/Projects/codex-work`. Oyun prototipi SDL3,
  Cairo ve Vulkan kullanıyor. İlk motor bağlantısı oyun commit’i `b74820c` içinde.

## 0.9.0 sonuçları ve bağımsız donanım testi

[Motor #22](https://github.com/bigsidechannel/mathot/issues/22) tamamlandı.
[Önkoşul #21](https://github.com/bigsidechannel/mathot/issues/21) ve
[RADV tanısı #23](https://github.com/bigsidechannel/mathot/issues/23)
kapalı. [Linux matrisi ve sürücü sınırları](GRAFIK.md) kayıtlı.
Yeni aygıt testiyle Fedora 45 X11'de NVIDIA ve llvmpipe için ayrı ayrı
Debug 39/39, Release 38/38 ve Wayland Debug 12/12 GPU denetimi geçti.
[Windows Server 2022](https://github.com/bigsidechannel/mathot/actions/runs/50614454488)
üzerinde llvmpipe ile 12 işlev testi geçti. Donanım koşulu CPU'yu reddetti.
Bu deneme fiziksel Windows GPU sonucundan ayrı kaydedildi.

1. [Ses kapalı paket hatası #28](https://github.com/bigsidechannel/mathot/issues/28)
   düzeltildi. [Üç Release paketi](DAGITIM.md) bağımsız C23 tüketicisiyle
   geçti. Ses kapalı paket CI'da ayrıca denetleniyor.
2. [Tuş tekrarı #25](../src/platform/README.md) için ayrı okuma çağrısı
   ve tek basış regresyonu eklendi. [Doku ölçümü #26](https://github.com/bigsidechannel/mathot/issues/26)
   tamamlandı. [Yeniden kullanım](GRAFIK.md) toplam kare medyanını
   iyileştirmedi. Doku API'si ve oyun alt modülü korundu.

**Bağımsız donanım kaydı.** 20 Aralık 2026 tarihli kullanıcı kararıyla
[Windows fiziksel GPU testi #27](https://github.com/bigsidechannel/mathot/issues/27)
0.9.0 ve 1.0.0 önkoşullarından çıkarıldı. [Test rehberi](WINDOWS_GPU.md)
ve [donanım sonucu](GRAFIK.md) birlikte tutulur.

## 0.6.0 entegrasyon değerlendirmesi

[mathot #18](https://github.com/bigsidechannel/mathot/issues/18) ve
[oyun #5](https://github.com/bigsidechannel/yorunge-lab/issues/5) kapsamında
v0.5.0 sabitlendi. Temiz klon ve iki sunum ortamının sonuçları
[yol haritasında](YOL_HARITASI.md). [Oyun #6](https://github.com/bigsidechannel/yorunge-lab/issues/6)
ile motorlu hedef 10 ms sabit adım ve eylem eşlemesine geçti. Temiz
klonda Debug ve Release 3/3 geçti. [Oyun #7](https://github.com/bigsidechannel/yorunge-lab/issues/7)
kapsamında pencere ve Vulkan sunumu mathot'a geçti. Fedora 45 X11
üzerinde iki sürücüde 4/4 geçti. Windows 10 x64 sanal masaüstünde
[oyun pencere testi](https://github.com/bigsidechannel/yorunge-lab/blob/main/docs/IHTIYACLAR.md)
llvmpipe ile iki tur geçti. #7 kapalı.

[Oyun #8](https://github.com/bigsidechannel/yorunge-lab/issues/8)
kapsamında [aygıtsız ses](https://github.com/bigsidechannel/yorunge-lab/commit/17581cf)
ve [sunum karşılaştırması](https://github.com/bigsidechannel/yorunge-lab/blob/56c8007/docs/PERFORMANS.md)
tamamlandı. Oyun sessiz kalıyor. Fedora 45 üzerinde aynı atışta süre
medyanı SDL ile 11,889 ms, mathot ile 6,953 ms oldu.

[Motor #19 kararı](YOL_HARITASI.md#uyum) o aşamada v0.5.0 sürümünü korudu.
Motor kodu değişmediği için v0.6.0 etiketi oluşturulmadı. Tuş tekrarları
ve sık güncellenen dokular için #25 ve #26 tamamlandı.

## 0.5.0 · İlk planın kapanışı

- [#15 sahne ve arayüz](../src/scene/README.md) ve
  [#16 konsol ve Tracy](../src/debug/README.md) kapalı. Son ölçümde 443
  kare örneği, kare başına iki çizim doğrulandı.
- [#17](https://github.com/bigsidechannel/mathot/issues/17) ilk planın son kaydıdır.
  [Dağıtım ve geçiş](DAGITIM.md) ile ayrı C23 projesi doğrulandı.
  Yerelde Linux GCC Release 13/13, Clang ASan ve UBSan 14/14 geçti.
  RTX 5070 Laptop Debug 31/31, Release 30/30, llvmpipe Debug 31/31 geçti.
  Doxygen 1.18.0 ile 13 başlık ve 82 işlev doğrulandı.
- GitHub'daki Linux ve Windows arşivleri, HTML belgeleri ve SHA256SUMS
  dosyası yerel özetlerle eşleşti. Sürüm etiketinden temiz Linux kurulumu
  ve tüketici testi tekrar geçti.

## Oturum kontrolü

```sh
git status -sb
git fetch origin --tags
git log -3 --oneline
bash scripts/senkron-kontrol.sh
gh issue view 27 --repo bigsidechannel/mathot --comments
gh issue list --repo bigsidechannel/mathot --state open
```

Yeni kayıt varsa [yol haritasını](YOL_HARITASI.md) ve önkoşulları doğrula. Erişim yoksa [bekleyenleri](BEKLEYEN.md) kontrol et.
Çalışma başlamadan çekirdeği doğrulamak için depo kökünde

```sh
cmake --preset debug
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure --no-tests=error
```

## Kalıcı kararlar

[Modül sınırları](MIMARI.md), [genel tasarım](TASLAK.md), [grafik](GRAFIK.md),
[ses ve varlıklar](VARLIKLAR.md) ile [geliştirme kuralları](GELISTIRME.md)
onaylanmış yönü gösterir. Uygulanan özellikleri [sürüm geçmişinden](../CHANGELOG.md)
ve koddan doğrula. Kullanıcı mimariyi belirler. Rutin Git işlemlerini model
yürütür. Yeni karar gerektiren veya erişilemeyen bir ihtiyaç varsa açıkça bildir.
Her teslimde bu sayfadaki durumu, yarım işleri ve sıradaki adımı güncelle.

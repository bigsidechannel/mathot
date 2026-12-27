# 1.9.0 sonrası · Görsel 2D editör planı

Hedef, boş projeden başlayıp kod yazmadan küçük bir 2D oyun oluşturmak
ve Linux ile Windows üzerinde editöre ihtiyaç duymadan çalıştırmak.
[Masaüstü prototipi](../examples/editor.c) C23 ve Vulkan kullanır.

[Güncel iş](DURUM.md) ve [destek hedefleri](UZUN_VADELI_PLAN.md)
temel planla birlikte izlenir. #51 ile olay ve eylem listesi, #57 ile
2D üretim araçları seçildi. Sonraki [üretim hedefleri](EDITOR_HEDEFLERI.md)
bu planın kabul ölçütlerini korur.
[Her kabul maddesinin kanıtı](GELISTIRME.md) ayrı kaydedilir.

Aşağıdaki sıra bağımlılıkları ve önerilen teslim sırasını birlikte gösterir.
Her satırın GitHub kaydında kabul ölçütleri ve belge sorumluluğu bulunur.
Aşama numaraları sürüm numarası değildir. Editör eklenmesi tek başına motoru
2.0.0 yapmaz. [Sürüm politikası](SURUMLER.md) ve [C23 sözleşmesi](API.md)
geçerlidir. Mevcut kodla geliştirme yolu korunur.

## [1 · Editör kapsamı ve proje dosyaları](https://github.com/bigsidechannel/mathot/milestone/20)

**Aşama sonunda** boş projeyi oluştur, kaydet ve başka bir dizinde yeniden aç.

### [#38 · İlk editörün kullanıcı akışını ve mimari seçeneklerini kararlaştır](https://github.com/bigsidechannel/mathot/issues/38) (tamamlandı)

20 Aralık 2026 tarihinde kullanıcı onayıyla kararlaştırılan editör mimarisi:

- **Arayüz araç takımı:** `mathot`'un kendi C23 2D arayüz ve Vulkan çizim
  katmanı kullanılır. Harici GUI kütüphanesi veya C++ bağımlılığı eklenmez;
  Linux ve Windows aynı derleme yolunu paylaşır. [Yazı lisansı](../third_party/README.md) paketle taşınır.
- **Depo ve süreç sınırı:** Editör çekirdeği (`src/editor/`,
  `include/mathot/editor_project.h`) `mathot` deposu içinde bağımsız bir
  modül olarak geliştirilir; mevcut 1.x C23 tüketicileri korunur. Oynatma
  önizlemesi düzenlenen sahne durumunu bozmayan izole durum kopyası
  üzerinde çalışır.
- **Proje ve sahne dosya biçimi:** Mutlak yol içermeyen, sürümlü
  (`mathot-project-v1`, `mathot-scene-v1`) ve 64 bit FNV-1a bütünlük
  doğrulamalı metin biçimi kullanılır. Desteklenmeyen sürüm
  `MT_ERROR_UNSUPPORTED`, eksik dosya `MT_ERROR_IO`, bozuk bütünlük
  `MT_ERROR_INVALID_ARGUMENT` döndürür.
- **İlk kapsam:** Boş proje oluşturma, taşıma/açma, sürümlü sahne kaydı,
  varlık önizleme, 2D nesne yerleştirme/seçme/düzenleme, geri al/yinele ve
  izole oynatma önizlemesi. 3D editör ve harici eklenti API'si ilk kapsam
  dışındadır.

### [#39 · Yeni proje oluşturma ve yeniden açma akışını doğrula](https://github.com/bigsidechannel/mathot/issues/39) (tamamlandı)

Önce [#38](https://github.com/bigsidechannel/mathot/issues/38) tamamlanır.

- [editor modülü](../src/editor/README.md) ile `mt_editor_project_create` ve
  `mt_editor_project_open` eklendi.
- [tests/editor_project.c](../tests/editor_project.c) Türkçe karakter ve boşluk
  içeren yolda oluşturma, başka dizine taşıma, dolu klasör koruması, eksik dosya
  (`MT_ERROR_IO`), desteklenmeyen sürüm (`MT_ERROR_UNSUPPORTED`) ve bozuk
  bütünlük (`MT_ERROR_INVALID_ARGUMENT`) durumlarını doğrular.

### [#40 · Sahne verisini sürümlü olarak kaydet ve geri yükle](https://github.com/bigsidechannel/mathot/issues/40) (tamamlandı)

Önce [#39](https://github.com/bigsidechannel/mathot/issues/39) tamamlanır.

- [editor_scene.h](../include/mathot/editor_scene.h) ve
  [tests/editor_scene.c](../tests/editor_scene.c) ile atomik `.tmp` yazma,
  sürümlü `mathot-scene-v1` + FNV-1a doğrulaması, yarım yazma / bilinmeyen
  sürüm / yinelenen kimlik koruması doğrulandı.

## [2 · Görsel sahne düzenleme](https://github.com/bigsidechannel/mathot/milestone/21)

**Aşama sonunda** bir görseli içe aktar, yerleştir, düzenle ve değişikliği geri al.

### [#41 · Varlık tarayıcısında görsel ve sesi önizle](https://github.com/bigsidechannel/mathot/issues/41) (tamamlandı)

[1.36.0 masaüstü kontrolü](../scripts/studyo-kontrol.py) PNG ve WAV çözme, filtreleme, sanal aygıtta ses ve eksik bağlantının onarımını sınar. Genel varlık inceleme API’si yalnız başlığa bakar.

Önce [#40](https://github.com/bigsidechannel/mathot/issues/40) tamamlanır.

- PNG ve ses dosyasını projeye ekle, filtrele ve önizle.
- Taşınan, eksik veya bozuk varlığı göster. Yeniden bağlayınca sahne bağlantısını doğrula.

### [#42 · Sahne görünümünde nesne yerleştir ve seç](https://github.com/bigsidechannel/mathot/issues/42) (tamamlandı)

[SDL olaylarıyla kamera ve seçim sonuçları](../examples/studio/README.md)
iki yüzey yoğunluğunda aynı seçim sırasını doğruladı.

Önce [#41](https://github.com/bigsidechannel/mathot/issues/41) tamamlanır.

- Görseli sürükleyip bırak. Kamera kaydırma ve yakınlaştırmada seçimin konumunu #29 ile karşılaştır.
- İki ekran ölçeğinde üst üste gelen nesnelerin seçim sırasını ve boş alana tıklamayı sına.

### [#43 · Hiyerarşi ve özellik panelini eşleştir](https://github.com/bigsidechannel/mathot/issues/43) (tamamlandı)

[Panel ve hiyerarşi kontrolü](../scripts/studyo-panel.py) ad, konum,
ölçek, açı ve üst nesne değişikliklerini, geçersiz sayı ve döngü reddini
ve yeni süreçte yeniden açmayı doğruladı.

Önce [#42](https://github.com/bigsidechannel/mathot/issues/42) tamamlanır.

- Ad, konum, açı ve ölçeği panelden değiştir. Görünüm ve seçim aynı nesneyi izlesin.
- Üst nesneyi değiştirip kaydı yeniden aç. Döngüyü ve geçersiz sayıları reddet.

### [#44 · Taşıma, döndürme ve ölçekleme işlemlerini geri al](https://github.com/bigsidechannel/mathot/issues/44) (tamamlandı)

[Geçmiş testi](../examples/studio/history.c) iki ayrı sürüklemeyi (serbest
ve ızgaralı), döndürme/ölçeklemeyi, ebeveyn silme + geri alma sonrası
bağlantı korumayı ve yeni değişiklikte yineleme dalı temizliğini doğruladı.

Önce [#43](https://github.com/bigsidechannel/mathot/issues/43) tamamlanır.

- Bir sürüklemeyi tek işlem olarak geri al ve yinele. Izgaraya hizalama ile serbest hareketi karşılaştır.
- Silme ve geri alma sonrasında bağlantıları koru. Yeni değişiklikte eski yineleme dalını temizle.

## [3 · Oynatılabilir önizleme](https://github.com/bigsidechannel/mathot/milestone/22)

**Aşama sonunda** sahneyi editörden oynat, durdur ve hataları kaynağında gör.

### [#45 · Düzenleme ve oynatma durumlarını ayır](https://github.com/bigsidechannel/mathot/issues/45) (tamamlandı)

[Önizleme kontrolü](../scripts/studyo-onizleme.py) 20 ardışık turda
oynat/duraklat/tek adım/durdur döngüsünü, düzenlenen sahnenin
korunduğunu ve pencere, girdi, ses ve canlı doku sayılarının sabit
kaldığını doğruladı.

Önce [#44](https://github.com/bigsidechannel/mathot/issues/44) tamamlanır.

- Oynat, duraklat, tek adım ilerlet ve durdur. Düzenlenen sahne ilk halinde kalmalı.
- Art arda 20 turda pencere, giriş, ses ve canlı kaynak sayılarını karşılaştır.

### [#46 · Önizleme hatasını ilgili nesne ve varlıkla ilişkilendir](https://github.com/bigsidechannel/mathot/issues/46) (tamamlandı)

[Tanı kontrolü](../scripts/studyo-tani.py) eksik doku ve geçersiz veri
için günlükten doğru nesneye gitmeyi, düzeltip yeniden oynatmayı, 16
kayıt sınırını ve özel yolların dışa aktarılmadığını doğruladı.

Önce [#45](https://github.com/bigsidechannel/mathot/issues/45) tamamlanır.

- Eksik doku ve geçersiz veri için günlükten doğru nesneye git.
- Sorunu giderip yeniden çalıştır. Günlüğün sınırlı kaldığını ve özel yolların dışa aktarılmadığını sına.

### [#47 · Sahne ve bağımsız çalıştırma sonuçlarını karşılaştır](https://github.com/bigsidechannel/mathot/issues/47) (tamamlandı)

[Eşlik kontrolü](../scripts/studyo-eslik.py) editör önizlemesi ile
bağımsız [mathot-player](../examples/player.c) arasında 60 sabit adımda
sıfır durum farkı ve aynı sürücüde `<= 1/255` piksel farkı doğruladı.

Önce [#46](https://github.com/bigsidechannel/mathot/issues/46) tamamlanır.

- Aynı kaydedilmiş girdiyle iki çalıştırmada sabit adım durumlarını karşılaştır.
- Kamera, katman ve metin çıktısını aynı sürücüde karşılaştır. Toleransları ve farkları kaydet.

## [4 · 2D içerik araçları](https://github.com/bigsidechannel/mathot/milestone/23)

**Aşama sonunda** animasyon, harita, çarpışma ve efektleri kod yazmadan düzenle.

### [#48 · Animasyon zaman çizelgesini #30 ile eşleştir](https://github.com/bigsidechannel/mathot/issues/48) (tamamlandı)

[Animasyon kontrolü](../scripts/studyo-anim.py) kare ekleme, sıralama,
süre değiştirme, tek seferlik/döngü önizleme, yeni süreçte yeniden açma
ve 18 zaman örneğinde motor #30 eşleşmesini doğruladı.

Önce [#47](https://github.com/bigsidechannel/mathot/issues/47) tamamlanır.

- Kare ekle, sırala ve sürelerini değiştir. Döngü ile tek seferlik oynatmayı önizle.
- Kaydet ve yükle sonrasında seçili zamanlardaki kareleri motorla karşılaştır.

### [#49 · Harita boyama ve çarpışma alanı düzenlemeyi birleştir](https://github.com/bigsidechannel/mathot/issues/49) (tamamlandı)

[Harita kontrolü](../scripts/studyo-harita.py) iki katmanda boyama, silme,
geri alma/yineleme, yeni süreçte yükleme, #32 hücre sınırları ve oynatmada
#31 çarpışma sonucunu doğruladı.

Önce [#48](https://github.com/bigsidechannel/mathot/issues/48) tamamlanır.

- Farklı katmanlarda boya, sil ve geri al. Hücre sınırlarını #32 ile karşılaştır.
- Temas alanını düzenle. Oynatmada çarpışma sonucunu #31 ile doğrula.

### [#50 · Parçacık, ses ve arayüz özelliklerini önizle](https://github.com/bigsidechannel/mathot/issues/50) (tamamlandı)

[Efekt kontrolü](../scripts/studyo-efekt.py) parçacık ömrü, ses seviyesi
ve HUD hizalamasının kaydedilip ses aygıtı olmadan yeni süreçte
açıldığını ve önizlemede #33 ile #34 sonuçlarının eşleştiğini doğruladı.

Önce [#49](https://github.com/bigsidechannel/mathot/issues/49) tamamlanır.

- Efekt ömrünü, ses seviyesini ve panel hizalamasını değiştirip yeniden aç.
- Önizlemede #33 ve #34 sonuçlarını karşılaştır. Ses aygıtı olmadan projeyi aç.

## [5 · Kodsuz etkileşimler](https://github.com/bigsidechannel/mathot/milestone/24)

**Aşama sonunda** girdi ve sahne olaylarını bağlayarak küçük bir 2D örnek oluştur.

### [#51 · Görsel davranış modelini kullanıcıyla seç](https://github.com/bigsidechannel/mathot/issues/51) (tamamlandı)

20 Aralık 2026 tarihinde kullanıcı onayıyla **Olay ve Eylem Listesi
(`mathot-rules-v1`)** seçildi. Aynı 2D örnek için olay-eylem listesi ile
düğüm grafiği anlaşılabilirlik, hata ayıklama, dar ekran (`960×660`),
C23 uyumluluğu ve bakım maliyeti açısından karşılaştırıldı. Mevcut
`MtBehaviorRule` üzerine oturan sürümlü metin biçimi 1.x C23
tüketicilerini korur; C23 kodu kuralları isteğe bağlı API üzerinden
okuyabilir. Geri dönüş ölçütü, gerçek üretim örneklerinde doğrusal
listenin okunamaz hâle gelmesidir.

Önce [#50](https://github.com/bigsidechannel/mathot/issues/50) tamamlanır.

- Aynı örnek için olay ve eylem listesi ile düğüm grafiğini anlaşılabilirlik, hata ayıklama ve maliyet açısından karşılaştır.
- Kullanıcının seçimini, C23 ile birlikte çalışma sınırını ve veri sürümünü belgeleyerek onay al.

### [#52 · Girdi, temas ve zamanlayıcı olaylarına eylem bağla](https://github.com/bigsidechannel/mathot/issues/52) (tamamlandı)

[Kural kontrolü](../scripts/studyo-kurallar.py) girdiyle hareket,
temasla ses, süre sonunda sahne geçişi ve kopuk bağlantı, geçersiz tür
ve sonsuz döngüde editörün donmadan tanı üretmesini doğruladı.

Önce [#51](https://github.com/bigsidechannel/mathot/issues/51) tamamlanır.

- Girdiyle hareket, temasla ses ve süre sonunda sahne geçişini düzenle.
- Kopuk bağlantı, geçersiz tür ve sonsuz döngüde editörün yanıt verdiğini ve hatayı gösterdiğini sına.

### [#53 · Boş projeden kod yazmadan oynanabilir örnek üret](https://github.com/bigsidechannel/mathot/issues/53) (tamamlandı)

[Kodsuz örnek kontrolü](../scripts/studyo-ornek.py) boş projeye iki PNG
ve bir WAV bırakır. Nesneler, katı engel, hareket, temasla ses ve puan
ile yeniden başlatma [editör işlemleriyle](../examples/studio/README.md)
kurulur. Kaydetme ve yeni süreçte açma sonrasında
[#86 karşılaştırması](https://github.com/bigsidechannel/mathot/issues/86)
iki hızda ve iki farklı kare düzeninde Linux ve Windows üzerinde geçti.
[Teslim kaydı](DURUM.md) hangi girdilerin testten geldiğini ve sınırları
açıklar.

Önce [#52](https://github.com/bigsidechannel/mathot/issues/52) tamamlanır.

- Kendi test varlıklarıyla hareket, hedefe ulaşma ve yeniden başlatma içeren örnek kur. Yörünge Lab kaynaklarını kullanma.
- Yeni kullanıcı adımlarını temiz projede tekrarla. Kayıt sonrası yeniden açıp aynı akışı doğrula.

## [6 · Dağıtım ve editör kararlılığı](https://github.com/bigsidechannel/mathot/milestone/25)

**Aşama sonunda** örneği iki platforma dağıt ve sonraki kapsamı ölçümlerle belirle.

### [#54 · Editörden Linux ve Windows için çalıştırılabilir paket üret](https://github.com/bigsidechannel/mathot/issues/54) (tamamlandı)

[Paketleyici](../scripts/oyun-paketle.py) ve [paket kontrolü](../scripts/studyo-paket.py)
#53 örneğini Linux (`.tar.gz` + `oyna.sh`) ve Windows (`.zip` +
`oyna.bat` + `SDL3.dll`) için bağımsız paketledi; varlıklar, lisanslar,
`VERSION.txt`, kaynak ağacı olmadan temiz dizinde çalıştırma ve eksik
bağımlılık uyarısı doğrulandı.

Önce [#53](https://github.com/bigsidechannel/mathot/issues/53) tamamlanır.

- Her hedefte örneği paketle. Gerekli varlıkları, lisansları ve sürüm bilgisini doğrula.
- Temiz sistemde editör ve kaynak dizini olmadan çalıştır. Eksik bağımlılıkta kullanıcıya düzeltme yolu göster.

### [#55 · Otomatik kayıt, kurtarma ve eski proje geçişini sına](https://github.com/bigsidechannel/mathot/issues/55) (tamamlandı)

[Kurtarma kontrolü](../scripts/studyo-kurtarma.py) kaydetme sırasında
kontrollü kesinti sonrası son geçerli sürümün açılmasını, `.autosave`
kurtarma seçimini (`Yoksay` ve `Kurtar`), eski projenin (`1.28.0`)
yedeklenip `1.36.0` sürümüne taşınmasını ve yedekten önceki sürüme
dönüşü doğruladı.

Önce [#54](https://github.com/bigsidechannel/mathot/issues/54) tamamlanır.

- Kaydetme sırasında kontrollü kesinti oluştur. Son geçerli sürümü aç ve kurtarma seçimini sına.
- Eski proje örneğini yedekle, taşı ve önceki sürüme dönüşü doğrula.

### [#56 · Editör adayını gerçek kullanım ve performans testinden geçir](https://github.com/bigsidechannel/mathot/issues/56) (tamamlandı)

[Performans ölçümü](../scripts/studyo-performans.py) ve
[PERFORMANS.md](PERFORMANS.md) ile küçük (`8` nesne) ve büyük (`256`
nesne) sahnelerde Fedora 45 (NVIDIA RTX 5070 Laptop + Mesa llvmpipe) ve
Windows Server 2022 (Mesa llvmpipe, CI `50662681239`) ölçümleri tüm
eşikleri geçti; Windows'ta `rename()` hatası `SDL_RenamePath` ile
giderildi. Kullanıcı onayıyla fiziksel Windows GPU sınırı not edilerek
dağıtım kararı tamamlandı.

Önce [#55](https://github.com/bigsidechannel/mathot/issues/55) tamamlanır.

- Küçük ve büyük sahnelerde açılış, seçim, kaydetme, bellek ve kare süresini ölç. Önceden kararlaştırılmış sınırlarla karşılaştır.
- Linux ve Windows sonuçlarını aygıtlarıyla kaydet. Açık hataları, geçiş adımlarını ve dağıtım kararını kullanıcıyla değerlendir.

### [#57 · Sonraki dönemin önceliklerini kanıtlarla belirle](https://github.com/bigsidechannel/mathot/issues/57) (tamamlandı)

20 Aralık 2026 tarihinde kullanıcı onayıyla sonraki dönem yönü olarak
**2D üretim araçları (`#68`–`#73`)** seçildi; isteğe bağlı ECS, 3B
editör ve eklenti desteği bu aşama sonrasına bırakıldı. İlk ölçülebilir
deney #68–#73 zinciriyle iki sahneli 2D üretim akışını gerçek editör ve
iki platformda doğrulamaktır.

Önce [#56](https://github.com/bigsidechannel/mathot/issues/56) tamamlanır.

- 2D araçları geliştirme, isteğe bağlı ECS, 3D ve eklenti desteği seçeneklerini kullanıcı ihtiyacı, karmaşıklık ve uyumluluk açısından karşılaştır.
- Seçilen yön için ilk ölçülebilir deneyi ve vazgeçme ölçütünü yaz. Kullanıcı kararı olmadan yeni mimariyi başlatma.

## 2D sprite animasyon nesne/klip kararı ve faz ayrımı · #145

26 Aralık 2026 tarihinde kullanıcı onayıyla
[#145](https://github.com/bigsidechannel/mathot/issues/145) için
**Seçenek 3** seçildi ve uygulama iki ayrı faza ayrıldı. `#145`
(`feddf3e`), Faz 1 `#146` (`2b5ac66`, biçim `7b1bd57`, CI `51980151076`
`8/8`) ve Faz 2 `#147` (`81d5e08`, CI `52016720604` `8/8`) kapatıldı.
Ardından `#148` (`a1cf303`, CI `52020243940` `8/8`), `#149` (`33c1e70`,
CI `52023362263` `8/8`), `#150` (`2c97667`, CI `52025466484` `8/8`),
`#151` (`2f1d63c`, CI `52027680445` `8/8`), `#152` (`ac1ed45`, CI
`52080512115` `8/8`), `#153` (`df37624`, CI `52082119805` `8/8`) ve
`#155` (`573e9a6`, CI `52084829257` `8/8`), `#156` (`097fc4b`, CI
`52085492457` `8/8`) ve `#154` (`ccaff60`, CI `52087807994` `8/8`,
`Rules` sekmesi `+10 Score` kırpması) tamamlanıp kapatıldı. Onaylı
`v1.43.0` sürüm kayıtlarına alındı. Açık kayıt: `#96` (insan
katılımcısı / fiziksel Windows GPU/hoparlör). Sıradaki iş: Beklemede —
yayın sonrası `#96` içinde iki sahneli temiz kurulumdan ilk kez
kullanan gerçek dış katılımcıyla üretim deneyine öncelik önerisi,
kullanıcı kararı.

- **Karar ve gerekçe:** Yalnız PNG yolu (Seçenek 1) ileride atlas
  eklenirken model dönüşümü riski taşır; yalnız atlas/kararlı kimlik
  (Seçenek 2) ilk görünür animasyon için kaynak dikdörtgeni ve atlas
  çözümü maliyetini öne çeker. Seçenek 3, nesne kimliğine bağlı ortak
  klip modelinde hem PNG yolunu hem de gelecekte `#76`
  `mathot-atlas-v1` kararlı kare kimliğini tür etiketli kare kaynağı
  olarak tanımlar ve aşamalı uygulamaya izin verir.
- **Veri biçimi, v1 okuma ve geri dönüş:** Yeni model ayrı sürümlü ve
  genişletilebilir veri biçimi kullanır; eski `mathot-anim-v1` dosyaları
  ve projeleri okunmaya devam eder. Geri dönüş yolu olarak mevcut v1
  okuma ve davranış yolu korunur; sorun çıkarsa kullanıcı ve motor v1
  çizelge akışına dönebilir.
- **Uyumluluk ve API:** 1.x C23 kaynak uyumluluğu bozulmaz. Yeni genel
  API adları İngilizce, Doxygen açıklamaları Türkçe yazılır.

### Faz 1 · [#146](https://github.com/bigsidechannel/mathot/issues/146) (tamamlandı)

Önkoşul `#145` mimari seçimi tamamlandı (`feddf3e`).

- Ortak `16` klip × `16` kare modeli (`StudioAnimBank`), tür etiketli
  kare kaynağı (`STUDIO_ANIM_SRC_PNG_PATH`, Faz 2 için ayrılmış
  `STUDIO_ANIM_SRC_ATLAS_ID`), `mathot-anim-v2` kaydı ve klip yokken
  `mathot-anim-v1` geri dönüşü uygulandı ([studio.h](../examples/studio/studio.h),
  [sim.c](../examples/studio/sim.c)).
- Şef testinde Debug `build-gpu` NVIDIA RTX 5070 Laptop (Vulkan
  `1.4.357`) üzerinde iki pencere boyutu (`1360×824`, `960×660`),
  `24+24` sabit adım trace eşliği, merkez RGBA
  `(253,0,0,255) -> (0,127,0,255)`, `restart`/`switch`/`restore`,
  `v1` + `14` bozuk `v2` reddi, atomik korunma, eksik kaynak, boş klip,
  13 ekran görüntüsü, eşlik (`state_diff=0`, `PAE=257`), efekt, eski
  anim ve `44/44` CTest geçti.
- Uygulama `2b5ac66` ve biçim düzeltmesi `7b1bd57` ile `#146` kapandı;
  ilk CI `51979774222` `7/8` (yalnız biçim sürümü farkı düzeltildi),
  son CI `51980151076` `8/8` geçti. Fiziksel Windows GPU/hoparlör
  sınanmadı. 1.x C23 uyumluluğu korundu (API İngilizce, Doxygen
  Türkçe). Atlas uygulaması Faz 1 kapsamı dışındadır.

### Faz 2 · [#147](https://github.com/bigsidechannel/mathot/issues/147) (tamamlandı)

Önkoşul `#146` tamamlandı (`2b5ac66`, biçim `7b1bd57`, CI
`51980151076` `8/8`). [atlas.c](../examples/studio/atlas.c) ile
`mathot-atlas-v1` (ızgara üst verisi + kararlı kimlikli açık bölge
kayıtları), atomik içe/yeniden içe aktarım, `mathot-anim-v2`
`cframe|...|atlas|<atlas_path>|<frame_id>` desteği, editör `Anim`
sekmesi (`+Atlas`, `A.Bağla`, `Atlas>`, `Kare>`, `Yenile`) ve bağımsız
`mathot-player` ortak çözümlemesi uygulandı.
`scripts/studyo-atlas-anim.py` (4 ekran görüntüsü),
`scripts/studyo-sprite-anim.py`, `scripts/studyo-eslik.py`,
`scripts/studyo-anim.py`, `scripts/studyo-efekt.py` ve `46/46` CTest
geçti; CI `52016720604` `8/8` geçti ve `#147` kapatıldı.

### Birleşik bağımsız 2D oyun teslimi · [#152](https://github.com/bigsidechannel/mathot/issues/152) (tamamlandı)

Önkoşullar `#151`, `#147`, `#146` ve `#100` tamamlandı.
[delivery_test.c](../examples/studio/delivery_test.c),
[editor.c](../examples/editor.c), [player.c](../examples/player.c) ve
[studyo-teslim.py](../scripts/studyo-teslim.py) ile tek boş projeden
yeni sahne (`scene2.mtscene`), aynı sahnede PNG ve kararlı ID Atlas
animasyon klipleri, WAV ses ve kural kurulumu iki pencere boyutunda
(`1360×824`, `960×660`), ayrı süreç yeniden açma + gerçek `File`/`Tools`
`Package Game` dışa aktarma, boşluk/Unicode dizine taşınan paket
başlatıcısı (`oyna.sh`) ile kaynak proje olmadan tek koşuda 24 kare
animasyon/kural/ses eşliği + görünür piksel kanıtı ve 5 eksik kaynak +
atomik kayıt hatası korumaları otomatikleştirilip doğrulandı.
`ac1ed45` ile CI `52080512115` `8/8` geçti (ilk Windows Release HTTP
indirme hatası retry ile geçti) ve `#152` kapatıldı; `Rules` `+10 Score`
kırpması `#154` kapsamında yerel olarak düzeltilip `tab=rules`
`ui_clipped_count == 0` regresyonuna bağlandı. 1.x C23 uyumluluğu ve
mevcut biçimler (`mathot-anim-v2`, `mathot-rules-v1`) korundu; `VERSION`
`1.42.0` kalır.

### Çok nesneli ve animasyonlu 2D sahne kare maliyeti · [#155](https://github.com/bigsidechannel/mathot/issues/155) (tamamlandı)

`128` nesne ve `16` klip (`8` PNG + `8` Atlas, `15` ısınma + `120` sabit
kare) üzerinde `step`/`draw` tahsisi `0`, NVIDIA Release CPU `p50`
editör `5.56×`/`7.29×`, oynatma `8.55×`, oyuncu `1.73×`, Mesa `llvmpipe`
tahsis `3298 -> 18` (`-%99.5`) ve oyuncu `428 -> 13` (`-%97.0`) ölçüldü;
`present` sürücü tahsisleri sürer (`draw` `1093`/`918`/`1059`/`138`,
`PAE=0`, `state_hash=0e4f1bc69e970917`, `score=110`, kapanış `375/375`
doku). Son şef tekrarında `44/44` çekirdek, `73/73` release X11 ve iki
GPU sanitizer (`NVIDIA` + `llvmpipe`) `67/67` geçti; Wayland `minimize`
timeout ve bir geçici kodsuz açılış hatası X11 yeniden çalıştırmada
geçti (zaman oynaklığı). Son görseller:
`/tmp/mathot-155-shots/scene-perf-1360x824.png` ve
`/tmp/mathot-155-shots/scene-perf-960x660.png`. `573e9a6`, CI
`52084829257` `8/8` geçti ve `#155` kapatıldı; `#153` (`df37624`, CI
`52082119805` `8/8`) kapalıdır.

### Etkileşimli 2D Gizmo ve Camera Bounds · [#159](https://github.com/bigsidechannel/mathot/issues/159) (Aşama 1 doğrulandı)

`VERSION` `1.43.0` üzerinde `1.44.0` adayı olarak
[gizmo.h](../examples/studio/gizmo.h),
[gizmo.c](../examples/studio/gizmo.c),
[gizmo_test.c](../examples/studio/gizmo_test.c) ve
[studyo-gizmo.py](../scripts/studyo-gizmo.py) ile iki boyutta (`1360×824`,
`960×660`) `W` Move (`X`/`Y`/merkez, Snap sabit off-grid eksen), `E`
Rotate (mavi halka, 15° snap, canlı açı), `R` Scale (yerel `X`/`Y`,
orantılı köşe), tek atomik undo/redo, no-op/`Esc`/sağ tık iptali,
düğüm/katman kilidi, oynatma/`hide_gizmo`/`Tile`/`Collision`/`Shift`/`Alt`
öncelikleri, parent + prefab override, `View -> Camera Bounds` (`960×600`,
`zoom=60`, oran `1.6`), yeni süreç kaydet/aç ve Mutter Wayland HiDPI
(`1×`/`2×`, `error=0.00000 px`) doğrulandı (`clipped=0`,
`studyo-eslik.py` `state_diff=0`). Çıplak `E`/`R` kısayol değişimi
(`Ctrl+E` Export Manifest, `Ctrl+R` `+15°`) nedeniyle
[diag_test.c](../examples/studio/diag_test.c) ve
[project_flow.c](../examples/studio/project_flow.c) güncellendi.

### Panel ayırıcıları ve temiz Content Drawer · [#160](https://github.com/bigsidechannel/mathot/issues/160) (doğrulandı)

`VERSION` `1.43.0` üzerinde `1.44.0` adayı olarak üç panel ayırıcısı
(Outliner/Inspector/alt panel, güvenli min/max sınırları, `EW`/`NS`
sistem imleci, odak/seçim/history korunumu, atomik `console=0/1`
kaydı, `NaN`/`Inf`/negatif/bozuk dosya reddi, küçültme/geri yükleme),
dar `152 px` Outliner 2 satır Tile bar, dar tuval 2 satır yüzer kapsül
ve `assets/editor/` bayt-bayt dahili kopya ayrımı (`is_bundled_editor_file`)
uygulanıp iki boyutta (`1360×824`, `960×660`) `--test-panels-160` ve
`--test-panels-160-compact` ile doğrulandı (`clipped=0 overlap=0`,
`build` `44/44`, `build-gpu` `46/46`).

# mathot · Uzun vadeli plan

[Ürün vizyonu](VIZYON.md) · [Güncel iş](DURUM.md) · [Temel sıra](EDITOR_PLANI.md)

## Güncel yön

[Üretim hedefleri](EDITOR_HEDEFLERI.md) güncel 2D sırayı, mevcut
deneyleri ve koşullu önerileri ayırır. 26 Aralık 2026
[ürün vizyonu kararıyla](VIZYON.md) Mathot profesyonel, hızlı ve
eksiksiz bir 2D oyun üretim ortamı olmayı hedefler; yeni 3B editör
yatırımı güncel ürün yol haritasından çıkarılmıştır. Mevcut 1.x C23 API,
mevcut 3B modülleri ve tarihsel 3B kanıtlar korunur. ECS, eklentiler ve
3B editör mimarisi için aşağıdaki seçenekler koşulludur ve uygulama
onayı taşımaz. Geçmiş deneyler yeni bir mimari seçimi yapmaz.

27 Aralık 2026 itibarıyla `#146`–`#156` kapatıldı (`#152`
`ac1ed45` CI `52080512115` `8/8` — ilk Windows Release HTTP retry;
`#153` `df37624` CI `52082119805` `8/8`; `#155` `573e9a6` CI
`52084829257` `8/8`; `#156` `097fc4b` CI `52085492457` `8/8`; `#154`
`ccaff60` CI `52087807994` `8/8`). `#155` ölçümünde sabit durumda
`step`/`draw` tahsisi `0`, `present` sürücü tahsisleri sürer, `PAE=0`;
son şef tekrarında `73/73` release X11, `44/44` çekirdek ve iki GPU
sanitizer `67/67` geçti (Wayland `minimize` timeout ve geçici kodsuz
açılış hatası X11 yeniden çalıştırmada geçti). Açık kayıt: `#96` (insan
katılımcısı / fiziksel Windows GPU ve hoparlör sınanmadı). Onaylı
`v1.43.0` sürüm kayıtlarına alındı. Sıradaki iş: Beklemede —
yayın sonrası `#96` içinde iki sahneli temiz kurulumdan ilk kez
kullanan gerçek dış katılımcıyla üretim deneyine öncelik önerisi,
kullanıcı kararı.

## İlk hedef · Tek bir oyunu baştan sona üretmek

İlk altı aşama #38–#57 ile izlenir. [Proje bütünlüğü ve teslim](https://github.com/bigsidechannel/mathot/milestone/27)
aynı hedefi destekler. Aşağıdaki sıra mevcut işlerin kabul ölçütlerini
korur. Her satırın bağlantısında kullanıcı işlemi ve hata deneyi yer alır.

| Destek işi | Önkoşul | Son kontrol |
|---|---|---|
| [#64 Masaüstü editöründe boş proje oluştur, aç ve taşı](https://github.com/bigsidechannel/mathot/issues/64) | #44 ve #39 | Süreci kapat, projeyi taşı ve .mtproj ile yeniden aç. Eksik veya bozuk seçimde açık çalışma korunur. |
| [#65 Kaydedilmemiş değişiklikleri kapatma ve proje geçişinde koru](https://github.com/bigsidechannel/mathot/issues/65) | #64 | Yazma hatasında düzenleme açık kalır. Geri alıp son kayıt durumuna dönünce gereksiz uyarı oluşmaz. |
| [#66 Karo, çarpışma ve davranış verilerini proje ile kalıcı sakla](https://github.com/bigsidechannel/mathot/issues/66) | #49, #52 ve #65 | Eski nesne dosyasını veri kaybetmeden aç. Desteklenmeyen sürümde kaynağı ve açık çalışmayı koru. Kayıt hatasında yarım proje bırakma. |
| [#67 Editör tesliminde temiz kurulumdan kullanıcı akışını tekrar et](https://github.com/bigsidechannel/mathot/issues/67) | #53 ve #66 | Aynı örneği oluştur, kaydet, kapat, aç ve oynat. İki ekran ölçeğinin görüntülerini ve fiziksel ya da yazılımsal aygıt bilgisini kaydet. |

Önerilen sıra, #44 sonrasında #64–#65 ile temiz proje akışını kurmak,
#45–#52 boyunca yeni içeriğin kayıt davranışını sınamak ve #66 ile
#53 örneğini kalıcı hale getirmektir. #67 editör kurulumunu, #54 ise
üretilen oyunu doğrular. #55–#56 ile kurtarma ve performans sonuçlarını
#57 kararına taşı. Veri kaybında yeni özellik eklemeyi ertele ve önce
kaybı tekrar üreten kontrolü kur.

## #57 kararında değerlendirilen yönler

Öncelik önerisi 2D üretim araçlarıdır. Aşağıdaki deneyler bir yönü
seçmeye yardımcı olur. Her deneyden önce karşılaştırılacak örnek,
ölçüm yöntemi ve başarı sınırı kaydedilir. Kullanıcı seçimi olmadan
yeni mimari veya sürüm takvimi kesinleşmez.

| Yön | İlk deney | Ne zaman ertelenir? |
|---|---|---|
| 2D düzenleme | Aynı sahneyi iki düzende kurarken görev süresini, hataları ve yardımı say. | Süre ve hata iyileşmiyorsa veya dar ekranda araç kayboluyorsa. |
| İsteğe bağlı ECS | #56 büyük sahnesinde aynı güncellemeyi mevcut yolla karşılaştır. | Ölçülmüş işlemci sorunu yoksa veya C23 tüketicisi değişmek zorundaysa. |
| 3B editör | Mevcut ağ çizicisiyle bir modeli seçme, taşıma ve yeniden açma maliyetini ölç. | 26 Aralık 2026 kararıyla güncel yol haritasından çıkarıldı; yeni karar olmadan başlatılmaz. |
| Eklentiler | İki farklı aracın ihtiyaç duyduğu ortak işlemleri ve sürüm sınırını çıkar. | Tek bir kullanım varsa veya bir araç hatası projeyi bozabiliyorsa. |

## #57 ile seçilen 2D üretim araçları

#68–#73 kapandı. #73 kapsamında teknik hazırlık ve iki platformun paket
kontrolü kaydedildi. Dış kullanıcı oturumu açık bir kanıt eksikliğidir.

| Öneri | Önkoşul | Son kontrol |
|---|---|---|
| [#68 Panel boyutlarını değiştir, düzeni sakla ve sıfırla](https://github.com/bigsidechannel/mathot/issues/68) | #57 | Yeniden başlat ve ekranı küçült. Pencere dışına taşan veya bozuk düzen tek işlemle erişilebilir varsayılana döner. |
| [#69 Editörde klavye erişimini ve ekran ölçeklendirmesini tamamla](https://github.com/bigsidechannel/mathot/issues/69) | #68 | %100 ve %200 ölçekte Türkçe metinleri, tıklama sınırlarını ve renk dışı hata işaretlerini karşılaştır. |
| [#70 Çoklu seçim ve hizalamayı tek işlem olarak geri al](https://github.com/bigsidechannel/mathot/issues/70) | #69 ve #44 | Grubu taşı, geri al ve yinele. Kimlikler, aralıklar ve ebeveynler yeniden açıldığında korunur. |
| [#71 Yeniden kullanılabilir nesne gruplarıyla iki sahne düzenle](https://github.com/bigsidechannel/mathot/issues/71) | #70 | Kopuk bağlantı ve döngüde hatanın kaynağını göster. Geri alma ve yeniden açma sonrası iki sahneyi karşılaştır. |
| [#72 Projeyi ikinci bilgisayara taşı ve varlık bağımlılıklarını denetle](https://github.com/bigsidechannel/mathot/issues/72) | #71 | Projeyi başka işletim sisteminde aç. Büyük küçük harf çakışmalarını ve eksik varlıkları bildir. Onarımdan sonra sahne ve ses yollarını doğrula. |
| [#73 İki sahneli örneği dış kullanıcıyla baştan sona doğrula](https://github.com/bigsidechannel/mathot/issues/73) | #72 | İki platformda dağıtılan çıktıyı çalıştır. Önceden belirlenen başarı ölçütlerine göre sonraki ürün kararını ve ertelenecek işleri kaydet. |

#73 sonrasında destek taleplerini, tamamlanamayan kullanıcı işlemlerini
ve performans farklarını sırala. En çok tekrarlanan engel için küçük
bir deney ve bırakma ölçütü öner. Sonraki dönemi bu sonuçla belirle.

## #73 sonrası · Teknik çalışmalar

#74–#83 kapandı. Aşağıdaki deneylerin hangi kısmının gerçek editör
işleminde kullanılabildiği ilgili kaydın kanıtından doğrulanır.
Numaralar öncelik belirtmez.

| Hedef | İlk deney | Son kontrol |
|---|---|---|
| [#74 Proje değişikliklerini karşılaştır ve güvenle birleştir](https://github.com/bigsidechannel/mathot/issues/74) | İki kopyada değişen nesneleri kimlikle listele | İptalde özgün dosyaların baytlarını karşılaştır |
| [#75 Kalabalık sahnelerde katmanları ve seçimi yönet](https://github.com/bigsidechannel/mathot/issues/75) | Bin nesnede ad ve etiketle ara | Yeniden açınca katman sırasını ve kilitleri karşılaştır |
| [#76 Görsel atlasını bağlantıları koruyarak yeniden içe aktar](https://github.com/bigsidechannel/mathot/issues/76) | Izgara ile kareleri ayır ve kenar boşluğunu ayarla | Hatalı aktarımı geri alıp önceki görüntüyü karşılaştır |
| [#77 Bölüm kamerası ve sinematik geçişleri düzenle](https://github.com/bigsidechannel/mathot/issues/77) | Takip hedefi ve ölü bölge tanımla | İki en boy oranında hedefin görünür kaldığını ölç |
| [#78 Kural çalışmasını adım adım izle](https://github.com/bigsidechannel/mathot/issues/78) | Seçilen olayda oynatmayı duraklat | İzleme açık ve kapalıyken aynı girdinin sonucunu karşılaştır |
| [#79 Oyun içi ses gruplarını ve geçişlerini düzenle](https://github.com/bigsidechannel/mathot/issues/79) | Müzik ve efektleri ayrı gruplara yönlendir | Sessiz aygıtta ve gerçek çıkışta sonuçları ayrı kaydet |
| [#80 Oyun arayüzünü farklı dil ve ekranlarda sına](https://github.com/bigsidechannel/mathot/issues/80) | Metinleri anahtar üzerinden iki dile bağla | Yazı ölçeği değişince düğme ve tıklama sınırlarını karşılaştır |
| [#81 Büyük haritalarda görünür alanı ve yükleme maliyetini ölç](https://github.com/bigsidechannel/mathot/issues/81) | Aynı içerikle küçük ve büyük harita oluştur | Önceden belirlenen bütçe aşılırsa en pahalı işlemi kaydet |
| [#82 Oyun güncellemesini eski kayıtlarla doğrula](https://github.com/bigsidechannel/mathot/issues/82) | Önceki paketle üç farklı ilerleme kaydı üret | İki platformda eski sürümün özgün kaydı açtığını doğrula |
| [#83 Yayımlanan oyundan gelen hatayı editörde yeniden üret](https://github.com/bigsidechannel/mathot/issues/83) | Kullanıcı onayıyla kısa girdi kaydı al | En küçük tekrarı otomatik gerileme testine dönüştür |

### Öncelik nasıl belirlenir?

1. #73 denemesinde takılınan adımı, tekrar sayısını, kaybedilen süreyi
   ve varsa veri kaybını kaydet. Doğrulanmış motor hatasını öneriden
   ayrı izle. Hata düzeltmesini bu dönemi beklemek için erteleme.
2. Önce veri kaybı veya teslimi engelleyen sorunu, ardından en sık
   tekrarlanan işi ele al. İhtiyaç kanıtı olmayan öneriyi beklet.
3. Seçilen işte başlangıç örneğini, başarı sınırını ve hangi durumda
   değişikliği geri alacağını denemeden önce yaz. Aynı örneği tekrar
   çalıştır. Fayda görülmezse kapsamı büyütmeden sonucu kaydet.
4. Her kabul maddesini ayrı doğrula. İş sonunda sıradaki numaraya
   otomatik geçmek yerine kalan ihtiyaçları yeni kanıtlarla değerlendir.

## Tarihsel modül envanteri

Bu tablo ilk uygulamaların hangi sürümlerde eklendiğini özetler.
[Editör kabul durumu](EDITOR_PLANI.md) ve GitHub yorumları iş akışı
bazında esas alınır. Çekirdek CI, görsel editörün uçtan uca testini
ve gerçek Windows GPU denemesini kapsamaz.

| Aşama | İlk sürüm | Durum | Kapsam |
|---|---|---|---|
| Aşama 1 | `v1.10.0` | Çekirdek doğrulandı | Editör mimarisi (`#38`), proje oluşturma/açma (`#39`), sürümlü atomik sahne kaydı (`#40`) |
| Aşama 2 | `v1.11.0` | Kısmi | Varlık tarayıcısı (`#41`), sahne seçimi (`#42`), hiyerarşi/özellik eşleştirme (`#43`), Undo/Redo (`#44`) |
| Aşama 3–4 | `v1.12.0` | Kısmi | İzole oynatılabilir önizleme (`#45–#47`), animasyon zaman çizelgesi ve karo/çarpışma tuvali (`#48–#50`) |
| Aşama 5–6 | `v1.13.0` | Kısmi | Kodsuz görsel davranış kural motoru (`#51–#53`), dışa aktarım manifesti ve otomatik kayıt/kurtarma (`#54–#57`) |
| Aşama 7–8 | `v1.14.0` | Uygulama mevcut | 2D dinamik ışık/gölge, 2D iskelet, zengin metin, OBB/SAT, 2D raycast, A* yol bulma ve davranış ağacı |
| Aşama 9–10 | `v1.15.0` | Uygulama mevcut | Adım sınırlı baytkod betik VM'i, içerik özeti tabanlı hot-reload, deterministik tekrar oynatma ve ağ benzetimi |
| Aşama 11 | `v1.16.0` | Uygulama mevcut | 3B matematik (`MtVec3`/`MtMat4`/`MtQuat`/`MtCamera3`), 3B fizik/raycast ve 3B sahne grafiği / glTF 2.0 `.glb` |
| Aşama 12 | `v1.17.0` | Uygulama mevcut | Uzamsal ses/DSP mikseri, yerelleştirme (`i18n`) ve erişilebilirlik profilleri (`accessibility`) |

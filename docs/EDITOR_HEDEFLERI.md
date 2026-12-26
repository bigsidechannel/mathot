# mathot editöründe ilk sahneden oyun teslimine

[Ürün vizyonu](VIZYON.md) · [Bugünkü davranış](DURUM.md) · [Onaylı sıra](YOL_HARITASI.md) · [GitHub takibi #96](https://github.com/bigsidechannel/mathot/issues/96)

## Kullanıcının tamamlayacağı iş

İlk kez kullanan biri boş proje açar. Kendi görselini ve sesini içe
aktarır. Oyuncuyu, engeli ve hedefi yerleştirir. Hareketi, temas sesini,
puanı ve bölüm geçişini bağlar. Oynatır, hatayı ilgili nesnede düzeltir,
durdurur ve kaydeder. İkinci sahnede aynı nesne grubunu kullanır.
Projeyi başka bir dizinde açar. Editörden paket üretir. Başka bir
bilgisayarda editör, kaynak ağacı ve geliştirme araçları olmadan oynar.

Unreal Engine burada yalnızca 2D sahne görünümü, nesne ağacı,
özellikler, içerik tarayıcısı, görsel davranış düzenleme, oyun denemesi
ve paketlemenin birlikte çalışması için referanstır; 3D/Unreal klonu
hedefi yoktur. mathot kendi arayüzünü, Türkçe anlatımını ve kodla oyun
geliştirme yolunu korur.

**Okuma kuralı.** Aşağıda dayanak sütunu önceki kanıtı gösterir.
Hedef ve deney sütunları yapılacak işi tarif eder. Bir test yardımcısı,
komut satırı aracı veya çekirdek modülü tek başına masaüstü teslimi
sayılmaz. Geçerli iş ve engeller [durum belgesindedir](DURUM.md).

## 2D üretim sırası

| Sıra ve dayanak | Kullanıcının elde edeceği sonuç | İlk küçük deney ve bitiş kanıtı |
|---|---|---|
| 1 · Kayıt ve kurtarma · #55, #65, #66, #88, #93, #94 | Hatalı kayıttan sonra son sağlam projeyi ve açık değişikliklerini korur. | [#95](https://github.com/bigsidechannel/mathot/issues/95) için son yan dosyanın yazımını engelle. Beş dosyayı önceki baytlarla karşılaştır. Engeli kaldır, kaydet, yeni süreçte aç ve oynat. Sonra aynı deneyi otomatik kayıt ve kurtarmada yap. |
| 2 · Oynatma · #45–#47, #86, #92 | Oynat, duraklat, tek adım ve durdur işlemleri tasarımı değiştirmez. Paket aynı sürede aynı olayları verir. | İki hızda 60 sabit ve 40 değişken kareyle konum, temas, ses, puan ve yeniden başlatmayı karşılaştır. Yeni eylem türü eklenince aynı karşılaştırmaya kat. İlk farklı kareyi ve nesneyi bildir. |
| 3 · Günlük düzenleme · #41–#44, #70–#72, #75–#76 | Kullanıcı varlığı bulur, sahneye bırakır, ağaçta arar ve özelliklerini değiştirir. | [#97](https://github.com/bigsidechannel/mathot/issues/97) ile rafı okunur kıl. Sonra aşağıdaki seçim ve varlık deneylerini ayrı ayrı yap. |
| 4 · Çalışma alanı · #68–#69 | Kullanıcı paneli fare ve klavyeyle taşır, kenara yerleştirir, boyutlandırır, gizler ve geri çağırır. | Önce tek ayırıcıyı gerçekten sürükle. Ardından tek paneli taşı. Seçim, odak ve tuval koordinatlarını denetle. Yeniden açınca düzen geri gelsin. Bozuk veya ekran dışı düzenden F8 ile çık. |
| 5 · Görsel davranış · #51–#52, #78, #90–#91 | Bir satırda olay, kaynak, hedef ve eylemi seçer. Bağımsız olarak düzenler, siler ve geri alır. | İki hedef ve iki WAV içinden ikinciyi seç. Sırayı değiştirip kaydet, yeniden aç. Yalnız seçilen hedef ses ve puan üretsin. Eksik hedefi satırda göster. Tek adımda önceki ve sonraki değeri karşılaştır. |
| 6 · Teslim · #54, #67, #72, #85 | Hedef platformu ve çıktı dizinini seçtikten sonra tek komutla editörden oyun paketi alır. | Önce [paketleme aracının](../scripts/oyun-paketle.py) bir Linux çıktısını editörden üret. Ardından Windows'u ekle. Eksik bağımlılıkta sorunu dosyasıyla göster ve eski çıktıyı koru. Temiz sistemde iki paketi de açıp oynat. |
| 7 · Performans ve hata ayıklama · #36, #46, #56, #78, #81, #83 | Yavaş kareyi veya bozulan olayı bulur, ilgili nesneye gider ve aynı girdiyi tekrar oynatır. | Aynı örnekte açılış, kayıt, kare süresi, bellek ve varlık sayısını ölç. Önce ve sonra aynı aygıtla karşılaştır. İzleme kapalıyken aynı oyun sonucunu doğrula. Paylaşılacak raporda yerel yolları ve kişisel verileri ayıkla. |

> **26 Aralık 2026 güncellemesi:** Önceki 8. satırdaki "3B hazırlığı"
> güncel ürün yol haritasından çıkarılmıştır. Yeni 3B editör yatırımı
> onay taşımaz; mevcut 3B modülleri ve tarihsel 3B doğrulama kanıtları
> (#102, #115, #123, #139, #140) korunur ([vizyon kararı](VIZYON.md)).

### Günlük düzenlemeyi küçük işlere ayırma

1. **İçerik tarayıcısı.** Ad ve türle filtrele, klasörde gezin,
   görseli ve sesi önizle. Eksik dosyayı yeniden bağla. Aynı adlı iki
   dosyada göreli yolu göster. Yeniden içe aktarımda ikinci sahnedeki
   bağlantıların da korunduğunu doğrula.
2. **Sahne görünümü ve ağaç.** Yakınlaştır, kaydır, seçime odaklan.
   Aynı adlı iki nesneyi sırayla seç. Tuval, ağaç ve özellikler aynı
   kimliği izlesin. Üst nesneyi değiştir, döngüyü reddet. Gizli ve
   kilitli öğelerle çoklu seçimi ve hizalamayı sına.
3. **Özellikler.** Konum, dönüş ve ölçeği sürükleme veya sayıyla
   değiştir. Geçersiz girdiyi alanında açıkla. Esc ile iptal et.
   Bir sürüklemeyi tek adımda geri al ve yinele. Kaydetmeden hemen
   önce yazılmış değeri yeni süreçte doğrula.
4. **Tekrar kullanım.** Bir grubu iki sahneye yerleştir. Ortak
   değişikliği yay, yerel değişikliği koru, geri al ve yeniden aç.
   [Prefab kararını](MIMARI.md) ve eski sahne okuyucusunu koru.
5. **İçerik araçları.** Aynı iki sahnede karo, çarpışma, animasyon,
   kamera, parçacık, ses grubu, HUD ve yerelleştirmeyi tek tek düzenle.
   Her değişikliğin paketlenmiş oyunda görünür veya ölçülebilir sonucunu
   kaydet. Kaydı doğrulanan ancak oynatmada tüketilmeyen alanı açık bırak.

## Son kullanım ve dağıtım deneyi

[İki sahneli teknik deneme](https://github.com/bigsidechannel/mathot/issues/73)
dış kullanıcı kanıtı sağlamadı. İlk kez kullanan bir katılımcıya üstteki
oyun görevini ver. Temiz kurulumdan başla. Hangi adımı yardımsız bitirdiğini,
yardımın nerede gerektiğini, süreyi, hataları ve kaybolan işi kaydet.
İlk takıldığı işlemi düzelt, aynı görevi tekrarla. Katılımcı yoksa
sonucu sınanmadı olarak bırak.

- Linux ve Windows arşivlerinde oynatıcı, çalışma zamanı, göreli varlıklar,
  sürüm ve lisansları denetle. Boşluk ve Türkçe karakter içeren bir dizine
  taşı. İkinci sahneye geç, yeniden başlat ve eski oyun kaydını yükle.
- Düzenleyiciyi 960×660 ve 1360×824 pencerelerde, iki ekran ölçeğinde
  dene. Önceki ve sonraki görüntüyü, klavye odağını, metni, tıklama
  alanlarını ve renkten bağımsız geri bildirimi denetle.
- Ölçümleri sürüm, commit, aygıt ve sürücüyle kaydet. Sanal ses olayını,
  duyulan sesi, yazılım çizicisini ve fiziksel GPU ölçümünü ayrı raporla.
  Performans sınırını deneyden önce [kalite kurallarına](KALITE.md) göre
  belirle. Veri kaybı veya önizleme farkı varsa önce gerilemeyi gider.

## 3B için tarihsel karar sırası (güncel yol haritası dışı)

26 Aralık 2026 [ürün vizyonu kararıyla](VIZYON.md) yeni 3B editör
yatırımı güncel ürün yol haritasından çıkarılmıştır. Aşağıdaki tablo
önceki tarihsel değerlendirme ve #102/#115/#123/#139/#140 kanıt
bağlamını korur; uygulama onayı, yeni dosya biçimi, mimari veya
platform taahhüdü taşımaz.

| Basamak | Mevcut dayanak ve deney | İlerleme koşulu |
|---|---|---|
| Görünüm | [Örnek küpü](../examples/cube3d.c) döndür, kamerayı yaklaştır ve [ışın sorgusuyla](../src/physics3/README.md) öndeki nesneyi seç. | Örtüşen iki küpte görünen nesne seçilir. Dönüşüm geri alınır. 2D testleri geçer. |
| Sahne ve içerik | [3B düğümler ve GLB incelemesi](../src/scene3/README.md) üzerinden örnek bir modelin hiyerarşisini, eksenlerini, ölçeğini ve malzeme bağlantılarını incele. | Tam model içe aktarma ve kalıcı sahne temsili için mevcut biçimi genişletme ile ayrı sürümlü belge seçeneklerini eski okuyucu ve geri dönüş maliyetiyle değerlendir. |
| Görsel kalite | [Mevcut çizici](../src/render3/README.md) ile derinlik, yüzey, doku ve aydınlatma örneğini ölç. Ardından gölge ve malzeme düzenleme ihtiyacını ölç. | Görsel referans ve fiziksel GPU ölçümüyle darboğazı göster. Çizim altyapısı değişecekse alternatifleri karşılaştır. |
| Oynanabilir bölüm | Kamera, girdi, katı engel, hareket, animasyon, ses, hedef ve yeniden başlatmayı tek odada birleştir. | Editör ile bağımsız oyunda aynı girdinin konum ve olay sonuçları eşleşir. İki platformda taşınan paketi çalıştır. |
| Ölçek | Birden fazla bölümde görünürlük, kaynak yükleme, bellek, fizik ve kare süresini ölç. | Ölçülen sınıra göre ayrıntı düzeyi, parça yükleme veya toplu çizim deneylerinden birini seç. Küçük sahneyi geriletirse geri dön. |

## Gereksinime bağlı yatırımlar

| Alan | Karar için gereken kanıt |
|---|---|
| Düğüm grafiği ve betik | #51 olay ve eylem listesiyle tamamlanamayan gerçek bir kuralı göster. Listeyi genişletme ile grafik veya betik seçeneklerini okunabilirlik, hata ayıklama ve eski kayıtlar üzerinden karşılaştır. |
| ECS ve eklentiler | İşlemci sorunu ölçülürse mevcut güncelleme ile ECS'yi aynı sahnede dene. İki bağımsız araç ortak genişletme noktası gerektirirse eklenti sınırını ve sürüm uyumunu değerlendir. |
| Karakter, sinematik ve yapay zekâ | Bir oynanış görevi için iskelet, klip geçişi, kamera izi veya yol bulma ihtiyacını ayrı göster. Her deneyi yeniden oynatılabilir bir sahneyle değerlendir. |
| Ekip çalışması ve büyük projeler | İki düzenleyenin aynı sahnede çakışmasını #74 ile tekrar et. Kayıpsız birleştirme, bağımlılık izlemesi ve tekrar üretilebilir paketleme yetersiz kalırsa yeni araç öner. |
| Ağ ve ek hedefler | İki istemcili gerçek oyun gereksiniminde gecikme, bağlantı kaybı ve yeniden katılmayı ölç. Yeni platform için talep, aygıt, dağıtım ve sürekli test maliyetini çıkar. |

## Bir hedefi geliştirmeye alma

Açık ve kapalı işleri, yorumları ve önkoşulları kontrol et. Bir kullanıcı
işlemini seç. Başlangıç davranışını, hata yolunu, beklenen sonucu ve
ölçüm yöntemini ilgili işe yaz. Mimari değişecekse seçenekleri, uyumluluk
etkisini ve geri dönüş yolunu kullanıcıya sun. [1.x C23 tüketicisi](API.md),
grafiksiz derleme, isteğe bağlı grafik ve oyun kaynaklarının ayrı kalması
her aşamada korunur.

[Çalışma alanındaki](../examples/studio/README.md) testleri başlangıç
noktası olarak kullan. Her kabul maddesi için aynı commit üzerinde geçti,
başarısız veya sınanmadı durumunu ve tekrarlama komutunu kaydet.
[GitHub takibini](https://github.com/bigsidechannel/mathot/issues/96)
yalnız kanıtlanan işlemler için güncelle. [Sürüm kararı](SURUMLER.md)
tamamlanan işlerin en yüksek etkisine göre verilir.

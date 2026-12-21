# mathot ürün vizyonu

mathot, Linux ve Windows için C23 ile oyun geliştirenlere ve sahneleri
görsel olarak kuranlara aynı motoru sunar. İlk ürün hedefi, ilk kez
kullanan birinin boş projeden başlayarak küçük bir 2D oyunu kod yazmadan
üretmesi ve başka bir bilgisayarda çalıştırabilmesidir.

## Başarıyı gösterecek oyun

Bir oyuncu karakterini hareket ettirir, bir engelle karşılaşır, hedefe
ulaşınca ses duyar ve bölümü yeniden başlatır. Bu akış için gereken
varlıkları ve kuralları kullanıcı editörde oluşturur. Editörü kapatıp
projeyi başka dizinde açtığında aynı sahne ve davranışlar geri gelir.
Paketlenmiş oyun Linux ve Windows'ta kaynak ağacına ihtiyaç duymaz.

Bu örnekteki bir eylem yalnızca hazır demoya gömülü kodla çalışıyorsa
o eylemi düzenleme hedefi hâlâ açıktır. [Bugünkü sınırlar](DURUM.md)
ile [hedefin kabul ölçütleri](EDITOR_PLANI.md) ayrı izlenir.

## Uzun vadeli yön

[Editör hedefleri](EDITOR_HEDEFLERI.md) aynı projede içerik üretme,
sahne düzenleme, davranış kurma, hata ayıklama ve bağımsız oyun
teslimini bir araya getirir. İlk ölçü, yeni kullanıcının iki sahneli
2D görevini tamamlamasıdır. 3B deneyleri bu akışı koruyarak ilerler.

## Öncelik sırası

1. **Veriyi koru.** Başarısız kayıt, bozuk girdi veya yanlış proje
   seçimi önceki çalışmayı kaybettirmemeli. Başarısızlık da test edilir.
2. **Günlük düzenlemeyi güvenilir kıl.** Görünen nesne, tıklanan
   nesne ve sağ panelde değişen nesne aynı kimliği taşımalı.
   Bir sürükleme tek geri alma adımı olmalı.
3. **Tasarımı çalıştır.** Önizleme düzenleme verisini korumalı.
   Aynı girdiyle bağımsız oyun ve önizleme sonuçları karşılaştırılmalı.
4. **Dağıt ve ölç.** Temiz kurulum, ilk kullanıcı denemesi, hatalar ve
   ölçülen gecikmeler sonraki yatırımı belirler.

Görsel kalite her adımın parçasıdır. Denetim keşfedilebilir mi, Türkçe
metin okunuyor mu, odak ve hata görünür mü, dar ekranda iş tamamlanıyor mu?
[Çalışma alanı](../examples/studio/README.md) karşılaştırma için örnek sunar.
Yeni bir panel eklemek ancak kullanıcı işlemini iyileştiriyorsa önceliklidir.

## Karar sınırları

| Korunan karar | Dayanak ve değişiklik yolu |
|---|---|
| Kodla oyun oluşturma, 1.x C23 kaynak uyumluluğu ve isteğe bağlı grafik | [API](API.md) ve [mimari](MIMARI.md). Grafik kapalı tüketiciyi de doğrula. |
| Editör çekirdeği ile masaüstü arayüzü ayrı, oynatma izole | [#38](https://github.com/bigsidechannel/mathot/issues/38). Mevcut C23, SDL3 ve Vulkan yolunu koru. |
| Sürümlü proje ve sahne, göreli yollar | [Biçim ve kayıt](../src/editor/README.md). Yeni biçimde eski okuyucu, yedek ve dönüş yolunu karara bağla. |
| Oyun ayrı depoda | [Tasarım](TASLAK.md). Motor örneklerinde bağımsız test varlıkları kullan. |

Mimariyi kullanıcı belirler. #51 ile olay ve eylem listesi, #57 ile
2D üretim araçları seçildi. Mevcut 3B modülleri ve kural API'si korunur.
3B editörün veri modeli henüz seçilmedi. Yeni kararı ilgili işte ve mimari belgesinde
tarih, gerekçe, değerlendirilen seçenekler, uyumluluk etkisi, doğrulama ve
geri dönüş ölçütüyle kaydet. Eski kararın yerini alan kayda bağlantı ver.

## Hangi bilgi nerede?

- [Güncel durum](DURUM.md) son doğrulamayı ve bir sonraki küçük işi gösterir.
- [Yol haritası](YOL_HARITASI.md) aşamaları, [uzun vadeli plan](UZUN_VADELI_PLAN.md)
  destek işlerini ve koşullu seçenekleri açıklar.
- [GitHub işleri](https://github.com/bigsidechannel/mathot/issues) kapsamı,
  önkoşulları ve yorumlardaki kanıtı taşır. Kapalı işler de aranır.
- [Teslim kuralları](GELISTIRME.md) kanıtın nasıl değerlendirileceğini,
  [sürüm geçmişi](../CHANGELOG.md) dağıtılan değişiklikleri gösterir.

Çelişkide ilgili sürümü ve dalı ayır. Son onaylı karar ile işin
ölçütlerini karşılaştır, kesin davranışı aynı commit üzerinde yeniden
üret. Eksik kanıtı görünür bırak. Bir kayıt kapanmışsa ve akış bozuksa
önce nedenini doğrula, ilgili kaydı düzelt veya gerileme kaydı aç.

# mathot ürün vizyonu

mathot, Linux ve Windows için C23 ile oyun geliştirenlere ve sahneleri
görsel olarak kuranlara aynı motoru sunar. İlk ürün hedefi, ilk kez
kullanan birinin boş projeden başlayarak küçük bir 2D oyunu kod yazmadan
üretmesi ve başka bir bilgisayarda çalıştırabilmesidir.

## Ürün ilkeleri · 27 Aralık 2026

Hedef, modern ISO C23 ile kod yazmayı ve görsel sahne kurmayı aynı açık
kaynak 2D editörde birleştirmek. SDL3 ve Vulkan altyapısını motor yönetir.
Bir geliştirici ilk sahnesini kurmak için Vulkan öğrenmek zorunda kalmamalı.
Görsel araçlar ve C23 yolu aynı proje verisini kullanmalı. Hafiflik için
açılış süresini, düzenleme tepkisini ve kaynak tüketimini ölç.

Öncelik kullanışlı, sade ve güvenilir bir araç. Oyun satışı bir ürün hedefi
değil. Örnek oyunlar üretim akışını sınar. Bağış, sponsorluk ve isteğe bağlı
ek paketler gelecekte değerlendirilebilir. Fiyat, lisans veya ücretli
özellik kararı alınmadı. Açık kaynak hedefi tek başına lisans vermez.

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
2D görevini tamamlamasıdır.

## Ürün yönü kararı · 26 Aralık 2026

- **Karar:** Mathot; profesyonel, hızlı ve eksiksiz bir **2D oyun üretim
  ortamı** olmayı hedefler. Temiz projeden bağımsız oynanabilir 2D
  oyuna giden akış önceliklidir. 3D veya Unreal Engine klonu hedefi
  yoktur. Mevcut uygulamanın eksikleri ayrı izlenir.
- **Gerekçe:** Ürün değerini ve kaynak odağını, kodla ve görsel editörle
  2D oyun üretimini kesintisiz ve güvenilir tamamlamakta toplamak; yeni
  3B editör mimarisinin getireceği karmaşıklığın 2D teslim kalitesini ve
  hızını bölmesini önlemek.
- **Önceki yön ve uyumluluk:** 20 Aralık 2026 onaylı sırasında 8. madde
  olarak 3B düzenleme araçları yer alıyordu; #57 ile 2D önceliklendirilmiş,
  #102/#115/#123/#139/#140 ile mevcut 3B modüllerde doğrulama kanıtları
  üretilmişti. Mevcut 1.x C23 API, mevcut 3B modülleri (`math3`,
  `scene3`, `physics3`, `render3`) ve geçmiş 3B doğrulama kanıtları
  silinmeden korunur. Yeni 3B editör yatırımı güncel ürün yol
  haritasından çıkarılmıştır. [Uzun vadeli plandaki](UZUN_VADELI_PLAN.md)
  ve [editör hedeflerindeki](EDITOR_HEDEFLERI.md) geleceğe dönük
  koşullu öneriler uygulama onayı taşımaz.
- **Geri dönüş:** Yeni 3B editör çalışması ancak kullanıcının açık
  ve yeni bir kararıyla başlatılabilir. O kararda uyumluluk ve 2D
  gerileme kanıtı değerlendirilir.
- **Takip:** 2D üretim kabul zinciri
  [#96](https://github.com/bigsidechannel/mathot/issues/96) üzerinde
  açık tutulur. Dış insan kullanıcı oturumu (#73 kapsamındaki katılımcı
  sınırı) ve fiziksel Windows GPU/hoparlör testi ayrı sınırlar olarak
  izlenir.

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

Görsel kalite her adımın parçasıdır. Denetim keşfedilebilir mi, standart
İngilizce editör arayüzü ile kullanıcı UTF-8/Türkçe içeriği net okunuyor
mu, odak ve hata görünür mü, dar ekranda iş tamamlanıyor mu?
[Obsidian Dark tasarım sistemi](UI_TASARIM_SISTEMI.md) ve
[çalışma alanı](../examples/studio/README.md) görsel ölçütleri ve
örnekleri sunar. Yeni bir panel eklemek ancak kullanıcı işlemini
iyileştiriyorsa önceliklidir.

## Karar sınırları

| Korunan karar | Dayanak ve değişiklik yolu |
|---|---|
| Kodla oyun oluşturma, 1.x C23 kaynak uyumluluğu ve isteğe bağlı grafik | [API](API.md) ve [mimari](MIMARI.md). Grafik kapalı tüketiciyi de doğrula. |
| Editör çekirdeği ile masaüstü arayüzü ayrı, oynatma izole | [#38](https://github.com/bigsidechannel/mathot/issues/38). Mevcut C23, SDL3 ve Vulkan yolunu koru. |
| Sürümlü proje ve sahne, göreli yollar | [Biçim ve kayıt](../src/editor/README.md). Yeni biçimde eski okuyucu, yedek ve dönüş yolunu karara bağla. |
| Oyun ayrı depoda | [Tasarım](TASLAK.md). Motor örneklerinde bağımsız test varlıkları kullan. |

Mimariyi kullanıcı belirler. #51 ile olay ve eylem listesi, #57 ile
2D üretim araçları seçildi. 26 Aralık 2026 kararıyla yeni 3B editör
yatırımı güncel yol haritasından çıkarıldı; mevcut 3B modülleri, 1.x C23
API ve geçmiş kanıtlar korunur. Yeni kararı ilgili işte ve mimari belgesinde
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

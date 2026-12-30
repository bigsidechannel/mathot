# mathot geliştirme kuralları

Aşağıdaki motor davranışları tasarım kararıdır. Sürüm ve [günlük arayüzü](../src/core/README.md) uygulanmıştır.

## Matematik

Vektör, matris ve dönüşüm işlemlerini motorun kendi matematik modülünde yaz.
Göreve özgü puanlama ve atış kuralları oyunda kalır. Her işlem için
koordinat sistemi, birim, geçerli aralık ve sınır davranışını belgeleyip
test et. Örneğin sıfır vektörünün normalleştirilmesi için beklenen davranış
işlem uygulanmadan önce tanımlanmalı.

## Hata ve günlük

Çağıran kodun işleyebileceği hata kodunu, geliştiricinin okuyabileceği
ayrıntılı açıklamayla birlikte sun. Merkezi günlük her olayın kaynağını,
önem düzeyini, işlemi ve nedenini göstermeli. Aynı hatayı her katmanda
yeniden yazma. Hassas veri kaydetme.

Örnek tanı metni

```text
[ERROR] [resources] texture_load (texture.c:42) MT_ERROR_IO: atlas.png okunamadı
```

## Kaynak kimlikleri

Doku, model ve ses gibi motor kaynakları dışarıya kimlik (handle) ile
sunulacak. Belleği ve yerel GPU nesnelerini motor yönetecek. Kaynağı
oluşturan, kullanan ve serbest bırakan tarafları her arayüzde belirt.
Geçersiz, bırakılmış ve yeniden kullanılan kimlikler için test planla.
[Doku kimliği](../src/renderer/README.md) 64 bit, geçersiz kullanım kodu MT_ERROR_INVALID_ARGUMENT olarak seçildi.

## Belgeleme ve biçim

Bir modül eklerken amacını, sınırlarını, bağımlılıklarını ve asgari kullanım
örneğini yaz. C başlığında dışa açık her işlev için şu bilgileri bulundur.

- Ne yapar, hangi önkoşulları bekler?
- Her girdinin birimi, aralığı ve geçerlilik süresi nedir?
- Dönüş değerinin sahibi kimdir, nasıl bırakılır?
- Hangi durumda ne hata verir, başarısızlıkta hangi durum korunur?
- Hangi test örnek davranışı ve hata yolunu doğrular?

Birimi ve sahipliği kodu okuyan kişinin tahminine bırakma. İç yorumlarda
özellikle alışılmadık seçimlerin gerekçesini yaz. API değişikliğiyle
belgeyi, testi ve değişiklik günlüğünü birlikte güncelle.

[.clang-format](../.clang-format) LLVM tabanlıdır. İki boşluk girinti,
80 sütun ve sağa yaslı işaretçi kullanır. Kaydetmeden önce
`clang-format -i dosya.c` çalıştırılabilir. CI, clang-format 18 ile
izlenen C başlıklarını ve kaynaklarını değiştirmeden denetler.

## Dil ve Doxygen

Kod ve API adları İngilizce, açıklamalar ve teknik belgeler Türkçe olacak.
Dışa açık C bildirimlerini ilgili başlıkta Doxygen ile belgele. Örneğin
aşağıdaki yorum yalnızca biçimi gösterir, kesinleşmiş bir işlev önermez.

```c
/**
 * @brief İki nokta arasındaki uzaklığı hesaplar.
 * @param[in] start Başlangıç noktası.
 * @param[in] end Bitiş noktası.
 * @return Girdilerle aynı birimde, negatif olmayan uzaklık.
 */
```

Geçerli olduğunda sahiplik, yaşam süresi, hata kodu ve önkoşulları belirt.
HTML için [API denetimini](DAGITIM.md) çalıştır. Kaynak başlıklarındaki açıklama
ile README'deki örnek birbirini tamamlamalı.

## Modül belgeleri

Her yeni modül kendi dizininde README.md ile başlar. Belgeyi
[rehbere](README.md) bağla. Sorumluluk, kapsam dışı işler, bağımlılıklar,
kullanım örneği, kaynak ömrü, hata davranışı ve test komutlarını yaz.

## Bir işi teslim etme

İşe başlamadan önce [ürün yönü](ROADMAP.md), [güncel hedef](DURUM.md)
ve işin son yorumlarını karşılaştır. Değişecek davranışı ve başarısız
durumu yaz. Her kabul maddesi için ilgili kanıtı iş kaydına ekle.

| İddia | Gerekli kanıt |
|---|---|
| Modül çalışıyor | İlgili birim testi, hata yolu ve değişiyorsa eski tüketici sonucu |
| Editörde kullanılabiliyor | Gerçek uygulamada başlangıç durumu, kullanıcı eylemi ve gözlenen sonuç. Testin doğrudan atadığı iç durumları belirt. |
| Görünüm uygun | Dar ve normal pencere çıktıları, odak ve okunabilirlik kontrolü. Ölçek iddiası için ayrıca gerçek piksel yoğunluğu ve seçim sonucu. |
| Veri kalıcı | Kaydet, süreci sonlandır, yeniden aç, değerleri karşılaştır. Geçersiz dosya ve önceki kaydın korunmasını sına. |
| Dağıtılabiliyor | İndirilen arşivin özeti, boş dizinde çalıştırma, bağımlılık ve lisans kontrolü, hedef platform sonucu |

Kayıtta commit, işletim sistemi, profil, ilgili aygıt ve sürücü, komut
veya tekrarlama adımları, beklenen ve gözlenen sonuç yer alır. Geçti,
başarısız ve sınanmadı ayrımını koru. Bir ölçüt eksikse iş açık kalır.
Ölçüt değiştirmek veya önkoşulu kaldırmak kullanıcı kararı gerektirir.

Aynı değişiklikte ilgili modül belgesini ve güncel durumu güncelle.
[Depo kuralına](../AGENTS.md) göre her değişikliği hemen GitHub ile eşitle.
Kabul kaydı değiştiğinde [ilerleme haritasını](atlas/README.md) aynı
commit içinde güncelle. [Karar kaydı](kararlar/003-esitleme-atlas.md)
eşitleme ile kabul kanıtının nasıl ayrıldığını açıklar.

Geçmiş kanıtları [arşivde](DOGRULAMA_GECMISI.md) tut. Ana dalda
`bash scripts/senkron-kontrol.sh` ile dal uçlarını, GitHub Actions ile
aynı commit'in sonucunu ayrı kontrol et. Yayın ve sürüm artışı
[sürüm politikasına](SURUMLER.md) bağlıdır.

### Plan denetimi

`python3 scripts/belge-kontrol.py` CI içinde ağ kullanmadan yerel
bağlantıları, iş numarası ile bağlantı hedefini ve güncel iş alanını
sınar. [Durumda](DURUM.md) tek bir `## Sıradaki iş` başlığı bulunur.
İlk satır ilgili GitHub işinin numaralı bağlantısıdır. Sırada onaylı iş
yoksa satıra `Beklemede — ` ile başlayan somut gerekçeyi yaz.

İş seçerken ve son durumu kaydederken GitHub CLI erişimiyle
`python3 scripts/belge-kontrol.py --canli` çalıştır. Ek kontrol seçilen
işin açık olduğunu ve GitHub gövdesinde `## Önkoşul` altındaki ilk
satırın ilk cümlesinde geçen numaraların tamamlanarak kapandığını
denetler. Erişim hatası doğrulama sayılmaz. Yorumları, kullanıcı
kararlarını ve kilometre taşını ayrıca incele.

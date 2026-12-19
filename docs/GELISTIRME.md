# mathot geliştirme kuralları

Aşağıdaki motor davranışları tasarım kararıdır. Henüz çalışan C API'si yok.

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

Örnek tanı metni (henüz bir API tanımı yok)

```text
[ERROR] [resources] texture_load — atlas.png okunamadı, dosya bulunamadı
```

## Kaynak kimlikleri

Doku, model ve ses gibi motor kaynakları dışarıya kimlik (handle) ile
sunulacak. Belleği ve yerel GPU nesnelerini motor yönetecek. Kaynağı
oluşturan, kullanan ve serbest bırakan tarafları her arayüzde belirt.
Geçersiz, bırakılmış ve yeniden kullanılan kimlikler için test planla.
Kimliğin veri biçimi ve geçersiz kullanımın hata kodu henüz seçilmedi.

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

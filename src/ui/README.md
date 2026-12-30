# ui · Menü ve sabit paneller

[Genel API](../../include/mathot/ui.h) oyun arayüzü için eylem
seçimi ve ekran koordinatlarında dikdörtgen çizimi sağlar.
Menünün sahibi uygulamadır. Eylemleri [input](../input/README.md) ile bağla.
Sahneye geçiş veya seçimin etkisi uygulamaya aittir.

```c
MtMenu menu = {.count = 2, .previous = 0, .next = 1, .confirm = 2};
MtStep step = {.end_ns = 10000000};
step.actions[1].presses = 1;
bool confirmed;
MtResult result = mt_ui_menu_step(&menu, &step, &confirmed);
```

Her adımda önce ileri ve geri basışlarının farkı seçenek sayısına göre
sarılır, ardından onay değerlendirilir. Basılı tutma tekrar üretmez.
Boş menü, geçersiz dizin veya çakışan eylemler durumu değiştirmez.
[Menü testi](../../tests/menu.c) için `ctest --test-dir build-debug -R ui.menu`.

`MATHOT_GRAPHICS=ON` iken panelleri dünya sprite'larından sonra sırala.

```c
mt_ui_panel(renderer, texture, (MtRect){13, 15, 36, 21},
            (MtColor){1, 1, 1, 1});
```

Dikdörtgenin başlangıcı sol üstten ölçülür. Boyutlar ekran pikselidir.
[Çizici](../renderer/README.md) komutu kopyalar ve doku başvurusunu
saklar. Geçersiz girdi kuyruğu korur. [Sahne testi](../scene/README.md)
kamerayı taşır, döndürür ve yakınlığı iki katına çıkarır. Dünya değişirken
panelin tamamının ve bir piksel çevresinin RGBA değerleri aynı kalır.

## Panel hizası ve Türkçe UTF-8 yazı

`mt_ui_anchor_rect` verilen kapsayıcı alan (`MtRect`) içinde yatay ve dikey
hizalamayla (`MT_ALIGN_START`, `MT_ALIGN_CENTER`, `MT_ALIGN_END`) kenar
boşluklu panel konumu hesaplar. `mt_ui_text_measure` geçerli UTF-8 metnin
piksel genişliğini ve yüksekliğini hesaplar; bozuk UTF-8 dizilerinde
`MT_ERROR_INVALID_ARGUMENT` döndürür. İki işlev de grafik gerektirmez.
[Yerleşim testi](../../tests/ui_layout.c) için
`ctest --test-dir build-debug -R ui.ui_layout`.

`MATHOT_GRAPHICS=ON` iken `mt_ui_rect` doku oluşturmadan ekrana sabit renkli
dikdörtgen, `mt_ui_text` ise Türkçe harfler (`Ç, Ğ, İ, Ö, Ş, Ü, ç, ğ, ı, ö,
ş, ü`), derece (`°`), çok satırlı `\n` ve ASCII karakterlerle metin çizer.
Ardışık panel ve metin çağrıları dahili beyaz doku üzerinden tek çizim
çağrısında birleşir. [Piksel testi](../../tests/ui_text.c) için
`ctest --test-dir build-gfx -R ui.ui_text -V` çalıştır.

## Odak geçişi ve ölçeklenebilir etkileşim alanları

1.6.0 ile `MtUiWidget`, `MtUiFocus`, `MtUiEvent`, `mt_ui_focus_step`,
`mt_ui_pointer_hit` ve `mt_ui_control_rect` eklendi. `mt_ui_focus_step`
yalnızca etkin (`enabled == true`) denetimler arasında döngüsel gezinir,
devre dışı denetimleri otomatik atlar ve tüm denetimler devre dışıysa
`MT_UI_NO_FOCUS` döndürür. `mt_ui_control_rect` UTF-8 metin ölçümünü
ölçeklenmiş iç boşlukla birleştirerek farklı ölçeklerde orantılı etkileşim
alanları üretir. [Odak testi](../../tests/ui_focus.c) için
`ctest --test-dir build-debug -R ui.ui_focus` çalıştır.

## İşaretçi devri ve dar ekranda UTF-8 satır sarma (1.44.0 adayı)

`mt_ui_pointer_hover` fare etkin bir denetimin üzerindeyken odağı günceller;
boş alana veya devre dışı denetime gidildiğinde önceki klavye odağını korur
(`D8.26`, `09.04`). `MtUiTextWrapSpec`, `MtUiTextLayout`, `mt_ui_text_wrap`
ve grafik etkin derlemede `mt_ui_text_wrapped` UTF-8 kod noktası ve kelime
sınırlarını izleyerek metni dar genişliğe sarar ve `max_lines` sınırında
üç nokta (`...`) ile taşmadan kısaltır (`D8.27`, `09.05`).

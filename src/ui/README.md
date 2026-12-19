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

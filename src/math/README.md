# math · 2D vektörler ve dönüşümler

[Genel arayüz](../../include/mathot/math2.h) sağa artan X ve yukarı
artan Y kullanır. Orijin (0, 0), pozitif dönüş saat yönünün tersine,
açı radyandır. Dünya birimini uygulama belirler. Nokta ve öteleme aynı
birimdedir. Ölçek boyutsuzdur. Önce yerel eksenlerde ölçekle, sonra
orijin etrafında döndür, son olarak ötele. Sıfır ölçek ekseni daraltır,
negatif ölçek yansıtır. Ekran koordinatlarına geçiş çizicinin işidir.

```c
MtTransform2 t = mt_transform2_identity();
t.translation.x = 3;
MtVec2 point = mt_transform2_point(t, (MtVec2){1, 2}); /* (4, 2) */
```

Girdiler ve ara sonuçlar sonlu float aralığında olmalı. Sıfır veya
sonlu olmayan vektörü normalleştirme isteği MT_ERROR_INVALID_ARGUMENT
verir ve hedefi korur. Diğer işlemler değer döndürür. Bellek tahsisi
yoktur. C matematik kütüphanesi Linux'ta CMake ile bağlanır.
GPU veya SDL gerektirmez.

[CTest](../../tests/math2.c) için `ctest --test-dir build-debug -R math
--output-on-failure` çalıştır. Birim dönüşümü, ötelemeyi, çeyrek turu,
ölçek sırasını ve normalleştirme sınırlarını denetler.

# math · 2D vektörler ve dönüşümler

[Genel arayüz](../../include/mathot/math2.h) sağa artan X ve yukarı
artan Y kullanır. Orijin (0, 0), pozitif dönüş saat yönünün tersine,
açı radyandır. Dünya birimini uygulama belirler. Nokta ve öteleme aynı
birimdedir. Ölçek boyutsuzdur. Önce yerel eksenlerde ölçekle, sonra
orijin etrafında döndür, son olarak ötele. Sıfır ölçek ekseni daraltır,
negatif ölçek yansıtır. Ekrana geçişte aşağıdaki kamera dönüşümü uygulanır.

```c
MtTransform2 t = mt_transform2_identity();
t.translation.x = 3;
MtVec2 point = mt_transform2_point(t, (MtVec2){1, 2}); /* (4, 2) */
```

Girdiler ve ara sonuçlar sonlu float aralığında olmalı. Sıfır veya
sonlu olmayan vektörü normalleştirme isteği MT_ERROR_INVALID_ARGUMENT
verir ve hedefi korur. Kamera hatalarında da hedef korunur. Bellek tahsisi
yoktur. C matematik kütüphanesi Linux'ta CMake ile bağlanır.
GPU veya SDL gerektirmez.

[CTest](../../tests/math2.c) için `ctest --test-dir build-debug -R math
--output-on-failure` çalıştır. Birim dönüşümü, ötelemeyi, çeyrek turu,
ölçek sırasını ve normalleştirme sınırlarını denetler.

## Kamera dönüşümü

1.1.0 ile `MtCamera2` ve iki yönlü dönüşüm grafik kapalıyken de kullanılabilir.
Kamera konumunu dünya noktasından çıkar, kamera açısının tersiyle döndür,
yakınlıkla çarp. Y eksenini ters çevirip yüzeyin merkezini ekle. Ters yönde
aynı işlemleri ters sırada geri al. Sol üst köşe (0, 0), ilk pikselin merkezi
(0.5, 0.5) olur. Çıktı yüzeye kırpılmaz. Uzaklık büyüdükçe float duyarlılığı
azalır. Çok küçük yakınlıkta ekran koordinatının yuvarlanması bilgi kaybettirir.

```c
MtCamera2 camera = {.position = {10, 20}, .zoom = 2};
MtVec2 pixel, world;
if (mt_camera2_world_to_screen(camera, 640, 360, (MtVec2){15, 23}, &pixel)
    == MT_SUCCESS) {
  /* pixel = (330, 174) */
  MtResult result = mt_camera2_screen_to_world(camera, 640, 360, pixel, &world);
  /* Başarıda world = (15, 23) */
  (void)result;
}
```

Genişlik ve yükseklik gerçek çizim yüzeyinin piksel boyutlarıdır. Pencere
birimindeki girdiyi önce yüzey pikseline ölçekle. Sabit yakınlıkta yüzey
genişledikçe görünen dünya alanı artar. Nesneler yatayda esnemez.
Sıfır boyut, pozitif olmayan yakınlık, sonlu olmayan değer, boş çıktı
veya sonuç taşması `MT_ERROR_INVALID_ARGUMENT` döndürür.

# physics · Temel 2D çarpışma ve sabit adımlı hareket

[Genel arayüz](../../include/mathot/physics2.h) eksen hizalı kutu (`MtAabb2`)
ve daire (`MtCircle2`) çarpışma sorgularını ile sabit adımlı 2D gövde
hareketini (`MtBody2`, `MtStepper2`) sağlar. Bellek tahsisi, SDL veya GPU
gerektirmez.

## Çarpışma kuralları

- Ayrık şekillerde `hit = false`, `touching = false`, `depth = 0`.
- Sınırda temas eden şekillerde `hit = true`, `touching = true`, `depth = 0`.
- Kesişen şekillerde `hit = true`, `touching = false`, `depth > 0`.
- `normal` her zaman birinci şekli ikinciden ayıran birim yöndedir.
- Sonlu olmayan değer, ters kutu (`min > max`), negatif yarıçap veya `NULL`
  çıktı `MT_ERROR_INVALID_ARGUMENT` döndürür ve hedef belleği korur.

## Sabit adımlı hareket

`MtStepper2` nanosaniye cinsinden süre biriktirir. Aynı toplam süre farklı
kare aralıklarına bölündüğünde aynı sayıda sabit adım ve bit düzeyinde aynı
`position` ve `velocity` sonucunu üretir.

```c
MtStepper2 stepper;
MtBody2 body = {
    .position = {0, 10},
    .velocity = {5, 0},
    .acceleration = {0, -10},
    .half_extents = {0.5f, 0.5f},
};
const MtAabb2 floor = {.min = {-10, -1}, .max = {10, 0}};
if (mt_stepper2_init(10000000ULL, &stepper) == MT_SUCCESS) {
  size_t steps = 0;
  bool collided = false;
  (void)mt_body2_advance(&stepper, 100000000ULL, &body, &floor, 1, &steps,
                         &collided);
}
```

## Katmanlar, tetikleyici bölgeler ve doğru parçası (1.28.0)

[Genişletilmiş arayüz](../../include/mathot/physics2_ext.h) 32-bit
katman/maske eşleşmesini (`mt_layers_match`), AABB tabanlı
`Enter`/`Stay`/`Exit` tetikleyici bölgelerini (`MtTriggerZone2`) ve
daire-doğru parçası çarpışma sorgusunu (`mt_collide_circle_segment2`) ekler.

## Testler

[CTest](../../tests/physics2.c) ve [genişletme testi](../../tests/physics2_ext.c)
için `ctest --test-dir build-debug -R physics --output-on-failure` çalıştır.

## Yatay platform ve mesafe bağı

Her sabit adımda platform kutusunu yatay hızla taşı. Gövdeyi
`mt_body2_step` ile ilerletirken bu platformu statik engeller arasına
ekleme. Ardından `mt_body2_resolve_platform` çağır. Aşağı düşen gövdenin
düşey hızını sıfırlayan itki, yatay hız değişimini de sınırlar.
Sınır sürtünme katsayısı ile düşey hızın mutlak değerinin çarpımıdır.
Yatay hız platformun hızını aşacak şekilde düzeltilmez. Yerçekimi yoksa
ve gövde düşmüyorsa sürtünme itkisi sıfırdır. Bu tek yönlü yüzey çözümü
sürekli çarpışma taraması yapmaz. Adımı, gövdenin merkezi yüzeyin altına
geçmeyecek ve alt kenarı platformu atlamayacak kadar küçük seç.

İki eşit kütleli gövdeyi ilerlettikten sonra
`mt_body2_constrain_distance(&a, &b, length)` çağır. Düzeltme orta noktayı,
toplam momentumu ve teğetsel hızları korur. Merkezler çakışırsa veya
uzaklığın bağıl hatası 0,00001 değerini aşarsa iki gövde de korunur.
Bağ ek durum saklamaz. Yeniden başlatırken iki başlangıç gövdesini
ve varsa adım biriktiricisini geri yükle. Çoklu bağ ve engel etkileşimi
için yinelemeli çözüm bu iki bağımsız işlevin kapsamı dışındadır.

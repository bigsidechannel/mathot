# steering modülü

`steering` modülü, 2D yapay zekâ ve sürü (flocking) ajanları için temel
Reynolds yönlendirme kuvvetlerini (`Seek`, `Flee`, `Arrive`, `Separation`) ve
hız sınırlı entegrasyon adımını sağlar.

## Kapsam

- `mt_steer2_seek` — Hedefe yönelme kuvveti.
- `mt_steer2_flee` — Tehditten uzaklaşma kuvveti.
- `mt_steer2_arrive` — Yavaşlama yarıçapı içinde yumuşak duruş kuvveti.
- `mt_steer2_separation` — Yakın komşulardan itici ayrışma kuvveti.
- `mt_steer2_integrate` — Kuvvet uygulama ve azami hız sınırlı konum adımı.

## Doğrulama

- Birim testleri [tests/steering.c](../../tests/steering.c) içinde
  `steering.steering` olarak koşar.

Konum dünya birimi, hız birim/saniye, ivme birim/saniye² cinsindendir.
Hız ve ivme sınırları pozitif ve sonlu olmalı. Hedefe uzaklık 10⁻⁶ veya
altındaysa Seek sıfır döndürür, Arrive frenler ve Flee pozitif X yönünü
seçer. Separation aynı yerdeki komşuları atlar. Sıfır sürede ajan korunur.
Konum taşarsa işlem hata döndürür ve hız dahil hiçbir alan değişmez.

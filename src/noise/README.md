# noise modülü

`noise` modülü, GPU veya dosya sistemi gerektirmeden deterministik 2D değer
gürültüsü, Fractal Brownian Motion (fBm) ve prosedürel RGBA8 dokuları üretir.

## Kapsam

- `mt_noise_value2` — 2D deterministik yumuşak değer gürültüsü (`[0..1]`).
- `mt_noise_fbm2` — Çok oktavlı (`1..12`) normalize fBm gürültüsü.
- `mt_proc_tex_checker` — Çağıranın RGBA8 tamponuna dama tahtası dokusu yazar.
- `mt_proc_tex_noise` — Çağıranın RGBA8 tamponuna renk geçişli fBm dokusu yazar.

## Sınırlar ve doğrulama

- Tüm işlevler bellek ayırmaz; hedef RGBA8 tamponu çağıran tarafından sağlanır.
- Geçersiz boyut, yetersiz tampon veya sonlu olmayan girdiler
  `MT_ERROR_INVALID_ARGUMENT` ile reddedilir.
- Birim testleri [tests/noise.c](../../tests/noise.c) içinde `noise.noise`
  olarak koşar.

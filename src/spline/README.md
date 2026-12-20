# spline modülü

`spline` modülü, 2D kübik Bézier ve 2D/3D Catmull-Rom eğri hesaplamaları ile
sabit hızlı yay uzunluğu parametreli 2D yol takipçisi (`MtPath2`) sunar.

## Kapsam

- `mt_bezier2_eval` / `mt_bezier2_tangent` — 2D kübik Bézier konum ve teğet.
- `mt_catmull_rom2_eval` / `mt_catmull_rom3_eval` — 2D ve 3D Catmull-Rom
  enterpolasyonu.
- `mt_path2_init` / `mt_path2_sample_distance` — Açık veya kapalı çoklu doğru
  yollarında sabit hızlı mesafe örneklemesi ve birim yön teğeti.

## Doğrulama

- Birim testleri [tests/spline.c](../../tests/spline.c) içinde `spline.spline`
  olarak koşar.

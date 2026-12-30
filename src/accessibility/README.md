# accessibility modülü

Metin ölçekleme (`mt_accessibility_scale_font`), azaltılmış hareket bayrağı,
yüksek karşıtlık güçlendirmesi ve renk körlüğü (protanopia, deuteranopia,
tritanopia) renk uyarlaması (`mt_color_accessibility`) sağlar.

1.44.0 adayı olarak `MtColorPair`, `mt_color_luminance`,
`mt_color_contrast_ratio` ve `mt_color_grayscale` yardımcıları eklendi;
`clamp01` sonlu olmayan değerleri güvenle sınırlar (`D8.28`, `09.06`).

- Genel başlık: [`include/mathot/accessibility.h`](../../include/mathot/accessibility.h)
- Testler: [`tests/product.c`](../../tests/product.c)

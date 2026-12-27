# Altyapı devri · 27 Aralık 2026

**Güncel temel sağlamlaştırma tamamlandı.**
Genel API ve dosya biçimi korunuyor. Paket 1.43.0, yayımlanmamış aday 1.44.0.

## Doğrulanan işler

- **Wayland GPU (14/14, LSan açık):** `mt_window_minimize(window, false)` Wayland
  oturumunda küçültülmüş pencere için `xdg-shell` protokolü programatik geri açmayı
  desteklemediğinden dürüstçe `MT_ERROR_UNSUPPORTED` döndürür; `renderer.present`
  küçültme sırasında çizimin durduğunu doğrulayıp Wayland üzerinde zaman aşımına
  düşmeden geçer. X11 üzerinde tam küçültme ve geri yükleme döngüsü korunur.
  `cmake/lsan.supp` içine yalnızca `libdecor-gtk.so` dar dış bastırması eklendi.
- **Dinamik animasyon kapasitesi:** `StudioAnimClip`, `StudioAnimBank` ve
  `anim_runtime` içindeki 16 klip ve klip başına 16 kare sabit sınırları kaldırıldı.
  Derin kopyalama, taşıma ve serbest bırakma yardımcıları eklendi. 24 klip ve klip
  başına 24 kare ile kaydetme, yeniden açma ve oynatma ASan+UBSan+LSan altında geçti.
- **Editör ve oyuncu ayrımı:** Klasör ağacı (`folders`), dışa aktarma, düzen,
  kurtarma ve onay yolları `StudioEditData` içine taşındı. `mathot-player` artık
  hiçbir `mt_editor_app_*` sembolüne bağlı değil; editör-oyuncu piksel eşliği
  (`state_diff=0`, kanal farkı `1/255`) ve içerik çekmecesi iki boyutta geçti.
- **Katman etiketi ve düğüm eşleşmesi kalıcılığı:** `.layers` yan dosyasına
  isteğe bağlı `meta|<node_id>|<layer_index>|<tag>` satırları eklendi (eski
  dosyalarla geriye dönük uyumlu, bozuk dosyada atomik koruma). Yeni süreçte
  1.000 nesneli sahnede etiket araması (`777/patron`) ve kilitli katman koruması
  doğrulandı.

## Kalan dış doğrulamalar

- Gerçek Windows makinesinde çalıştırma (çapraz derleme doğrulandı).
- Farklı yapay zekâ modelleriyle boş geçmişli uçtan uca görev kıyaslaması.
[Teknik borçlar](TEKNIK_BORCLAR.md) ve [teslim](DURUM.md).

# Altyapı devri · 27 Aralık 2026

**Yerel çalışma.** main ile origin/main ucu 0e0f5f7. Bu yama commit edilmedi.
Yeni dosyalar bu belge, [devam metni](../komutlar/07-altyapi.txt),
[bağlam aracı](../scripts/gorev.py) ve [senaryolar](../tests/gorev.py).
Aynı çalışma dizininde git status -sb -uall ve git diff --stat ile kontrol et.
Başka makinedeki temiz klon bu yamayı içermez. Commit ve push izni yok.
Genel API ve dosya biçimi korunuyor. Paket 1.43.0, yayımlanmamış aday 1.44.0.

## Doğrulanan işler

- Oyuncu düzenleme geçmişi veya örnek sahne oluşturmaz. StudioEditData alanları
  yalnız editöre açık. Oynatma çekirdeği ilk geçiş yedeğini geri çağırımla alır.
  Oyuncu simge tablosunda düzenleme başlangıcı, yedekleme, panel çizimi ve kayıt yok.
- Sahne dizini ile kural hedefleri dinamik. 65 sahne açıldı, 66. oluşturuldu.
  V2 yazma reddedildi ve v1 kayıt korundu. Linux Debug ölçek deneyinde
  50.000 düğüm dizisi 19.600.000 bayt, beş yineleme ortalaması 18,312 ms.
  Bu değer toplam süreç belleği veya kare süresi değildir.
- Linux tek işçi normal 48/48. X11 ASan+UBSan 70/70, sızıntı denetimi açık,
  mevcut dış kütüphane istisnaları kullanıldı. X11 sanitizer çoklu sahne
  ve Z-Order geçti. Gizmo, katman, prefab, iki referans PNG ve oyuncu
  eşliği geçti. Ayrı önizleme kıyasında durum farkı sıfır, en yüksek
  kanal farkı 1/255. Windows iki hedef çapraz derlendi, çalıştırılmadı.
  40 eski tüketici geçti. Uzak CI bu yamayı görmedi.
- 13 senaryoda doğru beceri, kaynak ve kabul koşulu seçildi. Hedef ve
  başlık bağlantıları sınandı. [Kullanım](BAGIMLILIKLAR.md).
  Bağımsız modellerle uçtan uca görev başarısı ölçülmedi.

## Açık işler ve ilk tekrar

Wayland GPU 13/14. Pencere boyutlandırma geçti. renderer.present son
koşuda 3. aşamada, ayrı başsız Mutter oturumunda 2. aşamada zaman aşımına
uğradı. Önce küçültme ve geri yükleme olaylarını zaman damgasıyla kaydet.
Testi atlama. libdecor kapatma yalnız tanı amaçlıdır. Varsayılan ortamda
sızıntı raporları açık. Uygulamanın pencere davranışı değiştirilmedi.

~~~bash
cmake --build build-night-sanitize -j1
SDL_VIDEO_DRIVER=wayland SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR=0 ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-night-sanitize -L gpu -j1 --output-on-failure
SDL_VIDEO_DRIVER=x11 ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-night-sanitize -j1 --output-on-failure
~~~

Studio ve MtEditorApp hâlâ ortak. Kalan düzenleme alanlarını ayırırken
oyuncu ve önizleme eşliğini koru. 16 klip ve klip başına 16 kare sınırı
devam ediyor. Dinamik sahipliğe geçmeden önce animasyon kopyalama ve
geri alma işlemlerini sına. Tüm yan biçimler için sürüm geçişi henüz
kanıtlanmadı. [Teknik borçlar](TEKNIK_BORCLAR.md) ve [teslim](DURUM.md).

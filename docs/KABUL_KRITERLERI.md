# Mathot · Teslim kontrolü

İş kaydının kendi kabul maddeleri ve [geliştirme kuralları](GELISTIRME.md)
önceliklidir. Her madde için beklenen sonuç, gözlenen sonuç, komut ve
kanıtlanan sürümü kaydet. Atlanan testi gerekçesiyle belirt.

## Her görevde

- [ ] İzinli dosyaları ve önceden var olan değişiklikleri ayır.
- [ ] 1.x ISO C23 uyumunu, veri biçimlerini ve kullanıcının çalışmalarını koru.
- [ ] Davranış değiştiyse normal akışı ve hata yolunu sına. Hata düzeltmesinde
      aynı hatayı yakalayacak bir test bırak.
- [ ] [Güncel devri](DURUM.md) ve etkilenen belgeleri güncelle.
- [ ] Depo kökünde aşağıdaki kontrolleri çalıştır. Yeni dosyaları ayrıca incele.

```bash
git status --short --untracked-files=all
git diff --check
python3 scripts/kalite-kontrol.py
python3 tests/kalite_kontrol.py
python3 scripts/belge-kontrol.py --canli
```

Yalnız belge değiştiyse derleme gerekmez. GitHub erişimi yoksa
`python3 scripts/belge-kontrol.py` yerel bağlantıları denetler.

## Kod değişiklikleri

Aşağıdaki örnek mevcut Linux derleme dizinleri içindir. Dizinler yoksa
[derleme rehberini](../README.md) ve [kalite kurallarını](KALITE.md)
izleyerek yapılandır. Sanitizer dizininde C derleyici bayraklarının
`-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined`
içerdiğini doğrula. Derlemeleri sırayla çalıştır.

```bash
cmake --build build-gpu -j1 && ctest --test-dir build-gpu -j1 --output-on-failure
cmake --build build-night-sanitize -j1 && ctest --test-dir build-night-sanitize -j1 -LE gpu --output-on-failure
```

GPU dışı sonuç GPU kapsamını kanıtlamaz. Etkilenen GPU testini ayrıca
sanitizer altında çalıştır. Sızıntı denetimi kapatıldıysa raporda belirt.

## Editör ve çizim sırası için örnek

```bash
shots=$(mktemp -d) &&
python3 scripts/studyo-zorder-hizala.py build-gpu/mathot-editor build-gpu/mathot-player --shots-dir "$shots" &&
printf '%s\n' "$shots"
python3 scripts/studyo-zorder-hizala.py build-night-sanitize/mathot-editor build-night-sanitize/mathot-player
```

Çıktı dizinini boş seç. Betik eski PNG dosyalarını temizleyebilir.
İki görüntüyü [referanslarla](UI_REFERANSLARI.md) karşılaştır. İngilizce UI,
kırpma, çakışma, seçim, geri alma, kaydetme, yeniden açma ve bağımsız
oynatıcı eşliğini doğrula. Başka özelliklerde ilgili kabul betiğini seç.

## Teslim ayrımı

Yerel kabul, commit, uzak dal, Windows ve CI sonuçlarını ayrı yaz.
Kullanıcının izin vermediği yayın işlemlerini yapma. CI sonucunu yalnız
aynı commit için bildir. Sürüm kararını [sürüm politikasına](SURUMLER.md)
göre açıkla. Belge düzenlemesi tek başına motor sürümünü değiştirmez.

## Temel mimari deneyi

```bash
ctest --test-dir build-gpu -j1 -R 'editor\.(editor_scale|studio_scale)' -V
ctest --test-dir build-night-sanitize -j1 -R 'editor\.(editor_scale|studio_scale)' -V
python3 scripts/studyo-kare-olcum.py build-gpu/mathot-editor build-gpu/mathot-player
```

Çekirdek deneyi 100, 1.000, 10.000 ve 50.000 düğümü sınar.
node_bytes yalnız düğüm dizisinin boyutudur. Süre beş yinelemenin ortalama CPU süresidir. Bir yineleme
sahne doğrulama, önizlemeyi başlatıp durdurma, iki geçmiş kaydı, geri alma
ve yinelemedir. Dosya yükleme, sahne oluşturma ve kare çizimi süreye dahil
değildir. Aynı derleyici seçeneklerini kullan. Kare ölçümünde editör ve
player durum özetleri eşleşmelidir. Linux üzerinde `nm build-gpu/mathot-player`
çıktısında `studio_gizmo_draw`, `studio_draw`, `studio_export_game` ve
`studio_save_bundle` tanımları bulunmamalıdır.

Linux GPU testi ve AddressSanitizer etkinse editör ve oyuncu da
[mevcut LSan test yardımcısını](../tests/lsan_nodelete.c) bağlar.
Bu yardımcı dış modüllerin çıkışa kadar eşli kalmasını sağlar.
Normal derlemeyi ve Windows hedeflerini değiştirmez. X11 karşılaştırması
için depo kökünden şu komutları kullan.

```bash
SDL_VIDEO_DRIVER=x11 ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-night-sanitize -j1 --output-on-failure
SDL_VIDEO_DRIVER=x11 ASAN_OPTIONS=detect_leaks=1 LSAN_OPTIONS="suppressions=$PWD/cmake/lsan.supp" python3 scripts/studyo-zorder-hizala.py build-night-sanitize/mathot-editor build-night-sanitize/mathot-player
```

[İstisnalar](../cmake/lsan.supp) dış kitaplıklarla sınırlıdır. Wayland
sonuçlarını ayrıca kaydet. Bir masaüstü ortamının başarısı diğerini kanıtlamaz.

## Görsel gerileme

Aynı Linux GPU ortamında `python3 scripts/kalite-kontrol.py --gorsel build-gpu`
iki PNG dosyasının baytlarını [referanslarla](UI_REFERANSLARI.md) karşılaştırır.
Sürücü veya kodlayıcı farkı da sonucu değiştirebilir. Farkta ekranları
aynı ortamda yeniden üretip incele. Referanslar otomatik yenilenmez.

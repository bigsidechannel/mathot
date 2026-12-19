# Test verileri

`config` altındaki geçerli ve kasıtlı bozuk TOML belgeleri bu depo için
yazıldı. `images` dizini FFmpeg renk üretecinden gelen 16 × 12 sabit
kırmızı, yeşil ve mavi örnekleri içerir. Dış görsel, oyun verisi veya
başka bir eserden alınmış örnek kullanılmaz. Sabit renkler atıf gerektirmez.
[Yeniden üretim](../../scripts/test-verisi.sh) yalnız test dosyalarını yazar.

`audio/tone.wav`, `audio/tone.flac` ve `audio/tone.mp3` için aynı
440 Hz sinüs dalgası FFmpeg 9.0.3 ile 48 kHz mono, 0,25 saniye
üretildi. Konuşma, müzik kaydı veya haricî örnek kullanılmadı.
Saf tonlar ve sabit renkler için üçüncü taraf içerik lisansı veya
atıf koşulu yoktur. Yeniden üretimde FFmpeg aracının kendisi dağıtılmaz.

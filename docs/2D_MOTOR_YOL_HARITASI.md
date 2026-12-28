# Tam donanımlı 2D oyun motoru yol haritası

Bu hedef kataloğu [vizyonu](VIZYON.md), [mevcut mimariyi](MIMARI.md),
[#96 üretim zincirini](https://github.com/bigsidechannel/mathot/issues/96)
ve [teslim kurallarını](GELISTIRME.md) tamamlar. Her hedef küçük işlere
bölünür; mevcut modülün bulunması görsel üretim akışının tamamlandığı
anlamına gelmez. Canlı işleri ve kanıtları kontrol ederek ilerle.
1.x C23 kaynak uyumluluğu, Linux/Windows, isteğe bağlı grafik,
Obsidian Dark ve İngilizce editör UI sabit sözleşmelerdir. Mevcut 3B
API korunur. Yeni 3B geliştirme ürün kapsamı dışındadır.

| Sıra | Hedef ve kapsam | Kabul kanıtı |
|---|---|---|
| 1 | Temel güvenilirlik: yaşam döngüsü, sahiplik, hata kodları, bellek havuzları, zamanlama/iş kuyruğu, dosya sistemi, tanı, proje/varlık kimliği ve sürümlü atomik kayıt | Bozuk girdi, kesilen kayıt, taşınan proje, sanitizer, uzun süreli çalıştırma, eski C23 tüketici ve dosya biçimi |
| 2 | Editör doğrudan düzenleme: gizmo, kamera sınırı, panel ayırıcıları, marquee, grup hareketi, hizalama, Z-order, klavye erişimi, arama, odak ve Undo/Redo | Seçim ve sıralama için [#161 kanıtı](https://github.com/bigsidechannel/mathot/issues/161). Her işlem yeni süreçte kalıcı, 1360×824 ve 960×660 kırpmasız |
| 3 | Görsel collider ve prefab: box/circle/polygon, sürüklenen kontrol noktaları, katman/mask, prefab instance/override/reset, sahne sekmeleri ve kirli dosya koruması | Aynı sahnede Play ve player temas eşliği; tek Undo/Redo; prefab yeniden içe aktarma ve iki sahne arasında kayıpsız geçiş. Tamamlanan araçlar ve kalan kapsam için [devri](DURUM.md) kontrol et |
| 4 | 2D çizim: sprite/atlas, sıralama, kamera, parallax, pixel-perfect, culling, batching, render target, shader/material, blend, ışık/gölge ve efektler | Piksel referansları, saydamlık/sıra, farklı pencere oranları, p50/p95 kare süresi ve tahsis sayısı |
| 5 | Harita ve dünya: grid/tilemap katmanları, atlas tabanlı boyama, fırça/silgi/doldurma, collision/navigation, büyük harita görünürlük ve yükleme | Küçük ve büyük tilemap, kaydet/aç, çarpışma/yol bulma, editör ve player eşliği |
| 6 | Fizik: sabit adım, dinamik/statik/kinematik gövdeler, temas/trigger, raycast, filtre/mask, sürtünme, yerçekimi, bağlar, hızlı cisim ve platformer davranışı | Deterministik testler, sahnede collider düzenleme ve hata çizimi, yeniden başlatma ve farklı kare hızları |
| 7 | Animasyon: sprite kareleri/atlas, timeline, keyframe, geçiş/olay, tween/easing, kamera ve parçacık, gereksinim oluşursa 2D iskelet | Görsel zaman çizelgesi, klipler, geçiş ve olay anı, kaydet/aç, player zaman eşliği |
| 8 | Ses: müzik/SFX, mixer/bus, seviye, mute/solo, döngü, konumsal pan, filtre, kaynak ömrü, editör önizleme ve olay bağlantıları | Aygıtsız deterministik karışım, gerçek hoparlör/aygıt değişimi, paketlenmiş oyunda tetiklenme |
| 9 | Girdi ve oyun UI: remap, klavye/fare/gamepad, eylemler, HUD, menu, layout/anchor, metin/font, lokalizasyon ve erişilebilirlik | Klavye/gamepad oturumu, ölçek/UTF-8/odak ve farklı ekran oranlarında kullanılabilir oyun UI |
| 10 | Varlık hattı: içe aktar/yeniden aktar, metadata/kimlik, bağımlılık, önizleme, klasör/arama, eksik varlık tanısı ve dağıtım | Taşıma, yeniden adlandırma, hatalı/eksik kaynak, kaynak ağacından bağımsız paket, önbellek ömrü |
| 11 | Oyun davranışı: olay/eylem, durum makineleri, C23 kod entegrasyonu, betik çalıştırma, AI/pathfinding, timer, save/load ve kayıtlı girdi replay | İki sahneli kodsuz oyun ve C23 tüketici oyunu; hata izi, aynı girdiyle eşlik, kayıt sürümü |
| 12 | Üretim editörü: Inspector/asistanlar, görsel fizik/harita/animasyon/ses/oyun UI araçları, doğrulama, profiler, console ve hata konumuna gitme | İlk kez kullanan kişi iki sahne üretir, hata çözer, paket çıkarır; erişilebilir klavye akışı, küçük ekran |
| 13 | Dağıtım ve kalite: bağımsız player, Linux/Windows paket, SDK, örnek tüketici, lisanslar, CI, sanitizer, GPU/sürücü/ölçek matrisi, performans ve insan kabulü | Temiz kurulum, fiziksel Windows GPU/ses, Linux GPU, paket olmadığında tanı, gerçek oyun ve uzun süreli test |

## İlerleme ve kararlar

İlk kullanıcı deneyi ve teslim kanıtları için [güncel devri](DURUM.md) izle.
Görsel çarpışma araçları, prefab ve çoklu sahne yönetimi uygulandı.
Bu alanlarda yeni iş seçmeden önce eksik kullanıcı işlemini doğrula.
Sonraki alanlarda mevcut `src` modülleri ve testler başlangıç
noktasıdır; eksik olan üretim bağlantısına öncelik ver. Platformer,
üstten görünüş ve bulmaca türündeki küçük bağımsız oyunlar uçtan uca
kanıt hedefidir. Gerçek oyun kaynakları motor deposu dışında tutulur.
Ağ/çok oyunculu, mobil, web, yeni bağımlılıklar veya mimari değişiklikler
somut oyun ihtiyacı ve kullanıcı kararı ile ele alınır. Her hedefin iş
kaydı, önkoşulu, hata yolu, ölçümü ve CI kanıtı bulunur; sürüm kararı
[SURUMLER.md](SURUMLER.md) uyarınca ayrıca alınır.

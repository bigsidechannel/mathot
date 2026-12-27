# mathot ile çalışma

Türkçe çalış. Yeni oturumda README.md, docs/DURUM.md, docs/TASLAK.md,
docs/DERSLER.md ve docs/BEKLEYEN.md dosyalarını oku. Git durumunu,
son commit'leri ve bigsidechannel/mathot GitHub Issues kayıtlarını kontrol et.
Erişilemeyen kayıtları boş kabul etme. Başka bir sohbeti varsayma.

[Ürün vizyonunu](docs/VIZYON.md), [mimariyi](docs/MIMARI.md) ve [yol haritasını](docs/YOL_HARITASI.md) oku.
İş seçerken `python3 scripts/belge-kontrol.py --canli` çalıştır. Canlı GitHub kaydını, yorumları ve önkoşulları denetle.
[Uzun vadeli plandaki](docs/UZUN_VADELI_PLAN.md) koşullu öneriler uygulama
onayı taşımaz. Kabul maddelerini [teslim kurallarıyla](docs/GELISTIRME.md)
tek tek doğrula ve kilometre taşını kontrol et. Kişisel başlangıç metinlerini
ve sohbet dökümlerini proje belgelerinden ayrı tut.

Mimariyi kullanıcı belirler. Uygulama aşaması başladı. Güncel kapsamı
docs/DURUM.md ve ilgili iş kaydından doğrula. Her turda tek, küçük ve doğrulanabilir
bir adım at. Oyunun kaynaklarını motor deposuna ekleme.

Açık ve kapalı işlerde mükerrer kayıt ara. Motor hatalarını bug, somut önerileri
enhancement etiketiyle kaydet. Çevrimdışı kayıtlar docs/BEKLEYEN.md içinde
bekler. Kök neden ve tekrarını önleyen kontrolü docs/DERSLER.md içine yaz.
Erişemediğin bir araç veya varlık gerekirse kullanımını, teknik biçimini,
sürümünü, lisansını, hedef konumunu ve doğrulama yolunu kullanıcıya bildir.

Değişiklikten önce git fetch origin ile karşılaştır. Çalışmayı koru.
Tasarım kararlarını ve devri güncelle. Her adımı doğrula, yalnızca ilgili
dosyaları commit et ve origin'e push et. İş dalı açtıysan test ve güvenli
birleştirmeyi kendin tamamla. Geçmişi yeniden yazma. Ana dalda
bash scripts/senkron-kontrol.sh ile uzak commit'i ve varsa CI sonucunu
kontrol et. Eşitleme engellenirse bekleyen işi açıkça bildir.

[Belge rehberini](docs/README.md), [geliştirme kurallarını](docs/GELISTIRME.md)
ve [sürüm geçmişini](CHANGELOG.md) oku. Belgeleri davranışla aynı adımda
güncelle. Sürüm numarasını [politikaya](docs/SURUMLER.md) göre sen seç,
gerekçesini kaydet ve kullanıcıya açıkla. Her push sürüm anlamına gelmez.

API ve kod adlarını İngilizce, Doxygen açıklamalarını ve teknik belgeleri
Türkçe yaz. Her modüle kendi README.md dosyasını ekle ve rehbere bağla.

## Alt ajan orkestrasyonu

Kullanıcı alt ajan kullanmanı istediğinde kendini organizatör olarak
konumlandır. Kullanıcının belirttiği model, araç, fallback ve işçi rollerini
uygula; ana ajan olarak başlangıç kontrollerini, iş sınırlarını, bağımsız
kabulü, commit/push/CI ve kapanışı bizzat yönet. İşçileri eşzamanlı dosya
çakışması yaratmayacak biçimde görevlendir, gerektiğinde seri bekle.
[Ajan orkestrasyonunu](docs/AJAN_ORKESTRASYONU.md) ve
[2D motor hedef kataloğunu](docs/2D_MOTOR_YOL_HARITASI.md) oku.

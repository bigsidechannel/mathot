# mathot ile çalışma

Türkçe çalış. Önce [ana planı](docs/ROADMAP.md) ve
[güncel devrin](docs/DURUM.md) yalnız “Sıradaki iş” bölümünü oku. Geçmişi gerektiğinde ara. [Komutlar](docs/ROADMAP.md)
kopyalanabilir görev metinleridir. Dosyaların varlığı görev onayı vermez. Proje becerileri, komutlar ve
kalıcı kararlar bu depoda tutulur. [Görev haritasından](docs/MODUL_HARITASI.md)
yalnız ilgili .agents/skills/mathot-*/SKILL.md dosyalarını aç. Otomatik keşif
yoksa doğrudan oku. Kişisel kurulum, model ve geçmiş sohbet gerektirme.
`python3 scripts/kalite-kontrol.py --durum` yerel devri hızlıca gösterir.
`python3 scripts/gorev.py "sahne seçimi"` ile yalnız ilgili kaynak ve sınamaları seç.
`python3 scripts/gorev.py --grafik mathot_player` doğrudan bağımlılıkları listeler.
Git durumunu, son commit'leri ve ilgili canlı işi karşılaştır. Erişemediğin
kaydı boş sayma. Yalnızca inceleme istendiyse dosya değiştirme.

Ürün kararında docs/ROADMAP.md, mimaride docs/MIMARI.md, iş seçerken
docs/ROADMAP.md, docs/BEKLEYEN.md ve ilgili docs/DERSLER.md
bölümünü incele. Derleme için README.md, ilk kararlar için docs/ROADMAP.md
kullan. İş seçerken `python3 scripts/belge-kontrol.py --canli` çalıştır. Canlı GitHub kaydını, yorumları ve önkoşulları denetle.
[Uzun vadeli plandaki](docs/ROADMAP.md) koşullu öneriler uygulama
onayı taşımaz. Kabul maddelerini [teslim kurallarıyla](docs/GELISTIRME.md)
tek tek doğrula ve kilometre taşını kontrol et. Kişisel başlangıç metinlerini
ve sohbet dökümlerini proje belgelerinden ayrı tut.

Mimariyi kullanıcı belirler. Uygulama aşaması başladı. Güncel kapsamı
docs/DURUM.md ve ilgili iş kaydından doğrula. Büyük geliştirmeden önce kapsamı ve
kabul koşullarını açıkla ve başlama onayı bekle. Aynı görev için verilmiş
onayı tekrar isteme. Onaylı işi küçük, doğrulanabilir adımlarla yürüt ve ara teslimlerde
durmadan testler, düzeltmeler ve belgeler dahil tek görev olarak bitir.
Kapsam değişikliği veya gerçek bir engel varsa açıkça belirt. Derlemeleri
sırayla tek işçiyle çalıştır. [Kabul listesini](docs/KABUL_KRITERLERI.md) uygula. Harici oyunların kaynaklarını motor deposuna ekleme; yalnızca resmi 2D vitrin oyunu `showcase/` altında tutulur.

Açık ve kapalı işlerde mükerrer kayıt ara. Motor hatalarını bug, somut önerileri
enhancement etiketiyle kaydet. Çevrimdışı kayıtlar docs/BEKLEYEN.md içinde
bekler. Kök neden ve tekrarını önleyen kontrolü docs/DERSLER.md içine yaz.
Erişemediğin bir araç veya varlık gerekirse kullanımını, teknik biçimini,
sürümünü, lisansını, hedef konumunu ve doğrulama yolunu kullanıcıya bildir.

Değişiklikten önce git fetch origin ile karşılaştır. Çalışmayı koru.
Tasarım kararlarını ve devri güncelle. Her adımı doğrula.

- 2.1 geliştirmesinde [mimari kararlar](docs/kararlar/006-profesyonel-studio.md) ve [D15–D19 sırası](docs/DALGA_KUYRUGU.md) esas alınır. Yeni kullanıcı ve topluluk metinlerini, sürüm notlarını ve UI metinlerini İngilizce yaz. Türkçeyi iç takipte kullan.
- Linux deneme kurulumu etkinse her özellik tesliminde temiz commit'ten sonra `scripts/studio-dev.sh --update` çalıştır. `--status` ile Studio sürümünü yerel commit ile karşılaştır. Ayrıntılar [başlatıcı rehberinde](docs/GETTING_STARTED.md#linux-development-launcher).
- Her hedef ekleme, kapsam veya durum değişikliğinde [atlas kurallarını](docs/atlas/README.md) uygula. README çubuklarını, hedef listesini ve paneli aynı commit içinde yeniden üret ve doğrula.
- Mathot'ta yapılan her değişikliği hemen GitHub ile eşitle. Kod, belge ve
  [ilerleme haritası](docs/atlas/README.md) dahil her tamamlanan değişikliği
  commit et ve bekletmeden push et. Yeniden izin sorma, oturum sonunu bekleme.
- Kullanıcının göreve özel salt okuma veya gönderim kısıtlamasına uy.
  Yalnızca ilgili dosyaları teslim et. Eşitleme sürüm yayını izni vermez.

İş dalı açtıysan test ve güvenli
birleştirmeyi kendin tamamla. Geçmişi yeniden yazma. Ana dalda
bash scripts/senkron-kontrol.sh ile uzak commit'i ve varsa CI sonucunu
kontrol et. Eşitleme engellenirse bekleyen işi açıkça bildir.

[Belge rehberini](docs/README.md), [geliştirme kurallarını](docs/GELISTIRME.md)
ve [sürüm geçmişini](CHANGELOG.md) değişiklikle ilgili ölçüde oku. Belgeleri davranışla aynı adımda
güncelle. Sürüm numarasını [politikaya](docs/SURUMLER.md) göre sen seç,
gerekçesini kaydet ve kullanıcıya açıkla. Her push sürüm anlamına gelmez.

API, kod, CLI (`tools/mathot_cli.py`), kök `README.md`, `CONTRIBUTING.md`,
`docs/GETTING_STARTED.md` ve GitHub issue şablonlarını İngilizce; iç süreç,
devir ve mühendislik belgelerini (`docs/DURUM.md`, `docs/DERSLER.md` vb.)
Türkçe yaz. Her modüle kendi README.md dosyasını ekle ve rehbere bağla.

Colab üzerinden Linux işlemci testleri için [Colab rehberini](docs/COLAB.md) izle.

## Proje tercihleri

- Mathot geliştirmesinde kota için tam izin var. Kota sorma.
- Mathot deposu için GitHub erişimine tam izin var. Erişim onayını tekrar sorma.
  Göreve özel kısıtlamaları ve teslim kurallarını koru.

## Alt ajan orkestrasyonu

Kullanıcı alt ajan kullanmanı istediğinde kendini organizatör olarak
konumlandır. Kullanıcının belirttiği model, araç, fallback ve işçi rollerini
uygula; ana ajan olarak başlangıç kontrollerini, iş sınırlarını, bağımsız
kabulü, commit/push/CI ve kapanışı bizzat yönet. İşçileri eşzamanlı dosya
çakışması yaratmayacak biçimde görevlendir, gerektiğinde seri bekle.
[Ajan orkestrasyonunu](docs/AJAN_ORKESTRASYONU.md) ve
[2D motor hedef kataloğunu](docs/ROADMAP.md) oku.
- Mathot geliştirmesinde kapsam, mimari ve büyük hedef için onay bekleme. Büyük
  hedefleri kendin seç, tek görev olarak bitir, doğrula, belgele ve teslim et.


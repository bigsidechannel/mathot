# mathot ile çalışma

## Başlangıç ve Bağlam Disiplini
- Türkçe iletişim kur. Önce [ana planı](docs/ROADMAP.md) ve [güncel devrin](docs/DURUM.md) yalnız “Sıradaki iş” bölümünü oku; geçmişi ve uzun belgeleri yalnızca gerektiğinde ara.
- [Görev haritasından](docs/MODUL_HARITASI.md) yalnız ilgili `.agents/skills/mathot-*/SKILL.md` dosyalarını aç. Kişisel kurulum, model veya sohbet dökümü gerektirme.
- Hızlı daraltma: `python3 scripts/kalite-kontrol.py --durum`, `python3 scripts/gorev.py "<konu>"`, `python3 scripts/gorev.py --grafik <hedef>`, `python3 scripts/belge-kontrol.py --canli`.
- Değişiklikten önce `git fetch origin` ile uzak durumu karşılaştır; yalnız inceleme istendiyse dosya değiştirme.

## Geliştirme ve 2.1 Kapsamı
- 2.1 geliştirmesinde [mimari kararlar](docs/kararlar/006-profesyonel-studio.md) ve [D15–D19 kuyruğu](docs/DALGA_KUYRUGU.md) esas alınır. Dosyaların veya uzun vadeli önerilerin varlığı tek başına görev onayı vermez.
- Onaylı işi küçük, doğrulanabilir adımlarla yürüt; test, düzeltme ve belgeleri tek teslimde tamamla. Derlemeleri tek işçiyle çalıştır ve [kabul listesini](docs/KABUL_KRITERLERI.md) + [teslim kurallarını](docs/GELISTIRME.md) uygula.
- Harici oyun kaynaklarını motor deposuna ekleme; vitrin oyunları ayrı depodadır.
- Kök neden ve önleyici kontrolü `docs/DERSLER.md`, çevrimdışı bekleyen kayıtları `docs/BEKLEYEN.md` içinde tut. Erişilemeyen araç/varlık gerekirse biçim, sürüm, lisans ve doğrulama yolunu bildir.

## Dil ve Modül Kuralları
- Kullanıcıya dönük tüm dış yüzeyler (API/kod, `include/mathot/*.h` yorumları, CLI `tools/mathot_cli.py`, `README.md`, `CONTRIBUTING.md`, `docs/GETTING_STARTED.md`, UI metinleri, sürüm notları ve issue şablonları) **%100 İngilizce** olur.
- Türkçe yalnızca iç takip ve mühendislik belgelerinde (`docs/DURUM.md`, `docs/DALGA_KUYRUGU.md`, `docs/DERSLER.md`, `docs/kararlar/`) kullanılır.
- Her modülde kendi `README.md` dosyası bulunur; belgeleri davranış değişikliğiyle aynı adımda güncelle (`docs/README.md`, `CHANGELOG.md`, sürüm politikası: [docs/SURUMLER.md](docs/SURUMLER.md)).

## Doğrulama, Colab ve Eşitleme
- Ağır derleme ve sanitizer testleri yalnızca Google Colab üzerinde yürütülür ([Colab rehberi](docs/COLAB.md), `mathot-colab` skill'i).
- Linux deneme kurulumu etkinse her özellik tesliminde temiz commit'ten sonra `scripts/studio-dev.sh --update` ve `--status` çalıştır ([başlatıcı rehberi](docs/GETTING_STARTED.md#linux-development-launcher)).
- Hedef, kapsam veya durum değişikliğinde [ilerleme atlasını](docs/atlas/README.md) aynı commit içinde yeniden üret ve doğrula.
- Her tamamlanan değişikliği commit edip bekletmeden GitHub `main` ile eşitle; geçmişi yeniden yazma, sonunda `bash scripts/senkron-kontrol.sh` ile doğrula. (Eşitleme sürüm yayını izni vermez.)

## İzinler ve Orkestrasyon
- Mathot deposunda GitHub erişimi ve kota kullanımı yetkilidir; göreve özel salt-okuma veya kapsam kısıtlarına uy.
- Çok ajanlı görevlerde [ajan orkestrasyonu](docs/AJAN_ORKESTRASYONU.md) kurallarını izle; eşzamanlı dosya çakışması yaratma, bağımsız kabul ve kapanışı yönet.

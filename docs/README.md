# mathot belge rehberi

[Türkçe belge sitesi](https://melihbaha.github.io/mathot/tr/) · [English documentation](https://melihbaha.github.io/mathot/)

[Başlangıç](BASLANGIC.md) · [İlk 2D oyununuz](ILK_2D_OYUN.md) · [Studio ve Player](STUDYO.md) · [C23 SDK ve VS Code](C23_SDK_VSCODE_TR.md) · [Script oyun alanı](OYUN_ALANI.md) · [Playground modülü](../apps/playground/README.md)

[Görev haritası](MODUL_HARITASI.md) · [Bağımlılıklar](BAGIMLILIKLAR.md) · [Teknik borçlar](TEKNIK_BORCLAR.md)

[Ana plan](ROADMAP.md) · [İleri seviye gelecek hedefleri (2.1 → 3.0+)](GELECEK_HEDEFLERI.md) · [Kabul listesi](KABUL_KRITERLERI.md)

| Soru | Belge |
|---|---|
| Studio ve motor için hangi kararlar alındı? | [2.1 tasarımı](kararlar/006-profesyonel-studio.md) · [Faz takibi](atlas/studio.svg) |
| Linux deneme derlemesini nasıl açarım? | [Studio geliştirme başlatıcısı](GETTING_STARTED.md#linux-development-launcher) |
| Yeni dönem (2.1 → 3.0+) mühendislik hedefleri nelerdir? | [Gelecek hedefleri ve mimari vizyon](GELECEK_HEDEFLERI.md) |
| Hangi hedefler için paket teslim edildi? | [Hedefler ve paketler](atlas/HEDEFLER.md) |
| İlk kullanıcı testi nasıl yapılır? | [Oturum adımları](KABUL_KRITERLERI.md#ilk-kullanıcı-oturumu) |
| 2D hedeflerini nasıl takip ederim? | [İlerleme haritası](atlas/README.md) |
| Değişiklikler ne zaman GitHub’a gider? | [Eşitleme kararı](kararlar/003-esitleme-atlas.md) |
| Colab ile işlemci testlerini nasıl çalıştırırım? | [Colab ve ajan akışı](COLAB.md) |
| Editörü nasıl açar ve kullanırım? | [2D çalışma alanı](STUDYO.md) |
| 2D editör arayüz tasarım sistemi ve token kuralları neler? | [UI tasarım sistemi (Obsidian Dark)](UI_TASARIM_SISTEMI.md) |
| 2D dönüşüm gizmosu ve Camera Bounds nasıl çalışır? | [2D çalışma alanı](archive/SUMMARY_1X.md) |
| 1.x hangi uyumluluğu sağlar? | [Genel API sözleşmesi](API.md) |
| Sürümü nasıl kurar, tüketiciyi ve API belgelerini nasıl sınarım? | [Dağıtım ve geçiş](DAGITIM.md) |
| Oyun geçişinde hangi sınırlar ve sürüm kararı kaydedildi? | [Uyumluluk](ROADMAP.md) |
| Ürünün yönü ve karar sınırları neler? | [Ürün vizyonu](ROADMAP.md) |
| Geçmiş sürümler nerede sınandı? | [Doğrulama geçmişi](DOGRULAMA_GECMISI.md) |
| Editör hedefleri ve koşullu öneriler neler? | [Görsel editör planı](ROADMAP.md) ve [Uzun vadeli plan](ROADMAP.md) |
| Editörden oyun teslimine ve 3B araçlara nasıl ilerlenir? | [Üretim hedefleri ve deneyler](ROADMAP.md) |
| Projenin güncel aşaması nedir? | [Durum](DURUM.md) |
| Otonom 2D geliştirme dalga kuyruğu ve `BLOCKED_HUMAN` listesi nedir? | [Dalga kuyruğu](DALGA_KUYRUGU.md) |
| Modüller nasıl ayrılır? | [Mimari](MIMARI.md) |
| SDL3 kaynağı nasıl doğrulanır? | [Dış bağımlılıklar](../third_party/README.md) |
| SDL3 bağlantısı ve pencere ömrü nasıl sınanır? | [platform modülü](../src/platform/README.md) |
| Tuşlar fizik adımına nasıl aktarılır? | [input modülü](../src/input/README.md) |
| Kayıt ve ayar dosyaları nasıl doğrulanır? | [save modülü](../src/save/README.md) |
| Editör projesi nasıl oluşturulur ve açılır? | [editor modülü](../src/editor/README.md) |
| Mantıksal dosya ve TOML nasıl okunur? | [filesystem modülü](../src/filesystem/README.md) |
| Dağıtım paketi nasıl hazırlanır? | [Araç](../tools/README.md) ve [.pak v1 biçimi](PAK.md) |
| Görsel sahipliği ve yenileme nasıl çalışır? | [resources modülü](../src/resources/README.md) |
| Müzik ve ses efektleri nasıl oynatılır? | [audio modülü](../src/audio/README.md) |
| Sahne ve varlık ömrü nasıl yönetilir? | [scene modülü](../src/scene/README.md) |
| Menü ve sabit paneller nasıl çalışır? | [ui modülü](../src/ui/README.md) |
| 2D dönüşümlerde birimler nelerdir? | [math modülü](../src/math/README.md) |
| Sprite animasyon zamanlaması nasıl çalışır? | [animation modülü](../src/animation/README.md) |
| 2D çarpışma ve sabit adımlı hareket nasıl çalışır? | [physics modülü](../src/physics/README.md) |
| Karo haritası dönüşümleri, görünürlük ve tohumlu üretim nasıl çalışır? | [tilemap modülü](../src/tilemap/README.md) |
| LDtk veya Tiled haritasını nasıl bağlarım? | [Studio](STUDYO.md) · [Biçim desteği](../src/editor/README.md) · [Sahiplik ve kayıt](kararlar/005-harita-aktarimi.md) |
| 2D parçacık havuzu ve yaşam döngüsü nasıl çalışır? | [particles modülü](../src/particles/README.md) |
| İleri 2D ışık, iskelet ve zengin metin nasıl çalışır? | [graphics2_adv modülü](../src/graphics2/README.md) |
| 2D raycast, OBB ve A* yol bulma nasıl çalışır? | [ai_physics2 modülü](../src/ai_physics2/README.md) |
| Baytkod betik VM ve hot-reload nasıl çalışır? | [script modülü](../src/script/README.md) |
| Deterministik tekrar oynatma ve ağ benzetimi nasıl çalışır? | [net modülü](../src/net/README.md) |
| Uzamsal ses panning, mikser ve DSP filtresi nasıl çalışır? | [audio_dsp modülü](../src/audio_dsp/README.md) |
| Çalışma zamanı çoklu dil (i18n) nasıl çalışır? | [i18n modülü](../src/i18n/README.md) |
| Erişilebilirlik profili ve renk körlüğü dönüşümü nasıl çalışır? | [accessibility modülü](../src/accessibility/README.md) |
| Easing/tween animasyonu ve 2D kamera takibi/sarsıntı nasıl çalışır? | [tween modülü](../src/tween/README.md) |
| Deterministik 2D gürültü ve prosedürel RGBA8 dokular nasıl üretilir? | [noise modülü](../src/noise/README.md) |
| Broad-phase 2D uzamsal hash ızgarası nasıl çalışır? | [spatial modülü](../src/spatial/README.md) |
| 2D spline eğrileri ve sabit hızlı 2D yol takipçisi nasıl çalışır? | [spline modülü](../src/spline/README.md) |
| Sabit kapasiteli olay veri yolu ve sonlu durum makinesi nasıl çalışır? | [events modülü](../src/events/README.md) |
| Deterministik PCG32 rastgele sayı, ağırlıklı seçim ve karıştırma nasıl çalışır? | [rng modülü](../src/rng/README.md) |
| Bekleyen işleri kaybetmeden nasıl kapatırım? | [İş kuyruğu](../src/jobs/README.md) |
| Kuşaklı tutamaç havuzu ve hizalı doğrusal arena nasıl çalışır? | [pool modülü](../src/pool/README.md) |
| Deterministik zamanlayıcı çizelgeleyici ve cooldown sayacı nasıl çalışır? | [timers modülü](../src/timers/README.md) |
| Sabit kapasiteli yapay zekâ davranış ağacı nasıl çalışır? | [behavior modülü](../src/behavior/README.md) |
| 2D ajan yönlendirme (Seek, Flee, Arrive, Separation) nasıl çalışır? | [steering modülü](../src/steering/README.md) |
| Tam donanımlı 2D motorun hedefleri ve kabul sırası neler? | [2D motor yol haritası](ROADMAP.md) |
| Alt ajanlarla kim hangi işi yapar? | [Ajan orkestrasyonu](AJAN_ORKESTRASYONU.md) |
| Hangi sırayla geliştireceğiz? | [Yol haritası](ROADMAP.md) |
| Sesler ve görseller nasıl yüklenir? | [Varlık yönetimi](VARLIKLAR.md) |
| Konsol ve Tracy nasıl çalışır? | [debug modülü](../src/debug/README.md) |
| Nasıl test edip performans ölçeceğiz? | [Kalite planı](KALITE.md), [Performans ölçümleri](PERFORMANS.md) ve [Kararlılık matrisi](KARARLILIK.md) |
| Sürüm, hata kodları ve günlükleme nasıl kullanılır? | [core modülü](../src/core/README.md) |
| Vulkan penceresi nasıl açılır? | [renderer modülü](../src/renderer/README.md) |
| Windows fiziksel GPU testi nasıl çalışır? | [Windows x64 Vulkan paketi](WINDOWS_GPU.md) |
| Grafik katmanı nasıl çalışacak? | [Grafik mimarisi](GRAFIK.md) |
| Hangi kararları aldık? | [Tasarım ve modüller](ROADMAP.md) |
| Arayüzleri nasıl belgeleyeceğiz? | [Geliştirme kuralları](GELISTIRME.md) |
| Son sürüm ne içeriyor? | [Değişiklik günlüğü](../CHANGELOG.md) ve [sürüm kuralları](SURUMLER.md) |
| Hangi hata nasıl önlenir? | [Dersler](DERSLER.md) ve [motor kayıtları](https://github.com/melihbaha/mathot/issues) |
| GitHub'a aktarılmamış kayıt var mı? | [Bekleyenler](BEKLEYEN.md) |

Bu sayfadan yeni modül belgelerine bağlantı ver. Bir kuralı tek yerde tut.
Plan, uygulama ve doğrulama durumlarını ayırt et. Kod geldiğinde örnekleri
ilgili testlere ve bildirimlere bağla.

# mathot belge rehberi

[Görev haritası](MODUL_HARITASI.md) · [Bağımlılıklar](BAGIMLILIKLAR.md) · [Teknik borçlar](TEKNIK_BORCLAR.md)

[Ana plan](MASTER_PLAN.md) · [Yeni sohbet komutları](../komutlar/README.md) · [Kabul listesi](KABUL_KRITERLERI.md)

| Soru | Belge |
|---|---|
| 2D hedeflerini nasıl takip ederim? | [İlerleme haritası](atlas/README.md) |
| Değişiklikler ne zaman GitHub’a gider? | [Eşitleme kararı](kararlar/003-esitleme-atlas.md) |
| Colab ile işlemci testlerini nasıl çalıştırırım? | [Colab ve ajan akışı](COLAB.md) |
| Editörü nasıl açar ve kullanırım? | [2D çalışma alanı](../examples/studio/README.md) |
| 2D editör arayüz tasarım sistemi ve token kuralları neler? | [UI tasarım sistemi (Obsidian Dark)](UI_TASARIM_SISTEMI.md) |
| 2D dönüşüm gizmosu ve Camera Bounds nasıl çalışır? | [2D çalışma alanı](../examples/studio/README.md#etkileşimli-2d-gizmo-ve-camera-bounds-159) |
| 1.x hangi uyumluluğu sağlar? | [Genel API sözleşmesi](API.md) |
| Sürümü nasıl kurar, tüketiciyi ve API belgelerini nasıl sınarım? | [Dağıtım ve geçiş](DAGITIM.md) |
| Oyun geçişinde hangi sınırlar ve sürüm kararı kaydedildi? | [Uyumluluk](YOL_HARITASI.md#uyum) |
| Ürünün yönü ve karar sınırları neler? | [Ürün vizyonu](VIZYON.md) |
| Geçmiş sürümler nerede sınandı? | [Doğrulama geçmişi](DOGRULAMA_GECMISI.md) |
| Editör hedefleri ve koşullu öneriler neler? | [Görsel editör planı](EDITOR_PLANI.md) ve [Uzun vadeli plan](UZUN_VADELI_PLAN.md) |
| Editörden oyun teslimine ve 3B araçlara nasıl ilerlenir? | [Üretim hedefleri ve deneyler](EDITOR_HEDEFLERI.md) |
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
| Karo haritası dönüşümleri ve görünürlük nasıl çalışır? | [tilemap modülü](../src/tilemap/README.md) |
| 2D parçacık havuzu ve yaşam döngüsü nasıl çalışır? | [particles modülü](../src/particles/README.md) |
| İleri 2D ışık, iskelet ve zengin metin nasıl çalışır? | [graphics2_adv modülü](../src/graphics2_adv/README.md) |
| 2D raycast, OBB ve A* yol bulma nasıl çalışır? | [ai_physics2 modülü](../src/ai_physics2/README.md) |
| Baytkod betik VM ve hot-reload nasıl çalışır? | [script modülü](../src/script/README.md) |
| Deterministik tekrar oynatma ve ağ benzetimi nasıl çalışır? | [net modülü](../src/net/README.md) |
| 3B vektör, dörtlü, 4x4 matris ve kamera nasıl çalışır? | [math3 modülü](../src/math3/README.md) |
| 3B AABB/küre çarpışmaları ve ışın izleme nasıl çalışır? | [physics3 modülü](../src/physics3/README.md) |
| 3B sahne hiyerarşisi, PBR ve glTF incelemesi nasıl çalışır? | [scene3 modülü](../src/scene3/README.md) |
| 3B üçgen ağı, Z-buffer ve PBR çizimi nasıl çalışır? | [render3 modülü](../src/render3/README.md) |
| Uzamsal ses panning, mikser ve DSP filtresi nasıl çalışır? | [audio_dsp modülü](../src/audio_dsp/README.md) |
| Çalışma zamanı çoklu dil (i18n) nasıl çalışır? | [i18n modülü](../src/i18n/README.md) |
| Erişilebilirlik profili ve renk körlüğü dönüşümü nasıl çalışır? | [accessibility modülü](../src/accessibility/README.md) |
| Easing/tween animasyonu ve 2D kamera takibi/sarsıntı nasıl çalışır? | [tween modülü](../src/tween/README.md) |
| Deterministik 2D gürültü ve prosedürel RGBA8 dokular nasıl üretilir? | [noise modülü](../src/noise/README.md) |
| Broad-phase 2D uzamsal hash ızgarası nasıl çalışır? | [spatial modülü](../src/spatial/README.md) |
| 2D/3D spline eğrileri ve sabit hızlı 2D yol takipçisi nasıl çalışır? | [spline modülü](../src/spline/README.md) |
| Sabit kapasiteli olay veri yolu ve sonlu durum makinesi nasıl çalışır? | [events modülü](../src/events/README.md) |
| Deterministik PCG32 rastgele sayı, ağırlıklı seçim ve karıştırma nasıl çalışır? | [rng modülü](../src/rng/README.md) |
| Bekleyen işleri kaybetmeden nasıl kapatırım? | [İş kuyruğu](../src/jobs/README.md) |
| Kuşaklı tutamaç havuzu ve hizalı doğrusal arena nasıl çalışır? | [pool modülü](../src/pool/README.md) |
| Deterministik zamanlayıcı çizelgeleyici ve cooldown sayacı nasıl çalışır? | [timers modülü](../src/timers/README.md) |
| Sabit kapasiteli yapay zekâ davranış ağacı nasıl çalışır? | [behavior modülü](../src/behavior/README.md) |
| 2D ajan yönlendirme (Seek, Flee, Arrive, Separation) nasıl çalışır? | [steering modülü](../src/steering/README.md) |
| Tam donanımlı 2D motorun hedefleri ve kabul sırası neler? | [2D motor yol haritası](2D_MOTOR_YOL_HARITASI.md) |
| Alt ajanlarla kim hangi işi yapar? | [Ajan orkestrasyonu](AJAN_ORKESTRASYONU.md) |
| Hangi sırayla geliştireceğiz? | [Yol haritası](YOL_HARITASI.md) |
| Sesler ve görseller nasıl yüklenir? | [Varlık yönetimi](VARLIKLAR.md) |
| Konsol ve Tracy nasıl çalışır? | [debug modülü](../src/debug/README.md) |
| Nasıl test edip performans ölçeceğiz? | [Kalite planı](KALITE.md), [Performans ölçümleri](PERFORMANS.md) ve [Kararlılık matrisi](KARARLILIK.md) |
| Sürüm, hata kodları ve günlükleme nasıl kullanılır? | [core modülü](../src/core/README.md) |
| Vulkan penceresi nasıl açılır? | [renderer modülü](../src/renderer/README.md) |
| Windows fiziksel GPU testi nasıl çalışır? | [Windows x64 Vulkan paketi](WINDOWS_GPU.md) |
| Grafik katmanı nasıl çalışacak? | [Grafik mimarisi](GRAFIK.md) |
| Hangi kararları aldık? | [Tasarım ve modüller](TASLAK.md) |
| Arayüzleri nasıl belgeleyeceğiz? | [Geliştirme kuralları](GELISTIRME.md) |
| Son sürüm ne içeriyor? | [Değişiklik günlüğü](../CHANGELOG.md) ve [sürüm kuralları](SURUMLER.md) |
| Hangi hata nasıl önlenir? | [Dersler](DERSLER.md) ve [motor kayıtları](https://github.com/bigsidechannel/mathot/issues) |
| GitHub'a aktarılmamış kayıt var mı? | [Bekleyenler](BEKLEYEN.md) |

Bu sayfadan yeni modül belgelerine bağlantı ver. Bir kuralı tek yerde tut.
Plan, uygulama ve doğrulama durumlarını ayırt et. Kod geldiğinde örnekleri
ilgili testlere ve bildirimlere bağla.

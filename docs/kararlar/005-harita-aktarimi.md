# 005 · Harita sahipliği ve canlı aktarım

31 Aralık 2026 · D10.5 · `GH-04.07` ve `GH-04.08`

## Sınırlar

SDK tüketicisi, [üretim işlevlerine](../../include/mathot/procgen2d.h)
tohumu, çalışma alanını ve çıktı tamponunu verir. İşlevler küresel rastgele
durum kullanmaz. Aynı girdi, kural sırası ve tohum aynı sonucu verir.
Başarısız üretim son geçerli çıktıyı korur. WFC çelişki durumunda kalan
denemeleri kullanır. Bağlantılı odalar gereken oyunda BSP üreticisi
kullanılır. Mağara otomatiğinin ayrı odacıkları birleştirme garantisi yoktur.

[İçe aktarıcı](../../src/editor/include/mathot/editor_map.h) yalnızca
`mathot_editor_core` içinde yer alır. Kaynak dosyalar, katmanlar ve alan
değerleri tek bir `MtMap2D` nesnesine aittir. Yerleşik 16×10 boya ızgarası
ve düzenlenebilir düğümler korunur. İçe aktarılan harita ayrı bir sahne
ekidir. Örneğin 20×10 bir haritanın sağ duvarı çizim ve fizikte kalır.
Yerleşik yol bulma, kendi 16×10 alanındaki hücre merkezlerini örnekler.

## Kaydetme ve geri dönüş

1. Ana belgeyi ve yalnızca kullandığı göreli bağımlılıkları oku. Kaynak
   dizininin dışına çıkan yolları, bağlantılı alt yolları ve tanınmayan
   bağımlılık türlerini reddet. Doğrulama sonunda dosya bilgilerini yeniden
   karşılaştır. Yeni görüntülerin tümü yüklenene kadar eski haritayı koru.
2. Düzenleme sırasında kaynakları 200 ms aralıkla kontrol et. Kısmi
   kayıttan sonra 500 ms bekle. Kullanıcı duraklattığında, komut paleti
   veya Project Hub açıkken, bekleyen bir işlem varken ve oynatma boyunca
   izlemeyi durdur. Önceki haritayı geri çağırmak canlı izlemeyi duraklatır.
3. Sahne kaydedilirken `.mtmap` ekini diğer dosyalarla aynı geçici yazma
   ve geri alma işlemine kat. `mathot-map-v1` başlığı, dosya sayısı,
   64 bit FNV-1a özeti ve her dosyanın ad ve içerik uzunlukları ile baytları
   saklanır. Sayılar küçük sonludur. Özet kazara bozulmayı saptar. Harita
   kaldırılırsa eski eki geçersiz kılmak için sıfır dosyalı kayıt yazılır.
4. Açılışta ve paket oynatımında tüm bağımlılıkları ekten çöz. İzlenen
   ana dosyanın bilgisayardaki mutlak yolunu eke yazma. Kullanıcı canlı
   izlemeye dönmek istediğinde kaynağı yeniden seçer. Oynatma sırasındaki
   sahne geçişleri düzenleyicinin bağlantısını ve geri dönüş kaydını korur.

[Ortak çalışma zamanı](../../src/game_runtime/map_runtime.c) aynı veriyi
Studio ve Player için çizer. Sıra korunarak her 64 karo ve çarpışma kutusu
için yüklemede kapsayıcı kutu hesaplanır. Kamera veya fizik sorgusu bu
kutularla kesişmeyen blokları atlar. Kare içinde yeni tampon ayrılmaz.

## Kanıt

[Üretim testi](../../tests/procgen2d.c) sabit sonuçları, komşulukları,
oda erişilebilirliğini ve örnek aralıklarını denetler.
[Aktarım testi](../../tests/editor_map.c) kaynak baytlarını ve kesilmiş
girdileri sınar. [Uygulama testi](../../scripts/studyo-harita-aktar.py)
görselleri taşınan projede ve pakette karşılaştırır. Dört çeyreği farklı
renkte olan örnek karo, sekiz Tiled yönünün her birini ayırt eder.

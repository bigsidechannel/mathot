# Test, hata ayıklama ve performans

Bu sayfa onaylanan hedefleri ve uygulama sırasını gösterir. Şu anda
[GitHub Actions](../.github/workflows/check.yml) belge bağlantılarını,
sürüm tutarlılığını ve clang-format ayarlarını denetliyor. Linux üzerinde C23 çekirdeği,
CTest ve ayrı bir tüketici derlemesi de denetlenir. Windows ve diğer profiller #3 kapsamındadır.

## 1 · Test altyapısı

Birim testleri C ile yazılacak ve CTest üzerinden çalışacak. Salt hesaplama
testleri pencere veya GPU gerektirmeyecek. Her test başlangıç koşulunu,
uygulanan işlemi ve beklenen sonucu açıkça gösterecek.

Örnek regresyon senaryosu: bir tuşa tek basıştan sonra aynı karede üç
fizik adımı çalıştır. Tek basış eylemi yalnız bir kez oluşmalı. Hata
düzeltmelerinde mümkünse önce hatayı tekrarlayan bir test ekle.

## 2 · Hata ayıklama

Desteklenen derleyici ve platformlarda bellek erişimleri için
AddressSanitizer, tanımsız davranışlar için UndefinedBehaviorSanitizer
kullanılacak. Vulkan çağrıları doğrulama katmanlarıyla ayrıca sınanacak.
Her raporda işletim sistemi, derleyici, profil ve varsa Vulkan aygıtını
kaydet. Desteklenmeyen kontrolü gerekçesiyle atlandı olarak bildir.

## 3 · Performans ölçümü

Tracy Profiler entegrasyonu ve motorun kendi ölçümleri planlandı.
Önce kare süresi (ms), FPS ve kare başına çizim çağrısı sayısını izle.
CPU ile GPU sürelerini ayrı etiketle. Aynı sahne, çözünürlük, aygıt ve
profilde karşılaştırma yap. Örneğin toplu çizimden önce ve sonra çizim
çağrılarını sayarken aynı görüntünün üretildiğini de kontrol et.

## 4 · Geliştirici konsolu

Uygulama içinden FPS görünümünü açıp kapatma, sahne değiştirme,
varlıkları yeniden yükleme ve günlükleri görüntüleme desteklenecek.
Komutlar kayıtlı motor işlemleriyle sınırlı olacak. Geçersiz bir sahne
isteği etkin sahneyi koruyup anlaşılır bir açıklama göstermeli.

## 5 · Derleme profilleri

| Profil | Amaç | Örnek kontrol |
|---|---|---|
| Debug | Hata ayıklama | Birim testleri ve desteklenen doğrulama araçları |
| Development | Günlük geliştirme | Konsol ve canlı kaynak yenileme |
| Profile | Performans karşılaştırması | Tracy kaydı ve motor sayaçları |
| Release | Son kullanıcı dağıtımı | Geliştirici araçlarına ihtiyaç duymadan açılış |

Bunlar hedef profillerdir. CMake ayarları ve platforma özgü seçenekler
uygulama aşamasında belirlenecek.

## 6 · GitHub kalite kontrolleri

Her dal gönderiminde ve birleştirme isteğinde aşağıdaki kontroller,
ilgili bileşen hazır oldukça çalıştırılacak.

| Aşama | Doğrulama |
|---|---|
| Bugün | Belgeler, sürüm, biçim, Linux Debug, CTest ve bağımsız tüketici |
| #3 | Linux ve Windows derleme matrisi, CTest ve statik analiz |
| Uygun test ortamı | Desteklenen sanitizer kontrolleri ve Vulkan doğrulaması |
| İlk dağıtım | Release açılışı ve gereken varlıkların yüklenmesi |

Bir testin geçmesi başka bir platformun veya profilin doğrulandığı anlamına
gelmez. Hata kayıtlarını ilgili commit ve test çıktısıyla ilişkilendir.

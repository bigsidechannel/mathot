# Tekrarı önleme

- Yapılandırma ile gerçek erişimi ayır. GitHub erişimini ve yerel Git
  yazma iznini komutun çalışacağı ortamda ayrı doğrula.
- Grafik denemelerinde işletim sistemini, SDL video sürücüsünü ve Vulkan
  aygıtını kaydet. Yazılımsal çizim sonucu fiziksel GPU testinin yerini tutmaz.

- #4 kapsamında SDL3 isteğe bağlı olduğundan tüm izlenen C dosyalarını
  clang-tidy aracına vermek SDL3 kurulu olmayan ortamda eksik başlık
  hatasına yol açar. Her yapılandırmayı kendi derleme veritabanıyla
  denetle. [Analiz komutları](KALITE.md).

Yeni ders için ilgili issue, belirti, kanıtlanmış neden, düzeltme ve
regresyon kontrolünü ekle.

- #7 için yüzey desteği sorgusu başarılı olsa da sunum zincirinin
  kurulumu sürücüde başarısız olabilir. Sonucu denetle, başarısız
  çağrının çıktısını sahiplenme. Aygıt adı ve sürücü ile hatayı kaydet.
  [Ayrı ICD denemeleri](GRAFIK.md) regresyon kontrolüdür.

- #13 ilk karıştırma denemesinde son ses durunca MT_ERROR_IO oluştu.
  miniaudio 0.11.26 başarılı okumada kalan tamponu sessizlikle doldurup
  daha az etkin kare bildirebilir. Başarılı durum kodunu esas al.
  [Regresyon testi](../tests/audio.c) hem oynatmadan önce hem de son
  durdurmadan sonra sessiz PCM bekler.

- #15 menü kodunda NULL tanımı grafik başlıklarından dolaylı gelebiliyordu.
  Grafik kapalı derleme eksik bağımlılığı gösterdi. Kullanılan standart
  tanımın başlığını doğrudan ekle. [Menü testini](../tests/menu.c)
  varsayılan profilde de derle.

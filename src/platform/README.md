# platform · SDL3 denemeleri

[Sürüm](sdl_version.c) ve [pencere](sdl_window.c) örnekleri SDL3'e
doğrudan bağlanır. Çekirdek ve genel motor başlıkları SDL3 gerektirmez.

[SDL 3.4.22](../../third_party/README.md) geliştirme paketinin CMake
yapılandırması kurulu olmalı. Depo kökünde çalıştır.

```sh
cmake --preset debug -B build-sdl -DMATHOT_CHECK_SDL=ON
cmake --build build-sdl
ctest --test-dir build-sdl --output-on-failure --no-tests=error
```

Paket bulunamazsa veya sürüm farklıysa yapılandırma durur. Özel kurulumda
ilk komuta `-DSDL3_DIR=...` ile SDL3Config.cmake dizinini ekle.
Paylaşımlı kütüphane çalışma anında erişilebilir olmalı.

`platform.sdl_version` başlık ve çalışma zamanı sürümlerini karşılaştırır.
Fark varsa iki sayısal değeri yazıp başarısız olur. SDL başlatılmaz,
pencere açılmaz ve bırakılacak kaynak oluşmaz.

## Pencere ömrü

Masaüstünde `./build-sdl/mathot_sdl_window` çalıştır. Örnek 640 × 480
pencere oluşturur. Ana iş parçacığı yeni olay gelene kadar
`SDL_WaitEvent` içinde bekler. Pencerenin kapatma düğmesiyle çıkabilirsin.
Döngü yalnızca kendi penceresine gelen `SDL_EVENT_WINDOW_CLOSE_REQUESTED`
veya uygulama genelindeki `SDL_EVENT_QUIT` ile başarıyla biter.
Pencerenin kenarını sürüklediğinde örnek kendi penceresine gelen
`SDL_EVENT_WINDOW_RESIZED` olayındaki genişliği ve yüksekliği terminale
yazar. Değerler SDL pencere koordinatlarıyla ölçülür. Yüksek piksel
yoğunluğunda çizim yüzeyinin piksel sayısı farklı olabilir.

Örnek pencerenin ve SDL'nin sahibidir. Başlatma, pencere oluşturma veya
olay işleme başarısız olursa SDL hata metnini yazıp hata koduyla çıkar.
Oluşturduğu pencereyi yok eder. Başlatmayı denediği her yolda `SDL_Quit`
çağırır ve `SDL_WasInit(0)` ile etkin alt sistem kalmadığını doğrular.

## Otomatik pencere testleri

İlk üç test `dummy` sürücüsüyle aynı olay döngüsünü çalıştırır ve gelen
kapatma olayının türünü doğrular. Her testin zaman sınırı 10 saniyedir.

- `platform.sdl_window` (`--test-close`) pencereye kapatma isteği gönderir.
- `platform.sdl_quit` (`--test-quit`) önce farklı bir pencere kimliğine
  kapatma isteği, ardından uygulamaya çıkış isteği gönderir.
- `platform.sdl_resize` (`--test-resize`) yeniden boyutlandırma bayrağını
  denetler ve `SDL_SetWindowSize` ile 800 × 600 ister. İstenen boyutu
  SDL olayında gördükten sonra kapatma isteği gönderir.
- `platform.sdl_init_failure` bulunmayan bir video sürücüsü seçer.
  Başlatma hatasını, kapanış mesajını ve 1 çıkış kodunu birlikte denetler.
- `platform.sdl_create_failure` (`--test-create-failure`) video sistemi
  açıldıktan sonra SDL'ye birbiriyle çelişen OpenGL ve Vulkan pencere
  bayrakları verir. SDL pencere oluşturmadan isteği reddeder. Sınama
  grafik bağlamı gerektirmez. [Ortak hata denetimi](../../tests/sdl_failure.cmake)
  hata veren çağrıyı, etkin alt sistem kalmadığını ve çıkış kodunu doğrular.

## Grafik penceresi

`MATHOT_GRAPHICS=ON` ile [pencere API'si](../../include/mathot/window.h)
statik kütüphaneye girer. [Kullanım ve test](../renderer/README.md).
Tek pencereli uygulama ana iş parçacığında pencereyi açar, olayları
okur ve çiziciyi kapattıktan sonra pencereyi bırakır. Modül SDL video
başvurusunu dengeler. Diğer SDL alt sistemlerine sahip değildir.
Boyut isteği pencere birimi, MT_EVENT_RESIZE sonucu piksel cinsindendir.
Tuş damgaları ve mt_time_ns aynı SDL zaman tabanını kullanır.

## Tek kuyruğa bağlı tuş tekrarları

`mt_window_poll` otomatik tekrarı süzer. Okları basılı tutarak menüde
ilerlemek isteyen uygulama aynı döngüde `mt_window_poll_with_repeat`
kullanabilir. `MtEvent` yapısı ve tuş kodları değişmez. Tekrar damgası
SDL'den gelir, motor kendi zamanlayıcısıyla tekrar üretmez.

```c
MtEvent event;
bool repeated;
while (mt_window_poll_with_repeat(window, &event, &repeated)) {
  if (repeated) {
    /* Yalnız tekrarlanması istenen eylemi işle. */
    continue;
  }
  /* Normal tuş, boyut ve kapatma olaylarını burada işle. */
}
```

Tekrar adresi NULL ise eski süzme davranışı geçerlidir. Uygulama aynı
kuyruğu ayrıca SDL üzerinden okumamalı. Tekrarları [sabit adım](../input/README.md)
kuyruğuna eklemek gerekmez. İlk basışı ve bırakmayı iletmek yeterlidir.

[#25 testi](../../tests/window_repeat.c) gerçek SDL olay kuyruğuna dört
ok, Boşluk ve Enter için ayrı ayrı basış, üç tekrar ve bırakma gönderir.
Olay sayısı varsayılan okuyucuda 12, tekrarlar açıkken 30 oldu. 18 tekrar
zaman damgasıyla ayrıldı. Her tuş 10 ms'lik beş fizik adımında toplam bir
basış üretti. Yabancı pencere, boş tarama kodu, NULL ve kapatma da sınandı.
Bu deneme işletim sisteminin tekrar hızı ayarını ölçmez.

Fedora 45, SDL 3.4.22, GCC Debug 17/17, Release 16/16, Clang ASan ve
UBSan 17/17 geçti. `ctest --test-dir build-sdl -R platform.window_repeat
--repeat until-fail:100` ile Release'te 100 tur geçti. Grafik açık ve
kapalı derlemeler aynı pencere kodunu sınar.

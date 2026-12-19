# debug · Geliştirici konsolu ve Tracy

[Konsol API'si](../../include/mathot/debug.h) yalnız çekirdeğe bağlıdır.
Debug, Development ve Profile derlemelerinde `MATHOT_HAS_DEBUG` tanımlanır.
Release derlemesinde konsol, ekran katmanı ve Tracy istemcisi yoktur.
Tracy varsayılan olarak kapalıdır.

## Komutlar

[Sahne örneğinde](../../examples/scenes.c) F1 ile konsolu açıp kapat.
Enter komutu çalıştırır. Backspace son harfi siler. Esc satırı temizleyip
konsolu kapatır. Düzenleme sırasında oyun eylemleri için yeni basış üretilmez.
Tuş bırakma olayları eşleyiciye gitmeye devam eder.

![Sahne örneğinde FPS, süre, çizim sayısı ve komut geçmişi](../../docs/console.png)

| Komut | Sonuç |
|---|---|
| `fps` | Önceki karenin FPS, ms ve çizim sayacı görünümünü değiştirir. |
| `scene dusk`, `scene night` | Sahneyi seçer. Geçersiz adda hata gösterir ve etkin sahneyi korur. |
| `reload` | Klasör görselini yeniden okur veya yerleşik manzarayı üretir. Yeni GPU dokusu hazır olunca eskisini bırakır. |
| `log` | Son dört kaydı gösterir veya gizler. Konsol açıkken en yeni yanıt her zaman görünür. |

Yalnız bu dört komut işlenir. Uygulama sahne ve yenileme işlemlerini
`MtConsoleActions` ile kaydeder. Adlar 1–63 ASCII harf, rakam, alt çizgi
veya tire içerir. Örnek yalnız iki sabit sahneye sahiptir.
`mt_console_logger` ile alınan [günlük alıcısı](../core/README.md) kendisine
iletilen iletileri 191 bayta kadar kopyalar, en son 16 kaydı tutar.
Varsayılan stderr alıcısı bağımsız kalır. Konsol yalnız oluşturan iş
parçacığında kullanılır. Geri çağrı sırasında komut veya kapatma isteme.

## Kullanım

```c
#ifdef MATHOT_HAS_DEBUG
MtConsole *console = NULL;
MtConsoleActions actions = {app, select_scene, reload_view};
if (mt_console_create(actions, &console) == MT_SUCCESS) {
  mt_console_command(console, "fps");
  mt_console_begin_frame(console, 1000);
  mt_console_end_frame(console, (MtFrameEnd){20001000, 2});
  MtMetrics m = mt_console_metrics(console);
  mt_console_destroy(console);
}
#endif
```

Gerçek döngüde başlangıç ve bitiş aynı artan saatten nanosaniye olarak
alınır. Başlangıçtan büyük bitiş gerekir. Örnekte 20 ms ve 50 FPS elde
edilir. Sunum atlanırsa `mt_console_cancel_frame` ile ölçümü iptal et.
Hatalı bitiş son ölçümü değiştirmez. Uygulama karesinin duvar saati süresi
sürücü beklemesini de içerir. GPU zaman damgası ölçülmez.

## Tekrarlanabilir deneme

[Gereksinimler](../renderer/README.md) ve [Tracy 0.15.1 araçları](../../third_party/README.md)
ile aşağıdaki komutları uygula. Son dört komutu sahne örneği açıkken ayrı
bir terminalde depo kökünden çalıştır. Araçlar aynı sürümde olmalı.

```sh
cmake --preset profile -DMATHOT_FILES=ON -DMATHOT_GRAPHICS=ON -DMATHOT_TRACY=ON
cmake --build build-profile
ctest --test-dir build-profile -R debug.console --output-on-failure
./build-profile/mathot_scenes

tracy-capture -a 127.0.0.1 -o build-profile/scenes.tracy -s 3
tracy-csvexport -F build-profile/scenes.tracy
tracy-csvexport -u -p build-profile/scenes.tracy > build-profile/scenes.csv
python3 scripts/tracy-kontrol.py build-profile/scenes.csv
```

[Kontrol](../../scripts/tracy-kontrol.py) CPU bölgelerini ve üç veri
dizisini arar. Her örnekte FPS × ms yaklaşık 1000 olmalı ve iki çizim
bulunmalıdır. [Birim testi](../../tests/console.c) ölçüm sınırlarını,
geçmişin sarılmasını, kopyalama ve komut hata yollarını sınar.
`MATHOT_GPU_TESTS=ON` ile `example.scenes` gerçek çiziciyi de kullanır.

20 Aralık 2026, Fedora 45 X11, Clang 23.1.6 Profile, RTX 5070 Laptop
Vulkan 1.4.357, 960×540 Dusk sahnesinde kaydedilen 443 ölçümde ortanca
6,959 ms ve 143,69 FPS görüldü. Her karede iki çizim vardı. Bağlantı
sınırlarında kısmi bölgeler olabildiğinden tam CPU bölgesi sayısı 442 idi.
Bu tek deneme performans eşiği belirlemez. Denetleyici, ilk çizim sayısı
üçe değiştirilen CSV'yi reddetti.

X11 üzerinde `reload` sonrasında örnek piksel kırmızı (253,0,0),
bozuk PNG ile aynı kırmızı, geçerli yeşil ile (0,127,0) oldu. RTX 5070
Laptop üzerinde Clang Debug ve Profile 31/31, GCC Release 30/30,
llvmpipe Clang Debug 31/31 geçti. Linux Clang ASan ve UBSan dosya ve
ses profillerinde 14/14 geçti. Tracy açık istenen tek ve çok yapılandırmalı
Release arşivlerinde konsol ve Tracy simgeleri bulunmadı.

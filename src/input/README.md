# input · Eylemler ve sabit adım

[Genel C23 arayüzü](../../include/mathot/input.h) ana iş parçacığında
çalışır. Modül fiziksel tuş kodlarını ve nanosaniye cinsinden zamanları
çağırandan alır. SDL bağımlılığı [örnekte](../../examples/actions.c) kalır.

```c
MtInput *input = NULL;
MtStep step;
if (mt_input_create(10000000, &input) == MT_SUCCESS) {
  if (mt_input_bind(input, 44, 0) == MT_SUCCESS &&
      mt_input_push(input, (MtKeyEvent){1000, 44, true}) == MT_SUCCESS) {
    while (mt_input_step(input, 30000000, &step)) {
      /* Üç adımın yalnızca ilkinde step.actions[0].presses == 1. */
    }
  }
  mt_input_destroy(input);
}
```

## Zaman ve sahiplik

- Uygulama adım aralığını ve eylem numaralarını belirler. Örnek 10 ms
  kullanır. Zamanı aynı başlangıca göre ölç. Her karede önce olayları
  sırayla ekle, sonra aynı toplam süreyle hazır adımları tüket.
- Sınırdaki olay o adıma dahildir. Kuyrukta bekleyen olaylardan daha
  eski bir damga reddedilir. Tamamlanmış adımlar yeniden yürütülmez.
  Geç ulaşmış olay ilk uygun adımda işlenir.
- Basılı tuşun tekrarı ikinci basış sayılmaz. Aynı eylem son tuş
  bırakılana dek etkin kalır. İki ayrı dokunuş tek adımda iki basış
  verebilir. Adım üretilemeyen karede basış silinmez.
- Eşleyici 64 bağ, 32 eylem ve 256 bekleyen olay tutar. Kapasite
  aşımında mevcut veriyi korur, MT_ERROR_OUT_OF_MEMORY verir.
  Çakışan bağ ve geçersiz giriş MT_ERROR_INVALID_ARGUMENT verir.
  Çağıran eşleyiciyi bırakır. Adım ve olaylar değer olarak kopyalanır.

## Doğrulama

`ctest --test-dir build-debug -R input --output-on-failure` iki tuşu,
sıfır ve üç adımı, kuyruk sınırını ve aynı zaman çizelgesinin iki farklı
görüntü hızındaki her adımını karşılaştırır. [Test](../../tests/input.c)

[SDL3 yapılandırmasıyla](../platform/README.md) `./build-sdl/mathot_actions`
çalıştır. Boşluk ve Enter aynı onay sayacını ilerletir. Ekransız
`ctest --test-dir build-sdl -R example.actions --output-on-failure`
iki tuşu SDL kuyruğuna gönderir ve iki onay bekler.

[Pencere tekrar testi](../platform/README.md) otomatik tekrarı tek
okuyucuyla ayırt eder. Basılı bir tuşun yinelenen olayları eşleyiciye
de iletilse bile yeni fizik basışı oluşmaz.

## Tuş bağı yeniden atama (1.44.0 adayı)

`MtKeyBinding`, `MtKeyRebind`, `mt_input_unbind`, `mt_input_rebind` ve
`mt_input_get_bindings` çalışma anında çakışmasız tuş değişimini, basılı
sayaç dengesini ve bağ listesini okumayı sağlar (`D8.25`, `09.03`).
Bellek veya girdi hatasında mevcut bağlar korunur.

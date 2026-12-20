# particles · Sabit kapasiteli 2D parçacık efektleri

[Genel arayüz](../../include/mathot/particles2.h) sabit kapasiteli,
deterministik tohumlu 2D parçacık havuzunu (`MtParticlePool2`), üretim
yayıcısını (`MtEmitter2`) ve bellek/yaşam döngüsü sayaçlarını
(`MtParticleStats`) sağlar. SDL veya GPU gerektirmez.

## Bellek ve yaşam döngüsü

- `mt_particles2_create` tüm kapasiteyi tek seferde ayırır. Kapasite
  dolduğunda yeni istekler `dropped` sayacına yazılır ve ek bellek
  ayrılmaz (`current_bytes == peak_bytes`).
- Aynı tohum ve aynı başlangıç koşulları iki ayrı havuzda birebir aynı
  parçacık konumlarını ve ömürlerini üretir.
- `mt_particles2_destroy` sahne kapanışında tüm belleği serbest bırakır;
  tüm havuzlar bırakıldığında `mt_particles2_live_bytes()` sıfır döndürür.

## Testler

[CTest](../../tests/particles2.c) için `ctest --test-dir build-debug -R
particles --output-on-failure` çalıştır. Deterministik üretimi, hareketi,
ömrün bitişini, kapasite sınırında bellek sabitliğini ve sahne kapanışında
bellek boşaltımını doğrular.

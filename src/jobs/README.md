# jobs · Sınırlı iş kuyruğu

[Genel C23 arayüzü](../../include/mathot/jobs.h) birden fazla üreticinin
işlerini tek bir arka plan işçisinde kabul sırasıyla çalıştırır. Örneğin
bir sahnenin CPU tarafındaki küçük hazırlık işlerini sıraya alabilirsin.
Her kuyruk bir işçi kullanır. İşçi boşta koşul değişkeninde bekler.
Kuyruk SDL, Vulkan, ses veya dosya modülü gerektirmez.
[İş parçacığı kararı](../../docs/kararlar/004-is-kuyrugu.md).

## Kullanım

```c
#include <mathot/mathot.h>

static void prepare(void *context) {
  int *result = context;
  *result = 42;
}

int main(void) {
  MtJobQueue *queue = NULL;
  if (mt_job_queue_create(8, &queue) != MT_SUCCESS)
    return 1;
  int result = 0;
  MtResult accepted = mt_job_queue_submit(queue, prepare, &result);
  if (mt_job_queue_destroy(queue) != MT_SUCCESS)
    return 2;
  return accepted == MT_SUCCESS && result == 42 ? 0 : 3;
}
```

## Kabul ve kapanış

- Kapasite yalnız bekleyen işleri sayar. İşçi çalıştırdığı işi önce
  kuyruktan çıkarır. Dolu kuyruğa gönderim `MT_ERROR_OUT_OF_MEMORY`
  döndürür. Üretici kendi işini saklayıp daha sonra tekrar deneyebilir.
- `mt_job_queue_close` yeni işleri reddeder ve bekleyen işçiyi uyandırır.
  Tekrarlanabilir. Gönderim ve kapatma aynı kilidi kullanır. Kapatmayla
  yarışan bir gönderim başarılıysa iş tam bir kez çalışır. Red durumunda
  işin bağlamı kullanılmaz.
- Önce kuyruğu kapat, dışarıdaki üreticilerin çağrılarını bitirmesini
  bekle, ardından sahibinden bir kez `mt_job_queue_destroy` çağır.
  Tek üreticiysen doğrudan yok edebilirsin. Yok etme son işin dönüşünü
  bekler. Başarıdan sonra kuyruk işaretçisini kullanma.
- İşlev ve bağlam iş bitene kadar geçerli kalmalı. Kuyruk bağlamı serbest
  bırakmaz. Başarılı gönderim dönmeden bile iş çalışabilir. Ortak veriyi
  eşzamanlı okuyacaksan ayrıca eşzamanlama kullan.
- İşlev kilit dışında çalışır. Kendi kuyruğuna iş gönderebilir ve onu
  kapatabilir. Kendi kuyruğunu yok edemez. Geri çağrı normal dönmeli,
  sıradaki işi beklememeli ve ana iş parçacığına ait çizim nesnelerine
  erişmemeli. Zorla iptal, öncelik ve paralel yürütme kapsam dışıdır.

## Doğrulama

[Regresyon testi](../../tests/jobs.c) boş ve dolu kuyruk, geçersiz girdi,
çalışan işten kapanış ve eşzamanlı üreticilerin kabul kayıtlarını denetler.
Colab'da `ctest --test-dir build-debug -j1 -R '^jobs[.]jobs$' --no-tests=error --output-on-failure`
ile çalıştır. [Bağımsız tüketici](../../examples/consumer/main.c)
kurulu pakette aynı yaşam döngüsünü kullanır.

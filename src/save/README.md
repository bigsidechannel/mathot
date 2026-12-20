# save · Sürümlü kayıt ve ayar deposu

[Genel arayüz](../../include/mathot/save.h) tam sayı, sonlu ondalık sayı,
mantıksal değer ve UTF-8 metin alanlarını sürümlü (`mathot-save-v1`) ve
64 bit FNV-1a bütünlük sağlama toplamlı metin dosyasına yazıp okur.
SDL, GPU veya harici kütüphane gerektirmez.

## Bütünlük ve hata davranışı

- Eksik veya açılamayan dosya `MT_ERROR_IO` döndürür.
- Bozuk başlık, desteklenmeyen sürüm, uyuşmayan sağlama toplamı, kesilmiş
  satır veya tür uyuşmazlığı `MT_ERROR_INVALID_ARGUMENT` döndürür ve çıktı
  işaretçisini değiştirmez.
- Metin değerlerindeki ters eğik çizgi ve satır sonları yazarken kaçışlanır,
  okurken birebir geri çözülür.

## Testler

[CTest](../../tests/save_gamepad.c) için `ctest --test-dir build-debug -R
save_gamepad --output-on-failure` çalıştır. Kayıt/ayar gidiş-dönüşünü,
eksik/bozuk veriyi ve oyun kumandasının klavye ile birlikte çalışmasını
doğrular.

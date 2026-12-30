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

## Sürüm göçü ve atomik kayıt (1.44.0 adayı)

- `mt_save_write_versioned` seçilen biçim sürümü (`1..1000000`) ve FNV-1a
  sağlama toplamıyla `.tmp` + yeniden adlandırma üzerinden atomik kayıt yazar.
- `mt_save_read_migrated` gömülü NUL baytını, öncü sıfırlı/aralık dışı sürüm
  başlıklarını ve bozuk sağlama toplamını göç geri çağrısını çalıştırmadan
  reddeder; `min_version <= dosya_sürümü < target_version` ise `migrate`
  çağrılarak nesne hedef sürüme yükseltilir.
- `mt_save_version`, `mt_save_remove` ve `mt_save_equal` şema dönüşümü ve
  bit düzeyinde içerik karşılaştırmasını destekler.

## Testler

[CTest](../../tests/save_gamepad.c) için `ctest --test-dir build-debug -R
save_gamepad --output-on-failure` çalıştır. Kayıt/ayar gidiş-dönüşünü,
eksik/bozuk veriyi, `v1->v2` sürüm göçü davranış eşliğini (`SAVE_MIGRATION_CORE_OK`)
ve oyun kumandasının klavye ile birlikte çalışmasını doğrular.

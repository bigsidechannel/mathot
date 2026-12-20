# editor · Sürümlü proje ve sahne yönetimi

[Genel arayüz](../../include/mathot/editor_project.h) görsel 2D editörün
temel proje oluşturma, taşıma ve yeniden açma katmanını sağlar.
Mevcut 1.x C23 tüketicilerini etkilemez, SDL veya GPU gerektirmez.

## Proje biçimi ve kurallar

- `mt_editor_project_create` boş veya yeni bir klasörde `project.mtproj`,
  `assets/` ve `scenes/` yapısını oluşturur.
- Dolu klasörde mevcut dosyalara dokunmaz ve `MT_ERROR_INVALID_ARGUMENT`
  döndürür.
- `project.mtproj` yalnızca göreli yollar (`scenes/main.mtscene`), sürümlü
  başlık (`mathot-project-v1`) ve 64 bit FNV-1a sağlama toplamı tutar;
  Türkçe karakter ve boşluk içeren yollar başka dizine taşındığında ek
  işlem olmadan açılır.
- Eksik dosya `MT_ERROR_IO`, desteklenmeyen sürüm `MT_ERROR_UNSUPPORTED`,
  bozuk bütünlük veya eksik alan `MT_ERROR_INVALID_ARGUMENT` döndürür.

## Testler

[CTest](../../tests/editor_project.c) için `ctest --test-dir build-debug -R
editor.editor_project --output-on-failure` çalıştır.

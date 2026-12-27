# Doğrudan bağımlılıklar

| Alan | Sorumluluk | Denetim |
|---|---|---|
| include/mathot | C23 genel başlıkları | SDL3, Vulkan ve örnek uygulama başlıklarını dışarı taşıma |
| src/core, src/math, src/editor | Günlük, matematik ve sahne işlemleri | Doğrudan SDL3 ve Vulkan başlığı alma |
| src dışındaki örnekler | Motoru tüketir | Motor örneğe geri bağlanmaz |
| mathot_studio_runtime | Çizim, simülasyon, medya ve ölçüm | Yeni ortak C kaynağını iki programda sınayıp izin listesini güncelle |
| mathot_player | Oyun çalıştırma | Panel, kayıt ve düzenleme deposunu bağlama |
| mathot_editor_app | Düzenleme, giriş ve kayıt | Panellerde renk için tema belirteci kullan |

[Kalite kontrolü](../scripts/kalite-kontrol.py) doğrudan include satırlarını,
kök CMake dosyasındaki açık hedefleri ve seçili panel dosyalarındaki
onaltılık renkleri tarar. Makro genişletmesi, geçişli bağlama veya kurulan
ek CMake dosyalarını çözmez. Kaynak değişiminde derle ve oyuncu eşliğini
ayrıca kontrol et. [Mimari](MIMARI.md) ve [karar kaydı](kararlar/001-depo.md).

## Yeni bilgisayarda

Depo kökünden Python 3.10 veya üstüyle aşağıdakileri çalıştır.
Kişisel beceri kurulumu ve çevrimiçi hesap gerekmez.

```bash
python3 scripts/kalite-kontrol.py --durum
python3 scripts/kalite-kontrol.py
python3 tests/kalite_kontrol.py
```

İlk komut yerel Git bilgisi ve güncel devri okur. İkincisi kaynaklar,
belgeler ve becerileri tarar. Son komut kural ihlallerinin yakalandığını
sınar. GitHub Actions son iki denetimi çalıştırır. [Başlangıç komutu](../komutlar/06-temiz-baslangic.txt)
ile yeni sohbetten görev seçimini ayrıca sınayabilirsin.

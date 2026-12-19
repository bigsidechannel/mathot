# mathot · Yeni oturuma devir

## Yeni modele verilecek mesaj

> mathot deposunda AGENTS.md ve docs/DURUM.md dosyalarını oku. Yerel Git durumunu ve GitHub'daki güncel işi doğrula. Sıradaki açık işten tek bir küçük adımla devam et. Testleri, belgeleri ve GitHub eşitlemesini tamamla.

Bu mesajı mathot kökünde kullan. Bu bilgisayarda dizin `~/Projects/mathot`.
Başka cihazda özel depoya erişimi olan hesapla `git clone https://github.com/bigsidechannel/mathot.git`
çalıştırıp `mathot` dizinini aç. Eski sohbet gerekmez.

## Doğrulanmış durum · 19 Aralık 2026

- [v0.1.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.1.0)
  sürüm commit'i `ab6a13c`. [İlk kilometre taşı](https://github.com/bigsidechannel/mathot/milestone/1)
  kapalı. #1 statik kütüphane, #2 günlükleme ve #3 platform testleri tamamlandı.
- [Genel C23 API](../src/core/README.md) sürüm, MtResult ve günlükleme sunar.
  [Sekiz kontrol](https://github.com/bigsidechannel/mathot/actions/runs/50495887452)
  geçti. Linux GCC ve Windows Clang Debug/Release doğrulandı. ASan ve
  UBSan yalnızca Linux'ta sınandı. [Profil kapsamı](KALITE.md).
- Devir sırasında yarım kod işi, bekleyen çevrimdışı kayıt veya bilinen
  engel yok. 17 motor işinin 3'ü kapalı. Güncel sayıyı GitHub'dan oku.
- [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab) ayrı özel
  depoda. Bu bilgisayarda `~/Projects/codex-work`. Oyun prototipi SDL3,
  Cairo ve Vulkan kullanıyor. mathot henüz oyuna bağlanmadı.

## Sıradaki iş · 0.2.0 kilometre taşı

[mathot #4](https://github.com/bigsidechannel/mathot/issues/4) açık ve
önkoşulu #3 tamamlandı. [SDL 3.4.22 arşivi ve lisansı](../third_party/README.md)
Linux'ta doğrulandı. [Pencere örneği](../src/platform/README.md)
Fedora 45'te Wayland ve X11 ile 640 × 480'den 800 × 600'e geçti.
X11'de pencere yöneticisiyle 820 × 520 ve 700 × 460 boyutları da
sınandı. Örnek iki olayı da bildirdi ve kapatma isteğiyle çıktı.
Vulkan kullanılmadı. Varsayılan Debug 4/4, SDL3 açıkken Debug ve
Clang ASan 9/9 geçti. Bağımsız örnek motor API'sini değiştirmediği
için sürüm 0.1.0 kaldı.

Sıradaki adım video başlatıldıktan sonra pencere oluşturma hatasında
kaynakların bırakıldığını ayrı bir testle doğrulamak. Windows SDL3
doğrulaması bekliyor.
Tüm kabul ölçütleri sağlanmadan #4'ü kapatma. Vulkan #7 kapsamındadır.
Yörünge Lab #4 farklı bir bakım işidir.

## Oturum kontrolü

```sh
git status -sb
git fetch origin --tags
git log -3 --oneline
bash scripts/senkron-kontrol.sh
gh issue view 4 --repo bigsidechannel/mathot --comments
gh issue list --repo bigsidechannel/mathot --state open
```

İş kapanmışsa [yol haritasından](YOL_HARITASI.md) önkoşulları tamamlanan
sonraki işi seç. Erişim yoksa [bekleyenleri](BEKLEYEN.md) kontrol et.
Çalışma başlamadan çekirdeği doğrulamak için depo kökünde

```sh
cmake --preset debug
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure --no-tests=error
```

## Kalıcı kararlar

[Modül sınırları](MIMARI.md), [genel tasarım](TASLAK.md), [grafik](GRAFIK.md),
[ses ve varlıklar](VARLIKLAR.md) ile [geliştirme kuralları](GELISTIRME.md)
onaylanmış yönü gösterir. Uygulanan özellikleri [sürüm geçmişinden](../CHANGELOG.md)
ve koddan doğrula. Kullanıcı mimariyi belirler. Rutin Git işlemlerini model
yürütür. Yeni karar gerektiren veya erişilemeyen bir ihtiyaç varsa açıkça bildir.
Her teslimde bu sayfadaki durumu, yarım işleri ve sıradaki adımı güncelle.

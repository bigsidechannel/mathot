# mathot · Yeni oturuma devir

## Yeni modele verilecek mesaj

> mathot deposunda AGENTS.md ve docs/DURUM.md dosyalarını oku. Yerel Git durumunu ve GitHub'daki güncel işi doğrula. Sıradaki açık işten tek bir küçük adımla devam et. Testleri, belgeleri ve GitHub eşitlemesini tamamla.

Bu mesajı mathot kökünde kullan. Bu bilgisayarda dizin `~/Projects/mathot`.
Başka cihazda özel depoya erişimi olan hesapla `git clone https://github.com/bigsidechannel/mathot.git`
çalıştırıp `mathot` dizinini aç. Eski sohbet gerekmez.

## Doğrulanmış durum · 20 Aralık 2026

- [v0.4.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.4.0)
  `27ff182` ile yayımlandı. #11–#14 ve dördüncü kilometre taşı kapalı.
  [CI](https://github.com/bigsidechannel/mathot/actions/runs/50519950042)
  Linux 11/11, Windows 18/18. [Paket ve görüntü eşitliği](PAK.md).

- [v0.3.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.3.0)
  `a37a493` ile yayımlandı. #7–#10 kapalı. [GPU kanıtları](GRAFIK.md).

- [v0.2.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.2.0)
  `b94ff1b` ile yayımlandı. #4–#6 ve ikinci kilometre taşı kapalı.

- [v0.1.0](https://github.com/bigsidechannel/mathot/releases/tag/v0.1.0)
  sürüm commit'i `ab6a13c`. [İlk kilometre taşı](https://github.com/bigsidechannel/mathot/milestone/1)
  kapalı. #1 statik kütüphane, #2 günlükleme ve #3 platform testleri tamamlandı.
- [Genel C23 API](../src/core/README.md) sürüm, MtResult ve günlükleme sunar.
  [Sekiz kontrol](https://github.com/bigsidechannel/mathot/actions/runs/50495887452)
  geçti. Linux GCC ve Windows Clang Debug/Release doğrulandı. ASan ve
  UBSan yalnızca Linux'ta sınandı. [Profil kapsamı](KALITE.md).
- Açık ve kapalı kayıtları GitHub üzerinden doğrula.
- [Yörünge Lab](https://github.com/bigsidechannel/yorunge-lab) ayrı özel
  depoda. Bu bilgisayarda `~/Projects/codex-work`. Oyun prototipi SDL3,
  Cairo ve Vulkan kullanıyor. mathot henüz oyuna bağlanmadı.

## Sıradaki iş · 0.5.0 kilometre taşı

[#16 Konsol ve Tracy](https://github.com/bigsidechannel/mathot/issues/16)
[Tracy denemesinde](../src/debug/README.md) 443 ölçüm ve kare başına iki
çizim doğrulandı. Hatalı PNG son görüntüyü korudu. Linux grafik profilleri
31/31, Release 30/30 geçti. #14 ve #15 kapalı. İlk CI denemesinin
clang-tidy 18 uyarısı için kontrol karakterleri ve UTF-8 testi eklendi.

Kontroller geçip iş kapandığında [#17](https://github.com/bigsidechannel/mathot/issues/17)
kaydını ve önkoşullarını doğrula. Sonuçları iş yorumlarında takip et.

## Oturum kontrolü

```sh
git status -sb
git fetch origin --tags
git log -3 --oneline
bash scripts/senkron-kontrol.sh
gh issue view 17 --repo bigsidechannel/mathot --comments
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

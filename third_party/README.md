# mathot dış bağımlılıkları

## SDL 3.4.22

[#4](https://github.com/bigsidechannel/mathot/issues/4) için
[resmî sürümün](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22)
kaynak arşivini seçtik. Linux'ta kurulu geliştirme paketi de aynı sürümde.
Planlanan platform modülü SDL3'ü pencere ve olay yönetimi için özel
bağımlılık olarak kullanacak. Çekirdek SDL3 gerektirmiyor. CMake yalnızca
[platform örnekleri](../src/platform/README.md) açıldığında kurulu paketi arar.

### Kaynağı edinme ve doğrulama

Linux'ta depo dışında boş bir dizinde çalıştır. GitHub sürüm kaydındaki
SHA-256 değeri eşleşmezse arşivi kullanma.

```sh
curl -fsSLO https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz &&
echo '60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427  SDL3-3.4.22.tar.gz' | sha256sum -c - &&
tar -xOf SDL3-3.4.22.tar.gz SDL3-3.4.22/LICENSE.txt
```

19 Aralık 2026'da Linux'ta arşiv özeti ve lisans metni doğrulandı.
`pkg-config --modversion sdl3` çıktısı `3.4.22` oldu. SDL kaynaktan derlenmedi.

### Lisans ve atıf

[Zlib lisansı](https://github.com/libsdl-org/SDL/blob/release-3.4.22/LICENSE.txt)
ticari kullanıma izin verir. Kaynağın kökenini doğru belirt, değiştirilmiş
kaynakları açıkça işaretle ve kaynak dağıtımlarında lisans bildirimini
aynen koru. Ürün belgelerinde atıf isteğe bağlıdır.

### Windows geliştirme paketi

CI, aynı sürümün [VC arşivini](https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip)
indirir. SHA-256 değeri
`8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b`.
Çıkarılan `SDL3-3.4.22` altında `cmake` dizinini SDL3_DIR, `lib/x64`
dizinini PATH içinde kullan. Çalıştırma sırasında SDL3.dll gerekir.

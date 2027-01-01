# Mathot Studio ve Player

**Studio** sahne kurduğunuz ve oyunu düzenlediğiniz uygulamadır. **Player** aynı sahneyi düzenleme panelleri olmadan çalıştırır. İkisi de aynı oyun kodunu kullanır. Aşağıdaki menü ve düğme adlarını uygulamada gördüğünüz biçimiyle bulabilirsiniz.

[English guide](../apps/studio/README.md) · [Kurulum](BASLANGIC.md) · [İlk 2D oyununuz](ILK_2D_OYUN.md)

## Proje açma

Studio’yu parametresiz açın. **Project Hub** içinde son projelerden birini seçin veya yeni bir klasörde bir şablon oluşturun. Önizleme kutusunda sahneyi, uyarılarda sürüm ya da SDK uyuşmazlıklarını görebilirsiniz. Daha sonra bu ekrana `Ctrl+Shift+H` ile dönebilirsiniz.

Bir projeyi doğrudan açmak için derlediğiniz Mathot deposunun kökünde şu komutu çalıştırın.

```bash
./build-gpu/mathot-editor my-first-game/project.mtproj
```

![Mathot Studio çalışma alanında sol tarafta nesneler, ortada sahne ve sağda özellikler](editor.png)

## Sahneyi düzenleme

| Yapmak istediğiniz işlem | Kullanacağınız alan veya kısayol |
|---|---|
| Nesne seçmek | Soldaki **Outliner** listesinde veya ortadaki **Viewport** üzerinde nesneye tıklayın. |
| Görüş alanını değiştirmek | Orta tuşla veya `Space` basılıyken sürükleyin. Tekerlekle yakınlaşın. |
| Taşımak, döndürmek veya ölçeklemek | Sırasıyla `W`, `E` veya `R` tuşuna basıp tutamacı sürükleyin. |
| Ad veya konum girmek | Sağdaki **Inspector** panelinde `F2` ile adı, `F3` ile dönüşüm değerlerini düzenleyin. |
| Görsel, ses veya kural seçmek | Alttaki **Content Drawer** panelinde ilgili sekmeyi açın. |
| Geri almak veya yinelemek | `Ctrl+Z` veya `Ctrl+Y` kullanın. |
| Önizlemek veya düzenlemeye dönmek | `F5` ile **Play** kipini açıp kapatın. |
| Kaydetmek | Düzenleme kipinde `Ctrl+S` kullanın. |

Kaydı denemek için bir nesneyi taşıyın, kaydedin ve projeyi yeniden açın. **Play** sırasında oluşan hareketler geçicidir. Başlangıç konumunu değiştirmek için önce önizlemeyi durdurun.

## Komut paleti ve sorun giderme

`Ctrl+K` ile paleti açıp aradığınız sözcüğü yazın. Önüne bir işaret ekleyerek sonuçları daraltabilirsiniz.

| Önek | Arama alanı | Örnek |
|---|---|---|
| `>` | Komutlar | `>Import Map` |
| `@` | Sahne nesneleri ve harita alanları | `@Player` |
| `#` | Varlıklar | `#player.png` |
| `,` | Ayarlar | `,` |
| `?` | Yardım | `?` |

Bir görsel yüklenmiyorsa `Shift+F7` ile **Diagnostics** panelini açın. Soruna gidip `Enter` ile ilgili nesneyi seçin. Eksik görsel bağlantısını `Shift+F3` ile onarın ve projeyi tekrar kaydedin.

## Mathot Script 2.0 ile hata ayıklama

1. `Ctrl+Shift+S` ile **Script Editor** penceresini açın. `Ctrl+S` burada etkin betiği kaydeder.
2. İncelemek istediğiniz satırın kenarına tıklayın veya `F9` ile kesme noktası ekleyin.
3. `F5` ile betiği çalıştırın. Durduğunda **Call Stack** çağrı sırasını, **Locals** yerel değişkenleri gösterir.
4. `F10` ile çağrıyı tek adımda geçin, `F11` ile işleve girin, `Shift+F11` ile çağırana dönün. Derleme hatasında **Console** veya **Diagnostics** satırına tıklayarak ilgili konuma gidin.

Kurallar sekmesinde **+ Script** düğmesi `mathot-rules-v2` tabanlı betik çağrısı kuralı ekler, **-> Script** ise mevcut kuralları tek tıkla `scripts/rules_generated.mt2` dosyası olarak Script Editor içinde açar. Harici düzenleyicide (VS Code, Neovim, Zed, Helix) çalışma alanı tanılaması için `python3 tools/mathot_cli.py lsp`, görsel kuralları Script 2.0’a aktarmak için `python3 tools/mathot_cli.py rules to-script` komutunu kullanabilirsiniz.

C ile çalışıyorsanız [C23 SDK ve VS Code rehberindeki](C23_SDK_VSCODE_TR.md) modül akışını izleyin. ABI v2 modülü yüklüyken bir nesne seçin. Inspector içindeki **Game State** kartında dışa açılan alanları düzenleyebilirsiniz. Bu değerler proje dosyasına yazılmaz.

## LDtk veya Tiled haritası ekleme

1. **Play** kipini durdurun. `.ldtk`, `.tmj` veya `.tsx` dosyasını Studio’ya bırakın ya da `Ctrl+K` ile **Import Map...** komutunu seçin. Bağımlı düzeyleri, karo kümelerini ve PNG dosyalarını ana dosyanın klasörü altında tutun.
2. Haritayı kendi uygulamasında düzenleyip kaydedin. Studio değişiklikleri izler. Dosya eksikse son geçerli harita ekranda kalır. Studio’da boyadığınız karolar ve yerleştirdiğiniz nesneler korunur.
3. `@Lantern coins` gibi bir sorgu yazın. **MAP** satırları nesneyle birlikte özel alanlarını gösterir. `Enter` kamerayı nesneye götürür. Alanları kaynak uygulamada değiştirin.
4. İzlemeyi **Pause Map Watch** ve **Resume Map Watch** ile yönetin. **Remove Imported Map** bağlantıyı kaldırır. **Restore Previous Map** bir önceki sürümü geri getirir ve izlemeyi duraklatır.
5. Sahneyi kaydedin. Yanında oluşan `.mtmap` dosyasını da taşıyın. Player ve `.pak` paketleri gömülü haritayı ve görselleri kullanır. Projeyi yeniden açtıktan sonra izlemeyi sürdürmek için kaynak dosyayı tekrar seçin.

Tiled için dik ızgara ve düzenli bir PNG karo sayfası kullanın. Veriyi JSON dizisi veya Base64 olarak dışa aktarın. Base64 verisinde zlib ve gzip desteklenir. Tek başına açılan TSX, karo sayfası olarak görünür. LDtk düzeylerinde karolar, IntGrid ve nesneler okunur. IntGrid’de sıfır boş hücredir.

Çarpışma katmanına **Walls**, **Collision** veya **Solid** adını verin. Katı şekilleri eksenlere paralel dikdörtgenler olarak hazırlayın. Tiled karo yönü değiştiğinde bağlı dikdörtgenler de döner veya aynalanır. [Biçim sınırları](../src/editor/README.md) ve [kayıt düzeni](kararlar/005-harita-aktarimi.md) ek ayrıntı verir.

## Player ile deneme

Player’a proje klasörünü verin. İlk komut oyunu açar. İkincisi 60 kare çalıştırıp kapanır.

```bash
./build-gpu/mathot-player --project my-first-game
./build-gpu/mathot-player --project my-first-game --smoke-frames 60
```

İkinci komutta `PLAYER_PROJECT_OK` satırını arayın. Görsel veya ses eksikse proje içindeki `assets/` yollarının büyük ve küçük harflerini de kontrol edin. [İlk 2D oyununuz](ILK_2D_OYUN.md) rehberi oyunu başka bir klasöre taşıyıp denemeyi anlatır.

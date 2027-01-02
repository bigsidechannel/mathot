# Mathot ile İlk 2D Oyununuz

Bu rehberde bir platform sahnesi kuracak, temasla puan kazandıracak ve oyunu bağımsız bir klasörden çalıştıracaksınız. [Başlangıç rehberindeki](BASLANGIC.md) Studio ve Player derlemesini tamamlayın. [English guide](FIRST_2D_GAME.md)

## 1. Başlangıç projesi oluşturun

Başlangıç rehberinde `my-first-game` klasörünü oluşturduysanız ikinci adıma geçin. Yeni bir proje açacaksanız depo kökünde şu komutu çalıştırın. `new --list` ile 15 şablonun tamamını görebilirsiniz.

```bash
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

Proje klasöründe şu dosyaları göreceksiniz.

```text
my-first-game/
  project.mtproj          # Sağlama toplamı doğrulanan proje bildirimi
  scenes/main.mtscene     # Oyuncu, zemin, çıkıntı ve hedef içeren başlangıç sahnesi
  assets/                 # Kullanıma hazır PNG sprite'lar
  include/mathot_sdk2d.h  # Tek başlıklı C23 oyun SDK'sı
  src/game_module.c       # İsteğe bağlı C23 sıcak yüklemeli oyun betiği
  .vscode/                # Hazır VS Code görevleri ve clangd ayarları
```

## 2. Projeyi Mathot Studio'da Açın

Görsel düzenleyiciyi proje dosyanızla başlatın.

```bash
# Linux / macOS
./build-gpu/mathot-editor my-first-game/project.mtproj

# Windows (v2.0.0 Apps veya Studio ZIP paketinden)
mathot-editor.exe my-first-game\project.mtproj
```

![Mathot Studio Obsidian Dark çalışma alanı](editor.png)

Studio’nun dört ana alanı vardır.

| Alan | Ne yapar |
|---|---|
| **Outliner (Sol)** | Sahnedeki tüm nesneleri (düğümleri) listeler (`Player`, `Ground`, `Ledge`, `Goal`). |
| **Viewport (Orta)** | Etkileşimli 2D tuval. Orta tuşla sürükleyerek veya `Space + Sürükle` ile kaydırın; fare tekerleğiyle yakınlaştırın. |
| **Inspector (Sağ)** | Seçili düğümün adını, konumunu, dönüşünü, ölçeğini, görünürlüğünü ve sprite varlığını gösterir. |
| **Content Drawer ve Rules (Alt)** | `assets/` klasörüne göz atın, tanıları (`Shift+F7`) inceleyin ve kodsuz oyun kuralları tanımlayın. |

## 3. Sahneyi Düzenleyin

Sahneyi düzenlerken şu kısayolları deneyin.

- **Outliner**'dan bir düğüm seçin veya **Viewport**'ta doğrudan tıklayın.
- Dönüşüm tutamaçlarını değiştirmek için **`W`** (Taşı), **`E`** (Döndür) veya **`R`** (Ölçekle) tuşlarına basın.
- Seçili düğümü yeniden adlandırmak için **`F2`**, dönüşüm alanlarına gitmek için **`F3`** tuşuna basın.
- Herhangi bir değişikliği geri almak veya yinelemek için **`Ctrl+Z`** / **`Ctrl+Y`** kullanın.
- `scenes/main.mtscene` dosyasını kaydetmek için **`Ctrl+S`** tuşuna basın.
- Komut paleti için **`Ctrl+K`**, Project Hub için **`Ctrl+Shift+H`** tuşlarını kullanın.

## 4. Karakteri hareket ettirin ve puan toplayın

`Player` sol tarafta, `Goal` kristali sağ üstte olmalı. Aşağıdaki görüntü yeni platform sahnesinin Player’da açıldığı ilk anı gösterir.

![Zeminde robot ve sandık, üst platformda toplanacak kristal](first-game-start.png)

### Görsel kurallarla, kod yazmadan

1. **Outliner** içinde `Player` nesnesini seçin. Alttaki **Rules** sekmesini açın.
2. **+ Move** düğmesine bir kez tıklayın. Artık yön tuşları veya WASD ile iki eksende hareket edebilirsiniz.
3. **+ Score** düğmesine tıklayın. Kural satırında `Player` ve `Goal` adlarını kontrol edin. Studio, kaynak dışındaki son nesneyi hedef seçer. Başlangıç sahnesinde bu nesne `Goal` olur.
4. **+ Collect** ekleyin. Kristal ilk temasta kaybolur. Bir WAV dosyası eklediyseniz aynı temasta ses çalmak için **+ Audio** da ekleyebilirsiniz.
5. **Ctrl+S** ile kaydedin ve **F5** ile oynayın. Sağ ve yukarı tuşlarıyla kristale yaklaşın. Sayaç `10` olduğunda **F5** ile düzenlemeye dönün. Tekrar oynattığınızda kristal ve ilk konum geri gelir.

### Hazır C23 modülüyle zıplayarak

Bu ikinci yolu kuralları eklemeden yeni bir projede deneyin. İki hareket yöntemini birlikte kullanırsanız ikisi de karakteri hareket ettirir. Bilgisayarda `cc`, `clang` veya `gcc` kurulu olmalıdır.

1. **Systems → C23** içinde **Build & Reload** düğmesine tıklayın. Studio `src/game_module.c` modülünü derler.
2. **F5** ile oynayın. **D** veya sağ okla sandığa doğru ilerleyin. Sandığın yanından geçerken sağ tuşu basılı tutup **Boşluk** ile zıplayın.
3. Üst platformda kristale değdiğinizde sayaç bir kez `10` olur. Hareketi değiştirmek için [C23 SDK rehberini](C23_SDK_VSCODE_TR.md) kullanın.

![Zıplama sonrasında üst platformdaki robot ve 10 puan](first-game-finish.png)

## 5. Bağımsız Çalıştırın ve Oyununuzu Paketleyin

Studio’da kaydettikten sonra depo kökünden bağımsız Player’ı açın.

```bash
./build-gpu/mathot-player --project my-first-game
```

Linux’ta oyunu paketlemek için depo kökünde şu komutu çalıştırın.

```bash
python3 tools/mathot_cli.py package game --target linux --project my-first-game \
  --player build-gpu/mathot-player --editor-data build-gpu/editor-data \
  --name my-first-game --out dist
```

`dist/` klasöründeki `.tar.gz` arşivini boş bir klasöre çıkarın. Oyunun klasörüne geçip `./oyna.sh --smoke-frames 60` çalıştırın. `PLAYER_PROJECT_OK` satırı oyunun yüklenip 60 kare çalıştığını gösterir. Ardından `./oyna.sh` ile oynayın.

Windows için `--target windows`, Windows Player ikilisi ve `--sdl-dll` ile `SDL3.dll` yolunu verin. Oluşan ZIP’in tamamını çıkarın ve `oyna.bat` dosyasını açın.

## 6. Sonraki Adımlar

- **Özel C23 oyun mantığı yazın:** Sıcak yüklemeyle `src/game_module.c` dosyasını düzenlemek için [C23 SDK ve VS Code Rehberi](C23_SDK_VSCODE_TR.md) belgesini izleyin.
- **Tam örnek oyunları inceleyin:** [Star Courier](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/star_courier) (yukarıdan görünüm + WebAssembly), [Sky Jumper](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/sky_jumper) (platformer) ve [Nova Swarm](https://github.com/bigsidechannel/yorunge-lab/tree/main/showcase/nova_swarm) (bullet-hell) Yörünge Lab'da.
- **Tüm C23 API'sini keşfedin:** [`docs/API.md`](API.md) belgesine veya çevrimiçi belge sitesine bakın.

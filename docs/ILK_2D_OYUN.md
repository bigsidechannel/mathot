# Mathot ile İlk 2D Oyununuz

Bu rehberde bir platform sahnesi kuracak, temasla puan kazandıracak ve oyunu bağımsız bir klasörden çalıştıracaksınız. [Başlangıç rehberindeki](BASLANGIC.md) Studio ve Player derlemesini tamamlayın. [English guide](FIRST_2D_GAME.md)

## 1. Başlangıç projesi oluşturun

Başlangıç rehberinde `my-first-game` klasörünü oluşturduysanız ikinci adıma geçin. Yeni bir proje açacaksanız depo kökünde şu komutu çalıştırın. `new --list` ile 15 şablonun tamamını görebilirsiniz.

```bash
python3 tools/mathot_cli.py new platformer my-first-game --name "My First Game"
```

Bu komut eksiksiz bir proje klasörü oluşturur:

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

Görsel editörü proje dosyanızla başlatın:

```bash
# Linux / macOS
./build-gpu/mathot-editor my-first-game/project.mtproj

# Windows (v2.0.0 Apps veya Studio ZIP paketinden)
mathot-editor.exe my-first-game\project.mtproj
```

![Mathot Studio Obsidian Dark çalışma alanı](editor.png)

Studio dört alandan oluşur:

| Alan | Ne yapar |
|---|---|
| **Outliner (Sol)** | Sahnedeki tüm nesneleri (düğümleri) listeler (`Player`, `Ground`, `Ledge`, `Goal`). |
| **Viewport (Orta)** | Etkileşimli 2D tuval. Orta tuşla sürükleyerek veya `Space + Sürükle` ile kaydırın; fare tekerleğiyle yakınlaştırın. |
| **Inspector (Sağ)** | Seçili düğümün adını, konumunu, dönüşünü, ölçeğini, görünürlüğünü ve sprite varlığını gösterir. |
| **Content Drawer ve Rules (Alt)** | `assets/` klasörüne göz atın, tanıları (`Shift+F7`) inceleyin ve kodsuz oyun kuralları tanımlayın. |

## 3. Sahneyi Düzenleyin

Viewport'ta şu temel kısayolları deneyin:

- **Outliner**'dan bir düğüm seçin veya **Viewport**'ta doğrudan tıklayın.
- Dönüşüm tutamaçlarını değiştirmek için **`W`** (Taşı), **`E`** (Döndür) veya **`R`** (Ölçekle) tuşlarına basın.
- Seçili düğümü yeniden adlandırmak için **`F2`**, dönüşüm alanlarına gitmek için **`F3`** tuşuna basın.
- Herhangi bir değişikliği geri almak veya yinelemek için **`Ctrl+Z`** / **`Ctrl+Y`** kullanın.
- `scenes/main.mtscene` dosyasını kaydetmek için **`Ctrl+S`** tuşuna basın.
- Komut paleti için **`Ctrl+K`**, Project Hub için **`Ctrl+Shift+H`** tuşlarını kullanın.

## 4. Oyun Kuralları Ekleyin (Kod Gerekmez)

Oyun davranışını görsel olarak eklemek için alt çekmecedeki **Rules** sekmesini açın:

![Mathot Studio Rules sayacı](editor-kural-sayaci.png)

1. `Player`, `Goal` veya `Crate` nesnesine değdiğinde `+10` puan vermek için **Collide → Score** düğmesine tıklayın.
2. Temas anında ses çalmak için **Collide → Audio** düğmesine tıklayın.
3. Toplanan nesneleri otomatik gizlemek için **Collide → Collect** düğmesine tıklayın.

![Mathot Studio temas puanı kuralı](editor-temas-puani.png)

Studio’da **`F5`** ile oyunu başlatın. Düzenlemeye dönmek için tekrar **`F5`** tuşuna basın. Değişiklikleri **`Ctrl+S`** ile kaydedin.

## 5. Bağımsız Çalıştırın ve Oyununuzu Paketleyin

Sahneniz istediğiniz gibi çalışınca hafif bağımsız Player ile çalıştırın:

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
- **Tam örnek oyunları inceleyin:** [`showcase/star_courier/`](../showcase/star_courier/README.md) (yukarıdan görünüm + WebAssembly), [`showcase/sky_jumper/`](../showcase/sky_jumper/README.md) (platformer) ve [`showcase/nova_swarm/`](../showcase/nova_swarm/README.md) (bullet-hell).
- **Tüm C23 API'sini keşfedin:** [`docs/API.md`](API.md) belgesine veya çevrimiçi belge sitesine bakın.

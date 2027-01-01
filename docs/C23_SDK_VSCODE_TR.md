# C23 oyun SDK’sı ve VS Code

Bir tuşa basıldığında puan ekleyen bir modül yazalım. Studio ile Player, modüle aynı [`mathot_sdk2d.h`](../assets/editor/mathot_sdk2d.h) arayüzünü verir. Bu örnekte yalnızca proje içindeki başlığa ve bir C derleyicisine ihtiyacınız var.

[English guide](C23_SDK_VSCODE.md) · [Başlangıç](BASLANGIC.md) · [Studio ve Player](STUDYO.md)

## 1. Deneme projesi oluşturun

Komutları Mathot deposunun kökünde çalıştırın. Hedef klasör boş olmalıdır.

```bash
python3 tools/mathot_cli.py new topdown my-game
cd my-game
```

VS Code ile `my-game` klasörünü açın. `.vscode/settings.json` ve `compile_flags.txt` dosyaları editöre `include/` klasörünü gösterir. Kod tamamlama için clangd kullanabilirsiniz. `Ctrl+Shift+B` ile **Build Mathot C23 Module** görevini çalıştırabilirsiniz.

## 2. Modülü yazın

Yeni deneme projesindeki `src/game_module.c` dosyasının içeriğini aşağıdaki örnekle değiştirin. Var olan bir proje üzerinde çalışıyorsanız önce kendi kodunuzu saklayın.

```c
#include "mathot_sdk2d.h"
#include <string.h>

static unsigned jumps;

static bool init(void *ctx) {
  const MtSdk2D *sdk = ctx;
  jumps = 0;
  return sdk && sdk->abi_version == MT_SDK2D_ABI_V1;
}

static void step(void *ctx, float dt) {
  (void)dt;
  MtSdk2D *sdk = ctx;
  if (sdk && sdk->input_pressed && sdk->input_pressed(sdk, "Jump")) {
    ++jumps;
    if (sdk->score_add)
      sdk->score_add(sdk, 1);
  }
}

static size_t save(void *ctx, void *data, size_t capacity) {
  (void)ctx;
  if (!data || capacity < sizeof jumps)
    return 0;
  memcpy(data, &jumps, sizeof jumps);
  return sizeof jumps;
}

static bool restore(void *ctx, const void *data, size_t size) {
  if (!ctx || !data || size != sizeof jumps)
    return false;
  memcpy(&jumps, data, size);
  return true;
}

#ifdef _WIN32
__declspec(dllexport)
#endif
const MtHotModuleApi *mathot_hot_module_api(void) {
  static const MtHotModuleApi api = {
      .abi_version = MT_SDK2D_ABI_V1,
      .on_init = init,
      .on_step = step,
      .on_save_state = save,
      .on_restore_state = restore,
  };
  return &api;
}
```

**Boşluk** tuşuna bir kez basınca `Jump` eylemi tetiklenir ve puan bir artar. Tuşu basılı tutmak aynı olayı tekrar oluşturmaz. `jumps` sayacı çalışma sırasında modül değiştirilirse örnek durumun nasıl taşındığını gösterir.

| Geri çağırım | Görevi |
|---|---|
| `on_init` | Başlangıç durumunu kurar ve SDK sürümünü denetler. |
| `on_step` | Her sabit adımda çağrılır. `dt` saniye cinsindendir. |
| `on_save_state` | Değişimden önce durumu verilen alana yazar ve bayt sayısını döndürür. |
| `on_restore_state` | Yeni modülde boyutu denetler ve durumu geri yükler. |

`ctx`, `MtSdk2D *` türündeki çalışma zamanı bağlantısıdır. Oyun değişkenlerini modül içinde saklayın. Kayda işaretçi eklemeyin. Yeniden yükleme için en çok 4096 bayt kullanabilirsiniz.

## 3. Derleyin ve sınayın

Linux’ta proje klasöründen aşağıdaki komutları çalıştırın. GCC 13 gibi derleyiciler C23 kipini `-std=c2x` adıyla tanır. macOS’ta `-shared -fPIC` yerine `-dynamiclib` kullanın ve Player’ın aradığı `game_module.so` adını koruyun.

```bash
mkdir -p scripts
cc -std=c2x -O2 -Wall -Wextra -Werror -shared -fPIC -Iinclude src/game_module.c -o scripts/game_module.so
```

Windows’ta Visual Studio geliştirici komut isteminde çalıştırın.

```bat
if not exist scripts mkdir scripts
cl /std:clatest /O2 /W4 /LD /Iinclude src\game_module.c /Fe:scripts\game_module.dll
```

Linux’ta aşağıdaki komut projeyi 60 kare çalıştırır. Çıktıda `PLAYER_PROJECT_OK` satırını arayın. Tuşu kendiniz denemek için `--smoke-frames 60` kısmını kaldırın.

```bash
../build-gpu/mathot-player --project . --smoke-frames 60
```

## 4. Studio’da yeniden yükleyin

1. **Systems → C23** içinde **Init C23** düğmesini kullanın. Durum satırı kaynak dosyanın yolunu gösterir. Yeni şablonlarda `src/game_module.c` ve `include/mathot_sdk2d.h` kullanılır. Önceden `scripts/game_module.c` varsa öncelik bu dosyadadır. Hiçbir kaynak yoksa Studio bu son yolu oluşturur.
2. **Build & Reload** seçeneğini çalıştırın. Studio `cc`, `clang` veya `gcc` ile derler. Kitaplığı `scripts/` altına yerleştirir. **F5** ile oynarken **Boşluk** tuşuna iki ayrı kez basın. Sayaç `2` olmalıdır.
3. **Watch** seçeneğini açın. Kodda `score_add(sdk, 1)` yerine `score_add(sdk, 5)` yazıp kaydedin. Yeni modül yüklenince bir kez daha **Boşluk** tuşuna basın. Sayaç `7` olur.
4. Derleme, başlangıç veya durum aktarımı başarısız olursa geçerli modül çalışmaya devam eder. Durum biçimini bilerek değiştirdiyseniz **Unload** ile önceki modülü kapatıp yeniden derleyin.

**Unload** modülü kapatır. Yükleme hatasında `scripts/` altındaki kitaplığın adını, `mathot_hot_module_api` girişini, SDK sürümünü ve derleyici çıktısını kontrol edin. Yalnızca güvendiğiniz projelerin yerel modüllerini çalıştırın.

## 5. Başka hangi işlevler var?

| Alan | Örnek işlevler |
|---|---|
| Sahne | `node_find`, `node_get_pos`, `node_set_pos`, `node_set_visible` |
| Girdi | `input_held`, `input_pressed`, `input_released`, `input_axis2d` |
| Karo ve yol bulma | `tile_is_solid`, `nav_step_towards` |
| Kamera ve efektler | `camera_shake`, `camera_follow`, `particles_burst` |
| Ses ve durum | `audio_cue`, `fsm_trigger`, `fsm_state` |
| Arayüz ve puan | `ui_set_text`, `ui_set_value`, `score_add`, `score_get`, `switch_scene`, `log_info` |

Yerleşik eylem adları büyük ve küçük harflere duyarlıdır. Yatay hareket için `MoveLeft` ve `MoveRight`, dikey hareket için `MoveDown` ve `MoveUp` kullanın.

## 6. C23 yenilenirken oyun durumunu koruma

Projenizde güncel [SDK başlığını](../assets/editor/mathot_sdk2d.h) kullanın. Init C23 mevcut dosyaları korur. Özelleştirdiğiniz başlığı güncellemeden önce yedekleyin. Yukarıdaki örnekte jumps bildirimini bu blokla değiştirin ve geri çağrılarda `jumps` yerine `state.jumps` kullanın.

```c
typedef struct { unsigned jumps; float speed; bool enabled; } GameState;
static GameState state;
static const MtSdkFieldDesc fields[] = {
    MT_EXPORT_FIELD(GameState, jumps),
    MT_EXPORT_FIELD(GameState, speed),
    MT_EXPORT_FIELD(GameState, enabled),
};
static const MtSdkStateSchema *schema(void *ctx) {
  (void)ctx;
  static const MtSdkStateSchema layout = {
      .fields = fields, .field_count = sizeof fields / sizeof fields[0],
      .state = &state, .state_size = sizeof state};
  return &layout;
}
```

Modül tablosunda `.abi_version = MT_SDK2D_ABI_V2` ve `.state_schema = schema` kullanın. Eski modüller için `sdk->abi_version` v1 kalır. V2 modülü `sdk->host_abi_version` değerini okuyabilir. Şema ve yazılabilir durum modül ömrü boyunca geçerli olmalı. Başlatmadan önce de aynı şemayı döndürün.

Bir nesne seçip **Inspector → Game State** kartına kaydırın. Sayıya tıklayın, Enter ile uygulayın veya Esc ile vazgeçin. Tab alan değiştirir. Mantıksal değer tıklamayla değişir. Düzenleme yalnızca çalışan oyunun belleğini etkiler. Yenileme sırasında eski modüle ait bekleyen giriş uygulanmaz.

İki modül de şema sunuyorsa önce adayın `on_init` işlevi çalışır. Ad ve tür eşleşirse alanın sırası değişse de değeri korunur. Yeni, yeniden adlandırılmış veya türü değişmiş alanlarda başlangıç değeri kalır. Bildirilmemiş alanlar aktarılmaz. Şema eşleşmesi yapılamadığında varsa eski kaydetme ve geri yükleme yolu kullanılır. Aday reddedildiğinde dış etkiler geri alınamayacağı için başlatma sırasında harici değişiklik yapmayın.

En fazla 256 benzersiz, çakışmayan alan tanımlayın. Adlar büyük küçük harfe duyarlıdır ve en fazla 63 bayttır. 32 bit işaretli veya işaretsiz tamsayı, 32 bit float ve bool desteklenir. İşaretçi eklemeyin. Geçersiz şema etkinleştirilmeden reddedilir. [Yüklenebilir test modüllerini](../tests/studio/reload_fixture.c) inceleyebilirsiniz.

# Etkileşimli Mathot Script 2.0 Oyun Alanı

**Mathot Script 2.0** kodunu doğrudan tarayıcınızda deneyin. Bu sayfa, `MtVm2` sanal makinesinin ve `MtSoft2D` yazılım tuvalinin saf C23 WebAssembly derlemesini kullanır. Hiçbir veri sunucuya gönderilmez; çevrimdışı da çalışır.

[English playground](PLAYGROUND.md) · [Başlangıç](BASLANGIC.md) · [C23 SDK ve VS Code](C23_SDK_VSCODE_TR.md)

## Hızlı ipuçları

- Düzenleyicinin üstünden bir hazır örnek seçip **Çalıştır** düğmesine (veya `Ctrl+Enter`) basın.
- Deterministik VM durumunu kare kare görmek için **Duraklat / Sürdür**, **+1 Kare**, **Anlık Görüntü** ve **Geri Al** düğmelerini kullanın.
- **Korutin ve Geri Alma** örneğinde durum **Olay bekliyor** olduğunda **pulse gönder** düğmesiyle `15` yükünü ileterek akışı sürdürün.
- **Klavye Koşucusu** örneğinde odak düzenleyici dışındayken **Ok tuşları / WASD** ve **Boşluk** tuşlarını ya da ekrandaki yön tuşlarını kullanın.
- Her `while (true)` döngüsünün içine `wait_frames(1);` koyun; böylece kare çiziciye güvenle devredilir.

## Yerleşik konak işlevleri

| İşlev | Görevi |
|---|---|
| `clear(r, g, b)` | `360×240` tuvali verilen RGB rengiyle (`0..255`) temizler. |
| `rect(x, y, w, h, r, g, b)` | Dolu dikdörtgen çizer. |
| `circle(x, y, r, g, b)` | Dolu daire çizer (renk kanalları `0..255`). |
| `glow(x, y, r, g, b)` | Toplamsal (additive) parlama dairesi çizer. |
| `line(x0, y0, x1, y1, r, g, b)` | 1 px çizgi segmenti çizer. |
| `log_int(value)` | Çıktı günlüğüne bir tam sayı satırı ekler. |
| `key_x()`, `key_y()` | Yön girdisini döndürür (`-1`, `0`, `1`). |
| `key_action()` | Eylem düğmesi durumunu döndürür (`0` veya `1`). |
| `frame()` | Güncel simülasyon kare sayacını döndürür. |
| `canvas_w()`, `canvas_h()` | Tuval boyutlarını döndürür (`360`, `240`). |

## Dil özeti

```text
enum Mode { Idle = 0, Boost = 5 }
struct Point { x: int; y: int; }
fn clamp(v: int, lo: int, hi: int) -> int {
  if (v < lo) { return lo; }
  if (v > hi) { return hi; }
  return v;
}
let samples = array<int, 12>(4);
let speed: fixed = 1.5;
wait_frames(1);
wait_seconds(0.2);
let payload: int = await_event("pulse");
```

## Kum havuzu sınırları

- **Kare başına adım sınırı:** Her devam/kare için `8000` VM komutu (sonsuz döngü `STEP_BUDGET` hatasıyla güvenle durdurulur).
- **Çizim sınırı:** Kare başına `512` çizim çağrısı; koordinat ve renkler otomatik sınırlanır.
- **Dış erişim yok:** Dosya sistemi, ağ ve işletim sistemi süreç yetenekleri kapalıdır.
- **Deterministik geri alma:** **Anlık Görüntü** sağlama toplamlı `MtVm2` durumunu, kare sayacını, günlüğü ve tuvali kaydeder; **Geri Al** bayt bayt eski ana döndürür.

# Interactive Mathot Script 2.0 Playground

Try **Mathot Script 2.0** directly in your browser using a pure C23 WebAssembly build of `MtVm2` and the `MtSoft2D` software framebuffer. Nothing leaves your browser and no server is required.

[Türkçe oyun alanı](OYUN_ALANI.md) · [Getting started](GETTING_STARTED.md) · [C23 SDK and VS Code](C23_SDK_VSCODE.md)

## Quick tips

- Pick a preset above the editor and press **Run** (or `Ctrl+Enter`) to compile and restart from frame `0`.
- Use **Pause / Resume**, **Step +1**, **Snapshot**, and **Rollback** to inspect deterministic VM state frame by frame.
- In the **Coroutine & Rollback** preset, wait until status reads **Waiting for event**, then press **Send pulse** to resume execution with payload `15`.
- Use the on-screen D-pad or hold **Arrow keys / WASD** and **Space** (while focus is outside the editor) to steer the **Keyboard Runner** preset.
- Add `wait_frames(1);` inside every `while (true)` loop so the frame yields cleanly to the renderer.

## Built-in host functions

| Function | Description |
|---|---|
| `clear(r, g, b)` | Clear the `360×240` canvas with an RGB color (`0..255`). |
| `rect(x, y, w, h, r, g, b)` | Draw a filled rectangle. |
| `circle(x, y, radius, r, g, b)` | Draw a filled circle. |
| `glow(x, y, radius, r, g, b)` | Draw an additive radial glow circle. |
| `line(x0, y0, x1, y1, r, g, b)` | Draw a 1 px line segment. |
| `log_int(value)` | Append an integer line to the output log. |
| `key_x()`, `key_y()` | Read directional input (`-1`, `0`, `1`). |
| `key_action()` | Read action button state (`0` or `1`). |
| `frame()` | Read the current simulation frame counter. |
| `canvas_w()`, `canvas_h()` | Read canvas dimensions (`360`, `240`). |

## Language essentials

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

## Sandbox limits

- **Per-frame step budget:** `8000` VM instructions per resume/frame (`STEP_BUDGET` fault stops infinite loops safely).
- **Draw budget:** `512` draw calls per frame; coordinates and colors are clamped automatically.
- **No I/O access:** Filesystem, network, and OS process capabilities are disabled inside the playground.
- **Deterministic rollback:** **Snapshot** captures the checksummed `MtVm2` state, frame counter, log, and framebuffer; **Rollback** restores them byte for byte.

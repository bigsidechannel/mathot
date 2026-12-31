# Mathot Script 2.0 Playground

Pure C23 WebAssembly host for the interactive browser playground on the
bilingual Mathot documentation portal (`playground.html` /
`tr/oyun-alani.html`).

## Architecture

- `playground.h` / `playground.c` — Sandbox host binding `MtVm2` (`script_vm.h`)
  to a `360×240` `MtSoft2D` RGBA8 framebuffer (`soft2d.h`) with 12 typed
  callbacks, bounded per-frame steps (`8000`) and draw calls (`512`), event
  signaling, live variable watch, and deterministic snapshot/rollback.
- `web_main.c` — Thin Emscripten exports (`MathotPlaygroundWasm`) packaged as a
  single self-contained `playground-wasm.js` file so the documentation site
  works online and over `file://`.
- `CMakeLists.txt` — Builds `mathot_playground_core` (static library),
  `playground_wasm` (under Emscripten), and CTest `playground.core`
  (`tests/playground.c`).

Public SDK headers under `include/mathot/` are unchanged.

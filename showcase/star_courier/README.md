# Star Courier — Mathot 2.0 Showcase Game

**Star Courier** is a playable, end-to-end 2D platformer built on Mathot 2.0's pure-C23 engine modules:

- `MtTilemap2` & `mt_collide_aabb2` (2 playable sectors with solid platforms & coyote-time movement)
- `MtParticlePool2` (jump, energy core, hazard, and portal bursts)
- `MtAudioMixer` & `mt_audio_spatial_gains` (2D spatial audio + WebAudio synth output in browser)
- `MtI18n` (live English / Turkish toggle with `L`)
- `MtSave` (versioned high-score persistence) & `MtReplayLog` (deterministic replay hash)

## Controls

- **Move:** `A/D` or `Left/Right`
- **Jump:** `Space`, `W`, or `Up`
- **Start / Confirm:** `Enter` or `Space`
- **Pause:** `P` · **Language (EN/TR):** `L` · **Restart:** `R`

## Build & Package for WebAssembly (Itch.io)

```bash
emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DMATHOT_GRAPHICS=OFF -DMATHOT_FILES=OFF -DMATHOT_AUDIO=OFF \
  -DMATHOT_BUILD_EXAMPLES=OFF -DMATHOT_BUILD_SHOWCASE=ON -DBUILD_TESTING=OFF
cmake --build build-wasm -j1
python3 tools/mathot_cli.py package wasm \
  --build-dir build-wasm/showcase/star_courier --app star_courier --out dist/wasm
```

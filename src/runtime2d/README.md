# `runtime2d`

Pure C23 2D runtime utilities shared across games, `apps/player`, and `apps/studio`:

- **`MtCamera2D`**: smooth target follow, world-bounds clamping, trauma-based screen shake, and world/screen coordinate conversion.
- **`MtFade2D`**: fade-in / fade-out scene transition state.
- **`MtCooldownBank2D`**: compact ability, dash, and invulnerability cooldown timers.
- **`MtFixedLoop2D`**: fixed-timestep accumulator with frame-delta clamping and render interpolation alpha.

Header: `include/mathot/runtime2d.h` · Test: `tests/runtime2d.c`.

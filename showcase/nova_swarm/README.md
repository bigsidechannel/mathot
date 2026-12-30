# Nova Swarm · 2D Bullet-Hell / Arena Survivor Showcase

A deterministic 2D arena bullet-hell showcase exercising Mathot 2.0 core modules
under multi-entity pressure:

- **Spatial Hashing (`spatial2.h`):** allocation-free 2D broad-phase spatial
  grid for hundreds of projectiles and enemies.
- **Autonomous Steering & RNG (`steering.h`, `rng.h`):** deterministic PCG32
  wave spawning and seek-based swarm steering.
- **2D Runtime & Soft2D (`runtime2d.h`, `particles2.h`, `soft2d.h`):**
  cooldowns (fire rate, nova pulse, i-frames), camera shake, burst particles,
  and additive-blended RGBA8 rendering.

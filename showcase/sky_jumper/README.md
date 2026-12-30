# Sky Jumper · 2D Platformer Showcase

A playable 2-level 2D platformer built on Mathot 2.0 core modules:

- **Physics & CCD (`physics2.h`):** swept AABB continuous collision detection,
  one-way cloud platforms (`mt_body2_resolve_oneway`), and layered goal
  triggers (`MtTriggerZone2`).
- **2D Runtime (`runtime2d.h`):** smooth bounded camera follow with trauma
  shake, coyote time, jump buffering, dash cooldowns, and level transitions.
- **Particles & Rendering (`particles2.h`, `soft2d.h`):** jump dust bursts and
  pure C23 RGBA8 software framebuffer rendering.

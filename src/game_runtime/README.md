# game_runtime · Shared 2D Game Runtime (Single Runtime Rule)

This directory holds the single shared 2D game runtime (`mathot_studio_runtime`)
linked by both [apps/studio](../../apps/studio/README.md) (editor preview) and
[apps/player](../../apps/player/player.c) (standalone player).

Core gameplay systems (world, simulation, physics, tile physics, animation,
timeline, 2D lighting, camera, audio mixer, gamepad, game UI, particles, FSM,
save/load, navigation, hot-reload, asset pipeline, pak export) live here instead
of inside `apps/studio/`, ensuring parity between editor play-mode and exported
standalone games.

## Imported scene maps

[`map_runtime.c`](map_runtime.c) owns the immutable map and its uploaded
textures. `MtEditorApp.world_map` borrows the current map. Use
`studio_map_swap` to change both pointers together and advance the collision
revision. A Play session saves the editor's link on its first scene switch
and restores it on Stop. Player loads only the scene's `.mtmap` attachment.

The renderer draws visible tiles in layer order below native paint and nodes.
Each batch holds up to 128 sprites. The same transformed boxes drive body
contacts, the SDK's point queries and Studio's overlay. Grid navigation
samples those boxes at native cell centers. Geometry outside that grid still
participates in collision checks. The dependency watcher, palette actions and
file dialog live in [Studio](../../apps/studio/README.md).

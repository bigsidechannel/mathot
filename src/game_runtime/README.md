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

### Precompiled rule calls

Set `MATHOT_GAME_SCRIPTS` to a directory of distributable Script 2.0 files when
configuring a graphics build. Both Studio and Player embed those sources and
their compiled functions. The shared runtime checks the actual file bytes on
each rule call. An edited file goes through the normal compiler and VM until
a matching build is available. Keep the scripts in the game package.
See the [build example](../script/README.md) and [Player test](../../tests/aot_player.py).

### Asset registry ownership & import metadata

Player scans and Studio scans of older projects update the in-memory registry
without writing `project.meta`. Studio can persist an index for current projects
and explicit asset operations (`studio_import`, `studio_import_with_meta`,
`studio_set_asset_import_meta`, rename, delete). Per-image import preferences
(`profile`, `color_space`, `alpha_mode`, `mip_mode`) are serialized as strict
`import=<asset_id>|<profile>|<color_space>|<alpha_mode>|<mips>` lines inside
`mathot-assets-v1` `project.meta` and mirrored onto `Media.import_meta` across
Studio and standalone `mathot-player` (`--project` and `--pak`). Missing
metadata falls back to `legacy` (`srgb`, `straight`, `off`) with zero disk
writes on open; corrupt `project.meta` files are rejected atomically without
altering the active project or disk state. A successful change of project
directory discards the previous registry and texture previews. A failed open
keeps the active project intact. See the [persistence regression](../../scripts/studyo-kalici.py)
and [asset pipeline regression](../../scripts/studyo-varlik-ileri.py).

### Mixed Pixel Art & Smooth 2D profiles (D16.4 / D16.5)

Shared helpers (`studio_filter_for_import_meta`, `studio_blend_for_import_meta`,
`studio_tint_for_import_meta`) propagate per-asset `MtAssetImportMeta` across
sprites, animated PNG/atlas clips (`sim_anim.c`, `atlas.c`, `world.c`), and
external LDtk/TMJ/TSX map tilesheets (`map_runtime.c`). `Pixel Art` assets
always sample with `MT_FILTER_NEAREST` (`mipLevels = 1`, `maxLod = 0`), while
`Smooth 2D` assets sample with `MT_FILTER_LINEAR`/trilinear and build
mip-aligned edge-padded atlas/tilesheet textures (`pad = 4`, `align = 8`) with
straight-alpha edge color dilation. `Legacy` assets retain backward-compatible
defaults. Updating metadata via `studio_set_asset_import_meta` refreshes live
GPU textures, atlases, and loaded map sheets (`studio_map_refresh_profiles`)
identically in Studio and standalone `mathot-player`. See
[render2d regression](../../scripts/studyo-cizim2d.py).

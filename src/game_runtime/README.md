# game_runtime · Shared 2D Game Runtime (Single Runtime Rule)

This directory holds the single shared 2D game runtime (`mathot_studio_runtime`)
linked by both [apps/studio](../../apps/studio/README.md) (editor preview) and
[apps/player](../../apps/player/player.c) (standalone player).

Core gameplay systems (world, simulation, physics, tile physics, animation,
timeline, 2D lighting, camera, audio mixer, gamepad, game UI, particles, FSM,
save/load, navigation, hot-reload, asset pipeline, pak export) live here instead
of inside `apps/studio/`, ensuring parity between editor play-mode and exported
standalone games.

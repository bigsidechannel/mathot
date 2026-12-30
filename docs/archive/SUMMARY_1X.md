# Mathot 1.x Historical Summary

Mathot 1.0–1.43 established the initial C23 engine modules, Vulkan 1.3 2D sprite renderer, SDL3 desktop studio, asset/atlas pipeline, tilemap editor, animation timeline, audio mixer, and automated regression suites.

In **2.0.0**, the repository was streamlined into a pure 2D engine:
- All legacy 3D modules (`math3`, `physics3`, `scene3`, `render3`, `gltf_mesh`, `cube3d`) were removed.
- Studio and Player moved from `examples/` to `apps/studio/` and `apps/player/`, with tests isolated under `tests/studio/`.
- Large monolithic studio files were decomposed into focused modules, and core 2D runtime utilities (`runtime2d`), deep 2D physics (CCD/raycast/SAT/joints), Mathot Script compiler + host bindings, and the pure C23 `soft2d` renderer were added.
- Full 1.x commit history remains available in Git (`git log --stat`).

# Phase 3 product screenshots (D17.10)

Real Studio frames captured by `tools/product_shots/capture.py`.

| Field | Value |
|---|---|
| Mathot | 2.0.0 |
| Source commit | `02a01da3b48256e328986838e24d2d3d855106b1` |
| UI scale | 1.0 |
| Windows | `1360x824` in `normal/`, `960x660` in `compact/` |
| Empty template | `empty_2d` (catalog index 0, 0 nodes) |
| Sample | Built-in sample scene from the standalone Hub (7 nodes, 1 scene variable, 1 HUD binding) |
| Renderer | llvmpipe (Mesa lavapipe, LLVM 20.1.2, Vulkan 1.4.318) under Xvfb and Openbox |

Validation layers were `VK_LAYER_KHRONOS_validation` and `VK_LAYER_VALIDATE_SYNC=1`.
These frames are not from a physical GPU. The ASan GPU build wrote byte-identical PNGs.
`product-shots.json` records the window, scale, clip count, and SHA-256 of each frame.

Flow: standalone Project Hub, Empty 2D, close project, built-in sample, Systems Variables (`score` = 30), HUD Bindings with live preview `Score 30`.

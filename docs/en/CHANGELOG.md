# Changelog

This page summarizes the changes that affect game projects. See the [complete history in Turkish](../../CHANGELOG.md) for individual test records and earlier releases.

## In development

- Switch between English and Turkish in the documentation. Search stays in the selected language.
- Use `Ctrl+K` in Studio to import LDtk and Tiled maps. Keep the `.mtmap` companion with its scene.
- Generate seeded caves, dungeons, points and tile patterns with [the procedural generation API](../../include/mathot/procgen2d.h).
- Try the project templates, script debugger, command palette and `scene apply` CLI on the development branch.

## Mathot 2.0.0

The core and the editor target 2D games. Studio lives in `apps/studio` and the standalone Player in `apps/player`. They share one runtime. The desktop renderer uses a C23 Vulkan allocator. The WebAssembly showcase uses the software renderer.

### Upgrading from 1.x

1. Check for uses of 3D math, physics, scenes, mesh rendering or glTF. The 2D release removed these APIs.
2. Use the public C23 headers in `include/mathot`. The editor data model belongs to the internal editor target.
3. Replace `physics2_ext.h` and `graphics2_adv.h` with `physics2.h` and `graphics2.h`. Rebuild the application with matching headers and library.
4. Run the [consumer checks](API.md) and test your own scenes in a clean directory before switching projects.

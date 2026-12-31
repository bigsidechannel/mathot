# Engine architecture

A Mathot game starts as a project manifest, scenes and assets. Studio edits this data. Player runs it without the editing panels. Both programs share the same simulation.

## Projects and scenes

[The editor core](../../src/editor/README.md) owns the project format, node graph, undo history and validation. Each node has a persistent identifier. Reordering a node changes its drawing order while references keep the same identifier. A scene can have companion files for rules, tiles, imported maps and other systems.

[Studio](../../apps/studio/README.md) owns selection, panels, diagnostics and file watching. It validates external maps before replacing the current snapshot. Native tiles and imported layers remain separate. The saved `.mtmap` file lets Player render the snapshot without opening the original map editor.

## Simulation

The shared `mathot_studio_runtime` target binds actions to input, advances gameplay, updates animations and renders the game. Starting Play creates a runtime copy of the scene. Stopping Play leaves authoring data in place. Compare a fixed number of frames in both applications to isolate differences.

## Drawing and audio

The desktop renderer uses SDL3 and Vulkan 1.3. The software path writes RGBA8 pixels to a CPU buffer, including for the WebAssembly showcase. The audio modules handle playback, mixing and spatial processing. A dummy audio driver allows repeatable testing without proving audible output.

## Public boundaries

The [engine SDK](API.md) exposes C23 headers and the `mathot::mathot` CMake target. A [gameplay module](../C23_SDK_VSCODE.md) receives a callback table. Studio’s internal headers stay inside the editor and runtime targets. See the [module map](MODULES.md) to find the source for each layer.

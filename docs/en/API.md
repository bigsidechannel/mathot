# C23 API guide

Choose the interface that fits the project. A standalone C application links the **engine library**. A gameplay module built for Studio uses the smaller **[gameplay SDK](../C23_SDK_VSCODE.md)** through callbacks.

## Link the installed library

Install the SDK from a Release build. Set the consumer’s `CMAKE_PREFIX_PATH` to that installation and use the imported target in its `CMakeLists.txt`.

```cmake
find_package(mathot 2.0 CONFIG REQUIRED)
target_link_libraries(my_game PRIVATE mathot::mathot)
```

Use only the public headers under [include/mathot](../../include/mathot/mathot.h). A target’s `MATHOT_HAS_*` definitions report which optional modules are available. The [consumer project](../../examples/consumer/README.md) exercises the installed package with real assets.

## Window, multi-device input, and custom fonts (2.0+)

- **Window & events (`include/mathot/window.h`):** `MtWindowConfig` extends zero-initialized defaults with `fullscreen`, `vsync` (`MtVsyncMode`: `MT_VSYNC_DEFAULT`, `ON`, `OFF`, `MAILBOX`, `ADAPTIVE`), `high_dpi`, `min_width`/`min_height`, and RGBA8 `icon`. `MtEvent` keeps legacy enumerators (`0..5`) frozen and adds mouse move/button/wheel, UTF-8 text input (`mt_window_set_text_input`), and gamepad connect/disconnect/button/axis events; `mt_input_push_window_event()` bridges them directly into `MtInput`.
- **Readable keys & multi-device bindings (`include/mathot/input.h`):** `MtKey` round-trips with USB HID / SDL3 scancodes via `mt_key_from_scancode()` / `mt_key_to_scancode()` (raw `uint32_t` scancode functions remain for backward compatibility and are marked `@deprecated`). `mt_input_bind_action()`, `mt_input_unbind_action()`, `mt_input_rebind_action()`, and `mt_input_list_bindings()` bind keyboard keys (`mt_binding_key`), mouse buttons (`mt_binding_mouse`), gamepad buttons (`mt_binding_gamepad_button`), and thresholded gamepad axes (`mt_binding_gamepad_axis`) to the same action.
- **Custom TrueType fonts & fallback (`include/mathot/ui.h`):** In graphics builds (`MATHOT_HAS_GRAPHICS`), `mt_font_load_file()` and `mt_font_load_memory()` (up to `MT_FONT_MAX_BYTES` = 32 MiB and `MT_FONT_MAX_PIXEL_HEIGHT` = 256 px) validate SFNT tables before loading `.ttf` glyphs, and `mt_font_metrics()`, `mt_font_measure()`, `mt_font_has_glyph()`, `mt_ui_draw_text()`, and `mt_ui_draw_text_wrapped()` render through a shelf-packed glyph cache. Passing `NULL` falls back to the embedded 5×11 font. In headless builds (`MATHOT_GRAPHICS=OFF`), `mt_font_*` calls return `MT_ERROR_UNSUPPORTED` without modifying outputs (`mt_font_has_glyph()` returns `false`); use `mt_ui_text_measure()` / `mt_ui_text_wrap()` for headless layout.

## Versions and migration

Use `mt_version()` to identify the linked build. Rebuild consumers with matching headers and libraries. A static library does not guarantee binary compatibility between releases. Internal Studio types, SDL and the Vulkan backend are outside the public contract.

The 2.0 release focuses on 2D. It removes the earlier 3D APIs and moves editor-only headers into the editor core. Check [migration notes](CHANGELOG.md) before changing a pinned version. The [1.x source compatibility contract](../API.md) covers supported configurations within that series.

## Verify a consumer

In a full Git checkout with file and audio modules enabled, use the Release build directory.

```bash
python3 scripts/tuketici-kontrol.py build-release --cc gcc --migration
```

The check extracts an SDK into a separate directory, rejects stale exact version requests, rebuilds historical 1.x examples, builds and runs the original `v2.0.0` consumer unchanged, runs `tests/compat/abi_compat.c` against the installed package, and compares a set of 1.0.0 result codes. It covers the exercised code paths. Validate your own assets and rendering backend separately.

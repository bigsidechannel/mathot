# C23 API guide

Choose the interface that fits the project. A standalone C application links the **engine library**. A gameplay module built for Studio uses the smaller **[gameplay SDK](../C23_SDK_VSCODE.md)** through callbacks.

## Link the installed library

Install the SDK from a Release build. Set the consumer’s `CMAKE_PREFIX_PATH` to that installation and use the imported target in its `CMakeLists.txt`.

```cmake
find_package(mathot 2.0 CONFIG REQUIRED)
target_link_libraries(my_game PRIVATE mathot::mathot)
```

Use only the public headers under [include/mathot](../../include/mathot/mathot.h). A target’s `MATHOT_HAS_*` definitions report which optional modules are available. The [consumer project](../../examples/consumer/README.md) exercises the installed package with real assets.

## Versions and migration

Use `mt_version()` to identify the linked build. Rebuild consumers with matching headers and libraries. A static library does not guarantee binary compatibility between releases. Internal Studio types, SDL and the Vulkan backend are outside the public contract.

The 2.0 release focuses on 2D. It removes the earlier 3D APIs and moves editor-only headers into the editor core. Check [migration notes](CHANGELOG.md) before changing a pinned version. The [1.x source compatibility contract](../API.md) covers supported configurations within that series.

## Verify a consumer

In a full Git checkout with file and audio modules enabled, use the Release build directory.

```bash
python3 scripts/tuketici-kontrol.py build-release --cc gcc --migration
```

The check extracts an SDK into a separate directory, rejects stale exact version requests, rebuilds historical examples and compares a set of result codes. It covers the exercised code paths. Validate your own assets and rendering backend separately.

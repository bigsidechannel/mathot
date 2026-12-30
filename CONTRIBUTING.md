# Contributing to Mathot

Thank you for your interest in contributing to Mathot.

## Language & Style Policy

- **Public surface (English):** C23 headers/code, CLI subcommands (`tools/mathot_cli.py`), GitHub issue templates, `README.md`, `CONTRIBUTING.md`, `docs/GETTING_STARTED.md`, and commit messages.
- **Internal engineering logs (Turkish):** `docs/DURUM.md`, `docs/DERSLER.md`, `docs/DALGA_KUYRUGU.md`, and historical archives under `docs/archive/`.
- **C23 standard:** Strict ISO C23 (`CMAKE_C_EXTENSIONS=OFF`), formatted with `clang-format-18` (`.clang-format`), and verified with `clang-tidy-18` (`.clang-tidy`).

## Repository Layout

- `src/` & `include/mathot/`: Core 2D engine and headless `src/editor/` library.
- `apps/studio/`: Visual 2D Studio GUI (`mathot-editor`). Must not leak editor-only code into `mathot_studio_runtime` or `mathot-player`.
- `apps/player/`: Standalone game runner (`mathot-player`).
- `tests/` & `tests/studio/`: Core tests and isolated studio test suites.
- `tools/mathot_cli.py`: Single entry point for checks, studio test suites, packaging, and Colab runs.

## Before Opening a Pull Request

1. Run static checks:
   ```bash
   python3 tools/mathot_cli.py check quality
   python3 tools/mathot_cli.py check licenses --repo
   python3 tools/mathot_cli.py atlas --check
   ```
2. Format changed C files with `clang-format-18 -i <files>`.
3. Verify core CPU tests (`debug`, `asan`, `ubsan`) and studio/GPU tests if you touched `apps/studio/` or `src/renderer/`.
4. Update `CHANGELOG.md` and module `README.md` files for user-visible changes.

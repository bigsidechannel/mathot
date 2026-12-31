# CPU tests on Google Colab

Use this workflow to test a commit on a fresh Linux machine. Local changes stay on your machine. The script fetches the verified commit from the public GitHub repository, without mounting Drive.

## Connect the command line

From Linux with Git, Bash and uv, install the CLI if necessary. Complete Google's sign-in flow in your own terminal. Keep authorization codes and account information private.

```bash
uv tool install google-colab-cli==0.8.1
colab version
colab usage
```

## Run a profile

At the repository root, check that the working tree is clean and matches the remote main branch. Choose one profile at a time.

```bash
python3 tools/mathot_cli.py colab debug
```

| Profile | What it checks |
|---|---|
| `debug` | Core build and tests with debug checks |
| `release` | Optimized build |
| `asan` | Invalid memory access |
| `ubsan` | Undefined behavior |

The runner tries Clang 18, Clang, then GCC. It uses one build worker and one test worker. Files and audio are enabled. Graphics are disabled. The log in `build-colab/` should show zero failed tests and a final `MATHOT_CPU_OK` line containing the full commit and profile.

## If a connection drops

Run `colab sessions` before starting a replacement. Stop only a session you know belongs to this run. A missing success line leaves the result unverified. The [Turkish guide](../COLAB.md) also covers the optional virtual display and Vulkan setup for Studio tests.

"""D7.11: tuketici-kontrol.py, colab_cpu.py ve colab.sh regresyonu."""
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from unittest.mock import patch

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
CONSUMER_TOOL = REPO / "scripts" / "tuketici-kontrol.py"
COLAB_CPU = REPO / "scripts" / "colab_cpu.py"
COLAB_SH = REPO / "scripts" / "colab.sh"
NULL_SHA = "0" * 40


def write_exec(path: Path, text: str) -> None:
    path.write_text(text, encoding="utf-8")
    path.chmod(0o755)


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    result: dict[str, bytes] = {}
    for item in sorted(root.rglob("*")):
        rel = item.relative_to(root).as_posix()
        if item.is_symlink():
            result[f"SYM:{rel}"] = os.readlink(item).encode("utf-8", errors="surrogateescape")
        elif item.is_file():
            result[f"FILE:{rel}"] = item.read_bytes()
        elif item.is_dir():
            result[f"DIR:{rel}"] = b""
    return result


def run_expect_fail(
    cmd: list[str],
    label: str,
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    expect_substr: str | None = None,
) -> str:
    res = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, timeout=30)
    combined = res.stdout + res.stderr
    if (
        res.returncode == 0
        or "Hata:" not in combined
        or "Traceback" in combined
        or "SyntaxError" in combined
    ):
        raise AssertionError(
            f"{label} beklenen biçimde reddedilmedi (rc={res.returncode}):\n{combined}"
        )
    if expect_substr is not None and expect_substr not in combined:
        raise AssertionError(
            f"{label} beklenen iletiyi ({expect_substr!r}) içermedi:\n{combined}"
        )
    return combined


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def test_tuketici_kontrol(tmp: Path) -> None:
    mod = load_module("tuketici_kontrol_mod", CONSUMER_TOOL)
    version = "1.43.0"
    syn_root = tmp / "syn_root"
    (syn_root / "tests" / "fixtures").mkdir(parents=True)
    shutil.copytree(REPO / "tests" / "compat", syn_root / "tests" / "compat")
    (syn_root / "tests" / "fixtures" / "sample.txt").write_text("ok\n", encoding="utf-8")
    (syn_root / "VERSION").write_text(f"{version}\n", encoding="utf-8")
    (syn_root / "include" / "mathot").mkdir(parents=True)
    (syn_root / "src" / "core").mkdir(parents=True)

    # Sentetik Git deposu (--require-clean ve --migration için)
    git_env = {
        **os.environ,
        "GIT_AUTHOR_NAME": "Test",
        "GIT_AUTHOR_EMAIL": "test@example.com",
        "GIT_COMMITTER_NAME": "Test",
        "GIT_COMMITTER_EMAIL": "test@example.com",
    }
    subprocess.run(["git", "init", "-q"], cwd=syn_root, check=True, env=git_env)
    subprocess.run(["git", "add", "."], cwd=syn_root, check=True, env=git_env)
    subprocess.run(["git", "commit", "-q", "-m", "init"], cwd=syn_root, check=True, env=git_env)

    syn_build = tmp / "syn_build"
    syn_build.mkdir()
    ext_deps = tmp / "ext_deps_sentinel"
    ext_deps.mkdir()
    (syn_build / "CMakeCache.txt").write_text(
        "CMAKE_PROJECT_NAME:STATIC=mathot\n"
        "MATHOT_GRAPHICS:BOOL=OFF\n"
        "MATHOT_FILES:BOOL=ON\n"
        "MATHOT_AUDIO:BOOL=ON\n"
        f"MATHOT_DEPS_DIR:PATH={ext_deps.as_posix()}\n",
        encoding="utf-8",
    )
    (syn_build / "CPackConfig.cmake").write_text("# cpack config\n", encoding="utf-8")
    archive_name = f"mathot-{version}-Linux-x86_64.tar.gz"
    sentinel_archive = syn_build / archive_name
    sentinel_archive.write_bytes(b"PREV_ARCHIVE_SENTINEL")

    stub_bin = tmp / "consumer_stub_bin"
    stub_bin.mkdir()
    write_exec(stub_bin / "ninja", r"#!/bin/sh" "\nexit 0\n")
    write_exec(stub_bin / "fake-cc", r"#!/bin/sh" "\nexit 0\n")
    write_exec(
        stub_bin / "cpack",
        r"""#!/usr/bin/env -S python3 -S
import io, os, sys, tarfile
from pathlib import Path

args = sys.argv[1:]
out_dir = Path(args[args.index("-B") + 1])
out_dir.mkdir(parents=True, exist_ok=True)
mode = os.environ.get("FAKE_CPACK_MODE", "ok")
if mode == "fail":
    sys.stderr.write("cpack synthetic error\n")
    sys.exit(1)
if mode == "zero":
    sys.exit(0)

version = os.environ["FAKE_VER"]
prefix = f"mathot-{version}-Linux-x86_64"
names = [f"{prefix}.tar.gz"]
if mode == "two":
    names.append(f"{prefix}-extra.tar.gz")

def add_bytes(tf, arcname, data):
    info = tarfile.TarInfo(name=arcname)
    info.size = len(data)
    info.mode = 0o644
    tf.addfile(info, io.BytesIO(data))

for fname in names:
    with tarfile.open(out_dir / fname, "w:gz") as tf:
        if mode == "tar_slip":
            add_bytes(tf, "../evil.txt", b"boom")
        elif mode == "tar_symlink":
            info = tarfile.TarInfo(name=f"{prefix}/link")
            info.type = tarfile.SYMTYPE
            info.linkname = "/etc/hosts"
            tf.addfile(info)
        if mode != "empty_cmake":
            cmake_body = "# clean cmake\n"
            if mode == "leak_root":
                cmake_body = os.environ["FAKE_LEAK_ROOT"] + "\n"
            elif mode == "leak_build":
                cmake_body = os.environ["FAKE_LEAK_BUILD"] + "\n"
            elif mode == "leak_deps":
                cmake_body = "foo/_deps/bar\n"
            elif mode == "leak_ext_deps":
                cmake_body = os.environ["FAKE_LEAK_EXT_DEPS"] + "\n"
            elif mode == "leak_home":
                cmake_body = "set(X /home/alice/secret)\n"
            add_bytes(tf, f"{prefix}/lib/cmake/mathot/mathotConfig.cmake", cmake_body.encode())
            add_bytes(tf, f"{prefix}/lib/cmake/mathot/mathotConfigVersion.cmake", b"# ver\n")
        header_body = "/* clean */\n"
        if mode == "leak_header":
            header_body = f"/* {os.environ['FAKE_LEAK_ROOT']} */\n"
        add_bytes(tf, f"{prefix}/include/mathot/mathot.h", header_body.encode())
        pack_py = (
            "import sys\nfrom pathlib import Path\n"
            "Path(sys.argv[2]).write_bytes(b'PAK')\n"
        )
        add_bytes(tf, f"{prefix}/share/mathot/tools/pack.py", pack_py.encode())
        add_bytes(
            tf,
            f"{prefix}/share/mathot/consumer/CMakeLists.txt",
            f"set(required_version {version})\n".encode(),
        )
        add_bytes(tf, f"{prefix}/share/mathot/consumer/main.c", b"int main(void){return 0;}\n")
""",
    )
    write_exec(
        stub_bin / "cmake",
        r"""#!/usr/bin/env -S python3 -S
import os, re, sys
from pathlib import Path

args = sys.argv[1:]
if "--build" in args:
    bdir = Path(args[args.index("--build") + 1])
    bdir.mkdir(parents=True, exist_ok=True)
    if bdir.name == "result-build":
        for name in ("reference", "current", "legacy_log", "abi_compat"):
            exe = bdir / name
            if name == "abi_compat":
                marker = "ABI_FAIL" if os.environ.get("FAKE_MIG_MODE") == "bad_abi" else "ABI_COMPAT_PHASE25_OK graphics=0"
                exe.write_text(f"#!/bin/sh\necho '{marker}'\n", encoding="utf-8")
                exe.chmod(0o755)
                continue
            codes = [f"case-{i} {i}" for i in range(19)]
            if name == "current" and os.environ.get("FAKE_MIG_MODE") == "wrong_code":
                codes[3] = "case-3 9"
            if os.environ.get("FAKE_MIG_MODE") == "empty_trace":
                codes = []
            exe.write_text("#!/bin/sh\n" + "".join(f"echo '{code}'\n" for code in codes), encoding="utf-8")
            exe.chmod(0o755)
        sys.exit(0)
    exe = bdir / "consumer"
    if os.environ.get("FAKE_CONSUMER_MODE") == "mismatch":
        body = 'echo "mathot 0.0.0"'
    else:
        body = 'echo "mathot $FAKE_VER"\necho audio\necho files'
    exe.write_text(f"#!/bin/sh\n{body}\n", encoding="utf-8")
    exe.chmod(0o755)
    sys.exit(0)

sdir = Path(args[args.index("-S") + 1])
bdir = Path(args[args.index("-B") + 1])
bdir.mkdir(parents=True, exist_ok=True)
text = (sdir / "CMakeLists.txt").read_text(encoding="utf-8")
m = re.search(r"required_version\s+([0-9.]+)", text)
req = m.group(1) if m else None
if req is None:
    m = re.search(r"find_package\(mathot\s+([0-9.]+)", text)
    req = m.group(1) if m else ""
major = os.environ["FAKE_VER"].split(".", 1)[0]
allowed = {os.environ["FAKE_VER"], f"{major}.0"}
if sdir.name == "result-source":
    allowed.add("2.0")
if req == "99.0.0" or req not in allowed:
    if os.environ.get("FAKE_CMAKE_MODE") == "accept_bad_ver":
        sys.exit(0)
    sys.stderr.write(f"mathotConfig.cmake rejected {req}\n")
    sys.exit(1)
sys.exit(0)
""",
    )
    write_exec(stub_bin / "ctest", r"#!/bin/sh" "\nexit 0\n")
    write_exec(
        stub_bin / "git",
        r"""#!/bin/sh
# 47 ayrı tüketicide aynı kısa dosyalar için Python başlatma.
if [ "$1" != show ]; then
    exec "$REAL_GIT" "$@"
fi
case "$2" in
    *:examples/consumer/main.c) echo 'int main(void){return 0;}' ;;
    *:examples/consumer/CMakeLists.txt)
        IFS=,
        for item in $FAKE_MIG_MAP; do
            if [ "${item#*=}" = "${2%%:*}" ]; then
                version=${item%%=*}
                if [ "$FAKE_MIG_MODE" = bad_pin ]; then version=wrong; fi
                printf 'set(required_version %s)\n' "$version"
                exit 0
            fi
        done
        exit 1 ;;
    *.c|*.h)
        if [ "$FAKE_MIG_MODE" = no_history ]; then exit 1; fi
        echo '/* historical fixture */' ;;
    *) exit 1 ;;
esac
""",
    )

    real_git = shutil.which("git")
    assert real_git is not None
    all_mig = {**mod.PREVIOUS_RELEASES, **mod.UNCHANGED_2X_CONSUMERS}
    mig_map = ",".join(f"{k}={v}" for k, v in all_mig.items())
    base_env = {
        **os.environ,
        "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}",
        "REAL_GIT": real_git,
        "FAKE_VER": version,
        "FAKE_LEAK_ROOT": syn_root.resolve().as_posix(),
        "FAKE_LEAK_BUILD": syn_build.resolve().as_posix(),
        "FAKE_LEAK_EXT_DEPS": ext_deps.resolve().as_posix(),
        "FAKE_MIG_MAP": mig_map,
    }

    # Negatif senaryolarda mevcut arşiv ve syn_build bayt bayt korunmalı
    saved_build = snapshot(syn_build)

    bad_invocations: list[tuple[str, list[str], dict[str, str]]] = [
        ("empty build", ["", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("whitespace build", ["   ", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("newline build", ["bad\nbuild", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("missing build", [str(tmp / "no_build"), "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("dev null build", ["/dev/null", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("traversal dev null", ["/tmp/../dev/null", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("proc self build", ["/proc/self", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("repo overlap root", [str(syn_root), "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("repo overlap src", [str(syn_root / "src"), "--cc", "fake-cc", "--root", str(syn_root)], base_env),
        ("empty cc", [str(syn_build), "--cc", "", "--root", str(syn_root)], base_env),
        ("option cc", [str(syn_build), "--cc", "-O2", "--root", str(syn_root)], base_env),
        ("missing cc", [str(syn_build), "--cc", "no_such_compiler_xyz", "--root", str(syn_root)], base_env),
        ("bad config", [str(syn_build), "--cc", "fake-cc", "--config", "Bogus", "--root", str(syn_root)], base_env),
        ("extra arg", [str(syn_build), "extra", "--cc", "fake-cc", "--root", str(syn_root)], base_env),
    ]
    for label, cli_args, env in bad_invocations:
        run_expect_fail([sys.executable, str(CONSUMER_TOOL), *cli_args], f"tuketici {label}", env=env)

    # Normal dosya ve sembolik bağlantı build yolları
    reg_file = tmp / "not_a_dir"
    reg_file.write_bytes(b"KEEP")
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(reg_file), "--cc", "fake-cc", "--root", str(syn_root)],
        "tuketici file build",
        env=base_env,
    )
    if reg_file.read_bytes() != b"KEEP":
        raise AssertionError("tuketici-kontrol normal dosyayı değiştirdi.")

    sym_build = tmp / "sym_build"
    sym_build.symlink_to(syn_build)
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(sym_build), "--cc", "fake-cc", "--root", str(syn_root)],
        "tuketici symlink build",
        env=base_env,
    )

    # cpack ve arşiv hata modları
    cpack_cases: list[tuple[str, str | None]] = [
        ("fail", "cpack başarısız"),
        ("zero", "Beklenen tek CPack arşivi"),
        ("two", "Beklenen tek CPack arşivi"),
        ("tar_slip", "üst dizin kaçışı"),
        ("tar_symlink", "bağlantı"),
        ("empty_cmake", "lib/cmake/mathot"),
        ("leak_root", "Yerel yol sızıntısı"),
        ("leak_build", "Yerel yol sızıntısı"),
        ("leak_deps", "Yerel yol sızıntısı"),
        ("leak_ext_deps", "Yerel yol sızıntısı"),
        ("leak_home", "Yerel yol sızıntısı"),
        ("leak_header", "Yerel yol sızıntısı"),
    ]
    for mode, expected_msg in cpack_cases:
        run_expect_fail(
            [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc", "--root", str(syn_root)],
            f"tuketici cpack {mode}",
            env={**base_env, "FAKE_CPACK_MODE": mode},
            expect_substr=expected_msg,
        )

    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc", "--root", str(syn_root)],
        "tuketici consumer mismatch",
        env={**base_env, "FAKE_CONSUMER_MODE": "mismatch"},
        expect_substr="Beklenen",
    )
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc", "--root", str(syn_root)],
        "tuketici accept bad version",
        env={**base_env, "FAKE_CMAKE_MODE": "accept_bad_ver"},
        expect_substr="Sürüm reddi",
    )
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc", "--migration", "--root", str(syn_root)],
        "tuketici migration bad pin",
        env={**base_env, "FAKE_MIG_MODE": "bad_pin"},
        expect_substr="Beklenmeyen sürüm sabitlemesi",
    )

    for mode, reason in (("wrong_code", "Sonuç kodu değişti"),
                         ("empty_trace", "Eksik sonuç izi"),
                         ("bad_abi", "ABI uyumluluk doğrulaması geçmedi"),
                         ("no_history", "Tam Git geçmişi gerekli")):
        run_expect_fail(
            [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc",
             "--migration", "--root", str(syn_root)],
            f"tuketici migration {mode}",
            env={**base_env, "FAKE_MIG_MODE": mode},
            expect_substr=reason,
        )

    # Hedef arşiv sembolik bağlantı ise reddedilmeli
    sym_dest_build = tmp / "sym_dest_build"
    shutil.copytree(syn_build, sym_dest_build)
    (sym_dest_build / archive_name).unlink()
    (sym_dest_build / archive_name).symlink_to(sentinel_archive)
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(sym_dest_build), "--cc", "fake-cc", "--root", str(syn_root)],
        "tuketici symlink dest archive",
        env=base_env,
        expect_substr="sembolik bağlantı",
    )

    # --require-clean kirli çalışma ağacını reddetmeli
    dirty_root = tmp / "dirty_root"
    shutil.copytree(syn_root, dirty_root)
    (dirty_root / "untracked.txt").write_text("dirty\n", encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc", "--require-clean", "--root", str(dirty_root)],
        "tuketici dirty untracked",
        env=base_env,
        expect_substr="çalışma ağacı kirli",
    )
    (dirty_root / "untracked.txt").unlink()
    (dirty_root / "tests" / "fixtures" / "sample.txt").write_text("modified\n", encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(CONSUMER_TOOL), str(syn_build), "--cc", "fake-cc", "--require-clean", "--root", str(dirty_root)],
        "tuketici dirty modified",
        env=base_env,
        expect_substr="çalışma ağacı kirli",
    )

    # Bozuk CMakeCache / eksik CPackConfig / bozuk VERSION / fixtures symlink
    for label, mutate in (
        ("wrong project", lambda r, b: (b / "CMakeCache.txt").write_text("CMAKE_PROJECT_NAME:STATIC=other\n", encoding="utf-8")),
        ("missing cpack cfg", lambda r, b: (b / "CPackConfig.cmake").unlink()),
        ("symlink cache", lambda r, b: ((b / "CMakeCache.txt").unlink(), (b / "CMakeCache.txt").symlink_to(syn_build / "CMakeCache.txt"))),
        ("bad version", lambda r, b: (r / "VERSION").write_text("../1.0.0\n", encoding="utf-8")),
        ("fixtures symlink", lambda r, b: (r / "tests" / "fixtures" / "bad_link").symlink_to(reg_file)),
    ):
        mr = tmp / f"tmut_r_{label.replace(' ', '_')}"
        mb = tmp / f"tmut_b_{label.replace(' ', '_')}"
        shutil.copytree(syn_root, mr)
        shutil.copytree(syn_build, mb)
        mutate(mr, mb)
        run_expect_fail(
            [sys.executable, str(CONSUMER_TOOL), str(mb), "--cc", "fake-cc", "--root", str(mr)],
            f"tuketici {label}",
            env=base_env,
        )

    if snapshot(syn_build) != saved_build:
        raise AssertionError("Başarısız tüketici doğrulamasından sonra önceki arşiv korunmadı!")

    # Başarılı çalışma ve --migration (47/47 eski sürüm)
    ok = subprocess.run(
        [
            sys.executable, str(CONSUMER_TOOL), str(syn_build),
            "--cc", "fake-cc", "--migration", "--require-clean", "--root", str(syn_root),
        ],
        env=base_env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "Result compatibility 1.0.0 OK (19 cases, legacy_log)" not in ok.stdout:
        raise AssertionError("Eski C23 hata kodu karşılaştırması çalışmadı.")
    if "ABI compatibility Phase 2.5 OK (abi_compat)" not in ok.stdout:
        raise AssertionError("Faz 2.5 ABI uyumluluk doğrulaması çalışmadı.")
    expected_mig_count = len(mod.PREVIOUS_RELEASES) + len(mod.UNCHANGED_2X_CONSUMERS)
    if "99.0.0 reddedildi" not in ok.stdout or ok.stdout.count(f"-> {version} OK") != expected_mig_count:
        raise AssertionError(f"Beklenmeyen tüketici çıktısı:\n{ok.stdout}")
    if sentinel_archive.read_bytes() == b"PREV_ARCHIVE_SENTINEL":
        raise AssertionError("Başarılı çalıştırma arşivi atomik olarak güncellemedi.")

    # Aynı 2.0.0 sürümünde eski 2.0.0 tüketicisi tek bayt değişmeden derlenmeli
    syn_root_20 = tmp / "syn_root_20"
    shutil.copytree(syn_root, syn_root_20)
    (syn_root_20 / "VERSION").write_text("2.0.0\n", encoding="utf-8")
    subprocess.run(["git", "add", "VERSION"], cwd=syn_root_20, check=True, env=git_env)
    subprocess.run(["git", "commit", "-q", "-m", "v2"], cwd=syn_root_20, check=True, env=git_env)
    syn_build_20 = tmp / "syn_build_20"
    shutil.copytree(syn_build, syn_build_20)
    ok20 = subprocess.run(
        [
            sys.executable, str(CONSUMER_TOOL), str(syn_build_20),
            "--cc", "fake-cc", "--migration", "--require-clean", "--root", str(syn_root_20),
        ],
        env={**base_env, "FAKE_VER": "2.0.0", "FAKE_LEAK_ROOT": syn_root_20.resolve().as_posix(),
             "FAKE_LEAK_BUILD": syn_build_20.resolve().as_posix()},
        capture_output=True, text=True, check=True, timeout=30,
    )
    if "Unchanged 2.0.0 consumer OK" not in ok20.stdout:
        raise AssertionError(f"Değişmeden 2.0.0 tüketici doğrulaması geçmedi:\n{ok20.stdout}")


def test_colab_cpu(tmp: Path) -> None:
    mod = load_module("colab_cpu_mod", COLAB_CPU)

    # find_compiler önceliği ve derleyicisiz ortam reddi
    for available in (["gcc"], ["clang", "gcc"], ["clang-18", "clang", "gcc"]):
        with patch("shutil.which", side_effect=lambda n, av=available: n if n in av else None):
            assert mod.find_compiler() == available[0]
    with patch("shutil.which", return_value=None):
        try:
            mod.find_compiler()
        except RuntimeError:
            pass
        else:
            raise AssertionError("Derleyicisiz ortam reddedilmedi")

    # Gerçek yerel Git deposu ile çevrimdışı uçtan uca sınama
    local_repo = tmp / "colab_local_repo"
    local_repo.mkdir()
    (local_repo / "CMakeLists.txt").write_text("# dummy\n", encoding="utf-8")
    git_env = {
        **os.environ,
        "GIT_AUTHOR_NAME": "Test",
        "GIT_AUTHOR_EMAIL": "test@example.com",
        "GIT_COMMITTER_NAME": "Test",
        "GIT_COMMITTER_EMAIL": "test@example.com",
    }
    subprocess.run(["git", "init", "-q"], cwd=local_repo, check=True, env=git_env)
    subprocess.run(["git", "add", "."], cwd=local_repo, check=True, env=git_env)
    subprocess.run(["git", "commit", "-q", "-m", "seed"], cwd=local_repo, check=True, env=git_env)
    rev_sha = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=local_repo, text=True).strip()

    stub_bin = tmp / "colab_cpu_stubs"
    stub_bin.mkdir()
    write_exec(stub_bin / "gcc", r"#!/bin/sh" "\necho 'gcc stub 14.0'\n")
    write_exec(stub_bin / "ninja", r"#!/bin/sh" "\nexit 0\n")
    write_exec(stub_bin / "ctest", r"#!/bin/sh" "\nexit 0\n")
    write_exec(
        stub_bin / "cmake",
        r"""#!/usr/bin/env python3
import os, sys
if sys.argv[1:] == ["-E", "capabilities"]:
    if os.environ.get("FAKE_BAD_CMAKE_JSON") == "1":
        print("NOT_JSON{{{")
        sys.exit(0)
    print('{"version":{"major":3,"minor":30}}')
    sys.exit(0)
sys.exit(0)
""",
    )
    stub_env = {**os.environ, "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}"}

    ok = subprocess.run(
        [sys.executable, str(COLAB_CPU), "--repo", str(local_repo), rev_sha, "debug"],
        env=stub_env, capture_output=True, text=True, check=True, timeout=30,
    )
    if f"MATHOT_CPU_OK {rev_sha} debug" not in ok.stdout.splitlines():
        raise AssertionError(f"Beklenmeyen colab_cpu çıktısı:\n{ok.stdout}")

    # Bozuk cmake JSON çıktısında çevrimdışı sahte pip modülüyle deterministik fallback doğrulaması
    fake_pypkg = tmp / "fake_pypkg"
    (fake_pypkg / "pip").mkdir(parents=True)
    (fake_pypkg / "pip" / "__init__.py").write_text("", encoding="utf-8")
    (fake_pypkg / "pip" / "__main__.py").write_text(
        r"""import os, sys
from pathlib import Path

args = sys.argv[1:]
target = Path(args[args.index("--target") + 1])
mode = os.environ.get("FAKE_PIP_MODE", "ok")
cmake_bin = target / "cmake" / "data" / "bin" / "cmake"
ctest_bin = target / "cmake" / "data" / "bin" / "ctest"
ninja_bin = target / "bin" / "ninja"
for path in (cmake_bin, ninja_bin) if mode == "missing_ctest" else (cmake_bin, ctest_bin, ninja_bin):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
    path.chmod(0o755)
""",
        encoding="utf-8",
    )
    pip_env_base = {
        **stub_env,
        "FAKE_BAD_CMAKE_JSON": "1",
        "PYTHONPATH": str(fake_pypkg),
    }
    fallback_ok = subprocess.run(
        [sys.executable, str(COLAB_CPU), "--repo", str(local_repo), rev_sha, "debug"],
        env={**pip_env_base, "FAKE_PIP_MODE": "ok"},
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    if f"MATHOT_CPU_OK {rev_sha} debug" not in fallback_ok.stdout.splitlines():
        raise AssertionError(f"Beklenmeyen cmake pip fallback çıktısı:\n{fallback_ok.stdout}")

    run_expect_fail(
        [sys.executable, str(COLAB_CPU), "--repo", str(local_repo), rev_sha, "debug"],
        "colab_cpu pip fallback missing ctest",
        env={**pip_env_base, "FAKE_PIP_MODE": "missing_ctest"},
        expect_substr="Kurulan araç eksik",
    )

    # Geçersiz revision, preset ve --repo yolları
    for label, cli_args in (
        ("empty rev", ["", "debug"]),
        ("short rev", ["abcdef", "debug"]),
        ("upper rev", ["A" * 40, "debug"]),
        ("non-hex rev", ["g" * 40, "debug"]),
        ("option rev", ["--" + "a" * 38, "debug"]),
        ("null rev", [NULL_SHA, "debug"]),
        ("bad preset", [rev_sha, "gpu"]),
        ("flag repo", ["--repo", "--upload-pack=/bin/sh", rev_sha, "debug"]),
        ("http repo", ["--repo", "http://example.com/repo.git", rev_sha, "debug"]),
        ("ssh repo", ["--repo", "ssh://example.com/repo.git", rev_sha, "debug"]),
        ("git proto repo", ["--repo", "git://example.com/repo.git", rev_sha, "debug"]),
        ("ext repo", ["--repo", "ext::sh -c true", rev_sha, "debug"]),
        ("file proto repo", ["--repo", f"file://{local_repo}", rev_sha, "debug"]),
        ("dev null repo", ["--repo", "/dev/null", rev_sha, "debug"]),
        ("non git dir", ["--repo", str(stub_bin), rev_sha, "debug"]),
        ("wrong sha", ["--repo", str(local_repo), "1" * 40, "debug"]),
    ):
        run_expect_fail([sys.executable, str(COLAB_CPU), *cli_args], f"colab_cpu {label}", env=stub_env)

    # Sembolik bağlantı --repo
    sym_repo = tmp / "sym_repo"
    sym_repo.symlink_to(local_repo)
    run_expect_fail(
        [sys.executable, str(COLAB_CPU), "--repo", str(sym_repo), rev_sha, "debug"],
        "colab_cpu symlink repo",
        env=stub_env,
        expect_substr="sembolik bağlantı",
    )

    # Kirli yerel çalışma ağacı (izlenmeyen ve değiştirilmiş dosya)
    dirty_repo = tmp / "dirty_colab_repo"
    shutil.copytree(local_repo, dirty_repo)
    (dirty_repo / "extra.txt").write_text("dirty\n", encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(COLAB_CPU), "--repo", str(dirty_repo), rev_sha, "debug"],
        "colab_cpu dirty untracked",
        env=stub_env,
        expect_substr="çalışma ağacı kirli",
    )
    (dirty_repo / "extra.txt").unlink()
    (dirty_repo / "CMakeLists.txt").write_text("# modified\n", encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(COLAB_CPU), "--repo", str(dirty_repo), rev_sha, "debug"],
        "colab_cpu dirty modified",
        env=stub_env,
        expect_substr="çalışma ağacı kirli",
    )


def test_colab_sh(tmp: Path) -> None:
    # Mevcut tests/colab.sh regresyonunu koru ve doğrula
    subprocess.run(["bash", str(REPO / "tests" / "colab.sh")], cwd=REPO, check=True, timeout=30)

    ws = tmp / "colab_sh_ws"
    (ws / "scripts").mkdir(parents=True)
    shutil.copy2(COLAB_SH, ws / "scripts" / "colab.sh")
    shutil.copy2(COLAB_CPU, ws / "scripts" / "colab_cpu.py")
    (ws / "scripts" / "colab.sh").chmod(0o755)
    (ws / "build-colab").mkdir()
    prev_default = ws / "build-colab" / "keep.log"
    prev_default.write_text("KEEP_DEFAULT\n", encoding="utf-8")
    custom_log = tmp / "custom_colab.log"
    custom_log.write_text("KEEP_CUSTOM\n", encoding="utf-8")

    stub_bin = tmp / "colab_sh_bin"
    stub_bin.mkdir()
    sha = "0123456789abcdef0123456789abcdef01234567"
    write_exec(
        stub_bin / "git",
        r"""#!/usr/bin/env bash
case "$1" in
    status)
        if [[ -n "${MOCK_STATUS_FAIL:-}" ]]; then exit 1; fi
        echo "${MOCK_DIRTY:-}"
        ;;
    rev-parse)
        echo "${MOCK_SHA:-}"
        ;;
    ls-remote)
        if [[ -n "${MOCK_REMOTE_FAIL:-}" ]]; then exit 1; fi
        printf '%s\trefs/heads/main\n' "${MOCK_REMOTE:-}"
        ;;
    *) exit 1 ;;
esac
""",
    )
    write_exec(
        stub_bin / "colab",
        r"""#!/usr/bin/env bash
if [[ -n "${MOCK_COLAB_MARKER:-}" ]]; then
    echo "$MOCK_COLAB_MARKER"
else
    echo "MATHOT_CPU_OK ${MOCK_SHA} debug"
fi
exit "${MOCK_COLAB_CODE:-0}"
""",
    )
    base_env = {
        **os.environ,
        "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}",
        "MOCK_SHA": sha,
        "MOCK_REMOTE": sha,
    }
    saved_default = snapshot(ws / "build-colab")

    for label, cli_args, env in (
        ("no args", [], base_env),
        ("bad profile", ["gpu"], base_env),
        ("duplicate profile", ["debug", "release"], base_env),
        ("unknown flag", ["--bogus", "debug"], base_env),
        ("empty log", ["--log", "", "debug"], base_env),
        ("newline log", ["--log", "bad\nlog", "debug"], base_env),
        ("dev null log", ["--log", "/dev/null", "debug"], base_env),
        ("traversal dev null log", ["--log", "/tmp/../dev/null", "debug"], base_env),
        ("proc self log", ["--log", "/proc/self", "debug"], base_env),
        ("repo overlap log", ["--log", str(ws / "scripts" / "out.log"), "debug"], base_env),
        ("dir log", ["--log", str(tmp), "debug"], base_env),
        ("dirty tree", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_DIRTY": " M a.c"}),
        ("status fail", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_STATUS_FAIL": "1"}),
        ("null sha", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_SHA": NULL_SHA, "MOCK_REMOTE": NULL_SHA}),
        ("bad sha", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_SHA": "short"}),
        ("remote fail", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_REMOTE_FAIL": "1"}),
        ("remote malformed", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_REMOTE": "not-a-sha"}),
        ("remote mismatch", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_REMOTE": "f" * 40}),
        ("colab fail", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_COLAB_CODE": "1"}),
        ("wrong marker", ["--log", str(custom_log), "debug"], {**base_env, "MOCK_COLAB_MARKER": "WRONG"}),
    ):
        run_expect_fail(["bash", str(ws / "scripts" / "colab.sh"), *cli_args], f"colab.sh {label}", env=env)

    # Sembolik bağlantı günlük dosyası ve sembolik bağlantı colab_cpu.py
    sym_log = tmp / "sym_colab.log"
    sym_log.symlink_to(custom_log)
    run_expect_fail(["bash", str(ws / "scripts" / "colab.sh"), "--log", str(sym_log), "debug"], "colab.sh symlink log", env=base_env)

    saved_runner = (ws / "scripts" / "colab_cpu.py").read_bytes()
    (ws / "scripts" / "colab_cpu.py").unlink()
    run_expect_fail(["bash", str(ws / "scripts" / "colab.sh"), "--log", str(custom_log), "debug"], "colab.sh missing runner", env=base_env)
    (ws / "scripts" / "colab_cpu.py").symlink_to(COLAB_CPU)
    run_expect_fail(["bash", str(ws / "scripts" / "colab.sh"), "--log", str(custom_log), "debug"], "colab.sh symlink runner", env=base_env)
    (ws / "scripts" / "colab_cpu.py").unlink()
    (ws / "scripts" / "colab_cpu.py").write_bytes(saved_runner)

    if custom_log.read_text(encoding="utf-8") != "KEEP_CUSTOM\n":
        raise AssertionError("Başarısız colab.sh sonrasında önceki --log dosyası korunmadı!")
    if snapshot(ws / "build-colab") != saved_default:
        raise AssertionError("Başarısız colab.sh sonrasında build-colab korunmadı!")

    # Başarılı --log ve varsayılan build-colab çalıştırmaları
    subprocess.run(
        ["bash", str(ws / "scripts" / "colab.sh"), "--log", str(custom_log), "debug"],
        env=base_env, capture_output=True, text=True, check=True, timeout=30,
    )
    if custom_log.read_text(encoding="utf-8").strip() != f"MATHOT_CPU_OK {sha} debug":
        raise AssertionError("Başarılı colab.sh --log beklenen içeriği yazmadı.")
    subprocess.run(
        ["bash", str(ws / "scripts" / "colab.sh"), "debug"],
        env=base_env, capture_output=True, text=True, check=True, timeout=30,
    )
    logs = sorted((ws / "build-colab").glob(f"{sha}-debug-*.log"))
    if len(logs) != 1 or logs[0].read_text(encoding="utf-8").strip() != f"MATHOT_CPU_OK {sha} debug":
        raise AssertionError("Başarılı colab.sh varsayılan günlük dosyası üretmedi.")


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str)
        test_tuketici_kontrol(tmp)
        test_colab_cpu(tmp)
        test_colab_sh(tmp)
    print("CONSUMER_COLAB_D711_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

"""Colab veya yerel Linux üzerinde yayımlanmış tek bir Mathot kaydını sına."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

REPO = "https://github.com/bigsidechannel/mathot.git"
NULL_SHA = "0" * 40
HTTPS_URL_RE = re.compile(r"^https://[A-Za-z0-9._~:/?#\[\]@!$&'()*+,;=%-]+$")
BLOCKED_POSIX_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def run(*args, cwd):
    print("+", *args, flush=True)
    with subprocess.Popen(
        args,
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        env=dict(os.environ, GIT_TERMINAL_PROMPT="0"),
    ) as proc:
        for line in proc.stdout:
            print(line, end="", flush=True)
        if proc.wait():
            raise subprocess.CalledProcessError(proc.returncode, args)


def find_compiler():
    for name in ("clang-18", "clang", "gcc"):
        if path := shutil.which(name):
            return path
    raise RuntimeError("Clang veya GCC gerekli. Colab için docs/COLAB.md dosyasına bak.")


def _validate_repo_source(raw_repo: str, git_bin: str) -> str:
    if not isinstance(raw_repo, str) or not raw_repo.strip():
        raise ValueError("Kaynak depo yolu boş veya geçersiz.")
    if raw_repo != raw_repo.strip() or any(ch in raw_repo for ch in ("\x00", "\r", "\n")):
        raise ValueError("Kaynak depo yolu geçersiz boşluk veya denetim karakteri içeriyor.")
    if raw_repo.startswith("-"):
        raise ValueError(f"Kaynak depo yolu seçenek gibi başlayamaz: {raw_repo}")

    if "://" in raw_repo or raw_repo.startswith(("git@", "ext::", "file:")):
        if not HTTPS_URL_RE.fullmatch(raw_repo):
            raise ValueError(f"Yalnız güvenli https:// depo adresleri kabul edilir: {raw_repo}")
        return raw_repo

    repo_path = Path(raw_repo)
    if repo_path.is_symlink() or not repo_path.exists() or not repo_path.is_dir():
        raise ValueError(f"Yerel kaynak depo bulunamadı, klasör değil veya sembolik bağlantı: {raw_repo}")
    resolved = repo_path.resolve()
    if os.name != "nt":
        if raw_repo in ("/", "/dev", "/proc", "/sys") or raw_repo.startswith(("/dev/", "/proc/", "/sys/")):
            raise ValueError(f"Sistem veya aygıt yolu kaynak depo olamaz: {raw_repo}")
        if resolved == Path("/") or any(resolved == r or resolved.is_relative_to(r) for r in BLOCKED_POSIX_ROOTS):
            raise ValueError(f"Sistem veya aygıt yolu kaynak depo olamaz: {raw_repo}")

    env = dict(os.environ, GIT_TERMINAL_PROMPT="0")
    check_git = subprocess.run(
        [git_bin, "rev-parse", "--git-dir"],
        cwd=resolved,
        env=env,
        text=True,
        capture_output=True,
        check=False,
    )
    if check_git.returncode != 0:
        raise ValueError(f"Yerel yol geçerli bir Git deposu değil: {resolved}")

    work_tree = subprocess.run(
        [git_bin, "rev-parse", "--is-inside-work-tree"],
        cwd=resolved,
        env=env,
        text=True,
        capture_output=True,
        check=False,
    )
    if work_tree.returncode == 0 and work_tree.stdout.strip() == "true":
        status = subprocess.run(
            [git_bin, "status", "--porcelain", "--untracked-files=all"],
            cwd=resolved,
            env=env,
            text=True,
            capture_output=True,
            check=False,
        )
        if status.returncode != 0:
            raise ValueError("Kaynak Git çalışma ağacı durumu okunamadı.")
        if status.stdout.strip():
            raise ValueError("Kaynak Git çalışma ağacı kirli; yerel değişiklikler sınanamaz.")
    return resolved.as_posix()


def _probe_cmake(cmake: str | None) -> str | None:
    if not cmake:
        return None
    try:
        output = subprocess.check_output(
            [cmake, "-E", "capabilities"],
            text=True,
            stderr=subprocess.DEVNULL,
        )
        version = json.loads(output)["version"]
        if (int(version["major"]), int(version["minor"])) < (3, 25):
            return None
    except (subprocess.SubprocessError, OSError, ValueError, KeyError, TypeError):
        return None
    ctest = Path(cmake).with_name("ctest")
    if ctest.is_symlink() or not ctest.is_file():
        return None
    return cmake


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("revision")
    parser.add_argument("preset", choices=["debug", "release", "asan", "ubsan"])
    parser.add_argument("--repo", default=REPO)
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[0-9a-f]{40}", args.revision) or args.revision == NULL_SHA:
        parser.error("Git kaydı sıfır olmayan 40 küçük onaltılık karakter olmalı.")

    try:
        git_bin = shutil.which("git")
        if not git_bin:
            raise RuntimeError("git bulunamadı.")
        repo_source = _validate_repo_source(args.repo, git_bin)

        with tempfile.TemporaryDirectory(prefix="mathot-") as tmp:
            root = Path(tmp)
            src = root / "src"
            run(git_bin, "init", "-q", "src", cwd=root)
            run(git_bin, "fetch", "--depth=1", "--no-tags", "--", repo_source, args.revision, cwd=src)
            run(git_bin, "checkout", "--detach", "FETCH_HEAD", cwd=src)

            env = dict(os.environ, GIT_TERMINAL_PROMPT="0")
            head_sha = subprocess.check_output(
                [git_bin, "rev-parse", "HEAD"], cwd=src, text=True, env=env
            ).strip()
            if head_sha != args.revision:
                raise RuntimeError("Git kaydı eşleşmedi.")
            obj_type = subprocess.check_output(
                [git_bin, "cat-file", "-t", "HEAD"], cwd=src, text=True, env=env
            ).strip()
            if obj_type != "commit":
                raise RuntimeError("Alınan Git nesnesi bir commit değil.")
            src_status = subprocess.check_output(
                [git_bin, "status", "--porcelain", "--untracked-files=all"],
                cwd=src,
                text=True,
                env=env,
            ).strip()
            if src_status:
                raise RuntimeError("İndirilen çalışma ağacı temiz değil.")
            cmake_lists = src / "CMakeLists.txt"
            if cmake_lists.is_symlink() or not cmake_lists.is_file() or cmake_lists.stat().st_size <= 0:
                raise RuntimeError("CMakeLists.txt eksik, boş veya sembolik bağlantı.")

            compiler = find_compiler()
            run(compiler, "--version", cwd=src)
            cmake = _probe_cmake(shutil.which("cmake"))
            ninja = shutil.which("ninja")
            if not cmake or not ninja:
                tools = root / "tools"
                run(
                    sys.executable, "-m", "pip", "install", "--target", str(tools),
                    "--only-binary=:all:", "cmake==3.31.6", "ninja==1.11.1.4",
                    cwd=root,
                )
                cmake_path = tools / "cmake/data/bin/cmake"
                ctest_path = cmake_path.with_name("ctest")
                ninja_path = tools / "bin/ninja"
                for tool_path in (cmake_path, ctest_path, ninja_path):
                    if tool_path.is_symlink() or not tool_path.is_file():
                        raise RuntimeError(f"Kurulan araç eksik veya sembolik bağlantı: {tool_path}")
                cmake = str(cmake_path)
                ninja = str(ninja_path)

            build = "build-" + args.preset
            run(
                cmake, "--preset", args.preset, "-DCMAKE_C_COMPILER=" + compiler,
                "-DCMAKE_MAKE_PROGRAM=" + ninja, "-DMATHOT_GRAPHICS=OFF",
                "-DMATHOT_FILES=ON", "-DMATHOT_AUDIO=ON",
                cwd=src,
            )
            run(cmake, "--build", build, "--parallel", "1", cwd=src)
            run(
                str(Path(cmake).with_name("ctest")), "--test-dir", build, "-j", "1",
                "--timeout", "120", "--output-on-failure", "--no-tests=error",
                cwd=src,
            )
    except (ValueError, RuntimeError, OSError, subprocess.SubprocessError) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1

    print("MATHOT_CPU_OK", args.revision, args.preset, flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

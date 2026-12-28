"""Genel API için Türkçe HTML üret ve her işlevin sayfada olduğunu doğrula."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
BLOCKED_SYS_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
PROTECTED_REPO_SUBDIRS = (
    "include", "src", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _require_safe_path_str(raw: Path | str, label: str) -> Path:
    text = os.fspath(raw)
    if not isinstance(text, str) or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    if any(ch in text for ch in ("\x00", "\n", "\r", '"')):
        raise ValueError(f"{label} geçersiz denetim veya tırnak karakteri içeriyor.")
    return Path(text)


def _validate_regular_nonempty_file(path: Path, label: str) -> None:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists() or not path.is_file() or path.stat().st_size <= 0:
        raise ValueError(f"{label} eksik, boş veya normal dosya değil: {path}")


def _is_blocked_system_path(path: Path, raw_text: str) -> bool:
    if raw_text in ("/dev", "/proc", "/sys") or raw_text.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    if path == Path("/"):
        return True
    return any(path == root or path.is_relative_to(root) for root in BLOCKED_SYS_ROOTS)


def build_api_docs(
    output_dir: Path | str = "build-api",
    *,
    root: Path | str | None = None,
) -> tuple[Path, int]:
    out_raw = _require_safe_path_str(output_dir, "Çıktı dizini")
    if out_raw.is_symlink() or (out_raw.exists() and not out_raw.is_dir()):
        raise ValueError(f"Çıktı yolu bir klasör değil veya sembolik bağlantı: {out_raw}")

    if root is None:
        root_path = Path(__file__).resolve().parents[1]
    else:
        root_path = _require_safe_path_str(root, "Kök dizin")
    if root_path.is_symlink() or not root_path.exists() or not root_path.is_dir():
        raise ValueError(f"Kök dizin bulunamadı, klasör değil veya sembolik bağlantı: {root_path}")

    version_file = root_path / "VERSION"
    _validate_regular_nonempty_file(version_file, "VERSION")
    version = version_file.read_text(encoding="utf-8").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    doxyfile = root_path / "Doxyfile"
    _validate_regular_nonempty_file(doxyfile, "Doxyfile")

    inc_dir = root_path / "include" / "mathot"
    if inc_dir.is_symlink() or not inc_dir.exists() or not inc_dir.is_dir():
        raise ValueError(f"include/mathot eksik, klasör değil veya sembolik bağlantı: {inc_dir}")
    for entry in inc_dir.iterdir():
        if entry.is_symlink():
            raise ValueError(f"include/mathot içinde sembolik bağlantı kabul edilmez: {entry}")
    headers = sorted(p for p in inc_dir.glob("*.h") if p.is_file())
    if not headers:
        raise ValueError("include/mathot içinde başlık dosyası bulunamadı.")

    output_resolved = out_raw.resolve()
    root_resolved = root_path.resolve()
    out_posix = output_resolved.as_posix()
    if any(ch in out_posix for ch in ("\n", "\r", '"')):
        raise ValueError("Çözümlenen çıktı yolu Doxyfile için geçersiz karakter içeriyor.")
    if _is_blocked_system_path(output_resolved, str(out_raw)):
        raise ValueError(f"Sistem veya aygıt yolu çıktı olarak kullanılamaz: {out_raw}")
    if output_resolved == root_resolved or any(
        output_resolved == (root_resolved / sub) or output_resolved.is_relative_to(root_resolved / sub)
        for sub in PROTECTED_REPO_SUBDIRS
    ):
        raise ValueError(f"Çıktı dizini depo kaynağıyla çakışıyor: {output_resolved}")

    final_html = output_resolved / "html"
    if final_html.is_symlink() or (final_html.exists() and not final_html.is_dir()):
        raise ValueError(f"Hedef html yolu klasör değil veya sembolik bağlantı: {final_html}")

    doxygen_bin = shutil.which("doxygen")
    if doxygen_bin is None:
        raise ValueError("doxygen bulunamadı.")

    output_resolved.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".api-stage-", dir=output_resolved) as stage_str:
        stage_dir = Path(stage_str)
        config = doxyfile.read_text(encoding="utf-8")
        config += f'\nPROJECT_NUMBER = {version}\nOUTPUT_DIRECTORY = "{stage_dir.as_posix()}"\n'
        res = subprocess.run(
            [doxygen_bin, "-"],
            cwd=root_path,
            input=config,
            text=True,
            capture_output=True,
            check=False,
        )
        if res.returncode != 0:
            detail = (res.stderr or res.stdout).strip()
            raise ValueError(f"doxygen başarısız (kod {res.returncode}): {detail}")

        stage_html = stage_dir / "html"
        if stage_html.is_symlink() or not stage_html.exists() or not stage_html.is_dir():
            raise ValueError("doxygen beklenen html dizinini üretmedi.")
        for entry in stage_html.rglob("*"):
            if entry.is_symlink():
                raise ValueError(f"Üretilen HTML içinde sembolik bağlantı kabul edilmez: {entry}")

        index_page = stage_html / "index.html"
        _validate_regular_nonempty_file(index_page, "html/index.html")
        if version not in index_page.read_text(encoding="utf-8"):
            raise ValueError("HTML sürümü uyuşmuyor.")

        total = 0
        for header in headers:
            escaped = header.stem.replace("_", "__")
            page_path = stage_html / f"{escaped}_8h.html"
            if page_path.is_symlink() or not page_path.exists() or not page_path.is_file():
                raise ValueError(f"Beklenen başlık HTML sayfası eksik: {page_path.name}")
            page_text = page_path.read_text(encoding="utf-8")
            code = re.sub(r"/\*.*?\*/", "", header.read_text(encoding="utf-8"), flags=re.S)
            names = set(re.findall(r"^(?:const\s+)?\w+\s+\**(mt_\w+)\(", code, re.M))
            for name in names:
                if f">{name}<" not in page_text:
                    raise ValueError(f"Eksik API belgesi {name}")
            total += len(names)
        if total == 0:
            raise ValueError("Hiçbir API işlevi doğrulanamadı.")

        backup_html = stage_dir / "prev-html"
        had_prev = final_html.exists()
        if had_prev:
            os.replace(final_html, backup_html)
        try:
            os.replace(stage_html, final_html)
        except Exception:
            if had_prev and backup_html.exists() and not final_html.exists():
                os.replace(backup_html, final_html)
            raise

    index_out = final_html / "index.html"
    print(f"mathot {version} · {total} işlev · {index_out}")
    return index_out, total


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("output", nargs="?", default="build-api")
    parser.add_argument("--root", default=None)
    args = parser.parse_args(argv)
    try:
        build_api_docs(args.output, root=args.root)
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

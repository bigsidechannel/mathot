"""#83: Onaylı kayıt, kişisel veri ayıklama, uyuşmazlık bildirimi, ilk farklı kare/nesne ve gerileme testi üretimi."""
import sys

sys.dont_write_bytecode = True

import argparse
import ast
import errno
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile

VERSION_RE = re.compile(r"^\d+\.\d+\.\d+$")
WIN_RESERVED = frozenset(
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
PROTECTED_REPO_SUBDIRS = (
    "src",
    "include",
    "docs",
    "scripts",
    "tests",
    "examples",
    "tools",
    "cmake",
    "assets",
    "third_party",
    ".git",
)
REQUIRED_HELPER_CALLABLES = (
    "sanitize_bundle",
    "sanitize_text",
    "check_compatibility",
    "find_first_divergence",
    "export_minimal_regression",
)


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str):
        raise ValueError(f"Geçersiz komut argümanı: {message}")


def _require_safe_path_str(raw: Path | str, label: str) -> tuple[Path, str]:
    text = str(raw)
    if not text or not text.strip():
        raise ValueError(f"{label} boş olamaz.")
    if any(ord(ch) < 32 or ord(ch) == 127 for ch in text):
        raise ValueError(f"{label} geçersiz kontrol karakteri içeriyor: {text!r}")
    return Path(text), text


def _is_blocked_system_path(path: Path, raw_text: str) -> bool:
    if raw_text.startswith(("\\\\.\\", "\\\\?\\")):
        return True
    norm = str(path).replace("\\", "/")
    if norm in ("/dev", "/proc", "/sys") or norm.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    for part in norm.split("/"):
        if not part:
            continue
        stem = part.split(".", 1)[0].upper()
        if stem in WIN_RESERVED:
            return True
    return False


def _walk_check_no_symlinks(abs_raw: Path, expect_final_dir: bool, label: str) -> tuple[bool, Path]:
    anchor = Path(abs_raw.anchor) if abs_raw.anchor else Path("/")
    parts = [p for p in abs_raw.parts[1:] if p != ""]
    if not parts:
        st = os.lstat(anchor)
        if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
            raise ValueError(f"{label} kök dizini geçersiz: {abs_raw}")
        return True, anchor.resolve(strict=True)
    cur = anchor
    last_idx = len(parts) - 1
    for idx, part in enumerate(parts):
        if part == ".":
            continue
        if part == "..":
            cur = cur.parent
            continue
        cur = cur / part
        if os.path.lexists(cur):
            st = os.lstat(cur)
            if stat.S_ISLNK(st.st_mode):
                raise ValueError(f"Sembolik bağlantı {label} yolunda kullanılamaz: {cur}")
            is_last = idx == last_idx
            if not is_last or expect_final_dir:
                if not stat.S_ISDIR(st.st_mode):
                    raise ValueError(f"{label} yolu veya üst yolu bir klasör değil: {cur}")
            else:
                if not stat.S_ISREG(st.st_mode):
                    raise ValueError(f"{label} normal bir dosya değil: {cur}")
    existed = os.path.lexists(abs_raw)
    if existed:
        return True, abs_raw.resolve(strict=True)
    parent = abs_raw
    missing: list[str] = []
    while not os.path.lexists(parent):
        if parent == parent.parent:
            raise ValueError(f"Geçersiz {label}: {abs_raw}")
        missing.append(parent.name)
        parent = parent.parent
    resolved = parent.resolve(strict=True)
    for part in reversed(missing):
        resolved = resolved / part
    return False, resolved


def _is_protected_repo_path(resolved: Path, repo_resolved: Path) -> bool:
    if resolved == repo_resolved:
        return True
    for sub in PROTECTED_REPO_SUBDIRS:
        sub_path = repo_resolved / sub
        if resolved == sub_path or resolved.is_relative_to(sub_path):
            return True
    return False


def _is_windows() -> bool:
    return os.name == "nt"


def _fsync_directory(path: Path) -> None:
    if _is_windows():
        return
    try:
        fd = os.open(path, os.O_RDONLY)
    except OSError:
        return
    try:
        os.fsync(fd)
    except OSError as exc:
        if exc.errno not in (errno.EINVAL, errno.EROFS, errno.EBADF):
            raise
    finally:
        os.close(fd)


def _ensure_dir_tracked(abs_raw: Path) -> list[Path]:
    created: list[Path] = []
    missing: list[Path] = []
    cur = abs_raw
    while not os.path.lexists(cur):
        if cur == cur.parent:
            break
        missing.append(cur)
        cur = cur.parent
    for directory in reversed(missing):
        directory.mkdir(exist_ok=False)
        created.append(directory)
    return created


def _cleanup_created_dirs(created: list[Path]) -> None:
    for directory in reversed(created):
        try:
            directory.rmdir()
        except OSError:
            pass


def _validate_regular_file(raw: Path | str, label: str, *, require_nonempty: bool = True) -> Path:
    path_raw, path_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(path_raw, path_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {path_raw}")
    abs_raw = path_raw if path_raw.is_absolute() else (Path.cwd() / path_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, False, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {path_raw}")
    st = os.lstat(abs_raw)
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
        raise ValueError(f"{label} geçerli bir normal dosya değil: {path_raw}")
    if require_nonempty and st.st_size <= 0:
        raise ValueError(f"{label} boş olamaz: {path_raw}")
    if _is_blocked_system_path(resolved, path_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {path_raw}")
    return resolved


def _validate_repo_root(raw: str | None) -> tuple[Path, str]:
    if raw is None:
        root_raw = Path(__file__).resolve().parents[1]
        root_text = str(root_raw)
    else:
        root_raw, root_text = _require_safe_path_str(raw, "Depo kökü")
    if _is_blocked_system_path(root_raw, root_text):
        raise ValueError(f"Sistem veya aygıt yolu depo kökü olamaz: {root_raw}")
    abs_raw = root_raw if root_raw.is_absolute() else (Path.cwd() / root_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, "depo kökü")
    if not existed:
        raise ValueError(f"Depo kökü bulunamadı: {root_raw}")
    if _is_blocked_system_path(resolved, root_text):
        raise ValueError(f"Sistem veya aygıt yolu depo kökü olamaz: {root_raw}")
    version_path = resolved / "VERSION"
    if os.path.lexists(version_path):
        version_file = _validate_regular_file(version_path, "VERSION", require_nonempty=True)
        version = version_file.read_text(encoding="utf-8", errors="strict").strip()
        if not VERSION_RE.fullmatch(version):
            raise ValueError(f"Geçersiz VERSION biçimi: {version!r}")
        return resolved, version
    ver_txt = resolved / "VERSION.txt"
    if os.path.lexists(ver_txt):
        vf = _validate_regular_file(ver_txt, "VERSION.txt", require_nonempty=True)
        for line in vf.read_text(encoding="utf-8", errors="strict").splitlines():
            if line.startswith("mathot="):
                cand = line.split("=", 1)[1].strip()
                if not VERSION_RE.fullmatch(cand):
                    raise ValueError(f"Geçersiz VERSION.txt sürümü: {cand!r}")
                return resolved, cand
    return resolved, "0.0.0"


def _validate_json_out(
    raw: str,
    flag_name: str,
    repo_resolved: Path,
    forbidden_files: set[Path],
) -> tuple[Path, Path]:
    out_raw, out_text = _require_safe_path_str(raw, flag_name)
    if _is_blocked_system_path(out_raw, out_text):
        raise ValueError(f"Sistem veya aygıt yolu {flag_name} olamaz: {out_raw}")
    abs_raw = out_raw if out_raw.is_absolute() else (Path.cwd() / out_raw)
    _, resolved = _walk_check_no_symlinks(abs_raw, False, flag_name)
    if _is_blocked_system_path(resolved, out_text):
        raise ValueError(f"Sistem veya aygıt yolu {flag_name} olamaz: {out_raw}")
    if _is_protected_repo_path(resolved, repo_resolved):
        raise ValueError(f"{flag_name} korumalı depo dizininde olamaz: {resolved}")
    if resolved in forbidden_files:
        raise ValueError(f"{flag_name} diğer dosyayla çakışamaz: {resolved}")
    return abs_raw, resolved


def _write_json_atomic(target_abs: Path, data: object) -> None:
    payload = (json.dumps(data, indent=2, ensure_ascii=False, allow_nan=False) + "\n").encode("utf-8")
    created_dirs = _ensure_dir_tracked(target_abs.parent)
    tmp_path: Path | None = None
    try:
        parent_dir = target_abs.parent.resolve(strict=True)
        final_path = parent_dir / target_abs.name
        if os.path.lexists(final_path):
            st = os.lstat(final_path)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Hedef JSON normal dosya değil: {final_path}")
        with tempfile.NamedTemporaryFile(
            mode="wb", prefix=f".{target_abs.name}.", suffix=".tmp", dir=parent_dir, delete=False
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(payload)
            fh.flush()
            os.fsync(fh.fileno())
        if os.path.lexists(final_path):
            st = os.lstat(final_path)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Hedef JSON normal dosya değil: {final_path}")
        os.replace(tmp_path, final_path)
        tmp_path = None
        _fsync_directory(parent_dir)
    except Exception:
        if tmp_path is not None:
            try:
                tmp_path.unlink()
            except OSError:
                pass
        _cleanup_created_dirs(created_dirs)
        raise


def _fnv1a64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def _load_helper(helper_py: Path):
    raw = helper_py.read_bytes()
    if b"\x00" in raw:
        raise ValueError(f"hata-tekrar.py NUL baytı içeriyor: {helper_py}")
    try:
        raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise ValueError(f"hata-tekrar.py geçersiz UTF-8: {helper_py}") from exc
    spec = importlib.util.spec_from_file_location("hata_tekrar", helper_py)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"hata-tekrar.py yüklenemedi: {helper_py}")
    mod = importlib.util.module_from_spec(spec)
    try:
        spec.loader.exec_module(mod)
    except Exception as exc:
        raise RuntimeError(f"hata-tekrar.py çalıştırılırken hata oluştu: {exc}") from exc
    missing = [name for name in REQUIRED_HELPER_CALLABLES if not callable(getattr(mod, name, None))]
    if missing:
        raise RuntimeError(f"hata-tekrar.py eksik işlevler içeriyor: {', '.join(missing)}")
    return mod


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(
        description="Onaylı hata tekrar paketi, kişisel veri ayıklama, sapma ve gerileme testi doğrulaması."
    )
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    helper_py = _validate_regular_file(
        repo_root / "scripts" / "hata-tekrar.py", "hata-tekrar.py", require_nonempty=True
    )

    forbidden_files = {helper_py}
    if os.path.lexists(repo_root / "VERSION"):
        forbidden_files.add((repo_root / "VERSION").resolve())
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, forbidden_files)

    mod = _load_helper(helper_py)

    # 1. Sıkı boolean onay zorunluluğu (kütüphane ve CLI).
    base_bad_consent = {
        "format": "mathot-repro-v1",
        "engine_version": "1.36.0",
        "inputs": [{"step": 0, "dx": 1, "dy": 0}],
    }
    for bad_val in (False, None, "true", 1, 0):
        cand = dict(base_bad_consent)
        if bad_val is not None:
            cand["consent"] = bad_val
        rejected = False
        try:
            mod.sanitize_bundle(cand)
        except PermissionError:
            rejected = True
        if not rejected:
            raise RuntimeError(f"Onaysız kayıt kabul edildi (consent={bad_val!r}).")

    # 2. Bozuk paket reddi (biçim, NaN, güvensiz yol, artmayan adım, yinelenen düğüm).
    malformed_cases = [
        {
            "label": "bad_format",
            "bundle": {"format": "mathot-repro-v99", "consent": True, "engine_version": "1.36.0", "inputs": []},
        },
        {
            "label": "nan_input",
            "bundle": {
                "format": "mathot-repro-v1",
                "consent": True,
                "engine_version": "1.36.0",
                "inputs": [{"step": 0, "dx": float("nan"), "dy": 0.0}],
            },
        },
        {
            "label": "unsafe_asset",
            "bundle": {
                "format": "mathot-repro-v1",
                "consent": True,
                "engine_version": "1.36.0",
                "assets": {"../secret.png": "aaa111"},
                "inputs": [],
            },
        },
        {
            "label": "abs_asset",
            "bundle": {
                "format": "mathot-repro-v1",
                "consent": True,
                "engine_version": "1.36.0",
                "assets": {"/etc/passwd": "aaa111"},
                "inputs": [],
            },
        },
        {
            "label": "non_increasing_step",
            "bundle": {
                "format": "mathot-repro-v1",
                "consent": True,
                "engine_version": "1.36.0",
                "inputs": [],
                "frames": [
                    {"step": 2, "nodes": [{"id": 1, "x": 0.0, "y": 0.0}]},
                    {"step": 2, "nodes": [{"id": 1, "x": 0.5, "y": 0.0}]},
                ],
            },
        },
        {
            "label": "dup_node_id",
            "bundle": {
                "format": "mathot-repro-v1",
                "consent": True,
                "engine_version": "1.36.0",
                "inputs": [],
                "frames": [
                    {
                        "step": 0,
                        "nodes": [
                            {"id": 1, "x": 0.0, "y": 0.0},
                            {"id": 1, "x": 1.0, "y": 0.0},
                        ],
                    }
                ],
            },
        },
    ]
    for case in malformed_cases:
        rejected = False
        try:
            mod.sanitize_bundle(case["bundle"])
        except ValueError:
            rejected = True
        if not rejected:
            raise RuntimeError(f"Bozuk paket reddedilmedi: {case['label']}")

    # 3. Onaylı kısa girdi kaydı + kişisel yol/kimlik/e-posta ayıklama.
    raw_bundle = {
        "format": "mathot-repro-v1",
        "consent": True,
        "engine_version": "1.36.0",
        "assets": {"assets/red.png": "aaa111"},
        "user_note": "Gizli kullanici notu",
        "local_path": "/home/gizli_kullanici/projeler/oyun",
        "log": [
            "Hata: /home/gizli_kullanici/oyun/sahne.mtscene yuklendi",
            "Yol: C:\\Users\\gizli_kullanici\\Desktop\\oyun.mtproj",
            "Kaynak: https://gizli_kullanici:parola123@ornek.com/kayit",
            "Iletisim: test@ornek.com",
        ],
        "inputs": [{"step": i, "dx": 1, "dy": 0} for i in range(10)],
        "frames": [
            {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5, 4), "y": 0.0}]}
            for i in range(10)
        ],
    }
    clean = mod.sanitize_bundle(raw_bundle)
    if "user_note" in clean or "local_path" in clean:
        raise RuntimeError("Bilinmeyen ek alanlar temizlenmiş paketten çıkarılmadı.")
    canonical_bytes = json.dumps(clean, sort_keys=True, ensure_ascii=False, allow_nan=False).encode("utf-8")
    dumped = canonical_bytes.decode("utf-8")
    for secret_tok in ("gizli_kullanici", "parola123", "test@ornek.com", "Gizli kullanici"):
        if secret_tok in dumped:
            raise RuntimeError(f"Kişisel veri sızdı ({secret_tok}): {dumped}")
    bundle_fnv1a = _fnv1a64(canonical_bytes)
    bundle_sha256 = hashlib.sha256(canonical_bytes).hexdigest()

    # 4. Sürüm ve varlık uyuşmazlığını oynatmadan bildir.
    mismatches = mod.check_compatibility(clean, "1.35.0", {"assets/red.png": "bbb222"})
    if (
        "version_mismatch:1.36.0!=1.35.0" not in mismatches
        or "asset_changed:assets/red.png" not in mismatches
    ):
        raise RuntimeError(f"Uyuşmazlık bildirimi eksik: {mismatches}")
    missing_issues = mod.check_compatibility(clean, "1.36.0", {})
    if missing_issues != ["asset_missing:assets/red.png"]:
        raise RuntimeError(f"Eksik varlık bildirimi hatalı: {missing_issues}")

    # 5. İlk farklı kareyi (step=4) ve nesneyi (id=1) bul.
    if mod.find_first_divergence(clean["frames"], clean["frames"]) is not None:
        raise RuntimeError("Özdeş karelerde sahte sapma bildirildi.")
    buggy_frames = [
        {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5 + (0.25 if i >= 4 else 0.0), 4), "y": 0.0}]}
        for i in range(10)
    ]
    div = mod.find_first_divergence(clean["frames"], buggy_frames)
    if (
        not div
        or div.get("step") != 4
        or div.get("node_id") != 1
        or div.get("expected") != [2.5, 0.0]
        or div.get("actual") != [2.75, 0.0]
    ):
        raise RuntimeError(f"İlk fark yanlış: {div}")

    # 6. CLI onay reddi, sembolik bağlantı reddi ve en küçük gerileme testi üretimi/koşusu.
    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)

        unconsented_path = tmp_dir / "unconsented.json"
        unconsented_path.write_text(
            json.dumps({**base_bad_consent, "consent": False}), encoding="utf-8"
        )
        sentinel_out = tmp_dir / "clean_sentinel.json"
        sentinel_bytes = b'{"sentinel": true}\n'
        sentinel_out.write_bytes(sentinel_bytes)
        cli_res = subprocess.run(
            [sys.executable, "-B", str(helper_py), "--sanitize", str(unconsented_path), "--out", str(sentinel_out)],
            capture_output=True,
            text=True,
            timeout=15,
            check=False,
        )
        if cli_res.returncode == 0 or "Hata:" not in (cli_res.stdout + cli_res.stderr):
            raise RuntimeError(
                f"CLI onaysız paketi reddetmedi (rc={cli_res.returncode}):\n{cli_res.stdout}{cli_res.stderr}"
            )
        if sentinel_out.read_bytes() != sentinel_bytes:
            raise RuntimeError("CLI onaysız paket reddinde mevcut çıktı dosyası değişti.")

        # Sembolik bağlantı hedef reddi.
        link_target = tmp_dir / "target.py"
        link_target.write_bytes(b"# keep-target\n")
        sym_out = tmp_dir / "sym_reg.py"
        sym_supported = False
        try:
            os.symlink(link_target, sym_out)
            sym_supported = True
        except OSError:
            pass
        if sym_supported:
            sym_rejected = False
            try:
                mod.export_minimal_regression(clean, div, sym_out)
            except ValueError:
                sym_rejected = True
            if not sym_rejected or link_target.read_bytes() != b"# keep-target\n":
                raise RuntimeError("export_minimal_regression sembolik bağlantı hedefini korumadı.")

        reg_path = tmp_dir / "repro_reg.py"
        reg_py = Path(mod.export_minimal_regression(clean, div, reg_path))
        reg_resolved = _validate_regular_file(reg_py, "repro_reg.py", require_nonempty=True)
        reg_bytes = reg_resolved.read_bytes()
        if b"\x00" in reg_bytes:
            raise RuntimeError("Üretilen gerileme testi NUL baytı içeriyor.")
        reg_text = reg_bytes.decode("utf-8", errors="strict")
        for secret_tok in ("gizli_kullanici", "parola123", "test@ornek.com", "Gizli kullanici"):
            if secret_tok in reg_text:
                raise RuntimeError(f"Gerileme testine kişisel veri sızdı ({secret_tok}).")
        try:
            ast.parse(reg_text, filename=str(reg_resolved))
        except SyntaxError as exc:
            raise RuntimeError(f"Üretilen gerileme testi geçersiz Python AST: {exc}") from exc
        if any(".tmp" in p.name for p in tmp_dir.iterdir()):
            raise RuntimeError("Gerileme testi üretiminde geçici .tmp artığı kaldı.")
        regression_sha256 = hashlib.sha256(reg_bytes).hexdigest()

        run = subprocess.run(
            [sys.executable, "-B", str(reg_resolved)],
            capture_output=True,
            text=True,
            timeout=15,
            check=False,
        )
        if run.returncode != 0 or "REGRESSION_MIN_OK steps=5 node=1 x=2.50" not in run.stdout:
            raise RuntimeError(f"Gerileme testi başarısız (rc={run.returncode}):\n{run.stdout}{run.stderr}")

    if json_out_plan is not None:
        summary = {
            "version": version,
            "format": "mathot-repro-v1",
            "consent_enforced": True,
            "pii_redacted": True,
            "mismatches": sorted(mismatches),
            "divergence": div,
            "minimal_steps": 5,
            "bundle_fnv1a": bundle_fnv1a,
            "bundle_sha256": bundle_sha256,
            "regression_sha256": regression_sha256,
        }
        _write_json_atomic(json_out_plan[0], summary)

    print("repro_ok consent=enforced pii=redacted mismatch=2 div=(step=4,node=1) minimal_steps=5")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, PermissionError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

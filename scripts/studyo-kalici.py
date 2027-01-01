"""Nesne, karo, çarpışma ve kuralların kalıcılığı, eski okuyucu ve sürüm koruması."""
import sys

sys.dont_write_bytecode = True

import argparse
import errno
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import subprocess
import tempfile
import wave

HEX16_BYTES = frozenset(b"0123456789abcdefABCDEF")
VERSION_RE = re.compile(r"^\d+\.\d+\.\d+$")
TILE_CELL_RE = re.compile(r"^cell (\d+) (\d+) (\d+) (\d+)$")
PERSIST_LINE_RE = re.compile(r"^x=([^\s]+)\s+score=(-?\d+)$")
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


def _validate_dir_tree_no_symlinks(raw: Path | str, label: str, *, require_nonempty: bool = True) -> Path:
    dir_raw, dir_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(dir_raw, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {dir_raw}")
    abs_raw = dir_raw if dir_raw.is_absolute() else (Path.cwd() / dir_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {dir_raw}")
    if _is_blocked_system_path(resolved, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {dir_raw}")
    file_count = 0
    for dirpath, dirnames, filenames in os.walk(resolved, topdown=True, followlinks=False):
        parent = Path(dirpath)
        for dname in dirnames:
            dp = parent / dname
            st = os.lstat(dp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
                raise ValueError(f"{label} içinde sembolik bağlantı veya geçersiz klasör var: {dp}")
        for fname in filenames:
            fp = parent / fname
            st = os.lstat(fp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"{label} içinde sembolik bağlantı veya normal olmayan dosya var: {fp}")
            file_count += 1
    if require_nonempty and file_count == 0:
        raise ValueError(f"{label} boş olamaz: {resolved}")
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


def _validate_pe64_binary(resolved: Path, label: str) -> Path:
    size = resolved.stat().st_size
    if size < 68:
        raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (çok küçük): {resolved}")
    with resolved.open("rb") as fp:
        header = fp.read(64)
        if len(header) < 64 or header[:2] != b"MZ":
            raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (MZ imzası yok): {resolved}")
        (pe_offset,) = struct.unpack_from("<I", header, 0x3C)
        if pe_offset < 64 or pe_offset > size - 6:
            raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (bozuk PE ofseti): {resolved}")
        fp.seek(pe_offset)
        pe_sig = fp.read(6)
        if len(pe_sig) < 6 or pe_sig[:4] != b"PE\x00\x00":
            raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (PE imzası yok): {resolved}")
        (machine,) = struct.unpack_from("<H", pe_sig, 4)
        if machine != 0x8664:
            raise ValueError(f"{label} x86_64 PE64 ikilisi değil (machine=0x{machine:04x}): {resolved}")
    return resolved


def _validate_elf64_binary(resolved: Path, label: str) -> Path:
    if not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {resolved}")
    with resolved.open("rb") as fp:
        header = fp.read(20)
    if (
        len(header) < 20
        or header[:4] != b"\x7fELF"
        or header[4] != 2
        or header[5] != 1
        or struct.unpack_from("<H", header, 18)[0] != 0x3E
    ):
        raise ValueError(f"{label} geçerli bir Linux x86_64 ELF64 ikilisi değil: {resolved}")
    return resolved


def _validate_studio_binary(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if _is_windows():
        _validate_pe64_binary(resolved, label)
        sdl_path = resolved.parent / "SDL3.dll"
        if os.path.lexists(sdl_path):
            sdl_resolved = _validate_regular_file(sdl_path, "SDL3.dll", require_nonempty=True)
            _validate_pe64_binary(sdl_resolved, "SDL3.dll")
    else:
        _validate_elf64_binary(resolved, label)
    _validate_dir_tree_no_symlinks(resolved.parent / "editor-data", "editor-data", require_nonempty=True)
    return resolved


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


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def _validate_checksummed_file(path: Path, tag: str) -> tuple[str, str]:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk ikili içerik (NUL baytı): {resolved}")
    hdr = f"{tag}\nchecksum=".encode("utf-8")
    if not raw.startswith(hdr) or len(raw) < len(hdr) + 17:
        raise RuntimeError(f"Geçersiz dosya başlığı ({tag}): {resolved}")
    sum_bytes = raw[len(hdr) : len(hdr) + 16]
    if raw[len(hdr) + 16 : len(hdr) + 17] != b"\n":
        raise RuntimeError(f"Geçersiz sağlama toplamı satırı: {resolved}")
    if not all(b in HEX16_BYTES for b in sum_bytes):
        raise RuntimeError(f"Geçersiz sağlama toplamı biçimi: {resolved}")
    body = raw[len(hdr) + 17 :]
    if body and not body.endswith(b"\n"):
        raise RuntimeError(f"Eksik satır sonu: {resolved}")
    expected_sum = sum_bytes.decode("ascii").lower()
    actual_sum = fnv1a_64(body)
    if actual_sum != expected_sum:
        raise RuntimeError(
            f"FNV-1a sağlama toplamı uyuşmuyor ({resolved}): beklenen={expected_sum} gerçek={actual_sum}"
        )
    try:
        body_text = body.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Geçersiz UTF-8 içeriği: {resolved}") from exc
    return actual_sum, body_text


def _validate_tiles_v1_file(path: Path, *, min_cells: int) -> int:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk tiles dosyası (NUL baytı): {resolved}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Tiles dosyası geçersiz UTF-8: {resolved}") from exc
    lines = text.splitlines()
    if not lines or lines[0] != "mathot-tiles-v1":
        raise RuntimeError(f"Tiles dosyası mathot-tiles-v1 başlığı içermiyor: {resolved}")
    prev_idx = -1
    cell_count = 0
    for ln in lines[1:]:
        match = TILE_CELL_RE.fullmatch(ln)
        if not match:
            raise RuntimeError(f"Geçersiz tiles satırı ({ln!r}): {resolved}")
        idx, bg, fg, col = (int(match.group(i)) for i in range(1, 5))
        if idx <= prev_idx:
            raise RuntimeError(f"Tiles hücre sırası artmıyor ({idx} <= {prev_idx}): {resolved}")
        if bg == 0 and fg == 0 and col == 0:
            raise RuntimeError(f"Boş tiles hücresi kaydedilmiş (idx={idx}): {resolved}")
        prev_idx = idx
        cell_count += 1
    if cell_count < min_cells:
        raise RuntimeError(
            f"Tiles hücresi sayısı yetersiz ({cell_count} < {min_cells}): {resolved}"
        )
    return cell_count


def _snapshot_tree(root: Path, label: str) -> dict[str, bytes]:
    resolved = _validate_dir_tree_no_symlinks(root, label, require_nonempty=True)
    snap: dict[str, bytes] = {}
    for dirpath, _, filenames in os.walk(resolved, topdown=True, followlinks=False):
        parent = Path(dirpath)
        for fname in sorted(filenames):
            fp = parent / fname
            st = os.lstat(fp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise RuntimeError(f"{label} içinde normal olmayan dosya var: {fp}")
            rel = fp.relative_to(resolved).as_posix()
            snap[rel] = fp.read_bytes()
    return dict(sorted(snap.items()))


def _assert_no_temp_artifacts(root: Path, label: str) -> None:
    for rel in _snapshot_tree(root, label):
        low = rel.lower()
        name = Path(rel).name.lower()
        if ".tmp" in name or "autosave" in low:
            raise RuntimeError(f"{label} içinde geçici veya otomatik kayıt artığı kaldı: {rel}")


def _parse_persist_line(stdout: str, prefix: str) -> tuple[str, float, int]:
    matches = [ln.strip() for ln in stdout.splitlines() if ln.startswith(f"{prefix} ")]
    if len(matches) != 1:
        raise RuntimeError(
            f"Tek bir '{prefix}' satırı bekleniyordu (bulunan={len(matches)}):\n{stdout}"
        )
    line = matches[0]
    rest = line[len(prefix) + 1 :]
    m = PERSIST_LINE_RE.fullmatch(rest)
    if not m:
        raise RuntimeError(f"Geçersiz '{prefix}' çıktı biçimi: {line!r}")
    try:
        x_val = float(m.group(1))
    except ValueError as exc:
        raise RuntimeError(f"Geçersiz '{prefix}' x değeri: {m.group(1)!r}") from exc
    if not math.isfinite(x_val):
        raise RuntimeError(f"Sonlu olmayan '{prefix}' x değeri: {m.group(1)!r}")
    score_val = int(m.group(2))
    if score_val != 10:
        raise RuntimeError(f"Beklenmeyen '{prefix}' puan değeri: {score_val} != 10")
    return line, x_val, score_val


def make_legacy_project(root: Path) -> Path:
    d = root / "EskiProje"
    (d / "assets").mkdir(parents=True)
    (d / "scenes").mkdir(parents=True)
    # Gerçek bir varlığı taramak da eski projenin diskteki içeriğini değiştirmemeli.
    with wave.open(str(d / "assets" / "legacy.wav"), "wb") as sound:
        sound.setparams((1, 2, 8000, 0, "NONE", ""))
        sound.writeframes(bytes(160))
    pbody = b"name=EskiProje\nengine=1.36.0\nmain_scene=scenes/main.mtscene\n"
    (d / "project.mtproj").write_bytes(
        b"mathot-project-v1\nchecksum=" + fnv1a_64(pbody).encode("ascii") + b"\n" + pbody
    )
    # 1.0f = 3f800000, 0.0f = 00000000
    sbody = b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|EskiNesne|sprites/box.png\n"
    (d / "scenes/main.mtscene").write_bytes(
        b"mathot-scene-v1\nchecksum=" + fnv1a_64(sbody).encode("ascii") + b"\n" + sbody
    )
    _validate_checksummed_file(d / "project.mtproj", "mathot-project-v1")
    _validate_checksummed_file(d / "scenes/main.mtscene", "mathot-scene-v1")
    return d


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(
        description="Nesne, karo, çarpışma ve kuralların kalıcılığı, eski okuyucu ve sürüm koruması."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo veya paket kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "mathot-editor")

    forbidden_files = {editor}
    if os.path.lexists(repo_root / "VERSION"):
        forbidden_files.add((repo_root / "VERSION").resolve())
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, forbidden_files)

    env = {
        **os.environ,
        "SDL_AUDIO_DRIVER": "dummy",
        "SDL_AUDIODRIVER": "dummy",
    }

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        full_proj = root / "Tam Proje"
        scenes_dir = full_proj / "scenes"
        legacy_proj = make_legacy_project(root)
        bad_ver = root / "Desteklenmeyen"
        shutil.copytree(legacy_proj, bad_ver)
        bad_rules = bad_ver / "scenes/main.mtscene.rules"
        bad_rules_bytes = b"mathot-rules-v99\nchecksum=0000000000000000\n"
        bad_rules.write_bytes(bad_rules_bytes)

        legacy_snap = _snapshot_tree(legacy_proj, "EskiProje")
        bad_ver_snap = _snapshot_tree(bad_ver, "Desteklenmeyen")

        try:
            r1 = subprocess.run(
                [str(editor), "--test-persist-save", str(full_proj), str(legacy_proj), str(bad_ver)],
                env=env,
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            if r1.returncode != 0:
                raise RuntimeError(
                    f"persist-save başarısız (rc={r1.returncode}):\n{r1.stdout}{r1.stderr}"
                )
            save_line, save_x, save_score = _parse_persist_line(r1.stdout, "persist_save")

            _assert_no_temp_artifacts(full_proj, "Tam Proje")
            proj_fnv, proj_body = _validate_checksummed_file(
                full_proj / "project.mtproj", "mathot-project-v1"
            )
            if "name=Tam Proje" not in proj_body.splitlines() or (
                "main_scene=scenes/main.mtscene" not in proj_body.splitlines()
            ):
                raise RuntimeError(f"project.mtproj beklenen alanları içermiyor:\n{proj_body}")

            scene_fnv, scene_body = _validate_checksummed_file(
                scenes_dir / "main.mtscene", "mathot-scene-v1"
            )
            scene_lines = [ln for ln in scene_body.splitlines() if ln.strip()]
            if (
                len(scene_lines) != 2
                or not any("|Oyuncu|" in ln for ln in scene_lines)
                or not any("|Hedef|" in ln for ln in scene_lines)
            ):
                raise RuntimeError(f"main.mtscene beklenen 2 düğümü içermiyor:\n{scene_body}")

            tiles_cells = _validate_tiles_v1_file(scenes_dir / "main.mtscene.tiles", min_cells=2)

            rules_fnv, rules_body = _validate_checksummed_file(
                scenes_dir / "main.mtscene.rules", "mathot-rules-v1"
            )
            rule_lines = [ln for ln in rules_body.splitlines() if ln.startswith("rule|")]
            if len(rule_lines) != 2:
                raise RuntimeError(f"main.mtscene.rules tam 2 kural içermeli:\n{rules_body}")

            if _snapshot_tree(legacy_proj, "EskiProje") != legacy_snap:
                raise RuntimeError("Kayıt sırasında eski proje kaynağı değişti.")
            if _snapshot_tree(bad_ver, "Desteklenmeyen") != bad_ver_snap:
                raise RuntimeError("Kayıt sırasında desteklenmeyen sürüm kaynağı değişti.")

            full_snap = _snapshot_tree(full_proj, "Tam Proje")

            r2 = subprocess.run(
                [str(editor), "--test-persist-reload", str(full_proj), str(legacy_proj), str(bad_ver)],
                env=env,
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            if r2.returncode != 0:
                raise RuntimeError(
                    f"persist-reload başarısız (rc={r2.returncode}):\n{r2.stdout}{r2.stderr}"
                )
            reload_line, reload_x, reload_score = _parse_persist_line(r2.stdout, "persist_reload")
            if save_line.split()[1:] != reload_line.split()[1:]:
                raise RuntimeError(f"Oynatma sonucu farklı: {save_line} != {reload_line}")

            # chmod(0555) kalmışsa yeniden okuma öncesinde geri aç.
            if not _is_windows() and scenes_dir.exists() and not scenes_dir.is_symlink():
                try:
                    os.chmod(scenes_dir, 0o755)
                except OSError:
                    pass

            _assert_no_temp_artifacts(full_proj, "Tam Proje")
            if _snapshot_tree(bad_ver, "Desteklenmeyen") != bad_ver_snap:
                raise RuntimeError("Desteklenmeyen sürüm kaynağı değişti.")
            if _snapshot_tree(legacy_proj, "EskiProje") != legacy_snap:
                raise RuntimeError("Eski proje kaynağı değişti.")
            if _snapshot_tree(full_proj, "Tam Proje") != full_snap:
                raise RuntimeError("Kayıt hatasında mevcut proje dosyaları bozuldu.")
        finally:
            if not _is_windows() and scenes_dir.exists() and not scenes_dir.is_symlink():
                try:
                    os.chmod(scenes_dir, 0o755)
                except OSError:
                    pass

    if json_out_plan is not None:
        summary = {
            "version": version,
            "x": reload_x,
            "score": reload_score,
            "save_x": save_x,
            "save_score": save_score,
            "project_fnv1a": proj_fnv,
            "scene_fnv1a": scene_fnv,
            "rules_fnv1a": rules_fnv,
            "tiles_cells": tiles_cells,
            "legacy_preserved": True,
            "bad_version_rejected": True,
            "readonly_save_protected": True,
        }
        _write_json_atomic(json_out_plan[0], summary)

    print(f"persist_ok {reload_line}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

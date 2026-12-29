"""Otomatik kayıt, kontrollü kesinti kurtarma ve eski proje geçişi kontrolü."""
import argparse
import errno
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
HEX16_BYTES = b"0123456789abcdefABCDEF"
PROTECTED_REPO_SUBDIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
BLOCKED_SYS_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
RESERVED_WIN_NAMES = (
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
LEGACY_ENGINE_VERSION = "1.28.0"


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        self.exit(2, f"Hata: {message}\n")


def _has_reserved_win_name(raw_text: str) -> bool:
    for part in raw_text.replace("\\", "/").split("/"):
        if not part or part in (".", ".."):
            continue
        cleaned = part.rstrip(" .")
        stem = cleaned.split(".", 1)[0].upper()
        if stem in RESERVED_WIN_NAMES:
            return True
    return False


def _require_safe_path_str(raw: Path | str, label: str) -> tuple[Path, str]:
    try:
        text = os.fspath(raw)
    except TypeError as exc:
        raise ValueError(f"{label} boş veya geçersiz.") from exc
    if not isinstance(text, str) or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    if any(ch in text for ch in ("\x00", "\r", "\n")):
        raise ValueError(f"{label} geçersiz denetim karakteri içeriyor.")
    if _has_reserved_win_name(text):
        raise ValueError(f"{label} ayrılmış aygıt adı içeriyor: {text}")
    return Path(text), text


def _is_blocked_system_path(path: Path, raw_text: str) -> bool:
    normalized = raw_text.replace("\\", "/")
    if (
        normalized == "/"
        or normalized in ("/dev", "/proc", "/sys")
        or normalized.startswith(("/dev/", "/proc/", "/sys/"))
    ):
        return True
    if path == Path("/"):
        return True
    return any(path == root or path.is_relative_to(root) for root in BLOCKED_SYS_ROOTS)


def _walk_check_no_symlinks(abs_raw: Path, expect_final_dir: bool, label: str) -> tuple[bool, Path]:
    parts = abs_raw.parts
    if not parts:
        raise ValueError(f"Geçersiz {label}: {abs_raw}")
    cur = Path(parts[0])
    last_idx = len(parts) - 1
    for idx in range(1, len(parts)):
        part = parts[idx]
        if part in ("", "."):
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


def _fsync_directory(path: Path) -> None:
    if os.name == "nt":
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
    version_file = _validate_regular_file(resolved / "VERSION", "VERSION", require_nonempty=True)
    version = version_file.read_text(encoding="utf-8", errors="strict").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION biçimi: {version!r}")
    if version == LEGACY_ENGINE_VERSION:
        raise ValueError(f"VERSION eski örnek sürüm ({LEGACY_ENGINE_VERSION}) ile aynı olamaz.")
    return resolved, version


def _validate_studio_binary(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if os.name == "nt":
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
    if not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {raw}")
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


def _write_bytes_atomic(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if os.path.lexists(path):
        st = os.lstat(path)
        if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
            raise ValueError(f"Hedef dosya sembolik bağlantı veya normal olmayan dosya: {path}")
    tmp_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb", prefix=f".{path.name}.", suffix=".tmp", dir=path.parent, delete=False
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(data)
            fh.flush()
            os.fsync(fh.fileno())
        if os.path.lexists(path):
            st = os.lstat(path)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Hedef dosya sembolik bağlantı veya normal olmayan dosya: {path}")
        os.replace(tmp_path, path)
        tmp_path = None
        _fsync_directory(path.parent)
    finally:
        if tmp_path is not None:
            try:
                tmp_path.unlink()
            except OSError:
                pass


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


def fnv1a64(data: bytes) -> int:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def _validate_checksummed_file(path: Path, tag: str) -> bytes:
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
    if f"{fnv1a64(body):016x}" != sum_bytes.decode("ascii").lower():
        raise RuntimeError(f"FNV-1a sağlama toplamı uyuşmuyor: {resolved}")
    try:
        body.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Geçersiz UTF-8 içeriği: {resolved}") from exc
    return raw


def write_mtproj(proj_dir: Path, name: str, engine: str) -> None:
    pbody = f"name={name}\nengine={engine}\nmain_scene=scenes/main.mtscene\n".encode("utf-8")
    chk = fnv1a64(pbody)
    payload = f"mathot-project-v1\nchecksum={chk:016x}\n".encode("utf-8") + pbody
    target = proj_dir / "project.mtproj"
    _write_bytes_atomic(target, payload)
    _validate_checksummed_file(target, "mathot-project-v1")


def dir_digest(d: Path) -> str:
    h = hashlib.sha256()
    for dirpath, dirnames, filenames in os.walk(d, topdown=True, followlinks=False):
        dirnames.sort()
        filenames.sort()
        parent = Path(dirpath)
        for dname in dirnames:
            dp = parent / dname
            st = os.lstat(dp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
                raise RuntimeError(f"Dizin içinde sembolik bağlantı veya geçersiz klasör var: {dp}")
        for fname in filenames:
            fp = parent / fname
            st = os.lstat(fp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise RuntimeError(f"Dizin içinde sembolik bağlantı veya normal olmayan dosya var: {fp}")
            h.update(fp.relative_to(d).as_posix().encode("utf-8"))
            h.update(b"\x00")
            h.update(fp.read_bytes())
            h.update(b"\x00")
    return h.hexdigest()


def run_editor(editor: Path, flag: str, proj: Path, env: dict[str, str], expected: str) -> str:
    proc = subprocess.run(
        [str(editor), flag, str(proj)],
        env=env,
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"{flag} başarısız (rc={proc.returncode}):\n{proc.stdout}{proc.stderr}"
        )
    if expected not in proc.stdout:
        raise RuntimeError(
            f"{flag} beklenen çıktıyı üretmedi ({expected!r}):\n{proc.stdout}{proc.stderr}"
        )
    return proc.stdout


def main() -> int:
    parser = _ErrorParser(description="Otomatik kayıt, kurtarma ve eski proje geçişi kontrolü")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--json-out", default=None, help="Opsiyonel atomik JSON özet çıktısı")
    parser.add_argument("--repo-root", default=None, help="Opsiyonel depo kökü")
    args = parser.parse_args()

    repo_resolved, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "editor")
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out, "--json-out", repo_resolved, {editor}
        )

    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")
    env.setdefault("SDL_AUDIODRIVER", "dummy")

    with tempfile.TemporaryDirectory(prefix="mathot-kurtarma-") as root_str:
        root = Path(root_str)
        proj = root / "kurtarma"

        # 1. Hazırlık: temiz kayıt (0,0) + otomatik kayıt (4.25, -1.50)
        run_editor(editor, "--test-recovery-prep", proj, env, "recovery_prep_ok")
        _validate_checksummed_file(proj / "project.mtproj", "mathot-project-v1")

        scene_file = proj / "scenes/main.mtscene"
        autosave_file = proj / "scenes/main.mtscene.autosave"
        orig_v1_scene_bytes = _validate_checksummed_file(scene_file, "mathot-scene-v1")
        autosave_backup = _validate_checksummed_file(autosave_file, "mathot-scene-v1")
        if orig_v1_scene_bytes == autosave_backup:
            raise RuntimeError("Hazırlık sahnesi ve otomatik kayıt birbirinden farklı olmalı.")
        if b"|00000000|00000000|" not in orig_v1_scene_bytes:
            raise RuntimeError("Hazırlık sahnesi beklenen (0.00, 0.00) konumunu içermiyor.")
        if b"|40880000|bfc00000|" not in autosave_backup:
            raise RuntimeError("Otomatik kayıt beklenen (4.25, -1.50) konumunu içermiyor.")

        # Kontrollü kesinti: kaydetme sırasında yarım bırakılmış .tmp dosyaları
        _write_bytes_atomic(proj / "scenes/main.mtscene.tmp", b"mathot-scene-v1\ncount=99\nYARIM")
        _write_bytes_atomic(proj / "scenes/main.mtscene.rules.tmp", b"mathot-rules-v1\nYARIM")

        # 2. Yeni süreçte son geçerli sürümü aç ve kurtarmayı YOKSAY (1360x824 + 960x660 gerçek UI tıklaması)
        run_editor(
            editor,
            "--test-recovery-discard",
            proj,
            env,
            "recovery_discard_ok x=0.00 y=0.00 ui=1 play_guard=1",
        )
        if _validate_checksummed_file(scene_file, "mathot-scene-v1") != orig_v1_scene_bytes:
            raise RuntimeError("Kurtarma yoksayma sonrasında sahne değişti.")
        if os.path.lexists(autosave_file):
            raise RuntimeError("Kurtarma yoksayma sonrasında .autosave temizlenmedi.")

        _write_bytes_atomic(autosave_file, autosave_backup)
        run_editor(
            editor,
            "--test-recovery-discard-compact",
            proj,
            env,
            "recovery_discard_ok x=0.00 y=0.00 ui=1 play_guard=1",
        )
        if _validate_checksummed_file(scene_file, "mathot-scene-v1") != orig_v1_scene_bytes:
            raise RuntimeError("Kompakt kurtarma yoksayma sonrasında sahne değişti.")
        if os.path.lexists(autosave_file):
            raise RuntimeError("Kompakt kurtarma yoksayma sonrasında .autosave temizlenmedi.")

        # 2b. Kurtarma anında .autosave bozulursa mevcut sahne korunur
        _write_bytes_atomic(autosave_file, autosave_backup)
        run_editor(
            editor,
            "--test-recovery-corrupt",
            proj,
            env,
            "recovery_corrupt_ok preserved=1 x=0.00 y=0.00",
        )
        if _validate_checksummed_file(scene_file, "mathot-scene-v1") != orig_v1_scene_bytes:
            raise RuntimeError("Bozuk otomatik kayıt denemesi sonrasında sahne değişti.")

        # 3. Kesinti durumunu geri koy, yeni süreçte aç ve kurtarmayı UYGULA (Kurtar + Z/Y + S)
        _write_bytes_atomic(autosave_file, autosave_backup)
        _write_bytes_atomic(proj / "scenes/main.mtscene.tmp", b"mathot-scene-v1\nKESILDI")
        run_editor(
            editor,
            "--test-recovery-apply",
            proj,
            env,
            "recovery_apply_ok x=4.25 y=-1.50 ui=1 undo=1 redo=1",
        )
        applied_bytes = _validate_checksummed_file(scene_file, "mathot-scene-v1")
        if applied_bytes == orig_v1_scene_bytes or b"|40880000|bfc00000|" not in applied_bytes:
            raise RuntimeError("Kurtarma uygulama sonrasında beklenen (4.25, -1.50) sahnesi kaydedilmedi.")
        if os.path.lexists(autosave_file):
            raise RuntimeError("Kurtarma uygulama sonrasında .autosave temizlenmedi.")

        # 3b. Kurtarılıp kaydedilen sahneyi yeni süreçte yeniden açıp kalıcılığı doğrula
        run_editor(editor, "--test-recovery-verify", proj, env, "x=4.25 y=-1.50")

        # 4. Eski proje (engine=1.28.0) yedekle, taşı (engine=VERSION) ve önceki sürüme dön
        legacy = root / "eski-proje"
        (legacy / "scenes").mkdir(parents=True)
        (legacy / "assets").mkdir()
        write_mtproj(legacy, "Eski Proje", LEGACY_ENGINE_VERSION)
        legacy_scene = legacy / "scenes/main.mtscene"
        _write_bytes_atomic(legacy_scene, orig_v1_scene_bytes)
        _validate_checksummed_file(legacy_scene, "mathot-scene-v1")

        backup = root / "eski-proje.bak"
        shutil.copytree(legacy, backup)
        orig_hash = dir_digest(legacy)

        # Taşıma: eski projeyi aç, yeni nesne+kural kaydet ve sürüm alanını güncelle
        run_editor(
            editor,
            "--test-recovery-migrate",
            legacy,
            env,
            f"migrate_state engine={LEGACY_ENGINE_VERSION} nodes=2 rules=1",
        )
        _validate_checksummed_file(legacy_scene, "mathot-scene-v1")
        _validate_checksummed_file(legacy / "scenes/main.mtscene.rules", "mathot-rules-v1")
        write_mtproj(legacy, "Eski Proje", version)

        # Taşınmış projeyi yeni süreçte salt okunur doğrula
        run_editor(
            editor,
            "--test-recovery-verify",
            legacy,
            env,
            f"verify_state engine={version} nodes=2 rules=1",
        )

        # Önceki sürüme dönüş: yedekten geri yükle ve yeni süreçte doğrula
        shutil.rmtree(legacy)
        shutil.copytree(backup, legacy)
        if dir_digest(legacy) != orig_hash:
            raise RuntimeError("Yedek geri dönüş sağlama toplamı uyuşmuyor")
        if os.path.lexists(legacy / "scenes/main.mtscene.rules"):
            raise RuntimeError("Yedekten dönüşte beklenmeyen yan dosya var")
        _validate_checksummed_file(legacy / "project.mtproj", "mathot-project-v1")
        _validate_checksummed_file(legacy_scene, "mathot-scene-v1")
        run_editor(
            editor,
            "--test-recovery-verify",
            legacy,
            env,
            f"verify_state engine={LEGACY_ENGINE_VERSION} nodes=1 rules=0",
        )

        summary = {
            "version": version,
            "discard": [0.0, 0.0],
            "apply": [4.25, -1.5],
            "ui": True,
            "compact": True,
            "corrupt_guard": True,
            "reopen": True,
            "migrated_version": version,
            "rollback_version": LEGACY_ENGINE_VERSION,
            "legacy_sha256": orig_hash,
        }
        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], summary)

    print(
        f"recovery_ok discard=(0.00,0.00) apply=(4.25,-1.50) ui=1 compact=1 "
        f"corrupt_guard=1 reopen=1 migrated={version} rollback={LEGACY_ENGINE_VERSION} sha={orig_hash[:12]}"
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

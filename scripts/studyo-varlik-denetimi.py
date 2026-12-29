"""#72: Varlık bağımlılık denetimi, büyük/küçük harf çakışması, onarım ve doğrulama testi."""
import argparse
import errno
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
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
CHECKSUM_RE = re.compile(r"^checksum=([0-9a-f]{16})$")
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


def _validate_repo_root(raw: str | None) -> Path:
    if raw is None:
        root_raw = Path(__file__).resolve().parent.parent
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
    return resolved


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


def _validate_executable(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if os.name != "nt" and not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {raw}")
    return resolved


def _validate_png_fixture(raw: Path | str, label: str) -> Path:
    path = _validate_regular_file(raw, label, require_nonempty=True)
    data = path.read_bytes()
    if len(data) <= 33 or not data.startswith(PNG_SIGNATURE):
        raise ValueError(f"{label} geçerli PNG imzasına sahip değil: {path}")
    offset = 8
    ihdr_seen = iend_seen = False
    idat_parts: list[bytes] = []
    while offset + 12 <= len(data):
        (length,) = struct.unpack_from(">I", data, offset)
        ctype = data[offset + 4 : offset + 8]
        p_start = offset + 8
        p_end = p_start + length
        crc_end = p_end + 4
        if crc_end > len(data):
            raise ValueError(f"{label} PNG parçası kesik: {path}")
        payload = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        if crc_got != (zlib.crc32(ctype + payload) & 0xFFFFFFFF):
            raise ValueError(f"{label} PNG CRC32 uyuşmuyor: {path}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"{label} PNG IHDR geçersiz: {path}")
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if w <= 0 or h <= 0 or bit_depth == 0 or comp != 0 or filt != 0 or interlace not in (0, 1):
                raise ValueError(f"{label} PNG IHDR alanları geçersiz: {path}")
            if color_type not in (0, 2, 3, 4, 6):
                raise ValueError(f"{label} PNG renk türü geçersiz: {path}")
            ihdr_seen = True
        elif ctype == b"IDAT" and length > 0:
            idat_parts.append(payload)
        elif ctype == b"IEND":
            if length != 0:
                raise ValueError(f"{label} PNG IEND geçersiz: {path}")
            offset = crc_end
            iend_seen = True
            break
        offset = crc_end
    if not ihdr_seen or not iend_seen or offset != len(data) or not idat_parts:
        raise ValueError(f"{label} PNG yapısı eksik veya fazladan veri içeriyor: {path}")
    try:
        raw_pixels = zlib.decompress(b"".join(idat_parts))
    except zlib.error as exc:
        raise ValueError(f"{label} PNG IDAT açılamadı: {path}") from exc
    if not raw_pixels:
        raise ValueError(f"{label} PNG piksel verisi boş: {path}")
    return path


def _validate_wav_fixture(raw: Path | str, label: str) -> Path:
    path = _validate_regular_file(raw, label, require_nonempty=True)
    data = path.read_bytes()
    if len(data) < 44 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError(f"{label} geçerli bir RIFF/WAVE dosyası değil: {path}")
    (riff_size,) = struct.unpack_from("<I", data, 4)
    if riff_size < 36 or riff_size + 8 > len(data):
        raise ValueError(f"{label} WAV RIFF boyutu geçersiz: {path}")
    pos = 12
    end = riff_size + 8
    has_fmt = False
    has_data = False
    while pos + 8 <= end:
        cid = data[pos : pos + 4]
        (csize,) = struct.unpack_from("<I", data, pos + 4)
        cstart = pos + 8
        cend = cstart + csize
        if cend > end:
            raise ValueError(f"{label} WAV parçası kesik: {path}")
        if cid == b"fmt " and csize >= 16:
            has_fmt = True
        elif cid == b"data" and csize > 0:
            has_data = True
        pos = cend + (csize & 1)
    if not has_fmt or not has_data:
        raise ValueError(f"{label} WAV içinde fmt veya boş olmayan data parçası eksik: {path}")
    return path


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


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def _verify_checksummed_file(path: Path, expected_header: str) -> None:
    _validate_regular_file(path, path.name, require_nonempty=True)
    raw = path.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"NUL baytı içeriyor: {path}")
    prefix = f"{expected_header}\nchecksum=".encode("utf-8")
    if not raw.startswith(prefix) or len(raw) < len(prefix) + 17:
        raise RuntimeError(f"Geçersiz başlık ({expected_header}): {path}")
    csum_line = raw[len(expected_header) + 1 : len(prefix) + 16].decode("ascii", errors="strict")
    m = CHECKSUM_RE.fullmatch(csum_line)
    if not m or raw[len(prefix) + 16 : len(prefix) + 17] != b"\n":
        raise RuntimeError(f"Geçersiz sağlama toplamı satırı: {path}")
    body = raw[len(prefix) + 17 :]
    if body and not body.endswith(b"\n"):
        raise RuntimeError(f"Satır sonu kesik: {path}")
    if fnv1a_64(body) != m.group(1):
        raise RuntimeError(f"FNV-1a sağlama toplamı uyuşmuyor: {path}")


def _resolve_fixtures_dir(repo_root: Path, editor: Path) -> Path:
    candidates = (repo_root / "tests/fixtures", repo_root / "fixtures", editor.parent / "fixtures")
    for cand in candidates:
        if os.path.lexists(cand):
            existed, resolved = _walk_check_no_symlinks(cand, True, "fixtures")
            if existed:
                return resolved
    raise ValueError(f"fixtures dizini bulunamadı: {candidates[0]}")


def _resolve_auditor(repo_root: Path, editor: Path) -> Path:
    candidates = (repo_root / "scripts/varlik-denetle.py", editor.parent / "scripts/varlik-denetle.py")
    for cand in candidates:
        if os.path.lexists(cand):
            return _validate_regular_file(cand, "varlik-denetle.py", require_nonempty=True)
    raise ValueError(f"varlik-denetle.py bulunamadı: {candidates[0]}")


def _parse_audit_report(raw_stdout: str) -> dict:
    try:
        rep = json.loads(raw_stdout)
    except json.JSONDecodeError as exc:
        raise RuntimeError(f"Denetim JSON çıktısı bozuk: {raw_stdout}") from exc
    if not isinstance(rep, dict):
        raise RuntimeError(f"Denetim JSON çıktısı nesne değil: {raw_stdout}")
    expected_types = {
        "used": dict,
        "missing": dict,
        "duplicates": list,
        "unused": list,
        "case_conflicts": list,
    }
    for key, typ in expected_types.items():
        if key not in rep or not isinstance(rep[key], typ):
            raise RuntimeError(f"Denetim JSON alanında tür/anahtar hatası ({key}): {raw_stdout}")
    return rep


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("editor")
    parser.add_argument("--json-out", default=None)
    parser.add_argument("--repo-root", default=None)
    args = parser.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    editor = _validate_executable(args.editor, "editor")
    auditor = _resolve_auditor(repo_root, editor)
    fixtures = _resolve_fixtures_dir(repo_root, editor)
    red_png = _validate_png_fixture(fixtures / "images/red.png", "red.png")
    green_png = _validate_png_fixture(fixtures / "images/green.png", "green.png")
    tone_wav = _validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")

    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, {editor, auditor})

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "tasinan_proje"
        env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}

        # 1. İki görsel + sesli temel projeyi gerçek editörle üret
        build_res = subprocess.run(
            [str(editor), "--test-nocode-build", str(proj), str(red_png), str(green_png), str(tone_wav)],
            cwd=editor.parent,
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if build_res.returncode != 0:
            raise RuntimeError(
                f"--test-nocode-build başarısız (rc={build_res.returncode}): {build_res.stdout} {build_res.stderr}"
            )
        for req_rel in (
            "project.mtproj",
            "scenes/main.mtscene",
            "scenes/main.mtscene.rules",
            "assets/red.png",
            "assets/green.png",
            "assets/tone.wav",
        ):
            _validate_regular_file(proj / req_rel, req_rel, require_nonempty=True)

        # 2. Yinelenen ve kullanılmayan varlıklar ekle (silme yapılmayacak)
        shutil.copy2(proj / "assets/red.png", proj / "assets/red_kopya.png")
        unused_marker = b"unused-marker-bytes"
        _write_bytes_atomic(proj / "assets/kullanilmayan.png", unused_marker)

        # 3. İkinci sahne ekle: eksik varlık + büyük/küçük harf uyuşmazlığı
        s2_body = (
            b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Kule|assets/RED.png\n"
            b"2|0|3f800000|00000000|00000000|3f800000|3f800000|1|Kayip|assets/eksik_dusman.png\n"
        )
        _write_bytes_atomic(
            proj / "scenes/level2.mtscene",
            b"mathot-scene-v1\nchecksum=" + fnv1a_64(s2_body).encode("ascii") + b"\n" + s2_body,
        )
        rules_path = proj / "scenes/main.mtscene.rules"
        rlines = rules_path.read_text(encoding="utf-8", errors="strict").splitlines()
        if len(rlines) < 3:
            raise RuntimeError(f"Beklenen kural satırları eksik: {rules_path}")
        rbody = ("\n".join(line.replace("assets/tone.wav", "assets/TONE.WAV") for line in rlines[2:]) + "\n").encode("utf-8")
        _write_bytes_atomic(
            rules_path,
            b"mathot-rules-v1\nchecksum=" + fnv1a_64(rbody).encode("ascii") + b"\n" + rbody,
        )

        # 4. İlk denetim (silme yapmadan tüm kategoriler + bağımlı sahneler)
        r1 = subprocess.run(
            [sys.executable, str(auditor), str(proj), "--json"],
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if r1.returncode != 0:
            raise RuntimeError(f"İlk varlık denetimi başarısız (rc={r1.returncode}): {r1.stdout} {r1.stderr}")
        rep1 = _parse_audit_report(r1.stdout)
        if (
            rep1["missing"] != {"assets/eksik_dusman.png": ["scenes/level2.mtscene"]}
            or len(rep1["duplicates"]) != 1
            or "assets/kullanilmayan.png" not in rep1["unused"]
            or len(rep1["case_conflicts"]) != 2
        ):
            raise RuntimeError(f"Beklenen denetim raporu eşleşmedi:\n{r1.stdout}")

        if not (proj / "assets/kullanilmayan.png").is_file() or (proj / "assets/kullanilmayan.png").read_bytes() != unused_marker:
            raise RuntimeError("Denetim sırasında kullanılmayan dosya silindi veya değiştirildi")

        # 5. Onarım: harf uyuşmazlıkları + eksik varlık eşleme
        r2 = subprocess.run(
            [
                sys.executable,
                str(auditor),
                str(proj),
                "--repair",
                "--remap",
                "assets/eksik_dusman.png=assets/green.png",
                "--json",
            ],
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if r2.returncode != 0:
            raise RuntimeError(f"Varlık onarımı başarısız (rc={r2.returncode}): {r2.stdout} {r2.stderr}")
        rep2 = _parse_audit_report(r2.stdout)
        if rep2["missing"] != {} or rep2["case_conflicts"] != [] or "assets/green.png" not in rep2["used"]:
            raise RuntimeError(f"Onarım sonrası hata kaldı:\n{r2.stdout}")

        if not (proj / "assets/kullanilmayan.png").is_file() or (proj / "assets/kullanilmayan.png").read_bytes() != unused_marker:
            raise RuntimeError("Onarım sırasında kullanılmayan dosya silindi veya değiştirildi")
        leftover_tmps = list((proj / "scenes").glob("*.tmp"))
        if leftover_tmps:
            raise RuntimeError(f"Onarım sonrası geçici dosya kaldı: {leftover_tmps}")
        _verify_checksummed_file(proj / "scenes/level2.mtscene", "mathot-scene-v1")
        _verify_checksummed_file(proj / "scenes/main.mtscene.rules", "mathot-rules-v1")

        # 6. Onarım sonrası gerçek editörde yeni süreçte aç ve görsel+ses akışını doğrula
        play = subprocess.run(
            [str(editor), "--test-nocode-play", str(proj)],
            cwd=editor.parent,
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if play.returncode != 0:
            raise RuntimeError(f"Onarım sonrası oynatma başarısız (rc={play.returncode}): {play.stdout} {play.stderr}")
        if "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1" not in play.stdout:
            raise RuntimeError(f"Onarım sonrası oynatma çıktısı eşleşmedi:\n{play.stdout}\n{play.stderr}")

        summary = {
            "before": {
                "missing": len(rep1["missing"]),
                "duplicates": len(rep1["duplicates"]),
                "unused": len(rep1["unused"]),
                "case_conflicts": len(rep1["case_conflicts"]),
            },
            "after": {
                "missing": len(rep2["missing"]),
                "duplicates": len(rep2["duplicates"]),
                "unused": len(rep2["unused"]),
                "case_conflicts": len(rep2["case_conflicts"]),
            },
            "unused_preserved": True,
            "checksums_verified": True,
            "play_verified": True,
            "audio": 1,
        }
        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], summary)

        print(
            f"asset_audit_ok before=(missing={len(rep1['missing'])},dup={len(rep1['duplicates'])},"
            f"unused={len(rep1['unused'])},case={len(rep1['case_conflicts'])}) "
            f"after=(missing=0,case=0) audio=1"
        )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

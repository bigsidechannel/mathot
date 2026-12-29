"""#100: Editörden tek düğmeyle bağımsız oyun paketi üretme ve temiz dizinde oynatma."""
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
UINT_RE = re.compile(r"^[0-9]+$")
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


def _resolve_fixtures_dir(repo_root: Path, editor: Path) -> Path:
    candidates = (repo_root / "tests/fixtures", repo_root / "fixtures", editor.parent / "fixtures")
    for cand in candidates:
        if os.path.lexists(cand):
            existed, resolved = _walk_check_no_symlinks(cand, True, "fixtures")
            if existed:
                return resolved
    raise ValueError(f"fixtures dizini bulunamadı: {candidates[0]}")


def _validate_exported_bundle_dir(bundle_dir: Path, required_rels: tuple[str, ...]) -> None:
    resolved = _validate_dir_tree_no_symlinks(bundle_dir, "dışa aktarılan paket", require_nonempty=True)
    launcher_name = "oyna.bat" if os.name == "nt" else "oyna.sh"
    player_name = "mathot-player.exe" if os.name == "nt" else "mathot-player"
    launcher = _validate_executable(resolved / launcher_name, launcher_name)
    player = _validate_executable(resolved / player_name, player_name)
    if launcher == player:
        raise RuntimeError("Başlatıcı ve oyuncu aynı dosya olamaz.")
    for rel in ("VERSION.txt", "LICENSES/third_party.md", "project/project.mtproj", *required_rels):
        _validate_regular_file(resolved / rel, rel, require_nonempty=True)
    _validate_dir_tree_no_symlinks(resolved / "editor-data", "paket editor-data", require_nonempty=True)


def parse_player_project_ok(text: str) -> dict[str, int]:
    matched_line: str | None = None
    for raw_line in text.splitlines():
        parts = raw_line.strip().split()
        if parts and parts[0] == "PLAYER_PROJECT_OK":
            if matched_line is not None:
                raise RuntimeError("Yinelenen PLAYER_PROJECT_OK satırı bulundu.")
            matched_line = raw_line.strip()
    if matched_line is None:
        raise RuntimeError(f"Beklenen PLAYER_PROJECT_OK satırı yok: {text}")
    parsed: dict[str, int] = {}
    for tok in matched_line.split()[1:]:
        if "=" not in tok:
            raise RuntimeError(f"Hatalı PLAYER_PROJECT_OK belirteci: {tok!r}")
        k, v = tok.split("=", 1)
        if not k or not UINT_RE.fullmatch(v):
            raise RuntimeError(f"Geçersiz PLAYER_PROJECT_OK alanı: {tok!r}")
        if k in parsed:
            raise RuntimeError(f"Yinelenen PLAYER_PROJECT_OK alanı: {k}")
        parsed[k] = int(v)
    for req in ("nodes", "rules", "frames"):
        if req not in parsed:
            raise RuntimeError(f"PLAYER_PROJECT_OK eksik alan: {req}")
    return parsed


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("editor")
    parser.add_argument("--json-out", default=None)
    parser.add_argument("--repo-root", default=None)
    args = parser.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    editor = _validate_executable(args.editor, "editor")
    player_name = "mathot-player.exe" if os.name == "nt" else "mathot-player"
    sibling_player = _validate_executable(editor.parent / player_name, player_name)
    _validate_dir_tree_no_symlinks(editor.parent / "editor-data", "editor-data", require_nonempty=True)

    fixtures = _resolve_fixtures_dir(repo_root, editor)
    red = _validate_png_fixture(fixtures / "images/red.png", "red.png")
    green = _validate_png_fixture(fixtures / "images/green.png", "green.png")
    wav = _validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")

    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, {editor, sibling_player})

    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "oyun_projesi"
        out_pkg = root / "paket_cikti"
        clean_dir = root / "temiz_sistem" / "oyun"

        build_res = subprocess.run(
            [str(editor), "--test-nocode-build", str(proj), str(red), str(green), str(wav)],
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
        _validate_regular_file(proj / "scenes/main.mtscene", "scenes/main.mtscene")
        selection = Path("scenes/main.mtscene.selection")
        _validate_regular_file(proj / selection, selection.as_posix())

        autosave = Path("scenes/main.mtscene.autosave")
        _write_bytes_atomic(proj / autosave, (proj / "scenes/main.mtscene").read_bytes())

        res = subprocess.run(
            [str(editor), "--test-export-game", str(proj), str(out_pkg)],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if res.returncode != 0:
            raise RuntimeError(
                f"--test-export-game başarısız (rc={res.returncode}): {res.stdout} {res.stderr}"
            )
        if "export_game_ok files=6 guard=preserved" not in res.stdout.splitlines():
            raise RuntimeError(res.stdout + res.stderr)

        if not (proj / selection).is_file() or os.path.lexists(out_pkg / "project" / selection):
            raise RuntimeError("Seçim dosyası yalnızca editör projesinde kalmalı.")
        if not (proj / autosave).is_file() or os.path.lexists(out_pkg / "project" / autosave):
            raise RuntimeError("Kurtarma kopyası yalnızca editör projesinde kalmalı.")
        _validate_exported_bundle_dir(
            out_pkg,
            ("project/scenes/main.mtscene", "project/assets/red.png", "project/assets/green.png", "project/assets/tone.wav"),
        )

        clean_dir.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(out_pkg), str(clean_dir))
        shutil.rmtree(proj)

        launcher = clean_dir / ("oyna.bat" if os.name == "nt" else "oyna.sh")
        play = subprocess.run(
            [str(launcher), "--smoke-frames", "5"],
            cwd=clean_dir.parent,
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if play.returncode != 0:
            raise RuntimeError(f"Taşınan paket oynatılamadı (rc={play.returncode}): {play.stdout} {play.stderr}")
        m1 = parse_player_project_ok(play.stdout)
        if m1["nodes"] != 2 or m1["rules"] != 4 or m1["frames"] != 5:
            raise RuntimeError(f"Tek sahne player ölçümleri uyuşmuyor: {m1}")

        # #110/#113: İki sahneli + alt klasör varlıklı projeyi paketle, boşluk ve
        # Türkçe karakterli dizine taşı ve oyna.sh ile sına.
        m_proj = root / "iki_sahne_proje"
        m_out = root / "iki_sahne_paket"
        m_clean = root / "temiz sistem" / "Oyun Paketi Şölen"
        ms_res = subprocess.run(
            [str(editor), "--test-multi-scene", str(m_proj)],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if ms_res.returncode != 0:
            raise RuntimeError(
                f"--test-multi-scene başarısız (rc={ms_res.returncode}): {ms_res.stdout} {ms_res.stderr}"
            )
        sub_asset = m_proj / "assets" / "sub" / "hero.png"
        sub_asset.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(red, sub_asset)
        res2 = subprocess.run(
            [str(editor), "--test-export-game", str(m_proj), str(m_out)],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if res2.returncode != 0:
            raise RuntimeError(
                f"İki sahneli --test-export-game başarısız (rc={res2.returncode}): {res2.stdout} {res2.stderr}"
            )
        if "export_game_ok files=6 guard=preserved" not in res2.stdout.splitlines():
            raise RuntimeError(res2.stdout + res2.stderr)
        _validate_exported_bundle_dir(
            m_out,
            ("project/scenes/main.mtscene", "project/scenes/scene2.mtscene", "project/assets/sub/hero.png"),
        )
        m_clean.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(m_out), str(m_clean))
        shutil.rmtree(m_proj)
        launcher2 = m_clean / ("oyna.bat" if os.name == "nt" else "oyna.sh")
        play2 = subprocess.run(
            [str(launcher2), "--smoke-frames", "20"],
            cwd=m_clean.parent,
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if play2.returncode != 0:
            raise RuntimeError(f"İki sahneli taşınan paket oynatılamadı (rc={play2.returncode}): {play2.stdout} {play2.stderr}")
        m2 = parse_player_project_ok(play2.stdout)
        if m2 != {"nodes": 2, "rules": 0, "frames": 20, "score": 0}:
            raise RuntimeError(f"İki sahneli player ölçümleri uyuşmuyor: {m2}")
        if "PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2" not in play2.stdout.splitlines():
            raise RuntimeError(play2.stdout + play2.stderr)

        summary = {
            "moved_clean": True,
            "unicode_space": True,
            "multi_scene_export": True,
            "guard_preserved": True,
            "single_scene_player": m1,
            "multi_scene_player": m2,
            "scene_switch_target": "scenes/scene2.mtscene",
        }
        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], summary)

    print("editor_export_game_ok moved_clean=1 unicode_space=1 multi_scene_export=1 PLAYER_PROJECT_OK")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

"""Mathot'un taşınabilir görev rehberleri ve doğrudan bağımlılık sınırları."""
import argparse
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import unicodedata
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
_SCRIPTS_DIR = str(Path(__file__).resolve().parent)
if _SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, _SCRIPTS_DIR)
from studio_png import read_png

REQUIRED = set("architecture c23 conduct documentation editor implement memory performance review testing ui-design verify vulkan".split())
PANELS = {"panels", "inspector_panel", "hierarchy_panel", "drawer", "drawer_tabs", "drawer_tabs_fx", "widgets", "view"}
SHARED = {
    "theme", "draw", "world", "map_runtime", "library", "library_assets", "atlas", "sim", "sim_physics", "sim_runtime", "sim_anim", "sim_timeline", "sim_lighting", "frame_metrics",
    "input_actions", "gamepad", "game_ui", "audio_mixer", "camera2d", "tile_physics", "tile_phys_adv",
    "particles_mat", "fsm_save", "nav_anim", "nav_anim_adv", "hot_reload", "ai_script",
    "asset_pipeline", "live_debug", "export_pak",
}
BLOCKED_SYS_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
RESERVED_WIN_NAMES = (
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
SCHEME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9+.-]*:")
PERSONAL_PATH_RE = re.compile(r"~/|/home/|/Users/|/root/|[A-Za-z]:[\\/][Uu]sers[\\/]|\.codex/skills/")
VISUAL_SPECS = (
    ("1360x824", (1360, 824)),
    ("960x660", (960, 660)),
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
    if normalized == "/" or normalized in ("/dev", "/proc", "/sys") or normalized.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    if path == Path("/"):
        return True
    return any(path == sys_root or path.is_relative_to(sys_root) for sys_root in BLOCKED_SYS_ROOTS)


def _validate_dir(raw: Path | str, label: str) -> Path:
    path_raw, raw_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(path_raw, raw_text):
        raise ValueError(f"Sistem veya aygıt yolu kullanılamaz: {path_raw}")
    try:
        st = os.lstat(path_raw)
    except OSError as exc:
        raise ValueError(f"{label} bulunamadı: {path_raw}") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path_raw}")
    if not stat.S_ISDIR(st.st_mode):
        raise ValueError(f"{label} bir klasör değil: {path_raw}")
    resolved = path_raw.resolve(strict=True)
    if _is_blocked_system_path(resolved, raw_text):
        raise ValueError(f"Sistem veya aygıt yolu kullanılamaz: {path_raw}")
    return resolved


def _has_symlink_between(root_resolved: Path, target_raw: Path) -> bool:
    norm_text = os.path.normpath(str(target_raw))
    candidate = Path(norm_text)
    if not candidate.is_absolute():
        candidate = Path(os.path.normpath(str(root_resolved / candidate)))
    try:
        rel = candidate.relative_to(root_resolved)
    except ValueError:
        return True
    current = root_resolved
    for part in rel.parts:
        current = current / part
        try:
            st = os.lstat(current)
        except OSError:
            return False
        if stat.S_ISLNK(st.st_mode):
            return True
    return False


def read(path):
    target = Path(path)
    try:
        st = os.lstat(target)
    except OSError as exc:
        raise ValueError(f"Dosya bulunamadı: {target}") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"Sembolik bağlantı kabul edilmez: {target}")
    if not stat.S_ISREG(st.st_mode):
        raise ValueError(f"Normal dosya değil: {target}")
    raw = target.read_bytes()
    if b"\x00" in raw:
        raise ValueError(f"NUL baytı içeriyor: {target}")
    try:
        return raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise ValueError(f"Geçerli UTF-8 değil: {target}") from exc


def _extract_markdown_anchors(md_text: str) -> set[str]:
    anchors = set(re.findall(r'<a\s+[^>]*(?:id|name)\s*=\s*["\']([^"\']+)["\']', md_text, re.I))
    counts: dict[str, int] = {}
    for line in md_text.splitlines():
        match = re.match(r"^#{1,6}\s+(.+?)\s*#*$", line)
        if not match:
            continue
        title = match.group(1)
        title = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", title)
        title = title.replace("`", "").strip().lower()
        cleaned = []
        for ch in title:
            cat = unicodedata.category(ch)
            if cat.startswith(("L", "N")) or ch in ("-", "_"):
                cleaned.append(ch)
            elif ch.isspace():
                cleaned.append("-")
        slug = "".join(cleaned)
        if not slug:
            continue
        seen = counts.get(slug, 0)
        counts[slug] = seen + 1
        anchors.add(slug if seen == 0 else f"{slug}-{seen}")
    return anchors


def boundaries(path, body):
    errors = []
    for line, row in enumerate(body.splitlines(), 1):
        match = re.match(r'^\s*#\s*include\s*[<"]([^">]+)', row)
        if match:
            header = match[1]
            parts = Path(header).parts
            if ((not path.startswith("examples/") and ("examples" in parts or "studio" in parts)) or
                    (not path.startswith(("src/editor/", "include/mathot/editor", "src/game_runtime/"))
                     and path != "include/mathot/mathot.h" and header.startswith("mathot/editor")) or
                    (path.startswith(("include/", "src/core/", "src/math/", "src/editor/"))
                     and header.startswith(("SDL3/", "vulkan/")))):
                errors.append(f"{path}:{line} yasak doğrudan bağımlılık {header}")
        if path.startswith("apps/studio/") and Path(path).stem in PANELS:
            if re.search(r'\b0x[0-9a-fA-F]{6,8}(?:[uU])?\b', row.split("//")[0]):
                errors.append(f"{path}:{line} renk için theme.c belirteci kullan")
    return errors


def targets(body):
    errors = []
    if not re.search(r'\badd_executable\s*\(\s*mathot_player\b', body):
        errors.append("mathot_player hedefi eksik")
    if not re.search(r'\badd_library\s*\(\s*mathot_studio_runtime\b', body):
        errors.append("mathot_studio_runtime hedefi eksik")
    for cmd, name, args in re.findall(
            r'\b(add_library|add_executable|target_sources|target_link_libraries)\s*\(\s*(mathot_player|mathot_studio_runtime)\b([^)]*)\)', body):
        if "mathot_editor_app" in args:
            errors.append(f"{name} editöre bağlanıyor")
        for source in re.findall(r'[\w./-]+\.c\b', args):
            allowed = {"apps/player/player.c"} if name == "mathot_player" else (
                {f"src/game_runtime/{stem}.c" for stem in SHARED}
                | {f"apps/studio/{stem}.c" for stem in SHARED}
            )
            if source not in allowed:
                errors.append(f"{name} beklenmeyen kaynak {source}")
    if not re.search(r'target_link_libraries\(mathot_player\b[^)]*\bmathot_studio_runtime\b', body):
        errors.append("Player ortak oynatma hedefine bağlı değil")
    return errors


def guides(root):
    root_path = Path(root)
    try:
        root_resolved = _validate_dir(root_path, "Kök dizin")
    except ValueError as exc:
        return [f"Geçersiz kök dizin: {root} ({exc})"]
    errors = []
    try:
        index = read(root_resolved / "docs/MODUL_HARITASI.md")
    except ValueError as exc:
        errors.append(f"docs/MODUL_HARITASI.md okunamadı: {exc}")
        index = ""
    found = set()
    skill_pages = []
    agents_dir = root_resolved / ".agents"
    skills_dir = agents_dir / "skills"
    if os.path.lexists(agents_dir) and agents_dir.is_symlink():
        errors.append(".agents depodan bağımsız kopyalanamıyor")
    elif os.path.lexists(skills_dir) and skills_dir.is_symlink():
        errors.append(".agents/skills depodan bağımsız kopyalanamıyor")
    elif os.path.lexists(skills_dir) and not stat.S_ISDIR(os.lstat(skills_dir).st_mode):
        errors.append(".agents/skills bir klasör değil")
    elif skills_dir.is_dir():
        for entry in sorted(skills_dir.iterdir()):
            name = entry.name
            if entry.is_symlink():
                errors.append(f"{name} depodan bağımsız kopyalanamıyor")
                continue
            if not name.startswith("mathot-") or not stat.S_ISDIR(os.lstat(entry).st_mode):
                continue
            skill = entry / "SKILL.md"
            if not os.path.lexists(skill):
                continue
            try:
                skill_st = os.lstat(skill)
            except OSError:
                continue
            if stat.S_ISLNK(skill_st.st_mode) or not stat.S_ISREG(skill_st.st_mode):
                errors.append(f"{name} depodan bağımsız kopyalanamıyor")
                continue
            has_nested_symlink = False
            for dirpath, dirnames, filenames in os.walk(entry, topdown=True, followlinks=False):
                parent = Path(dirpath)
                for item in (*dirnames, *filenames):
                    if stat.S_ISLNK(os.lstat(parent / item).st_mode):
                        has_nested_symlink = True
                        break
                if has_nested_symlink:
                    break
            if has_nested_symlink:
                errors.append(f"{name} depodan bağımsız kopyalanamıyor")
                continue
            try:
                text = read(skill)
            except ValueError as exc:
                errors.append(f"{name} okunamadı: {exc}")
                continue
            if not text.strip():
                errors.append(f"{name} boş olamaz")
                continue
            found.add(name.removeprefix("mathot-"))
            skill_pages.append((skill, text))
            if not re.match(r'---\nname: ' + re.escape(name) + r'\ndescription: \S[^\n]*\n---\n', text):
                errors.append(f"{name} başlık veya dizin adı hatalı")
            if skill.relative_to(root_resolved).as_posix() not in index:
                errors.append(f"{name} haritada yok")
            if not skill.resolve().is_relative_to(root_resolved):
                errors.append(f"{name} depodan bağımsız kopyalanamıyor")
            for link in re.findall(r'\]\(([^)\n]*)\)', text):
                if (
                    not link
                    or link != link.strip()
                    or any(ord(c) < 32 or ord(c) == 127 for c in link)
                    or "\\" in link
                    or "://" in link
                    or SCHEME_RE.match(link)
                ):
                    errors.append(f"{name} geçersiz kaynak {link}")
                    continue
                target_part, sep, fragment = link.partition("#")
                if sep == "#" and not fragment:
                    errors.append(f"{name} geçersiz kaynak {link}")
                    continue
                if target_part:
                    if target_part.startswith("/"):
                        errors.append(f"{name} geçersiz kaynak {link}")
                        continue
                    raw_dest = skill.parent / target_part
                    if not os.path.lexists(raw_dest) or stat.S_ISLNK(os.lstat(raw_dest).st_mode):
                        errors.append(f"{name} geçersiz kaynak {link}")
                        continue
                    dest = raw_dest.resolve()
                    if (
                        _is_blocked_system_path(dest, target_part)
                        or not dest.is_relative_to(root_resolved)
                        or _has_symlink_between(root_resolved, raw_dest)
                        or not stat.S_ISREG(os.lstat(dest).st_mode)
                    ):
                        errors.append(f"{name} geçersiz kaynak {link}")
                        continue
                else:
                    dest = skill.resolve()
                if sep == "#" and dest.suffix.lower() == ".md":
                    try:
                        dest_text = read(dest)
                    except ValueError:
                        errors.append(f"{name} geçersiz kaynak {link}")
                        continue
                    if unquote(fragment) not in _extract_markdown_anchors(dest_text):
                        errors.append(f"{name} geçersiz kaynak {link}")
    for key in sorted(REQUIRED - found):
        errors.append(f"Eksik beceri mathot-{key}")

    pages_to_scan = [root_resolved / "AGENTS.md"]
    komutlar_dir = root_resolved / "komutlar"
    if os.path.lexists(komutlar_dir):
        if komutlar_dir.is_symlink():
            errors.append("komutlar sembolik bağlantı olamaz")
        elif stat.S_ISDIR(os.lstat(komutlar_dir).st_mode):
            for entry in sorted(komutlar_dir.iterdir()):
                if entry.suffix == ".txt":
                    pages_to_scan.append(entry)
    for page in pages_to_scan:
        try:
            page_text = read(page)
        except ValueError as exc:
            errors.append(f"{page.name} okunamadı: {exc}")
            continue
        if PERSONAL_PATH_RE.search(page_text):
            errors.append(f"{page.name} kişisel yola bağlı")
    for skill_path, skill_text in skill_pages:
        if PERSONAL_PATH_RE.search(skill_text):
            errors.append(f"{skill_path.name} kişisel yola bağlı")
    return errors


def check(root=ROOT):
    root_resolved = _validate_dir(root, "Kök dizin")
    cmake_body = read(root_resolved / "CMakeLists.txt")
    errors = guides(root_resolved) + targets(cmake_body)
    for folder in ("src", "include", "apps/studio"):
        fdir = root_resolved / folder
        if not os.path.lexists(fdir):
            errors.append(f"{folder} dizini bulunamadı")
            continue
        if fdir.is_symlink() or not stat.S_ISDIR(os.lstat(fdir).st_mode):
            errors.append(f"{folder} geçerli bir klasör değil")
            continue
        code_count = 0
        for dirpath, dirnames, filenames in os.walk(fdir, topdown=True, followlinks=False):
            dirnames.sort()
            filenames.sort()
            parent = Path(dirpath)
            keep_dirs = []
            for dname in dirnames:
                dp = parent / dname
                dst = os.lstat(dp)
                if stat.S_ISLNK(dst.st_mode):
                    errors.append(f"{dp.relative_to(root_resolved).as_posix()} sembolik bağlantı olamaz")
                elif stat.S_ISDIR(dst.st_mode):
                    keep_dirs.append(dname)
            dirnames[:] = keep_dirs
            for fname in filenames:
                fp = parent / fname
                rel_posix = fp.relative_to(root_resolved).as_posix()
                fst = os.lstat(fp)
                if stat.S_ISLNK(fst.st_mode):
                    errors.append(f"{rel_posix} sembolik bağlantı olamaz")
                    continue
                if not stat.S_ISREG(fst.st_mode):
                    errors.append(f"{rel_posix} normal dosya değil")
                    continue
                if fp.suffix in (".c", ".h", ".cpp"):
                    code_count += 1
                    try:
                        errors.extend(boundaries(rel_posix, read(fp)))
                    except ValueError as exc:
                        errors.append(f"{rel_posix} okunamadı: {exc}")
        if code_count == 0:
            errors.append(f"{folder} içinde kaynak dosyası bulunamadı")
    src_dir = root_resolved / "src"
    if os.path.lexists(src_dir) and not src_dir.is_symlink() and src_dir.is_dir():
        for folder in sorted(src_dir.iterdir()):
            fst = os.lstat(folder)
            if stat.S_ISLNK(fst.st_mode):
                errors.append(f"src/{folder.name} sembolik bağlantı olamaz")
                continue
            if stat.S_ISDIR(fst.st_mode):
                readme = folder / "README.md"
                try:
                    readme_text = read(readme)
                except ValueError:
                    errors.append(f"{folder.name} modül rehberi yok")
                    continue
                if not readme_text.strip():
                    errors.append(f"{folder.name} modül rehberi yok")
    if errors:
        raise SystemExit("\n".join(errors))
    belge_script = root_resolved / "scripts/belge-kontrol.py"
    try:
        bst = os.lstat(belge_script)
    except OSError as exc:
        raise SystemExit(f"scripts/belge-kontrol.py bulunamadı: {exc}") from exc
    if stat.S_ISLNK(bst.st_mode) or not stat.S_ISREG(bst.st_mode) or bst.st_size <= 0:
        raise SystemExit("scripts/belge-kontrol.py geçerli bir normal dosya değil.")
    res = subprocess.run(
        [sys.executable, str(belge_script), "--root", str(root_resolved)],
        cwd=root_resolved,
        check=False,
    )
    if res.returncode != 0:
        raise SystemExit(res.returncode)
    print("Beceri, bağımlılık ve panel rengi kontrolleri geçti.")


def _validate_png_bytes(
    path: Path,
    label: str,
    *,
    expected_size: tuple[int, int] | None = None,
) -> bytes:
    try:
        st = os.lstat(path)
    except OSError as exc:
        raise ValueError(f"{label} bulunamadı: {path}") from exc
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 33:
        raise ValueError(f"{label} geçerli bir PNG dosyası değil: {path}")
    data = path.read_bytes()
    read_png(
        data,
        f"{label} ({path})",
        rgb8=True,
        allow_interlace=True,
        expected_size=expected_size,
    )
    return data


def _find_executable(build_dir: Path, base_name: str) -> Path:
    candidates = [build_dir / base_name]
    if os.name == "nt":
        candidates.append(build_dir / f"{base_name}.exe")
    else:
        candidates.append(build_dir / f"{base_name}.exe")
    for candidate in candidates:
        if not os.path.lexists(candidate):
            continue
        st = os.lstat(candidate)
        if stat.S_ISLNK(st.st_mode):
            raise SystemExit(f"Yürütülebilir dosya sembolik bağlantı olamaz: {candidate}")
        if not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
            raise SystemExit(f"Yürütülebilir dosya geçersiz: {candidate}")
        if os.name != "nt" and not os.access(candidate, os.X_OK):
            raise SystemExit(f"Dosya çalıştırılabilir değil: {candidate}")
        return candidate
    raise SystemExit(f"Yürütülebilir dosya bulunamadı: {build_dir / base_name}")


def compare(build, root=ROOT):
    root_resolved = _validate_dir(root, "Kök dizin")
    build_resolved = _validate_dir(build, "Derleme dizini")
    editor = _find_executable(build_resolved, "mathot-editor")
    player = _find_executable(build_resolved, "mathot-player")
    helper = root_resolved / "scripts/studyo-zorder-hizala.py"
    try:
        hst = os.lstat(helper)
    except OSError as exc:
        raise SystemExit(f"scripts/studyo-zorder-hizala.py bulunamadı: {exc}") from exc
    if stat.S_ISLNK(hst.st_mode) or not stat.S_ISREG(hst.st_mode) or hst.st_size <= 0:
        raise SystemExit("scripts/studyo-zorder-hizala.py geçerli bir dosya değil.")
    references = {}
    for size, expected_size in VISUAL_SPECS:
        name = f"align-zorder-{size}.png"
        references[name] = (
            _validate_png_bytes(
                root_resolved / "docs/ui" / name,
                f"docs/ui/{name}",
                expected_size=expected_size,
            ),
            expected_size,
        )
    with tempfile.TemporaryDirectory() as tmp:
        res = subprocess.run(
            [sys.executable, str(helper), str(editor), str(player), "--shots-dir", tmp],
            cwd=root_resolved,
            check=False,
        )
        if res.returncode != 0:
            raise SystemExit(res.returncode)
        for name, (ref_bytes, expected_size) in references.items():
            actual_bytes = _validate_png_bytes(Path(tmp) / name, name, expected_size=expected_size)
            if ref_bytes != actual_bytes:
                raise SystemExit(f"{name} PNG verisi değişti. Aynı ortamda görsel inceleme gerekli.")
            print(name, "referansla aynı")


def status(root=ROOT):
    root_resolved = _validate_dir(root, "Kök dizin")
    try:
        durum_text = read(root_resolved / "docs/DURUM.md")
    except ValueError as exc:
        raise SystemExit(f"docs/DURUM.md okunamadı: {exc}") from exc
    sections = re.findall(r"^## Sıradaki iş\n(.*?)(?=^## |\Z)", durum_text, re.M | re.S)
    if len(sections) != 1 or not sections[0].strip():
        raise SystemExit("docs/DURUM.md içinde tek bir Sıradaki iş bölümü gerekli.")
    git_bin = shutil.which("git")
    if git_bin is None:
        raise SystemExit("git bulunamadı.")
    for cmd in (
        [git_bin, "--no-optional-locks", "status", "-sb", "-uall"],
        [git_bin, "log", "-1", "--oneline"],
    ):
        res = subprocess.run(cmd, cwd=root_resolved, check=False)
        if res.returncode != 0:
            raise SystemExit(res.returncode)
    print(sections[0])
    print("Görev haritası docs/MODUL_HARITASI.md")


def main(argv=None):
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("--durum", action="store_true", help="Yalnızca yerel durumu göster")
    parser.add_argument("--gorsel", type=str, default=None, help="Aynı ortamda GPU derlemesiyle PNG karşılaştır")
    parser.add_argument("--root", type=str, default=None, help="Doğrulanacak depo kök dizini")
    args = parser.parse_args(argv)
    if args.durum and args.gorsel is not None:
        parser.error("--durum ve --gorsel birlikte kullanılamaz.")
    try:
        target_root = _validate_dir(args.root, "Kök dizin") if args.root is not None else _validate_dir(ROOT, "Kök dizin")
        if args.durum:
            status(target_root)
            return
        check(target_root)
        if args.gorsel is not None:
            compare(args.gorsel, target_root)
    except ValueError as exc:
        raise SystemExit(f"Hata: {exc}") from exc


if __name__ == "__main__":
    main()

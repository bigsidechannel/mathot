"""Yerel beceri, kaynak, test ve doğrudan bağımlılık seçimi. Dosya yazmaz."""
import argparse
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess

ROOT = Path(__file__).resolve().parents[1]
# Anahtarlar görev metnindeki sözcük kökleri. Kaynak ve sınama yolları depo köküne göre.
TASKS = {
    "architecture": ("mimari bağımlılık cmake ayır", "CMakeLists.txt", "tests/kalite_kontrol.py"),
    "c23": ("c23 tüketici api abi", "include/mathot/mathot.h", "scripts/tuketici-kontrol.py"),
    "conduct": ("koordin ajanlı orkestrasyon", "docs/AJAN_ORKESTRASYONU.md", "AGENTS.md"),
    "documentation": ("belge doküman devir sürüm", "docs/DURUM.md", "scripts/belge-kontrol.py"),
    "editor": ("sahne undo seçim prefab düzenle", "apps/studio/workspace.c", "tests/editor_scene.c"),
    "implement": ("uygula işçi geliştir", "AGENTS.md", "docs/KABUL_KRITERLERI.md"),
    "memory": ("bellek sızıntı tahsis asan", "src/editor/tools.c", "tests/editor_tools.c"),
    "performance": ("performans kare hız ölçek gecikme", "src/game_runtime/frame_metrics.c", "tests/editor_scale.c"),
    "review": ("incele risk denetle", "docs/KABUL_KRITERLERI.md", "scripts/kalite-kontrol.py"),
    "testing": ("test regresyon sanitizer", "CMakeLists.txt", "docs/KABUL_KRITERLERI.md"),
    "ui-design": ("arayüz panel ikon tema tasarım", "src/game_runtime/theme.c", "scripts/studyo-zorder-hizala.py"),
    "verify": ("kabul teslim doğrula", "docs/KABUL_KRITERLERI.md", "scripts/kalite-kontrol.py"),
    "vulkan": ("vulkan gpu wayland sunum", "src/renderer/vulkan/present.c", "examples/clear.c"),
}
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
    if normalized == "/" or normalized in ("/dev", "/proc", "/sys") or normalized.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    if path == Path("/"):
        return True
    return any(path == sys_root or path.is_relative_to(sys_root) for sys_root in BLOCKED_SYS_ROOTS)


def _validate_root(raw: Path | str) -> Path:
    root_raw, root_text = _require_safe_path_str(raw, "Kök dizin")
    if _is_blocked_system_path(root_raw, root_text):
        raise ValueError(f"Sistem veya aygıt yolu kök olarak kullanılamaz: {root_raw}")
    try:
        st = os.lstat(root_raw)
    except OSError as exc:
        raise ValueError(f"Kök dizin bulunamadı: {root_raw}") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"Kök dizin sembolik bağlantı olamaz: {root_raw}")
    if not stat.S_ISDIR(st.st_mode):
        raise ValueError(f"Kök dizin bir klasör değil: {root_raw}")
    resolved = root_raw.resolve(strict=True)
    if _is_blocked_system_path(resolved, root_text):
        raise ValueError(f"Sistem veya aygıt yolu kök olarak kullanılamaz: {root_raw}")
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


def _read_regular_utf8(
    path: Path,
    root_resolved: Path,
    label: str,
    *,
    allow_empty: bool = False,
) -> str:
    if _has_symlink_between(root_resolved, path):
        raise ValueError(f"{label} sembolik bağlantı olamaz.")
    try:
        st = os.lstat(path)
    except OSError as exc:
        raise ValueError(f"{label} bulunamadı.") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"{label} sembolik bağlantı olamaz.")
    if not stat.S_ISREG(st.st_mode):
        raise ValueError(f"{label} normal dosya değil.")
    if not allow_empty and st.st_size <= 0:
        raise ValueError(f"{label} boş olamaz.")
    raw = path.read_bytes()
    if not allow_empty and not raw:
        raise ValueError(f"{label} boş olamaz.")
    if b"\x00" in raw:
        raise ValueError(f"{label} NUL baytı içeriyor.")
    try:
        return raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise ValueError(f"{label} geçerli UTF-8 değil.") from exc


def _validate_regular_nonempty(path: Path, root_resolved: Path, label: str) -> None:
    if _has_symlink_between(root_resolved, path):
        raise ValueError(f"{label} sembolik bağlantı olamaz.")
    try:
        st = os.lstat(path)
    except OSError as exc:
        raise ValueError(f"{label} bulunamadı.") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"{label} sembolik bağlantı olamaz.")
    if not stat.S_ISREG(st.st_mode):
        raise ValueError(f"{label} normal dosya değil.")
    if st.st_size <= 0:
        raise ValueError(f"{label} boş olamaz.")


def _validate_graph_query(query: str) -> str:
    if (
        not isinstance(query, str)
        or not query.strip()
        or query != query.strip()
        or any(ord(c) < 32 or ord(c) == 127 for c in query)
        or any(ch in query for ch in ('"', "'", "\\"))
        or query.startswith("/")
        or ".." in query.split("/")
        or _has_reserved_win_name(query)
        or query in ("/dev", "/proc", "/sys")
        or query.startswith(("/dev/", "/proc/", "/sys/"))
    ):
        raise ValueError("Geçersiz --grafik sorgusu.")
    return query


def select(text):
    if not isinstance(text, str) or "\x00" in text:
        raise ValueError("Görev metni geçersiz.")
    words = re.findall(r'\w+', text.lower().replace('i\u0307', 'i'))
    scores = {key: sum(w.startswith(tuple(values[0].split())) for w in words)
              for key, values in TASKS.items()}
    return sorted((key for key in scores if scores[key]), key=lambda key: -scores[key])[:3]


def edges(root=ROOT):
    """Gerçek başlıklar ve CMake üzerinde açıkça listelenen kaynaklar."""
    root_resolved = _validate_root(root)
    cmake = _read_regular_utf8(root_resolved / "CMakeLists.txt", root_resolved, "CMakeLists.txt")
    for folder in ("src", "include", "examples"):
        fdir = root_resolved / folder
        if not os.path.lexists(fdir):
            raise ValueError(f"{folder} dizini bulunamadı.")
        fst = os.lstat(fdir)
        if stat.S_ISLNK(fst.st_mode):
            raise ValueError(f"{folder} sembolik bağlantı olamaz.")
        if not stat.S_ISDIR(fst.st_mode):
            raise ValueError(f"{folder} bir klasör değil.")
        for dirpath, dirnames, filenames in os.walk(fdir, topdown=True, followlinks=False):
            dirnames.sort()
            filenames.sort()
            parent = Path(dirpath)
            for dname in dirnames:
                dp = parent / dname
                dst = os.lstat(dp)
                rel_d = dp.relative_to(root_resolved).as_posix()
                if stat.S_ISLNK(dst.st_mode):
                    raise ValueError(f"{rel_d} sembolik bağlantı olamaz.")
                if not stat.S_ISDIR(dst.st_mode):
                    raise ValueError(f"{rel_d} bir klasör değil.")
            for fname in filenames:
                fp = parent / fname
                rel_f = fp.relative_to(root_resolved).as_posix()
                fst_item = os.lstat(fp)
                if stat.S_ISLNK(fst_item.st_mode):
                    raise ValueError(f"{rel_f} sembolik bağlantı olamaz.")
                if not stat.S_ISREG(fst_item.st_mode):
                    raise ValueError(f"{rel_f} normal dosya değil.")
                if fp.suffix not in (".c", ".h", ".cpp"):
                    continue
                body = _read_regular_utf8(fp, root_resolved, rel_f, allow_empty=True)
                for op, header in re.findall(r'^\s*#\s*include\s*([<"])([^>"]+)', body, re.M):
                    if any(ch in header for ch in ("\x00", "\r", "\n", "\\")):
                        continue
                    dirs = [root_resolved / "include", root_resolved / "src/editor/include"]
                    if op == '"':
                        dirs.insert(0, fp.parent)
                    for base in dirs:
                        raw_dest = base / header
                        if not os.path.lexists(raw_dest):
                            continue
                        try:
                            rst = os.lstat(raw_dest)
                        except OSError:
                            continue
                        if stat.S_ISLNK(rst.st_mode):
                            continue
                        dest = raw_dest.resolve()
                        if (
                            dest.is_relative_to(root_resolved)
                            and not _has_symlink_between(root_resolved, dest)
                            and stat.S_ISREG(os.lstat(dest).st_mode)
                        ):
                            yield rel_f, dest.relative_to(root_resolved).as_posix()
                            break
    for kind, target, args in re.findall(
            r'\b(mathot_module|add_library|add_executable|target_sources|target_link_libraries)\s*\(\s*(\w+)\s+([^)]*)\)',
            cmake):
        name = "mathot_" + target if kind == "mathot_module" else target
        for entry in args.split():
            if entry.endswith((".c", ".cpp")):
                if entry.startswith("/") or "\\" in entry or ".." in entry.split("/"):
                    continue
                cand = root_resolved / entry
                if (
                    os.path.lexists(cand)
                    and not _has_symlink_between(root_resolved, cand)
                    and stat.S_ISREG(os.lstat(cand).st_mode)
                ):
                    yield name, entry
            elif kind == "target_link_libraries" and entry.startswith("mathot"):
                yield name, entry.replace("mathot::mathot", "mathot")


def context(text, root=ROOT):
    root_resolved = _validate_root(root)
    chosen = select(text)
    if not chosen:
        return []
    _read_regular_utf8(root_resolved / "AGENTS.md", root_resolved, "AGENTS.md")
    status = _read_regular_utf8(root_resolved / "docs/DURUM.md", root_resolved, "docs/DURUM.md")
    sections = re.findall(r'^## Sıradaki iş\n(.*?)(?=^## |\Z)', status, re.M | re.S)
    if len(sections) != 1 or not sections[0].strip():
        raise ValueError("docs/DURUM.md içinde tek ve dolu bir Sıradaki iş bölümü gerekli.")
    current = sections[0].strip()
    result = ["Önce AGENTS.md. Öneri görev izni vermez.", current]
    for key in chosen:
        _, src, test = TASKS[key]
        _validate_regular_nonempty(root_resolved / src, root_resolved, src)
        _validate_regular_nonempty(root_resolved / test, root_resolved, test)
        guide = Path(f".agents/skills/mathot-{key}/SKILL.md")
        guide_text = _read_regular_utf8(root_resolved / guide, root_resolved, guide.as_posix())
        if not re.match(r'---\nname: mathot-' + re.escape(key) + r'\ndescription: \S[^\n]*\n---\n', guide_text):
            raise ValueError(f"{guide.as_posix()} başlık veya dizin adı hatalı.")
        acceptance = guide_text.strip().split("\n\n")[-1].strip()
        if not acceptance:
            raise ValueError(f"{guide.as_posix()} kabul bölümü boş.")
        result.append(f"{guide.as_posix()} | {src} | {test}\n{acceptance}")
    return result


def main(argv=None):
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("gorev", nargs="*")
    parser.add_argument("--grafik", type=str, default=None, metavar="DOSYA_VEYA_HEDEF")
    parser.add_argument("--root", type=str, default=None, help="Doğrulanacak depo kök dizini")
    args = parser.parse_args(argv)
    try:
        target_root = _validate_root(args.root) if args.root is not None else _validate_root(ROOT)
        if args.grafik is not None:
            if args.gorev:
                raise ValueError("--grafik ile görev metni birlikte kullanılamaz.")
            query = _validate_graph_query(args.grafik)
            links = sorted(set((a, b) for a, b in edges(target_root) if query in (a, b)))
            if not links:
                raise ValueError("Doğrudan bağlantı bulunamadı. Depoya göre tam yolu kullan.")
            for a, b in links:
                for label in (a, b):
                    if any(ord(c) < 32 or ord(c) == 127 for c in label) or '"' in label or "\\" in label:
                        raise ValueError(f"Grafik düğüm adı geçersiz: {label!r}")
            print("digraph mathot {")
            for a, b in links:
                print(f'  "{a}" -> "{b}";')
            print("}")
            return
        if not args.gorev:
            raise ValueError("Boş görev sorgusu verilemez.")
        joined = " ".join(args.gorev)
        if not joined.strip() or any(ord(c) < 32 or ord(c) == 127 for c in joined):
            raise ValueError("Boş görev sorgusu verilemez.")
        sections = context(joined, target_root)
        if not sections:
            raise ValueError("Otomatik eşleşme yok. docs/MODUL_HARITASI.md üzerinden seç.")
        git_bin = shutil.which("git")
        if git_bin is None:
            raise ValueError("git bulunamadı.")
        res = subprocess.run(
            [git_bin, "--no-optional-locks", "status", "-sb", "-uall"],
            cwd=target_root,
            text=True,
            capture_output=True,
            check=False,
        )
        lines = res.stdout.splitlines()
        if res.returncode != 0 or not lines:
            raise ValueError("Git durumu okunamadı.")
        print(lines[0], f"Yerel değişiklik sayısı {len(lines) - 1} (git status -sb -uall)")
        print("\n\n".join(sections))
    except (ValueError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()

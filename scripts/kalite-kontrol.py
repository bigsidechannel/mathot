"""Mathot'un taşınabilir görev rehberleri ve doğrudan bağımlılık sınırları."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
REQUIRED = set("architecture c23 conduct documentation editor implement memory performance review testing ui-design verify vulkan".split())
PANELS = {"panels", "inspector_panel", "hierarchy_panel", "drawer", "widgets", "view"}
SHARED = {
    "theme", "draw", "world", "library", "atlas", "sim", "frame_metrics",
    "input_actions", "game_ui", "audio_mixer", "camera2d", "tile_phys_adv",
    "particles_mat", "fsm_save", "nav_anim_adv", "hot_reload", "ai_script",
    "asset_pipeline", "live_debug", "export_pak",
}


def read(path):
    return path.read_text(encoding="utf-8")


def boundaries(path, body):
    errors = []
    for line, row in enumerate(body.splitlines(), 1):
        match = re.match(r'^\s*#\s*include\s*[<"]([^">]+)', row)
        if match:
            header = match[1]
            parts = Path(header).parts
            if ((not path.startswith("examples/") and ("examples" in parts or "studio" in parts)) or
                    (not path.startswith(("src/editor/", "include/mathot/editor"))
                     and path != "include/mathot/mathot.h" and header.startswith("mathot/editor")) or
                    (path.startswith(("include/", "src/core/", "src/math/", "src/editor/"))
                     and header.startswith(("SDL3/", "vulkan/")))):
                errors.append(f"{path}:{line} yasak doğrudan bağımlılık {header}")
        if path.startswith("examples/studio/") and Path(path).stem in PANELS:
            if re.search(r'\b0x[0-9a-fA-F]{6,8}(?:[uU])?\b', row.split("//")[0]):
                errors.append(f"{path}:{line} renk için theme.c belirteci kullan")
    return errors


def targets(body):
    errors = []
    for cmd, name, args in re.findall(
            r'\b(add_library|add_executable|target_sources|target_link_libraries)\s*\(\s*(mathot_player|mathot_studio_runtime)\b([^)]*)\)', body):
        if "mathot_editor_app" in args:
            errors.append(f"{name} editöre bağlanıyor")
        for source in re.findall(r'[\w./-]+\.c\b', args):
            allowed = {"examples/player.c"} if name == "mathot_player" else {
                f"examples/studio/{stem}.c" for stem in SHARED}
            if source not in allowed:
                errors.append(f"{name} beklenmeyen kaynak {source}")
    if not re.search(r'target_link_libraries\(mathot_player\b[^)]*\bmathot_studio_runtime\b', body):
        errors.append("Player ortak oynatma hedefine bağlı değil")
    return errors


def guides(root):
    errors = []
    index = read(root / "docs/MODUL_HARITASI.md")
    found = set()
    for skill in (root / ".agents/skills").glob("*/SKILL.md"):
        name = skill.parent.name
        if not name.startswith("mathot-"):
            continue
        found.add(name.removeprefix("mathot-"))
        text = read(skill)
        if not re.match(r'---\nname: ' + re.escape(name) + r'\ndescription: [^\n]+\n---\n', text):
            errors.append(f"{name} başlık veya dizin adı hatalı")
        if skill.relative_to(root).as_posix() not in index:
            errors.append(f"{name} haritada yok")
        if skill.is_symlink() or not skill.resolve().is_relative_to(root):
            errors.append(f"{name} depodan bağımsız kopyalanamıyor")
        for target in re.findall(r'\]\(([^)]+)\)', text):
            dest = (skill.parent / target).resolve()
            if not dest.is_relative_to(root) or not dest.is_file():
                errors.append(f"{name} geçersiz kaynak {target}")
    for key in sorted(REQUIRED - found):
        errors.append(f"Eksik beceri mathot-{key}")
    for page in [root / "AGENTS.md", *root.glob("komutlar/*.txt"), *root.glob(".agents/skills/*/SKILL.md")]:
        if re.search(r'~/|/home/|/Users/|[A-Za-z]:\\Users\\|\.codex/skills/', read(page)):
            errors.append(f"{page.name} kişisel yola bağlı")
    return errors


def check():
    errors = guides(ROOT) + targets(read(ROOT / "CMakeLists.txt"))
    for folder in ("src", "include", "examples/studio"):
        for file in (ROOT / folder).rglob("*"):
            if file.suffix in (".c", ".h", ".cpp"):
                errors.extend(boundaries(file.relative_to(ROOT).as_posix(), read(file)))
    for folder in (ROOT / "src").iterdir():
        if folder.is_dir() and not (folder / "README.md").is_file():
            errors.append(f"{folder.name} modül rehberi yok")
    if errors:
        raise SystemExit("\n".join(errors))
    subprocess.run([sys.executable, "scripts/belge-kontrol.py"], cwd=ROOT, check=True)
    print("Beceri, bağımlılık ve panel rengi kontrolleri geçti.")


def compare(build):
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([sys.executable, "scripts/studyo-zorder-hizala.py",
                        str(build / "mathot-editor"), str(build / "mathot-player"),
                        "--shots-dir", tmp], cwd=ROOT, check=True)
        for size in ("1360x824", "960x660"):
            name = f"align-zorder-{size}.png"
            if (ROOT / "docs/ui" / name).read_bytes() != (Path(tmp) / name).read_bytes():
                raise SystemExit(f"{name} PNG verisi değişti. Aynı ortamda görsel inceleme gerekli.")
            print(name, "referansla aynı")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--durum", action="store_true", help="Yalnızca yerel durumu göster")
    parser.add_argument("--gorsel", type=Path, help="Aynı ortamda GPU derlemesiyle PNG karşılaştır")
    args = parser.parse_args()
    if args.durum:
        subprocess.run(["git", "--no-optional-locks", "status", "-sb", "-uall"], cwd=ROOT, check=True)
        subprocess.run(["git", "log", "-1", "--oneline"], cwd=ROOT, check=True)
        print(read(ROOT / "docs/DURUM.md").split("## Sıradaki iş", 1)[1].split("\n## ", 1)[0])
        print("Görev haritası docs/MODUL_HARITASI.md")
        return
    check()
    if args.gorsel:
        compare(args.gorsel.resolve())


if __name__ == "__main__":
    main()

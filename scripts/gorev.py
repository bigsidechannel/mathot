"""Yerel beceri, kaynak, test ve doğrudan bağımlılık seçimi. Dosya yazmaz."""
import argparse
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
# Anahtarlar görev metnindeki sözcük kökleri. Kaynak ve sınama yolları depo köküne göre.
TASKS = {
    "architecture": ("mimari bağımlılık cmake ayır", "CMakeLists.txt", "tests/kalite_kontrol.py"),
    "c23": ("c23 tüketici api abi", "include/mathot/mathot.h", "scripts/tuketici-kontrol.py"),
    "conduct": ("koordin ajanlı orkestrasyon", "docs/AJAN_ORKESTRASYONU.md", "AGENTS.md"),
    "documentation": ("belge doküman devir sürüm", "docs/DURUM.md", "scripts/belge-kontrol.py"),
    "editor": ("sahne undo seçim prefab düzenle", "examples/studio/workspace.c", "tests/editor_scene.c"),
    "implement": ("uygula işçi geliştir", "AGENTS.md", "docs/KABUL_KRITERLERI.md"),
    "memory": ("bellek sızıntı tahsis asan", "src/editor/tools.c", "tests/editor_tools.c"),
    "performance": ("performans kare hız ölçek gecikme", "examples/studio/frame_metrics.c", "tests/editor_scale.c"),
    "review": ("incele risk denetle", "docs/KABUL_KRITERLERI.md", "scripts/kalite-kontrol.py"),
    "testing": ("test regresyon sanitizer", "CMakeLists.txt", "docs/KABUL_KRITERLERI.md"),
    "ui-design": ("arayüz panel ikon tema tasarım", "examples/studio/theme.c", "scripts/studyo-zorder-hizala.py"),
    "verify": ("kabul teslim doğrula", "docs/KABUL_KRITERLERI.md", "scripts/kalite-kontrol.py"),
    "vulkan": ("vulkan gpu wayland sunum", "src/renderer/vulkan/present.c", "examples/clear.c"),
}


def select(text):
    words = re.findall(r'\w+', text.lower().replace('i\u0307', 'i'))
    scores = {key: sum(w.startswith(tuple(values[0].split())) for w in words)
              for key, values in TASKS.items()}
    return sorted((key for key in scores if scores[key]), key=lambda key: -scores[key])[:3]


def edges():
    """Gerçek başlıklar ve CMake üzerinde açıkça listelenen kaynaklar."""
    for folder in ("src", "include", "examples"):
        for path in (ROOT / folder).rglob("*"):
            if path.suffix not in (".c", ".h", ".cpp") or path.is_symlink():
                continue
            body = path.read_text(encoding="utf8")
            for op, header in re.findall(r'^\s*#\s*include\s*([<"])([^>"]+)', body, re.M):
                dirs = [ROOT / "include"]
                if op == '"':
                    dirs.insert(0, path.parent)
                for base in dirs:
                    dest = (base / header).resolve()
                    if dest.is_relative_to(ROOT) and dest.is_file():
                        yield path.relative_to(ROOT).as_posix(), dest.relative_to(ROOT).as_posix()
                        break
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf8")
    for kind, target, args in re.findall(
            r'\b(mathot_module|add_library|add_executable|target_sources|target_link_libraries)\((\w+)\s+([^)]*)\)', cmake):
        name = "mathot_" + target if kind == "mathot_module" else target
        for entry in args.split():
            if entry.endswith((".c", ".cpp")) and (ROOT / entry).is_file():
                yield name, entry
            elif kind == "target_link_libraries" and entry.startswith("mathot"):
                yield name, entry.replace("mathot::mathot", "mathot")


def context(text):
    chosen = select(text)
    if not chosen:
        return []
    status = (ROOT / "docs/DURUM.md").read_text(encoding="utf8")
    current = status.split("## Sıradaki iş", 1)[1].split("\n## ", 1)[0].strip()
    result = ["Önce AGENTS.md. Öneri görev izni vermez.", current]
    for key in chosen:
        _, src, test = TASKS[key]
        guide = Path(f".agents/skills/mathot-{key}/SKILL.md")
        acceptance = (ROOT / guide).read_text(encoding="utf8").strip().split("\n\n")[-1]
        result.append(f"{guide.as_posix()} | {src} | {test}\n{acceptance}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gorev", nargs="*")
    parser.add_argument("--grafik", metavar="DOSYA_VEYA_HEDEF")
    args = parser.parse_args()
    if args.grafik:
        links = sorted(set((a, b) for a, b in edges() if args.grafik in (a, b)))
        if not links:
            parser.error("Doğrudan bağlantı bulunamadı. Depoya göre tam yolu kullan.")
        print("digraph mathot {")
        for a, b in links:
            print(f'  "{a}" -> "{b}";')
        print("}")
        return
    sections = context(" ".join(args.gorev))
    if not sections:
        parser.error("Otomatik eşleşme yok. docs/MODUL_HARITASI.md üzerinden seç.")
    lines = subprocess.check_output(
        ["git", "--no-optional-locks", "status", "-sb", "-uall"], cwd=ROOT,
        text=True, errors="replace").splitlines()
    print(lines[0], f"Yerel değişiklik sayısı {len(lines) - 1} (git status -sb -uall)")
    print("\n\n".join(sections))


if __name__ == "__main__":
    main()

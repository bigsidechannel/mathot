"""İki boyutlu editör deneylerinin ortak girdi, proje ve çıktı denetimleri."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

# Tireli dosyayı yalnız bu betiğin yanından yükle. Aynı dosya biçimleri
# için Rules deneyindeki doğrulayıcıları ve atomik yazıcıyı paylaş.
_spec = importlib.util.spec_from_file_location("studio_rules", Path(__file__).with_name("studyo-kurallar.py"))
checks = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(checks)

REOPEN = {
    "gizmo": "gizmo_reopen_ok count=3 parent_ok=1 child_ok=1",
    "ergonomy": "ergonomy_reopen_ok count=4 parent_ok=1 dup_parity=1 assets_ok=1",
}
SIZES = ("1360x824", "960x660")


def execute(cmd, cwd, expected):
    result = subprocess.run(
        cmd, cwd=cwd, env={**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"},
        capture_output=True, text=True, timeout=45,
    )
    lines = [line.strip() for line in result.stdout.splitlines()
             if line.strip().startswith(expected.split()[0])]
    if result.returncode or len(lines) != 1 or not re.fullmatch(expected, lines[0]):
        raise RuntimeError(f"{cmd[1]} (exit={result.returncode})\n{result.stdout}{result.stderr}")
    print(lines[0])


def expected_line(mode, compact, size):
    width, height = size.split("x")
    patterns = {
        "gizmo": rf"width={width} height={height} clipped=0 bounds_ratio=\d+\.\d{{3}}",
        "ergonomy": (f"size={size} count=4 outliner=1 viewport=1 ctrl_d=1 menu=1 inspector=1 "
                     "del_key=1 guards=1 snap=1 multi_rel=1 parent_child=1 redo_cancel=1 assets_ok=1"),
        "drawer": (rf"size={size} folders=[1-9]\d* grid_rows=[1-9]\d* "
                   "drag_added=1 anim_btns=8 console_ok=1 clipped=0"),
    }
    return f"{mode.upper()}_TEST_OK compact={compact} " + patterns[mode]


def check_project(project, assets):
    checks._assert_no_temp_or_symlinks(project, "Proje")
    checksum, body = checks._validate_checksummed_file(project / "project.mtproj", "mathot-project-v1")
    if "main_scene=scenes/main.mtscene" not in body.splitlines():
        raise ValueError("Ana sahne yolu geçersiz.")
    scene = project / "scenes/main.mtscene"
    scene_hash, _ = checks._validate_checksummed_file(scene, "mathot-scene-v1")
    info = {"project_fnv1a": checksum, "scene_fnv1a": scene_hash}
    rules = scene.with_suffix(".mtscene.rules")
    if rules.exists():
        info["rules_fnv1a"], _ = checks._validate_checksummed_file(rules, "mathot-rules-v1")
    for name, data in assets.items():
        if (project / "assets" / name).read_bytes() != data:
            raise ValueError(f"Kopyalanan varlık kaynakla uyuşmuyor: {name}")
    return info


def publish(outputs):
    # Yalnız bu deneye ait dosyalara dokun. JSON son yazılır.
    previous = {p: p.read_bytes() if p.exists() else None for p in outputs}
    created, attempted = [], []
    try:
        for path, data in outputs.items():
            created.extend(checks._ensure_dir_tracked(path.parent))
            attempted.append(path)
            checks._write_bytes_atomic(path, data)
    except Exception:
        for path in reversed(attempted):
            old = previous[path]
            if old is None:
                path.unlink(missing_ok=True)
            elif not path.exists() or path.read_bytes() != old:
                checks._write_bytes_atomic(path, old)
        checks._cleanup_created_dirs(created)
        raise


def run(mode, args):
    repo, version = checks._validate_repo_root(args.repo_root)
    editor = checks._validate_studio_binary(args.editor, "mathot-editor")
    protected = {editor.parent / "editor-data", editor.parent / "fixtures", repo / "tests"}
    inputs, assets = [], {}
    if mode == "drawer":
        fixtures = checks._resolve_fixtures_dir(repo, editor)
        png = fixtures / "images/red.png"
        _, _, image, _ = checks._read_png_validated(png, "red.png", require_rgb_8bit=False)
        wav = checks._validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")
        inputs = [png, wav]
        assets = {"chars/hero.png": image, "props/crate_alt.png": image, "audio/tone.wav": wav.read_bytes()}

    for raw in (args.shots_dir, args.json_out):
        if raw and ".." in Path(raw).parts:
            raise ValueError("Çıktı yolunda üst dizin geçişi kullanılamaz.")
    shots = report = None
    if args.shots_dir is not None:
        _, shots = checks._validate_shots_dir(args.shots_dir, repo, protected | {editor.parent}, (".png",))
    if args.json_out is not None:
        forbidden = {editor, editor.parent / "SDL3.dll", repo / "VERSION", repo / "VERSION.txt", *inputs}
        _, report = checks._validate_json_out(args.json_out, "--json-out", repo, forbidden, shots, (".png",))
    for target in (shots, report):
        if target and (checks._is_protected_repo_path(target, Path(__file__).resolve().parents[1])
                       or any(target.is_relative_to(d) for d in protected)):
            raise ValueError(f"Çıktı girdi dizininde olamaz: {target}")
    if report and shots and shots.is_relative_to(report):
        raise ValueError("JSON dosyası görüntü diziniyle çakışıyor.")

    prefixes = ("drawer", "drawer-anim", "drawer-console") if mode == "drawer" else (mode,)
    outputs, modes = {}, {}
    for compact, size in enumerate(SIZES):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project = root / "project"
            flag = f"--test-{mode}" + ("-compact" if compact else "")
            paths = [root / f"{prefix}-{size}.png" for prefix in prefixes] if shots else []
            execute([editor, flag, project, *inputs, *paths], root, expected_line(mode, compact, size))
            info = check_project(project, assets)
            if mode in REOPEN:
                execute([editor, f"--test-{mode}-reopen", project / "project.mtproj"], root, REOPEN[mode])
                if check_project(project, assets) != info:
                    raise ValueError("Yeniden açma proje verisini değiştirdi.")
            for path in paths:
                w, h, data, _ = checks._read_png_validated(path, path.name)
                if f"{w}x{h}" != size:
                    raise ValueError(f"Beklenmeyen görüntü boyutu: {path.name} ({w}x{h})")
                outputs[shots / path.name] = data
                info.setdefault("png_sha256", {})[path.name] = hashlib.sha256(data).hexdigest()
            modes[size] = info

    names = [path.name for path in outputs]
    if report:
        summary = {"version": version, "tool": mode, "modes": modes, "shots": names}
        outputs[report] = (json.dumps(summary, indent=2) + "\n").encode()
    publish(outputs)
    print(f"{mode.upper()}_ALL_OK shots_count={len(names)}")


def main(mode):
    parser = argparse.ArgumentParser(description=f"{mode} deneyi, 1360x824 ve 960x660")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--repo-root", help="Depo kökü")
    parser.add_argument("--shots-dir", help="PNG ekran görüntüleri dizini")
    parser.add_argument("--json-out", help="Doğrulama raporu")
    try:
        run(mode, parser.parse_args())
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        return 1
    return 0

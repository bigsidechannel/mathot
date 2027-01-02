"""Proje, koruma ve kodsuz örnek deneylerinin ortak girdi, veri ve çıktı denetimleri."""
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

# Tireli dosyayı yalnız bu betiğin yanından yükle. Aynı dosya biçimleri
# için Rules deneyindeki doğrulayıcıları ve atomik yazıcıyı paylaş.
_spec = importlib.util.spec_from_file_location("studio_rules", Path(__file__).with_name("studyo-kurallar.py"))
checks = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(checks)

BAD_MTPROJ_TEXT = "mathot-project-v1\nchecksum=0000000000000000\nname=X\n"
_NOCODE_METRICS_RE = (
    r"max_x=(-?\d+\.\d{3}) final_x=(-?\d+\.\d{3}) audio=(\d+) score=(\d+) restarts=(\d+)"
)
_CELL_LINE_RE = re.compile(r"^cell (\d+) (\d+) (\d+) (\d+)$")
_FRAME_LINE_RE = re.compile(r"^frame (\d+) (\d+)$")
_MODE_LINE_RE = re.compile(r"^mode=([01])$")
_COUNT_LINE_RE = re.compile(r"^count=(\d+)$")
_LIFE_LINE_RE = re.compile(r"^life_ms=(\d+)$")
_VOL_LINE_RE = re.compile(r"^volume=([+-]?(?:\d+(?:\.\d*)?|\.\d+))$")
_HUD_H_RE = re.compile(r"^hud_h=([012])$")
_HUD_V_RE = re.compile(r"^hud_v=([012])$")
_META_NEXT_RE = re.compile(r"^next=\d+$")
_META_ASSET_RE = re.compile(r"^asset=(\d+)\|(\d+)\|(\d+)\|(-?\d+)\|(.+)$")
_META_IMPORT_RE = re.compile(
    r"^import=([1-9]\d*)\|(legacy|smooth_2d|pixel_art)\|(srgb|linear)\|(straight|premultiplied)\|(off|on)$"
)


def _normalize_project_meta(raw: bytes, label: str) -> bytes:
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk project.meta içeriği (NUL baytı): {label}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"project.meta geçersiz UTF-8: {label}") from exc
    lines = text.splitlines()
    if len(lines) < 2 or lines[0] != "mathot-assets-v1":
        raise RuntimeError(f"Geçersiz project.meta başlığı: {label}")
    if not _META_NEXT_RE.fullmatch(lines[1]):
        raise RuntimeError(f"Geçersiz project.meta next satırı: {label} ({lines[1]!r})")
    out = [lines[0], lines[1]]
    asset_kinds: dict[str, int] = {}
    seen_imports: set[str] = set()
    for line in lines[2:]:
        if not line:
            continue
        match = _META_ASSET_RE.fullmatch(line)
        if match:
            asset_kinds[match.group(1)] = int(match.group(2))
            out.append(f"asset={match.group(1)}|{match.group(2)}|{match.group(3)}|0|{match.group(5)}")
            continue
        imp_match = _META_IMPORT_RE.fullmatch(line)
        if imp_match:
            aid = imp_match.group(1)
            if asset_kinds.get(aid) != 0 or aid in seen_imports:
                raise RuntimeError(f"Geçersiz project.meta import satırı: {label} ({line!r})")
            seen_imports.add(aid)
            out.append(line)
            continue
        raise RuntimeError(f"Geçersiz project.meta asset satırı: {label} ({line!r})")
    return ("\n".join(out) + "\n").encode("utf-8")


def _cross_size_snapshot(snap: dict[str, bytes], label: str) -> dict[str, bytes]:
    normalized = dict(snap)
    if "project.meta" in normalized:
        normalized["project.meta"] = _normalize_project_meta(normalized["project.meta"], label)
    return normalized


def _read_utf8_text_no_nul(path: Path, label: str) -> str:
    resolved = checks._validate_regular_file(path, label, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk ikili içerik (NUL baytı): {resolved}")
    try:
        return raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Geçersiz UTF-8 içeriği: {resolved}") from exc


def _validate_tiles_nonempty(path: Path) -> int:
    checks._validate_tiles_v1_file(path)
    lines = _read_utf8_text_no_nul(path, path.name).splitlines()
    cell_count = 0
    for line in lines[1:]:
        match = _CELL_LINE_RE.fullmatch(line)
        if not match:
            raise RuntimeError(f"Geçersiz tiles hücre satırı ({path.name}): {line!r}")
        cell_count += 1
    if cell_count == 0:
        raise RuntimeError(f"Tiles dosyasında hiç hücre kaydı yok: {path}")
    return cell_count


def _validate_anim_v1_file(path: Path, *, expected_count: int | None = None) -> dict[str, int]:
    text = _read_utf8_text_no_nul(path, path.name)
    lines = text.splitlines()
    if len(lines) < 3 or lines[0] != "mathot-anim-v1":
        raise RuntimeError(f"Geçersiz anim başlığı ({path.name}): {path}")
    mode_match = _MODE_LINE_RE.fullmatch(lines[1])
    count_match = _COUNT_LINE_RE.fullmatch(lines[2])
    if not mode_match or not count_match:
        raise RuntimeError(f"Geçersiz anim üst verisi ({path.name}): {lines[1:3]!r}")
    mode = int(mode_match.group(1))
    count = int(count_match.group(1))
    if expected_count is not None and count != expected_count:
        raise RuntimeError(
            f"Beklenmeyen anim kare sayısı ({path.name}): beklenen={expected_count} gerçek={count}"
        )
    frame_lines = lines[3:]
    if len(frame_lines) != count:
        raise RuntimeError(
            f"Anim kare satır sayısı uyuşmuyor ({path.name}): üstveri={count} satır={len(frame_lines)}"
        )
    for line in frame_lines:
        match = _FRAME_LINE_RE.fullmatch(line)
        if not match or int(match.group(2)) <= 0:
            raise RuntimeError(f"Geçersiz anim kare satırı ({path.name}): {line!r}")
    return {"mode": mode, "count": count}


def _validate_fx_v1_file(
    path: Path,
    *,
    expected_life_ms: int | None = None,
    expected_volume: float | None = None,
) -> dict[str, int | float]:
    text = _read_utf8_text_no_nul(path, path.name)
    lines = text.splitlines()
    if len(lines) != 5 or lines[0] != "mathot-fx-v1":
        raise RuntimeError(f"Geçersiz fx başlığı veya satır sayısı ({path.name}): {path}")
    life_m = _LIFE_LINE_RE.fullmatch(lines[1])
    vol_m = _VOL_LINE_RE.fullmatch(lines[2])
    hud_h_m = _HUD_H_RE.fullmatch(lines[3])
    hud_v_m = _HUD_V_RE.fullmatch(lines[4])
    if not life_m or not vol_m or not hud_h_m or not hud_v_m:
        raise RuntimeError(f"Geçersiz fx alanı ({path.name}): {lines[1:]!r}")
    life_ms = int(life_m.group(1))
    volume = float(vol_m.group(1))
    hud_h = int(hud_h_m.group(1))
    hud_v = int(hud_v_m.group(1))
    if not (100 <= life_ms <= 5000):
        raise RuntimeError(f"Geçersiz fx life_ms ({path.name}): {life_ms}")
    if not math.isfinite(volume) or not (0.0 <= volume <= 1.0):
        raise RuntimeError(f"Geçersiz fx volume ({path.name}): {volume}")
    if expected_life_ms is not None and life_ms != expected_life_ms:
        raise RuntimeError(
            f"Beklenmeyen fx life_ms ({path.name}): beklenen={expected_life_ms} gerçek={life_ms}"
        )
    if expected_volume is not None and abs(volume - expected_volume) > 1e-3:
        raise RuntimeError(
            f"Beklenmeyen fx volume ({path.name}): beklenen={expected_volume} gerçek={volume}"
        )
    return {"life_ms": life_ms, "volume": volume, "hud_h": hud_h, "hud_v": hud_v}


def _snapshot_tree(root: Path, label: str) -> dict[str, bytes]:
    checks._assert_no_temp_or_symlinks(root, label)
    return {
        path.relative_to(root).as_posix(): path.read_bytes()
        for path in sorted(root.rglob("*"))
        if path.is_file()
    }


def _execute_lines(
    cmd: list[str | Path],
    cwd: Path,
    checks_spec: list[tuple[str, str]],
) -> list[str]:
    result = subprocess.run(
        [str(part) for part in cmd],
        cwd=cwd,
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"},
        capture_output=True,
        text=True,
        timeout=45,
    )
    if result.returncode:
        raise RuntimeError(f"{cmd[1]} (exit={result.returncode})\n{result.stdout}{result.stderr}")
    matched: list[str] = []
    stdout_lines = [line.strip() for line in result.stdout.splitlines()]
    for prefix, pattern in checks_spec:
        hits = [line for line in stdout_lines if line.startswith(prefix)]
        if len(hits) != 1 or not re.fullmatch(pattern, hits[0]):
            raise RuntimeError(
                f"{cmd[1]} beklenen satır bulunamadı veya çoğullandı ({prefix!r}): {hits!r}\n"
                f"{result.stdout}{result.stderr}"
            )
        print(hits[0])
        matched.append(hits[0])
    return matched


def _validate_report_target(
    raw_json_out: str | None,
    repo: Path,
    protected_dirs: set[Path],
    forbidden_files: set[Path],
) -> Path | None:
    if raw_json_out is None:
        return None
    if ".." in Path(raw_json_out).parts:
        raise ValueError("Çıktı yolunda üst dizin geçişi kullanılamaz.")
    _, report = checks._validate_json_out(
        raw_json_out, "--json-out", repo, forbidden_files, None, ()
    )
    if checks._is_protected_repo_path(report, Path(__file__).resolve().parents[1]) or any(
        report.is_relative_to(d) for d in protected_dirs
    ):
        raise ValueError(f"Çıktı korumalı dizinde olamaz: {report}")
    return report


def _publish_json(report: Path, payload: dict[str, object]) -> None:
    data = (json.dumps(payload, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    old = report.read_bytes() if report.exists() else None
    created: list[Path] = []
    try:
        created = checks._ensure_dir_tracked(report.parent)
        checks._write_bytes_atomic(report, data)
    except Exception:
        if old is None:
            report.unlink(missing_ok=True)
        elif not report.exists() or report.read_bytes() != old:
            checks._write_bytes_atomic(report, old)
        checks._cleanup_created_dirs(created)
        raise


def _check_project_header(
    project: Path,
    label: str,
    *,
    expected_name: str | None = None,
) -> tuple[str, str]:
    checks._assert_no_temp_or_symlinks(project, label)
    proj_hash, proj_body = checks._validate_checksummed_file(
        project / "project.mtproj", "mathot-project-v1"
    )
    proj_lines = proj_body.splitlines()
    if "main_scene=scenes/main.mtscene" not in proj_lines:
        raise ValueError(f"{label} ana sahne yolu geçersiz.")
    if expected_name is not None and f"name={expected_name}" not in proj_lines:
        raise ValueError(f"{label} proje adı beklenenle uyuşmuyor: {expected_name}")
    scene_hash, scene_body = checks._validate_checksummed_file(
        project / "scenes/main.mtscene", "mathot-scene-v1"
    )
    return proj_hash, f"{scene_hash}\n{scene_body}"


def run_project(args) -> None:
    repo, version = checks._validate_repo_root(args.repo_root)
    editor = checks._validate_studio_binary(args.editor, "mathot-editor")
    fixtures = checks._resolve_fixtures_dir(repo, editor)
    red_path = fixtures / "images/red.png"
    _, _, red_bytes, _ = checks._read_png_validated(red_path, "red.png")
    wav_path = checks._validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")
    wav_bytes = wav_path.read_bytes()

    protected = {
        editor.parent,
        editor.parent / "editor-data",
        editor.parent / "fixtures",
        repo / "tests",
    }
    forbidden = {
        editor,
        editor.parent / "SDL3.dll",
        repo / "VERSION",
        repo / "VERSION.txt",
        red_path,
        wav_path,
    }
    report = _validate_report_target(args.json_out, repo, protected, forbidden)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        work = root / "Çalışma Alanı"
        work.mkdir()
        dir1 = work / "İlk Proje"
        dir2 = work / "İkinci Proje"
        bad_dir = root / "Bozuk Proje"
        bad_dir.mkdir(parents=True)
        bad_proj = bad_dir / "project.mtproj"
        bad_proj.write_text(BAD_MTPROJ_TEXT, encoding="utf-8")

        _execute_lines(
            [editor, "--test-project-flow", dir1, dir2, bad_proj, red_path, wav_path],
            root,
            [("project_flow_ok ", r"project_flow_ok p1=İlk Proje asset=assets/red\.png")],
        )

        p1_proj_hash, p1_scene_data = _check_project_header(
            dir1, "İlk Proje", expected_name="İlk Proje"
        )
        p1_scene_hash, p1_scene_body = p1_scene_data.split("\n", 1)
        if "assets/red.png" not in p1_scene_body:
            raise ValueError("İlk Proje sahnesinde assets/red.png bağlantısı yok.")
        if (dir1 / "assets/red.png").read_bytes() != red_bytes:
            raise ValueError("İlk Proje assets/red.png kaynakla uyuşmuyor.")
        if os.path.lexists(dir1 / "assets/tone.wav"):
            raise ValueError("İlk Proje içine beklenmeyen assets/tone.wav sızdı.")

        p2_proj_hash, p2_scene_data = _check_project_header(
            dir2, "İkinci Proje", expected_name="İkinci Proje"
        )
        p2_scene_hash, _ = p2_scene_data.split("\n", 1)
        if (dir2 / "assets/tone.wav").read_bytes() != wav_bytes:
            raise ValueError("İkinci Proje assets/tone.wav kaynakla uyuşmuyor.")
        if os.path.lexists(dir2 / "assets/red.png"):
            raise ValueError("İkinci Proje içine beklenmeyen assets/red.png sızdı.")

        saved_dir1 = _snapshot_tree(dir1, "İlk Proje")
        moved = root / "Taşınan Klasör" / "İlk Proje"
        moved.parent.mkdir(parents=True)
        shutil.move(str(dir1), str(moved))

        reopen_lines = _execute_lines(
            [editor, "--test-project-reopen", moved / "project.mtproj", bad_proj],
            root,
            [("project_reopen_ok ", r"project_reopen_ok name=İlk Proje dir=(.+)")],
        )
        dir_match = re.fullmatch(r"project_reopen_ok name=İlk Proje dir=(.+)", reopen_lines[0])
        if not dir_match or Path(dir_match.group(1)).resolve() != moved.resolve():
            raise ValueError(f"Yeniden açılan proje dizini uyuşmuyor: {reopen_lines[0]!r}")
        if _snapshot_tree(moved, "Taşınan İlk Proje") != saved_dir1:
            raise ValueError("Taşınan proje yeniden açıldıktan sonra değişti.")
        if bad_proj.read_text(encoding="utf-8") != BAD_MTPROJ_TEXT:
            raise ValueError("Bozuk proje dosyası test sırasında değişti.")

    if report is not None:
        payload: dict[str, object] = {
            "version": version,
            "tool": "project",
            "projects": {
                "first": {"project_fnv1a": p1_proj_hash, "scene_fnv1a": p1_scene_hash},
                "second": {"project_fnv1a": p2_proj_hash, "scene_fnv1a": p2_scene_hash},
            },
            "moved_parity": True,
        }
        _publish_json(report, payload)
    print("PROJECT_ALL_OK p1=İlk Proje moved=1")


def run_guard(args) -> None:
    repo, version = checks._validate_repo_root(args.repo_root)
    editor = checks._validate_studio_binary(args.editor, "mathot-editor")
    protected = {
        editor.parent,
        editor.parent / "editor-data",
        editor.parent / "fixtures",
        repo / "tests",
    }
    forbidden = {
        editor,
        editor.parent / "SDL3.dll",
        repo / "VERSION",
        repo / "VERSION.txt",
    }
    report = _validate_report_target(args.json_out, repo, protected, forbidden)

    modes: dict[str, object] = {}
    for size, flag in (("1360x824", "--test-guard"), ("960x660", "--test-guard-compact")):
        with tempfile.TemporaryDirectory() as root_str:
            root = Path(root_str)
            proj_a = root / "Proje A"
            proj_b = root / "Proje B"
            _execute_lines(
                [editor, flag, proj_a, proj_b],
                root,
                [
                    ("guard_bundle_ok ", r"guard_bundle_ok atomic=5"),
                    ("guard_ok ", r"guard_ok rules=protected"),
                ],
            )

            b_proj_hash, b_scene_data = _check_project_header(proj_b, f"Proje B ({size})")
            b_scene_hash, _ = b_scene_data.split("\n", 1)
            b_scene = proj_b / "scenes/main.mtscene"
            b_tiles = _validate_tiles_nonempty(b_scene.with_suffix(".mtscene.tiles"))
            b_anim = _validate_anim_v1_file(b_scene.with_suffix(".mtscene.anim"), expected_count=2)
            b_fx = _validate_fx_v1_file(
                b_scene.with_suffix(".mtscene.fx"),
                expected_life_ms=600,
                expected_volume=0.7,
            )
            saved_b = _snapshot_tree(proj_b, f"Proje B ({size})")
            _execute_lines(
                [editor, "--test-guard-reopen", proj_b / "project.mtproj"],
                root,
                [
                    ("guard_settings_ok ", r"guard_settings_ok frames=2 life=600 volume=0\.700"),
                    ("guard_tiles_ok ", r"guard_tiles_ok bg=1 fg=1 col=1"),
                ],
            )
            if _snapshot_tree(proj_b, f"Proje B reopen ({size})") != saved_b:
                raise ValueError(f"Proje B ({size}) yeniden açma sonrasında değişti.")

            a_proj_hash, a_scene_data = _check_project_header(proj_a, f"Proje A ({size})")
            a_scene_hash, _ = a_scene_data.split("\n", 1)
            a_scene = proj_a / "scenes/main.mtscene"
            a_tiles = _validate_tiles_nonempty(a_scene.with_suffix(".mtscene.tiles"))
            a_rules_hash, _ = checks._validate_checksummed_file(
                a_scene.with_suffix(".mtscene.rules"), "mathot-rules-v1"
            )
            a_anim = _validate_anim_v1_file(a_scene.with_suffix(".mtscene.anim"), expected_count=1)
            a_fx = _validate_fx_v1_file(
                a_scene.with_suffix(".mtscene.fx"),
                expected_life_ms=600,
            )
            saved_a = _snapshot_tree(proj_a, f"Proje A ({size})")
            _execute_lines(
                [editor, "--test-guard-reopen", proj_a / "project.mtproj"],
                root,
                [(
                    "guard_bundle_reopen_ok ",
                    r"guard_bundle_reopen_ok nodes=2 col=1 rules=2 frames=1 life=600 play=ok",
                )],
            )
            if _snapshot_tree(proj_a, f"Proje A reopen ({size})") != saved_a:
                raise ValueError(f"Proje A ({size}) yeniden açma sonrasında değişti.")

            modes[size] = {
                "project_b": {
                    "project_fnv1a": b_proj_hash,
                    "scene_fnv1a": b_scene_hash,
                    "tile_cells": b_tiles,
                    "anim": b_anim,
                    "fx": b_fx,
                },
                "project_a": {
                    "project_fnv1a": a_proj_hash,
                    "scene_fnv1a": a_scene_hash,
                    "rules_fnv1a": a_rules_hash,
                    "tile_cells": a_tiles,
                    "anim": a_anim,
                    "fx": a_fx,
                },
            }

    if report is not None:
        _publish_json(report, {"version": version, "tool": "guard", "modes": modes})
    print("GUARD_ALL_OK modes=2 atomic=5")


def run_sample(args) -> None:
    repo, version = checks._validate_repo_root(args.repo_root)
    editor = checks._validate_studio_binary(args.editor, "mathot-editor")
    fixtures = checks._resolve_fixtures_dir(repo, editor)
    red_path = fixtures / "images/red.png"
    green_path = fixtures / "images/green.png"
    _, _, red_bytes, _ = checks._read_png_validated(red_path, "red.png")
    _, _, green_bytes, _ = checks._read_png_validated(green_path, "green.png")
    wav_path = checks._validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")
    wav_bytes = wav_path.read_bytes()

    protected = {
        editor.parent,
        editor.parent / "editor-data",
        editor.parent / "fixtures",
        repo / "tests",
    }
    forbidden = {
        editor,
        editor.parent / "SDL3.dll",
        repo / "VERSION",
        repo / "VERSION.txt",
        red_path,
        green_path,
        wav_path,
    }
    report = _validate_report_target(args.json_out, repo, protected, forbidden)

    modes: dict[str, object] = {}
    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        reference: dict[str, bytes] | None = None
        reference_metrics: str | None = None
        for size, width, flag in (
            ("1360x824", 1360, "--test-nocode-build"),
            ("960x660", 960, "--test-nocode-build-compact"),
        ):
            proj = root / str(width) / "Kodsuz Örnek"
            proj.parent.mkdir()
            build_lines = _execute_lines(
                [editor, flag, proj, red_path, green_path, wav_path],
                root,
                [("nocode_build ", "nocode_build " + _NOCODE_METRICS_RE)],
            )
            build_metrics = build_lines[0].split(" ", 1)[1]
            m = re.fullmatch(_NOCODE_METRICS_RE, build_metrics)
            if not m:
                raise ValueError(f"Kodsuz örnek ölçüm satırı ayrıştırılamadı: {build_lines[0]!r}")
            max_x = float(m.group(1))
            final_x = float(m.group(2))
            audio = int(m.group(3))
            score = int(m.group(4))
            restarts = int(m.group(5))
            if (
                not math.isfinite(max_x)
                or not math.isfinite(final_x)
                or max_x <= 0.0
                or audio < 1
                or score < 10
                or restarts < 1
            ):
                raise ValueError(f"Geçersiz kodsuz örnek ölçümü ({size}): {build_metrics}")

            proj_hash, scene_data = _check_project_header(proj, f"Kodsuz Örnek ({size})")
            scene_hash, _ = scene_data.split("\n", 1)
            scene = proj / "scenes/main.mtscene"
            rules_hash, _ = checks._validate_checksummed_file(
                scene.with_suffix(".mtscene.rules"), "mathot-rules-v1"
            )
            tile_cells = _validate_tiles_nonempty(scene.with_suffix(".mtscene.tiles"))
            for rel, expected_data in (
                ("assets/red.png", red_bytes),
                ("assets/green.png", green_bytes),
                ("assets/tone.wav", wav_bytes),
            ):
                if (proj / rel).read_bytes() != expected_data:
                    raise ValueError(f"Kopyalanan varlık uyuşmuyor ({size}): {rel}")

            saved = _snapshot_tree(proj, f"Kodsuz Örnek ({size})")
            play_lines = _execute_lines(
                [editor, "--test-nocode-play", proj / "project.mtproj"],
                root,
                [("nocode_play ", "nocode_play " + _NOCODE_METRICS_RE)],
            )
            play_metrics = play_lines[0].split(" ", 1)[1]
            if play_metrics != build_metrics:
                raise ValueError(
                    f"{size} px yeniden açma sonucu farklı: build={build_metrics!r} play={play_metrics!r}"
                )
            if _snapshot_tree(proj, f"Kodsuz Örnek reopen ({size})") != saved:
                raise ValueError(f"{size} px yeniden açma sonrasında proje dosyaları değişti.")
            comparable = _cross_size_snapshot(saved, f"Kodsuz Örnek ({size})")
            if reference is not None and (comparable != reference or build_metrics != reference_metrics):
                raise ValueError("Dar ve normal pencerede kaydedilen projeler veya ölçümler farklı.")
            reference = comparable
            reference_metrics = build_metrics
            print(f"nocode_ok nocode_play {play_metrics} width={width}")
            modes[size] = {
                "project_fnv1a": proj_hash,
                "scene_fnv1a": scene_hash,
                "rules_fnv1a": rules_hash,
                "tile_cells": tile_cells,
                "max_x": max_x,
                "final_x": final_x,
                "audio": audio,
                "score": score,
                "restarts": restarts,
            }

    if report is not None:
        _publish_json(
            report,
            {"version": version, "tool": "sample", "modes": modes, "cross_size_parity": True},
        )
    print("SAMPLE_ALL_OK modes=2 parity=1")


_RUNNERS = {
    "project": run_project,
    "guard": run_guard,
    "sample": run_sample,
}


def main(mode: str, argv: list[str] | None = None) -> int:
    parser = checks._ErrorParser(description=f"{mode} stüdyo doğrulaması")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--repo-root", default=None, help="Depo kökü")
    parser.add_argument("--json-out", default=None, help="Doğrulama raporu")
    try:
        _RUNNERS[mode](parser.parse_args(argv))
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        return 1
    return 0

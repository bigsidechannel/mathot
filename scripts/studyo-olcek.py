"""Editör yerleştirmesini geçici Mutter oturumunda iki yoğunlukta sına."""
import argparse
import errno
import json
import math
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time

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
NUM_PAT = r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?|[+-]?(?:nan|inf|infinity)"
WINDOW_RE = re.compile(
    rf"^window=(\d+)x(\d+) pixels=(\d+)x(\d+) density=({NUM_PAT})$", re.IGNORECASE
)
DROP_RE = re.compile(
    rf"^camera=\(({NUM_PAT}),({NUM_PAT})\) zoom=({NUM_PAT}) id=(\d+) "
    rf"drop=\(({NUM_PAT}),({NUM_PAT})\) error=({NUM_PAT}) px$",
    re.IGNORECASE,
)
PICK_RE = re.compile(r"^step=(\d+) picked=(\d+)$")
EXPECTED_PICKS = ((5, 0), (6, 9), (7, 9), (8, 8))
EXPECTED_DROP_IDS = (8, 9)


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


def _reject_json_constant(token: str) -> None:
    raise ValueError(f"JSON içinde geçersiz sabit: {token}")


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


def _validate_executable(raw: Path | str, label: str) -> Path:
    exe_raw, exe_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(exe_raw, exe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {exe_raw}")
    abs_raw = exe_raw if exe_raw.is_absolute() else (Path.cwd() / exe_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, False, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {exe_raw}")
    st = os.lstat(abs_raw)
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
        raise ValueError(f"{label} geçerli bir normal dosya değil: {exe_raw}")
    if os.name != "nt" and not os.access(abs_raw, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {exe_raw}")
    if _is_blocked_system_path(resolved, exe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {exe_raw}")
    return resolved


def _require_system_tool(name: str) -> str:
    found = shutil.which(name)
    if not found:
        raise ValueError(f"Gerekli araç bulunamadı: {name}")
    tool_raw, tool_text = _require_safe_path_str(found, name)
    if _is_blocked_system_path(tool_raw, tool_text):
        raise ValueError(f"Sistem veya aygıt yolu araç olamaz: {found}")
    try:
        st = os.lstat(tool_raw)
    except OSError as exc:
        raise ValueError(f"Araç okunamadı: {found}") from exc
    if stat.S_ISLNK(st.st_mode):
        resolved = tool_raw.resolve(strict=True)
        if _is_blocked_system_path(resolved, str(resolved)):
            raise ValueError(f"Sistem veya aygıt yolu araç olamaz: {found}")
        st = os.stat(resolved)
    else:
        resolved = tool_raw.resolve(strict=True)
    if not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
        raise ValueError(f"Araç geçerli bir normal dosya değil: {found}")
    if os.name != "nt" and not os.access(resolved, os.X_OK):
        raise ValueError(f"Araç çalıştırılabilir değil: {found}")
    return str(resolved)


def _validate_runtime_dir(raw: str | None) -> Path:
    if raw is None:
        raise ValueError("XDG_RUNTIME_DIR tanımlı değil.")
    rt_raw, rt_text = _require_safe_path_str(raw, "XDG_RUNTIME_DIR")
    if _is_blocked_system_path(rt_raw, rt_text):
        raise ValueError(f"Sistem veya aygıt yolu XDG_RUNTIME_DIR olamaz: {rt_raw}")
    abs_raw = rt_raw if rt_raw.is_absolute() else (Path.cwd() / rt_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, "XDG_RUNTIME_DIR")
    if not existed:
        raise ValueError(f"XDG_RUNTIME_DIR bulunamadı: {rt_raw}")
    if _is_blocked_system_path(resolved, rt_text):
        raise ValueError(f"Sistem veya aygıt yolu XDG_RUNTIME_DIR olamaz: {rt_raw}")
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
        raise ValueError(f"{flag_name} yürütülebilir dosyayla çakışamaz: {resolved}")
    return abs_raw, resolved


def _write_json_atomic(target_abs: Path, data: object) -> None:
    payload = (json.dumps(data, indent=2, allow_nan=False) + "\n").encode("utf-8")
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


def _parse_finite_float(text: str, label: str) -> float:
    try:
        val = float(text)
    except ValueError as exc:
        raise RuntimeError(f"{label} sayısal değil: {text!r}") from exc
    if not math.isfinite(val):
        raise RuntimeError(f"{label} sonlu değil: {text!r}")
    return val


def validate_placement_output(stdout: str, scale: int) -> dict[str, object]:
    if isinstance(scale, bool) or scale not in (1, 2):
        raise ValueError(f"Geçersiz ölçek: {scale!r}")
    lines = [ln.strip() for ln in stdout.splitlines() if ln.strip()]
    if len(lines) != 7:
        raise RuntimeError(
            f"{scale}× yerleştirme çıktı satır sayısı beklenenden farklı ({len(lines)} != 7): {stdout!r}"
        )

    m_win = WINDOW_RE.match(lines[0])
    if not m_win:
        raise RuntimeError(f"{scale}× pencere satırı geçersiz: {lines[0]!r}")
    w, h, pw, ph = (int(m_win.group(i)) for i in range(1, 5))
    density = _parse_finite_float(m_win.group(5), f"{scale}× density")
    if w <= 0 or h <= 0 or pw != w * scale or ph != h * scale:
        raise RuntimeError(
            f"{scale}× piksel boyutu uyuşmuyor: window={w}x{h} pixels={pw}x{ph}"
        )
    if abs(density - float(scale)) > 1e-2:
        raise RuntimeError(
            f"{scale}× density uyuşmuyor: {density} != {float(scale)}"
        )

    drops: list[dict[str, object]] = []
    for idx, exp_id in enumerate(EXPECTED_DROP_IDS):
        line = lines[1 + idx]
        m_drop = DROP_RE.match(line)
        if not m_drop:
            raise RuntimeError(f"{scale}× drop satırı geçersiz: {line!r}")
        cx = _parse_finite_float(m_drop.group(1), f"{scale}× camera.x")
        cy = _parse_finite_float(m_drop.group(2), f"{scale}× camera.y")
        zoom = _parse_finite_float(m_drop.group(3), f"{scale}× zoom")
        node_id = int(m_drop.group(4))
        dx = _parse_finite_float(m_drop.group(5), f"{scale}× drop.x")
        dy = _parse_finite_float(m_drop.group(6), f"{scale}× drop.y")
        err = _parse_finite_float(m_drop.group(7), f"{scale}× error")
        if node_id != exp_id:
            raise RuntimeError(
                f"{scale}× drop düğüm kimliği beklenenden farklı: {node_id} != {exp_id}"
            )
        if zoom <= 0.0:
            raise RuntimeError(f"{scale}× zoom pozitif olmalı: {zoom}")
        if err < 0.0 or err > 0.5:
            raise RuntimeError(f"{scale}× yerleştirme hatası sınır dışı: {err} px")
        drops.append(
            {
                "id": node_id,
                "camera": [cx, cy],
                "zoom": zoom,
                "drop": [dx, dy],
                "error_px": err,
            }
        )

    picks: list[dict[str, int]] = []
    for idx, (exp_step, exp_picked) in enumerate(EXPECTED_PICKS):
        line = lines[3 + idx]
        m_pick = PICK_RE.match(line)
        if not m_pick:
            raise RuntimeError(f"{scale}× pick satırı geçersiz: {line!r}")
        step = int(m_pick.group(1))
        picked = int(m_pick.group(2))
        if (step, picked) != (exp_step, exp_picked):
            raise RuntimeError(
                f"{scale}× seçim adımı uyuşmuyor: step={step} picked={picked} "
                f"(beklenen step={exp_step} picked={exp_picked})"
            )
        picks.append({"step": step, "picked": picked})

    return {
        "scale": scale,
        "window": [w, h],
        "pixels": [pw, ph],
        "density": density,
        "drops": drops,
        "picks": picks,
    }


def _validate_scales_payload(data: object) -> dict[str, dict[str, object]]:
    if not isinstance(data, dict):
        raise RuntimeError("Yerleştirme metrik JSON nesnesi geçersiz.")
    scales = data.get("scales")
    if not isinstance(scales, dict):
        raise RuntimeError("Yerleştirme metrik JSON içinde 'scales' eksik.")
    out: dict[str, dict[str, object]] = {}
    for key, exp_scale in (("1x", 1), ("2x", 2)):
        entry = scales.get(key)
        if not isinstance(entry, dict):
            raise RuntimeError(f"Yerleştirme metriği eksik: {key}")
        if entry.get("scale") != exp_scale:
            raise RuntimeError(f"Yerleştirme scale uyuşmuyor ({key}): {entry.get('scale')!r}")
        density = entry.get("density")
        if isinstance(density, bool) or not isinstance(density, (int, float)) or not math.isfinite(float(density)):
            raise RuntimeError(f"Yerleştirme density geçersiz ({key}): {density!r}")
        drops = entry.get("drops")
        picks = entry.get("picks")
        if not isinstance(drops, list) or len(drops) != 2:
            raise RuntimeError(f"Yerleştirme drops geçersiz ({key}).")
        if not isinstance(picks, list) or len(picks) != 4:
            raise RuntimeError(f"Yerleştirme picks geçersiz ({key}).")
        out[key] = entry
    return out


def wait_for_display(compositor, socket, owns_name, timeout=10):
    """Soket ve görüntü ayarları hizmeti birbirinden bağımsız başlar."""
    if isinstance(timeout, bool) or not isinstance(timeout, (int, float)) or not math.isfinite(timeout) or timeout < 0:
        raise ValueError(f"Geçersiz timeout değeri: {timeout!r}")
    deadline = time.monotonic() + timeout
    while True:
        status = compositor.poll()
        if status is not None:
            raise RuntimeError(f"Mutter hazır olmadan kapandı (çıkış kodu {status})")
        ready = socket.is_socket()
        if ready and owns_name():
            return
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            missing = "Mutter DisplayConfig" if ready else "Wayland soketi"
            raise TimeoutError(f"{missing} için {timeout} saniyelik bekleme süresi doldu")
        time.sleep(min(0.05, remaining))


def check(editor, metrics_out=None):
    from gi.repository import Gio

    editor_path = _validate_executable(editor, "mathot-editor")
    runtime_dir = _validate_runtime_dir(os.environ.get("XDG_RUNTIME_DIR"))
    mutter_bin = _require_system_tool("mutter")

    name = "org.gnome.Mutter.DisplayConfig"
    path = "/org/gnome/Mutter/DisplayConfig"
    metrics: dict[str, dict[str, object]] = {}
    with subprocess.Popen([
        mutter_bin, "--wayland", "--headless", "--no-x11",
        "--virtual-monitor", "3840x2160", "--wayland-display", "mathot-test",
    ]) as compositor:
        try:
            socket = runtime_dir / "mathot-test"
            bus = Gio.DBusProxy.new_for_bus_sync(
                Gio.BusType.SESSION, 0, None, "org.freedesktop.DBus",
                "/org/freedesktop/DBus", "org.freedesktop.DBus", None
            )
            wait_for_display(
                compositor, socket, lambda: bus.NameHasOwner("(s)", name, timeout=1000)
            )
            proxy = Gio.DBusProxy.new_for_bus_sync(
                Gio.BusType.SESSION, 0, None, name, path, name, None
            )
            for scale in (1, 2):
                state = proxy.GetCurrentState()
                if not isinstance(state, (tuple, list)) or len(state) < 3:
                    raise RuntimeError("Mutter GetCurrentState çıktısı geçersiz.")
                serial, monitors = state[0], state[1]
                if not isinstance(monitors, (tuple, list)) or len(monitors) != 1:
                    raise RuntimeError("Tek sanal monitör bekleniyordu.")
                monitor = monitors[0]
                connector = monitor[0][0]
                mode_id = monitor[1][0][0]
                if not isinstance(connector, str) or not connector or not isinstance(mode_id, str) or not mode_id:
                    raise RuntimeError("Mutter monitör/kip tanımı geçersiz.")
                output = (connector, mode_id, {})
                proxy.ApplyMonitorsConfig(
                    "(uua(iiduba(ssa{sv}))a{sv})", serial, 1,
                    [(0, 0, float(scale), 0, True, [output])], {},
                )
                after_state = proxy.GetCurrentState()
                if (
                    not isinstance(after_state, (tuple, list))
                    or len(after_state) < 3
                    or not after_state[2]
                    or len(after_state[2][0]) < 3
                ):
                    raise RuntimeError("Ölçek sonrası DisplayConfig durumu geçersiz.")
                applied_scale = after_state[2][0][2]
                if (
                    isinstance(applied_scale, bool)
                    or not isinstance(applied_scale, (int, float))
                    or not math.isfinite(float(applied_scale))
                    or abs(float(applied_scale) - float(scale)) >= 1e-6
                ):
                    raise RuntimeError(f"Ölçek uygulanamadı: {applied_scale!r} != {scale}")
                run_env = {
                    **os.environ,
                    "SDL_VIDEO_DRIVER": "wayland",
                    "WAYLAND_DISPLAY": "mathot-test",
                    "SDL_AUDIO_DRIVER": os.environ.get("SDL_AUDIO_DRIVER", "dummy"),
                }
                res = subprocess.run(
                    [str(editor_path), "--test-placement", str(scale)],
                    env=run_env,
                    capture_output=True,
                    text=True,
                    timeout=30,
                    check=False,
                )
                if res.stdout:
                    sys.stdout.write(res.stdout)
                if res.stderr:
                    sys.stderr.write(res.stderr)
                if res.returncode != 0:
                    raise RuntimeError(
                        f"{scale}× yerleştirme testi başarısız (rc={res.returncode})."
                    )
                metrics[f"{scale}x"] = validate_placement_output(res.stdout, scale)
        finally:
            compositor.terminate()
            try:
                compositor.wait(timeout=5)
            except subprocess.TimeoutExpired:
                compositor.kill()

    if metrics_out is not None:
        out_abs, _ = _validate_json_out(str(metrics_out), "metrics_out", Path("/nonexistent-repo-guard"), {editor_path})
        _write_json_atomic(out_abs, {"scales": metrics})


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("editor", help="mathot-editor ikilisi")
    parser.add_argument("--json-out", default=None, help="Ölçek ölçüm sonuçlarını JSON olarak yaz")
    parser.add_argument("--repo-root", default=None, help="İsteğe bağlı depo kökü")
    args = parser.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    editor = _validate_executable(args.editor, "mathot-editor")
    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, {editor})

    dbus_bin = _require_system_tool("dbus-run-session")
    _require_system_tool("mutter")

    with tempfile.TemporaryDirectory() as tmp:
        inner_metrics = Path(tmp) / "placement_metrics.json"
        env = dict(
            os.environ,
            XDG_RUNTIME_DIR=tmp,
            XDG_CONFIG_HOME=tmp,
            XDG_DATA_HOME=tmp,
            XDG_CACHE_HOME=tmp,
            GSETTINGS_BACKEND="memory",
        )
        for key in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "DBUS_SESSION_BUS_ADDRESS"):
            env.pop(key, None)
        # Masaüstü portalları ve dosya bağlama hizmetleri otomatik başlamasın.
        config = Path(tmp) / "bus.conf"
        config.write_text(
            """<busconfig>
          <type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth>
          <policy context="default">
            <allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/>
          </policy>
        </busconfig>""",
            encoding="utf-8",
        )
        # Ekran ayarlarını yalnız yeni oturum veri yolunda değiştir.
        res = subprocess.run(
            [
                dbus_bin,
                f"--config-file={config}",
                "--",
                sys.executable,
                "-c",
                "import runpy,sys; runpy.run_path(sys.argv[1])['check'](sys.argv[2], sys.argv[3])",
                str(Path(__file__).resolve()),
                str(editor),
                str(inner_metrics),
            ],
            cwd=tmp,
            env=env,
            timeout=90,
            check=False,
        )
        if res.returncode != 0:
            raise RuntimeError(f"Mutter oturumu başarısız (rc={res.returncode}).")
        try:
            st = os.lstat(inner_metrics)
        except OSError as exc:
            raise RuntimeError("Mutter oturumu metrik çıktısı üretmedi.") from exc
        if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
            raise RuntimeError("Mutter oturumu geçersiz metrik çıktısı üretti.")
        try:
            raw_text = inner_metrics.read_text(encoding="utf-8", errors="strict")
            parsed = json.loads(raw_text, parse_constant=_reject_json_constant)
        except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as exc:
            raise RuntimeError(f"Mutter metrik JSON çözümlenemedi: {exc}") from exc
        validated_scales = _validate_scales_payload(parsed)

        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], {"scales": validated_scales})
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, TimeoutError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

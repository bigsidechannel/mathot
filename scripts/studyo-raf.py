"""#97: Varlık rafında ipucu, sekmeler, oklar ve kartların iki boyut ve iki ölçekte çakışmaması."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import time


def check(editor):
    from gi.repository import Gio

    repo = Path(__file__).resolve().parent.parent
    png = repo / "tests/fixtures/images/red.png"
    wav = repo / "tests/fixtures/audio/tone.wav"
    name = "org.gnome.Mutter.DisplayConfig"
    path = "/org/gnome/Mutter/DisplayConfig"
    with tempfile.TemporaryDirectory() as proj_root:
        with subprocess.Popen([
            "mutter", "--wayland", "--headless", "--no-x11",
            "--virtual-monitor", "3840x2160", "--wayland-display", "mathot-shelf",
        ]) as compositor:
            try:
                socket = Path(os.environ["XDG_RUNTIME_DIR"]) / "mathot-shelf"
                for _ in range(100):
                    if socket.is_socket() or compositor.poll() is not None:
                        break
                    time.sleep(0.1)
                if not socket.is_socket():
                    raise RuntimeError("Geçici Wayland ekranı açılamadı")
                proxy = Gio.DBusProxy.new_for_bus_sync(
                    Gio.BusType.SESSION, 0, None, name, path, name, None
                )
                for _ in range(50):
                    try:
                        proxy.GetCurrentState()
                        break
                    except Exception:
                        time.sleep(0.05)
                for scale in (1, 2):
                    serial, monitors, _, _ = proxy.GetCurrentState()
                    monitor, = monitors
                    output = (monitor[0][0], monitor[1][0][0], {})
                    proxy.ApplyMonitorsConfig(
                        "(uua(iiduba(ssa{sv}))a{sv})", serial, 1,
                        [(0, 0, float(scale), 0, True, [output])], {},
                    )
                    if proxy.GetCurrentState()[2][0][2] != scale:
                        raise RuntimeError("Ölçek uygulanamadı")
                    for tag, flag in (("normal", "--test-shelf"), ("compact", "--test-shelf-compact")):
                        proj = Path(proj_root) / f"shelf_{tag}_s{scale}"
                        run = subprocess.run(
                            [editor, flag, str(scale), proj, png, wav],
                            capture_output=True, text=True, check=True, timeout=30,
                            env={**os.environ, "SDL_VIDEO_DRIVER": "wayland",
                                 "WAYLAND_DISPLAY": "mathot-shelf",
                                 "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"},
                        )
                        if f"shelf_ok scale={scale}" not in run.stdout:
                            raise RuntimeError(run.stdout + run.stderr)
                        print(run.stdout.strip())
            finally:
                compositor.terminate()
                try:
                    compositor.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    compositor.kill()


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Kullanım: python3 scripts/studyo-raf.py build-gpu/mathot-editor")
    editor = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, XDG_RUNTIME_DIR=tmp, XDG_CONFIG_HOME=tmp,
                   XDG_DATA_HOME=tmp, XDG_CACHE_HOME=tmp, GSETTINGS_BACKEND="memory")
        for key in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "DBUS_SESSION_BUS_ADDRESS"):
            env.pop(key, None)
        config = Path(tmp) / "bus.conf"
        config.write_text("""<busconfig>
          <type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth>
          <policy context="default">
            <allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/>
          </policy>
        </busconfig>""", encoding="utf-8")
        subprocess.run(
            ["dbus-run-session", f"--config-file={config}", "--", sys.executable, "-c",
             "import runpy,sys; runpy.run_path(sys.argv[1])['check'](sys.argv[2])",
             Path(__file__).resolve(), editor],
            cwd=tmp, env=env, check=True,
        )

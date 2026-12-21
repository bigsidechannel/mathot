"""Editör yerleştirmesini geçici Mutter oturumunda iki yoğunlukta sına."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import time


def wait_for_display(compositor, socket, owns_name, timeout=10):
    """Soket ve görüntü ayarları hizmeti birbirinden bağımsız başlar."""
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


def check(editor):
    from gi.repository import Gio

    name = "org.gnome.Mutter.DisplayConfig"
    path = "/org/gnome/Mutter/DisplayConfig"
    with subprocess.Popen([
        "mutter", "--wayland", "--headless", "--no-x11",
        "--virtual-monitor", "3840x2160", "--wayland-display", "mathot-test",
    ]) as compositor:
        try:
            socket = Path(os.environ["XDG_RUNTIME_DIR"]) / "mathot-test"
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
                serial, monitors, _, _ = proxy.GetCurrentState()
                monitor, = monitors
                output = (monitor[0][0], monitor[1][0][0], {})
                proxy.ApplyMonitorsConfig(
                    "(uua(iiduba(ssa{sv}))a{sv})", serial, 1,
                    [(0, 0, float(scale), 0, True, [output])], {},
                )
                if proxy.GetCurrentState()[2][0][2] != scale:
                    raise RuntimeError("Ölçek uygulanamadı")
                subprocess.run(
                    [editor, "--test-placement", str(scale)], check=True, timeout=30,
                    env={**os.environ, "SDL_VIDEO_DRIVER": "wayland",
                         "WAYLAND_DISPLAY": "mathot-test"},
                )
        finally:
            compositor.terminate()
            try:
                compositor.wait(timeout=5)
            except subprocess.TimeoutExpired:
                compositor.kill()


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Kullanım: python3 scripts/studyo-olcek.py build-gpu/mathot-editor")
    editor = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, XDG_RUNTIME_DIR=tmp, XDG_CONFIG_HOME=tmp,
                   XDG_DATA_HOME=tmp, XDG_CACHE_HOME=tmp, GSETTINGS_BACKEND="memory")
        for key in ("DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "DBUS_SESSION_BUS_ADDRESS"):
            env.pop(key, None)
        # Masaüstü portalları ve dosya bağlama hizmetleri otomatik başlamasın.
        config = Path(tmp) / "bus.conf"
        config.write_text("""<busconfig>
          <type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth>
          <policy context="default">
            <allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/>
          </policy>
        </busconfig>""", encoding="utf-8")
        # Ekran ayarlarını yalnız yeni oturum veri yolunda değiştir.
        subprocess.run(
            ["dbus-run-session", f"--config-file={config}", "--", sys.executable, "-c",
             "import runpy,sys; runpy.run_path(sys.argv[1])['check'](sys.argv[2])",
             Path(__file__).resolve(), editor],
            cwd=tmp, env=env, check=True,
        )

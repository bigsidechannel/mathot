"""Yerel HTTP sunucusuyla CMake indirme ve önbellek sözleşmesini sına."""
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import subprocess
import sys
import tempfile
from threading import Thread

DATA = b"verified dependency"
MODULE = Path(__file__).resolve().parents[1] / "cmake" / "Dependencies.cmake"


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        self.server.requests += 1
        if self.server.requests == 1 or self.path == "/missing":
            self.send_error(503)
            return
        self.send_response(200)
        self.end_headers()
        self.wfile.write(DATA if self.path == "/ok" else b"wrong")


def check(server, root):
    script = root / "check.cmake"
    script.write_text(
        f'include("{MODULE.as_posix()}")\n'
        f'mathot_download("nested/lib.c" "${{url}}" "{hashlib.sha256(DATA).hexdigest()}")\n',
        encoding="utf-8",
    )
    dest = root / "_deps/nested/lib.c"

    def run(path, count, error=None):
        before = server.requests
        url = f"http://127.0.0.1:{server.server_port}/{path}"
        result = subprocess.run([sys.argv[1], f"-Durl={url}", "-P", str(script)],
                                cwd=root, capture_output=True, text=True, timeout=20)
        if (server.requests - before != count or
                (error is None and result.returncode != 0) or
                (error and (not result.returncode or error not in result.stderr)) or
                dest.with_suffix(".c.part").exists()):
            raise RuntimeError(f"{path}: {server.requests - before} requests\n"
                               f"{result.stdout}{result.stderr}")

    run("ok", 2)
    run("missing", 0)
    if dest.read_bytes() != DATA:
        raise RuntimeError("Cache content changed")
    dest.write_bytes(b"corrupt")
    run("ok", 0, "Unexpected checksum")
    dest.unlink()
    run("bad", 1, "Unexpected checksum")
    run("missing", 3, "Failed to download")
    if dest.exists():
        raise RuntimeError("Invalid dependency cached")


if __name__ == "__main__":
    with HTTPServer(("127.0.0.1", 0), Handler) as http, tempfile.TemporaryDirectory() as tmp:
        http.requests = 0
        worker = Thread(target=http.serve_forever, daemon=True)
        worker.start()
        try:
            check(http, Path(tmp))
        finally:
            http.shutdown()
            worker.join()

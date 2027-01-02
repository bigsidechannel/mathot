"""D12.2: mathot_lsp.py, mathot_cli.py lsp/rules ve rules_bridge.py regresyon testi."""
import json
import os
from pathlib import Path
import select
import struct
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[1]
CLI = REPO / "tools" / "mathot_cli.py"
LSP = REPO / "tools" / "mathot_lsp.py"
BRIDGE = REPO / "tools" / "rules_bridge.py"

sys.path.insert(0, str(REPO / "tools"))
import rules_bridge as rb  # noqa: E402


def f32(value: float) -> str:
    return struct.pack(">f", value).hex()


def write_checksummed(path: Path, tag: str, body: str) -> None:
    data = body.encode("utf-8")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(
        f"{tag}\nchecksum={rb.fnv1a_64(data)}\n".encode("utf-8") + data)


def node_line(node_id: int, parent: int, name: str, asset: str) -> str:
    return (f"{node_id}|{parent}|{f32(0.0)}|{f32(0.0)}|{f32(0.0)}|"
            f"{f32(1.0)}|{f32(1.0)}|1|{name}|{asset}\n")


MAIN_MT2 = """// Türkçe yorum: ğşüöçıİ
enum Kind { Idle = 0, Run = 1 }
struct Player { hp: int; speed: fixed }
fn on_hit(dmg: int, crit: bool, score: int) -> int {
  let p: Player = Player { hp: 10, speed: 1.5 };
  let total: int = dmg + score;
  if (crit) { total = total * 2; }
  await_event("Jump");
  return total;
}
fn rules_step(dx: int, dy: int, dt_ms: int) -> int {
  let fired: int = 0;
  return fired;
}
"""


def build_project(root: Path) -> Path:
    proj = root / "proj"
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    (proj / "assets" / "player.png").write_bytes(b"player")
    (proj / "assets" / "coin.png").write_bytes(b"coin")
    (proj / "assets" / "hit.wav").write_bytes(b"hit")
    (proj / "scripts").mkdir(parents=True, exist_ok=True)
    (proj / "scripts" / "main.mt2").write_text(MAIN_MT2, encoding="utf-8")
    write_checksummed(
        proj / "scenes" / "main.mtscene", "mathot-scene-v1",
        node_line(1, 0, "Player", "assets/player.png")
        + node_line(2, 1, "Coin", "assets/coin.png"))
    (proj / "scenes" / "main.input").write_text(
        "mathot-input-v1\ncount=2\n"
        "action=Jump 44 0 -1 -1 0.200\n"
        "action=Left 80 0 -1 -1 0.200\n",
        encoding="utf-8")
    rules = [
        rb.RuleEntry(0, 0, 1, 0, 3.0, 0, ""),
        rb.RuleEntry(1, 8, 1, 2, 0.0, 0,
                     "scripts/main.mt2#on_hit(10, true, $score)"),
    ]
    (proj / "scenes" / "main.mtscene.rules").write_bytes(
        rb.format_rules_bytes(rules)[1])
    return proj


class LspSession:
    def __init__(self, root: Path) -> None:
        self.proc = subprocess.Popen(
            [sys.executable, str(CLI), "lsp", "--root", str(root)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE, bufsize=0)
        self.next_id = 1
        self._buf = bytearray()

    def _fill(self) -> None:
        fd = self.proc.stdout.fileno()
        if os.name != "nt":
            ready, _, _ = select.select([fd], [], [], 20)
            if not ready:
                raise AssertionError("LSP yanıtı zaman aşımına uğradı")
        chunk = os.read(fd, 65536)
        if not chunk:
            raise AssertionError("LSP sunucusu beklenmedik şekilde kapandı")
        self._buf.extend(chunk)

    def _readline(self) -> bytes:
        while True:
            nl = self._buf.find(b"\n")
            if nl >= 0:
                line = bytes(self._buf[:nl + 1])
                del self._buf[:nl + 1]
                return line
            self._fill()

    def _readexact(self, length: int) -> bytes:
        while len(self._buf) < length:
            self._fill()
        data = bytes(self._buf[:length])
        del self._buf[:length]
        return data

    def send_raw(self, body: bytes) -> None:
        self.proc.stdin.write(
            b"Content-Length: " + str(len(body)).encode("ascii") + b"\r\n\r\n" + body)
        self.proc.stdin.flush()

    def send(self, message: dict) -> None:
        self.send_raw(json.dumps(message, ensure_ascii=False).encode("utf-8"))

    def recv(self) -> dict:
        headers = {}
        while True:
            line = self._readline()
            if line in (b"\r\n", b"\n"):
                break
            key, value = line.decode("ascii").split(":", 1)
            headers[key.strip().lower()] = value.strip()
        length = int(headers["content-length"])
        payload = self._readexact(length)
        return json.loads(payload.decode("utf-8"))

    def notify(self, method: str, params: dict) -> None:
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def request(self, method: str, params: dict) -> dict:
        msg_id = self.next_id
        self.next_id += 1
        self.send({"jsonrpc": "2.0", "id": msg_id, "method": method,
                   "params": params})
        while True:
            message = self.recv()
            if message.get("id") == msg_id:
                return message

    def open(self, path: Path, text: str, version: int = 1) -> list:
        self.notify("textDocument/didOpen", {"textDocument": {
            "uri": path.as_uri(), "languageId": "mathot",
            "version": version, "text": text}})
        while True:
            message = self.recv()
            if message.get("method") == "textDocument/publishDiagnostics":
                return message["params"]["diagnostics"]

    def change(self, path: Path, text: str, version: int) -> list:
        self.notify("textDocument/didChange", {
            "textDocument": {"uri": path.as_uri(), "version": version},
            "contentChanges": [{"text": text}]})
        while True:
            message = self.recv()
            if message.get("method") == "textDocument/publishDiagnostics":
                return message["params"]["diagnostics"]

    def close(self) -> int:
        if self.proc.poll() is not None:
            for pipe in (self.proc.stdin, self.proc.stdout, self.proc.stderr):
                if pipe and not pipe.closed:
                    pipe.close()
            return self.proc.returncode
        try:
            self.request("shutdown", {})
            self.notify("exit", {})
            if self.proc.stdin and not self.proc.stdin.closed:
                self.proc.stdin.close()
        except (BrokenPipeError, AssertionError, ValueError):
            pass
        rc = self.proc.wait(timeout=20)
        for pipe in (self.proc.stdin, self.proc.stdout, self.proc.stderr):
            if pipe and not pipe.closed:
                pipe.close()
        return rc


def run_cli(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(CLI), *args],
                          capture_output=True, text=True, encoding="utf-8",
                          timeout=60)


def run_lsp(*args: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(LSP), *args],
                          capture_output=True, text=True, encoding="utf-8",
                          timeout=60)


def check_json(target: Path, root: Path) -> tuple[int, dict]:
    res = run_lsp("--check", str(target), "--root", str(root), "--json")
    return res.returncode, json.loads(res.stdout)


class LspProtocolTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls._tmp = tempfile.TemporaryDirectory(prefix="mathot_lsp_")
        cls.root = Path(cls._tmp.name).resolve()
        cls.proj = build_project(cls.root)
        cls.mt2 = cls.proj / "scripts" / "main.mt2"
        cls.rules = cls.proj / "scenes" / "main.mtscene.rules"
        cls.scene = cls.proj / "scenes" / "main.mtscene"
        cls.input = cls.proj / "scenes" / "main.input"

    @classmethod
    def tearDownClass(cls) -> None:
        cls._tmp.cleanup()

    def setUp(self) -> None:
        self.session = LspSession(self.proj)
        result = self.session.request("initialize", {"rootUri": self.proj.as_uri()})
        self.capabilities = result["result"]["capabilities"]
        self.session.notify("initialized", {})

    def tearDown(self) -> None:
        self.session.close()

    def test_initialize_capabilities(self) -> None:
        self.assertEqual(self.capabilities["textDocumentSync"], 1)
        for key in ("completionProvider", "definitionProvider", "hoverProvider",
                    "documentSymbolProvider", "workspaceSymbolProvider",
                    "referencesProvider", "signatureHelpProvider"):
            self.assertIn(key, self.capabilities)

    def test_diagnostics_and_fix(self) -> None:
        broken = MAIN_MT2.replace("let total: int = dmg + score;",
                                  "let total: bool = dmg + score;")
        diags = self.session.open(self.mt2, broken)
        self.assertTrue(diags, "bozuk betik için tanılama bekleniyordu")
        self.assertEqual(diags[0]["severity"], 1)
        fixed = self.session.change(self.mt2, MAIN_MT2, 2)
        self.assertEqual(fixed, [])

    def test_multi_error_recovery(self) -> None:
        broken = (
            "fn f(a: int) -> int {\n"
            "  let x: bool = a;\n"
            "  if (a) { return 1; }\n"
            "  z = 3;\n"
            "  return a;\n"
            "}\n"
            "fn g() -> int {\n"
            "  return f(1, 2);\n"
            "}\n"
        )
        diags = self.session.open(self.mt2, broken)
        self.assertGreaterEqual(len(diags), 3, diags)

    def test_completion_struct_and_enum(self) -> None:
        text = ("struct Player { hp: int; speed: fixed }\n"
                "enum Kind { Idle = 0, Run = 1 }\n"
                "fn f() -> int {\n"
                "  let p: Player = Player { hp: 1, speed: 1.0 };\n"
                "  p.\n"
                "  let k: int = Kind.\n"
                "  return 0;\n"
                "}\n")
        self.session.open(self.mt2, text)
        fields = self.session.request("textDocument/completion", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 4, "character": 4}})
        labels = {item["label"] for item in fields["result"]["items"]}
        self.assertEqual(labels, {"hp", "speed"})
        members = self.session.request("textDocument/completion", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 5, "character": 20}})
        labels = {item["label"] for item in members["result"]["items"]}
        self.assertEqual(labels, {"Idle", "Run"})

    def test_completion_event_and_scope(self) -> None:
        text = ("fn f() -> int {\n"
                "  await_event(\"\");\n"
                "  return 0;\n"
                "}\n")
        self.session.open(self.mt2, text)
        events = self.session.request("textDocument/completion", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 1, "character": 15}})
        labels = {item["label"] for item in events["result"]["items"]}
        self.assertIn("Jump", labels)
        self.assertIn("Left", labels)
        self.assertIn("Player", labels)
        self.assertIn("Coin", labels)
        scope = self.session.request("textDocument/completion", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 2, "character": 2}})
        labels = {item["label"] for item in scope["result"]["items"]}
        self.assertIn("f", labels)
        self.assertIn("rule_move", labels)
        self.assertIn("let", labels)
        self.assertIn("Jump", labels)

    def test_completion_rules(self) -> None:
        self.session.open(self.rules, self.rules.read_text(encoding="utf-8"))
        line = self.rules.read_text(encoding="utf-8").split("\n")[3]
        hash_at = line.index("#")
        after = self.session.request("textDocument/completion", {
            "textDocument": {"uri": self.rules.as_uri()},
            "position": {"line": 3, "character": hash_at + 3}})
        labels = {item["label"] for item in after["result"]["items"]}
        self.assertEqual(labels, {"on_hit", "rules_step"})
        lparen = line.index("(")
        placeholders = self.session.request("textDocument/completion", {
            "textDocument": {"uri": self.rules.as_uri()},
            "position": {"line": 3, "character": lparen + 1}})
        labels = {item["label"] for item in placeholders["result"]["items"]}
        self.assertEqual(labels, {"$source_id", "$target_id", "$score",
                                  "$dx", "$dy", "$var:"})

    def test_definition_local_and_fn(self) -> None:
        self.session.open(self.mt2, MAIN_MT2)
        local = self.session.request("textDocument/definition", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 6, "character": 22}})
        self.assertEqual(local["result"][0]["range"]["start"]["line"], 5)
        fn = self.session.request("textDocument/definition", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 3, "character": 4}})
        self.assertEqual(fn["result"][0]["range"]["start"]["line"], 3)

    def test_definition_event_cross_file(self) -> None:
        self.session.open(self.mt2, MAIN_MT2)
        result = self.session.request("textDocument/definition", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 7, "character": 16}})
        self.assertEqual(result["result"][0]["uri"], self.input.as_uri())
        self.assertEqual(result["result"][0]["range"]["start"]["line"], 2)

    def test_definition_scene_parent(self) -> None:
        self.session.open(self.scene, self.scene.read_text(encoding="utf-8"))
        result = self.session.request("textDocument/definition", {
            "textDocument": {"uri": self.scene.as_uri()},
            "position": {"line": 3, "character": 3}})
        self.assertEqual(result["result"][0]["range"]["start"]["line"], 2)

    def test_definition_rules_targets(self) -> None:
        text = self.rules.read_text(encoding="utf-8")
        self.session.open(self.rules, text)
        line = text.split("\n")[3]
        fn_col = line.index("#") + 2
        fn = self.session.request("textDocument/definition", {
            "textDocument": {"uri": self.rules.as_uri()},
            "position": {"line": 3, "character": fn_col}})
        self.assertEqual(fn["result"][0]["uri"], self.mt2.as_uri())
        self.assertEqual(fn["result"][0]["range"]["start"]["line"], 3)
        node = self.session.request("textDocument/definition", {
            "textDocument": {"uri": self.rules.as_uri()},
            "position": {"line": 3, "character": 9}})
        self.assertEqual(node["result"][0]["uri"], self.scene.as_uri())

    def test_hover(self) -> None:
        self.session.open(self.mt2, MAIN_MT2)
        local = self.session.request("textDocument/hover", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 5, "character": 8}})
        self.assertIn("total", local["result"]["contents"]["value"])
        event = self.session.request("textDocument/hover", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 7, "character": 16}})
        self.assertIn("input action", event["result"]["contents"]["value"])
        fn = self.session.request("textDocument/hover", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 3, "character": 4}})
        self.assertIn("on_hit", fn["result"]["contents"]["value"])

    def test_document_and_workspace_symbols(self) -> None:
        self.session.open(self.mt2, MAIN_MT2)
        symbols = self.session.request("textDocument/documentSymbol", {
            "textDocument": {"uri": self.mt2.as_uri()}})
        names = {item["name"] for item in symbols["result"]}
        for expected in ("Kind", "Player", "on_hit", "rules_step", "total"):
            self.assertIn(expected, names)
        workspace = self.session.request("workspace/symbol", {"query": "on_"})
        names = {item["name"] for item in workspace["result"]}
        self.assertIn("on_hit", names)

    def test_references_cross_file(self) -> None:
        self.session.open(self.mt2, MAIN_MT2)
        result = self.session.request("textDocument/references", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 3, "character": 4},
            "context": {"includeDeclaration": True}})
        uris = {loc["uri"] for loc in result["result"]}
        self.assertIn(self.mt2.as_uri(), uris)
        self.assertIn(self.rules.as_uri(), uris)

    def test_signature_help(self) -> None:
        text = ("fn f(a: int, b: bool) -> int { return a; }\n"
                "fn g() -> int {\n"
                "  return f(1, true);\n"
                "}\n")
        self.session.open(self.mt2, text)
        result = self.session.request("textDocument/signatureHelp", {
            "textDocument": {"uri": self.mt2.as_uri()},
            "position": {"line": 2, "character": 13}})
        self.assertEqual(result["result"]["activeParameter"], 1)
        self.assertIn("f(a: int, b: bool)", result["result"]["signatures"][0]["label"])

    def test_unknown_method_and_bad_json(self) -> None:
        result = self.session.request("bogus/method", {})
        self.assertEqual(result["error"]["code"], -32601)
        self.session.send_raw(b"{not json")
        message = self.session.recv()
        self.assertEqual(message["error"]["code"], -32700)

    def test_shutdown_exit_code(self) -> None:
        self.assertEqual(self.session.close(), 0)


class CliModeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls._tmp = tempfile.TemporaryDirectory(prefix="mathot_lsp_cli_")
        cls.root = Path(cls._tmp.name).resolve()
        cls.proj = build_project(cls.root)

    @classmethod
    def tearDownClass(cls) -> None:
        cls._tmp.cleanup()

    def test_check_clean_and_error(self) -> None:
        code, report = check_json(self.proj, self.proj)
        self.assertEqual(code, 0, report)
        self.assertEqual(report["errors"], 0)
        broken = self.root / "broken.mt2"
        broken.write_text("fn f() -> int {\n  return true;\n}\n", encoding="utf-8")
        code, report = check_json(broken, self.proj)
        self.assertEqual(code, 1)
        self.assertGreaterEqual(report["errors"], 1)
        text = run_lsp("--check", str(broken), "--root", str(self.proj))
        self.assertEqual(text.returncode, 1)
        self.assertIn("error:", text.stdout)

    def test_print_editor_config(self) -> None:
        for editor in ("vscode", "neovim", "zed", "helix"):
            res = run_cli("lsp", "--print-editor-config", editor)
            self.assertEqual(res.returncode, 0, res.stderr)
            self.assertIn("mathot_cli.py", res.stdout)
            self.assertIn("lsp", res.stdout)
        bad = run_cli("lsp", "--print-editor-config", "emacs")
        self.assertEqual(bad.returncode, 2)

    def test_scene_diagnostics(self) -> None:
        scene = self.proj / "scenes" / "main.mtscene"
        code, report = check_json(scene, self.proj)
        self.assertEqual(code, 0, report)
        bad_checksum = self.root / "bad_checksum.mtscene"
        bad_checksum.write_bytes(scene.read_bytes().replace(b"Player", b"Playe"))
        code, report = check_json(bad_checksum, self.proj)
        self.assertEqual(code, 1)
        self.assertIn("checksum", report["diagnostics"][0]["message"])
        cycle = self.root / "cycle.mtscene"
        write_checksummed(cycle, "mathot-scene-v1",
                          node_line(1, 2, "A", "") + node_line(2, 1, "B", ""))
        code, report = check_json(cycle, self.proj)
        self.assertEqual(code, 1)
        self.assertTrue(any("cycle" in d["message"] for d in report["diagnostics"]))
        orphan = self.root / "orphan.mtscene"
        write_checksummed(orphan, "mathot-scene-v1", node_line(1, 9, "A", ""))
        code, report = check_json(orphan, self.proj)
        self.assertEqual(code, 1)
        self.assertTrue(any("parent node" in d["message"]
                            for d in report["diagnostics"]))
        bad_float = self.root / "bad_float.mtscene"
        write_checksummed(bad_float, "mathot-scene-v1",
                          "1|0|zzzzzzzz|00000000|00000000|3f800000|3f800000|1|A|\n")
        code, report = check_json(bad_float, self.proj)
        self.assertEqual(code, 1)
        self.assertTrue(any("float32" in d["message"]
                            for d in report["diagnostics"]))

    def test_input_diagnostics(self) -> None:
        code, report = check_json(self.proj / "scenes" / "main.input", self.proj)
        self.assertEqual(code, 0, report)
        bad = self.root / "bad.input"
        bad.write_text(
            "mathot-input-v1\ncount=3\n"
            "action=Jump 44 0 -1 -1 0.200\n"
            "action=Jump 44 0 -1 -1 0.200\n"
            "action=X 900 0 99 9 1.5\n", encoding="utf-8")
        code, report = check_json(bad, self.proj)
        self.assertEqual(code, 1)
        messages = " ".join(d["message"] for d in report["diagnostics"])
        self.assertIn("duplicate action", messages)
        self.assertIn("scancode", messages)
        self.assertIn("deadzone", messages)
        self.assertIn("count=3", messages)

    def test_rules_diagnostics(self) -> None:
        code, report = check_json(self.proj / "scenes" / "main.mtscene.rules",
                                  self.proj)
        self.assertEqual(code, 0, report)

        def write_rules(name: str, rules, force_v2: bool = True) -> Path:
            path = self.root / name
            path.write_bytes(rb.format_rules_bytes(rules, force_v2=force_v2)[1])
            return path

        argc = write_rules("argc.rules", [rb.RuleEntry(
            1, 8, 1, 2, 0.0, 0, "scripts/main.mt2#on_hit(10, true)")])
        code, report = check_json(argc, self.proj)
        self.assertEqual(code, 1)
        self.assertIn("expects 3 argument", report["diagnostics"][0]["message"])

        types = write_rules("types.rules", [rb.RuleEntry(
            1, 8, 1, 2, 0.0, 0, "scripts/main.mt2#on_hit(true, true, 1)")])
        code, report = check_json(types, self.proj)
        self.assertEqual(code, 1)
        self.assertIn("expects int", report["diagnostics"][0]["message"])

        nofn = write_rules("nofn.rules", [rb.RuleEntry(
            1, 8, 1, 2, 0.0, 0, "scripts/main.mt2#nope()")])
        code, report = check_json(nofn, self.proj)
        self.assertEqual(code, 1)
        self.assertIn("not declared", report["diagnostics"][0]["message"])

        nofile = write_rules("nofile.rules", [rb.RuleEntry(
            1, 8, 1, 2, 0.0, 0, "scripts/ghost.mt2#on_hit(1, true, 2)")])
        code, report = check_json(nofile, self.proj)
        self.assertEqual(code, 1)
        self.assertIn("script file not found", report["diagnostics"][0]["message"])

        (self.root / "nonode.mtscene").write_bytes(
            (self.proj / "scenes" / "main.mtscene").read_bytes())
        nonode = write_rules("nonode.mtscene.rules", [rb.RuleEntry(
            1, 8, 99, 2, 0.0, 0, "scripts/main.mt2#on_hit(10, true, $score)")])
        code, report = check_json(nonode, self.proj)
        self.assertEqual(code, 1)
        self.assertIn("source_id 99", report["diagnostics"][0]["message"])

        body = ("rule|1|8|1|2|0.0000|0|"
                "scripts/main.mt2#on_hit(10, true, $score)\n")
        v1 = self.root / "v1_effect8.rules"
        v1.write_bytes(
            b"mathot-rules-v1\nchecksum="
            + rb.fnv1a_64(body.encode()).encode("ascii") + b"\n" + body.encode())
        code, report = check_json(v1, self.proj)
        self.assertEqual(code, 1)

    def test_rules_to_script_v1(self) -> None:
        rules = self.root / "v1.rules"
        rules.write_bytes(rb.format_rules_bytes([
            rb.RuleEntry(0, 0, 1, 0, 3.0, 0, ""),
            rb.RuleEntry(1, 2, 1, 2, 0.0, 0, "restart"),
        ])[1])
        res = run_cli("rules", "to-script", str(rules))
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertIn("fn rules_step(dx: int, dy: int, dt_ms: int) -> int {",
                      res.stdout)
        self.assertIn("rule_switch_scene", res.stdout)

    def test_rules_to_script_v2_scene_and_out(self) -> None:
        rules = self.proj / "scenes" / "main.mtscene.rules"
        scene = self.proj / "scenes" / "main.mtscene"
        out = self.root / "generated.mt2"
        res = run_cli("rules", "to-script", str(rules), "--scene", str(scene),
                      "--out", str(out))
        self.assertEqual(res.returncode, 0, res.stderr)
        text = out.read_text(encoding="utf-8")
        self.assertIn("// Rule 1 - Player", text)
        self.assertIn("rule_call_script", text)
        code, report = check_json(out, self.proj)
        self.assertEqual(code, 0, report)

    def test_rules_to_script_preserves_out_on_error(self) -> None:
        out = self.root / "keep.mt2"
        out.write_text("// keep me\n", encoding="utf-8")
        corrupt = self.root / "corrupt.rules"
        corrupt.write_bytes(b"mathot-rules-v1\nchecksum=0000000000000000\nrule|x\n")
        res = run_cli("rules", "to-script", str(corrupt), "--out", str(out))
        self.assertNotEqual(res.returncode, 0)
        self.assertIn("Hata:", res.stderr)
        self.assertEqual(out.read_text(encoding="utf-8"), "// keep me\n")

    def test_exported_script_parses_cleanly(self) -> None:
        rules = [
            rb.RuleEntry(0, 0, 1, 0, 3.0, 0, ""),
            rb.RuleEntry(1, 3, 1, 2, 0.0, 0, ""),
            rb.RuleEntry(1, 4, 1, 2, 0.0, 0, ""),
            rb.RuleEntry(1, 1, 1, 2, 0.0, 0, "assets/hit.wav"),
            rb.RuleEntry(1, 5, 1, 2, 0.0, 0, "keys+=1"),
            rb.RuleEntry(1, 6, 1, 2, 0.0, 0, "keys>=1:restart"),
            rb.RuleEntry(1, 7, 1, 2, 0.0, 0, "GotKey"),
            rb.RuleEntry(1, 8, 1, 2, 0.0, 0,
                         "scripts/main.mt2#on_hit(10, true, $score)"),
            rb.RuleEntry(2, 2, 0, 0, 0.0, 500, "restart"),
            rb.RuleEntry(2, 3, 0, 0, 0.0, 250, ""),
        ]
        code = rb.export_rules_to_script2(rules)
        path = self.root / "exported.mt2"
        path.write_text(code, encoding="utf-8")
        result = run_lsp("--check", str(path), "--root", str(self.proj))
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("0 error(s)", result.stdout)


class BridgeTests(unittest.TestCase):
    def test_host_specs(self) -> None:
        self.assertEqual(len(rb.HOST_SPECS), 16)
        self.assertEqual(rb.HOST_SPECS[0][0], "rule_add_score")
        self.assertEqual(rb.HOST_SPECS[-1][0], "rule_call_script")
        for name, params, ret, caps, doc in rb.HOST_SPECS:
            self.assertTrue(rb.ident_ok(name))
            self.assertIn(ret, ("int", "bool", "fixed"))
            self.assertIn(caps, ("world_read", "world_write", "audio"))
            self.assertTrue(doc)

    def test_script_path_validation(self) -> None:
        self.assertTrue(rb.validate_script_path("scripts/main.mt2"))
        self.assertTrue(rb.validate_script_path("a.mtscript"))
        for bad in ("", "/abs.mt2", "\\x.mt2", "a\\b.mt2", "c:/x.mt2",
                    "../x.mt2", "a//b.mt2", "a/b/", "a.txt", ".mt2",
                    "a|b.mt2", "a\x01.mt2"):
            self.assertFalse(rb.validate_script_path(bad), bad)

    def test_script_call_round_trip(self) -> None:
        call = rb.parse_script_call(
            "scripts/main.mt2#on_hit(-42, -9223372036854775808, true, 1.5, "
            "$var:keys_1)")
        self.assertEqual(call.func_name, "on_hit")
        self.assertEqual(len(call.args), 5)
        self.assertEqual(
            rb.format_script_call(call),
            "scripts/main.mt2#on_hit(-42, -9223372036854775808, true, 1.5, "
            "$var:keys_1)")
        for bad in ("", "a.mt2#f(", "a.mt2#f()x", "a.mt2#f(,)", "a.mt2#f(1,)",
                    "a.mt2#f(1.1234567)", "a.mt2#f($var:)", "a.mt2#f(1|2)",
                    "a.mt2#f(99999999999999999999)", "a.mt2#f(1) "):
            with self.assertRaises(ValueError, msg=bad):
                rb.parse_script_call(bad)

    def test_rules_round_trip(self) -> None:
        rules = [rb.RuleEntry(1, 8, 1, 2, 0.0, 0,
                              "scripts/main.mt2#on_hit(10, true, $score)")]
        version, data = rb.format_rules_bytes(rules)
        self.assertEqual(version, 2)
        parsed_version, parsed = rb.parse_rules_bytes(data)
        self.assertEqual(parsed_version, 2)
        self.assertEqual(parsed[0].payload, rules[0].payload)
        with self.assertRaises(ValueError):
            rb.parse_rules_bytes(data.replace(b"mathot-rules-v2", b"mathot-rules-v4"))
        with self.assertRaises(ValueError):
            rb.parse_rules_bytes(data.replace(b"mathot-rules-v2", b"mathot-rules-v3"))
        with self.assertRaises(ValueError):
            rb.parse_rules_bytes(data.replace(b"on_hit", b"on_hix"))

    def test_rules_v3_conditions_upgrade_and_lsp(self) -> None:
        for text in (
            "always",
            "var:alive:bool==true",
            "var:alive#5:bool!=false",
            "var:keys:int>=1",
            "var:score#12:int<-42",
            "var:hp:float<=25.5",
            "var:vel#3:float>-1.25",
            "var:zero:float==0.0",
            "var:phase:str==boss_1",
            "var:tag#9:str!=",
        ):
            cond = rb.parse_condition(text)
            self.assertEqual(rb.format_condition(cond), text)
        for bad in (
            "", "never", "var::int==1", "var:1bad:int==1", "var:keys#0:int==1",
            "var:alive:bool<true", "var:alive:bool==1", "var:tag:str>=abc",
            "var:tag:str==a|b", "var:hp:float==nan", "var:keys:int==9223372036854775808",
        ):
            with self.assertRaises(ValueError, msg=bad):
                rb.parse_condition(bad)

        v3_rules = [
            rb.RuleEntry(0, 0, 1, 0, 4.5, 0, "",
                         rb.parse_condition("var:can_move:bool==true")),
            rb.RuleEntry(1, 2, 1, 2, 0.0, 0, "restart",
                         rb.parse_condition("var:keys:int>=1")),
            rb.RuleEntry(3, 3, 1, 0, 0.0, 0, "",
                         rb.parse_condition("var:hp#2:float<=0.5")),
            rb.RuleEntry(1, 8, 1, 2, 0.0, 0,
                         "scripts/main.mt2#on_hit(10, true, $score)",
                         rb.parse_condition("var:phase:str==ready")),
        ]
        ver, raw = rb.format_rules_bytes(v3_rules)
        self.assertEqual(ver, 3)
        self.assertTrue(raw.startswith(b"mathot-rules-v3\nchecksum="))
        pver, parsed = rb.parse_rules_bytes(raw)
        self.assertEqual(pver, 3)
        self.assertEqual(len(parsed), 4)
        self.assertEqual(rb.format_condition(parsed[2].condition),
                         "var:hp#2:float<=0.5")

        legacy = [
            rb.RuleEntry(1, 6, 1, 2, 0.0, 0, "keys>=2:scenes/next.mtscene"),
            rb.RuleEntry(2, 3, 1, 0, 0.0, 250, ""),
        ]
        upgraded = rb.upgrade_rules_v3(legacy)
        self.assertEqual(upgraded[0].effect, rb.ACT_SWITCH_SCENE)
        self.assertEqual(rb.format_condition(upgraded[0].condition),
                         "var:keys:int>=2")
        self.assertEqual(upgraded[0].payload, "scenes/next.mtscene")

        # LSP analysis + hover + definition on v3 .rules file.
        with tempfile.TemporaryDirectory(prefix="mathot_v3_lsp_") as td:
            root = Path(td)
            proj = build_project(root)
            v3_path = proj / "scenes" / "main.mtscene.rules"
            v3_path.write_bytes(raw)
            code, report = check_json(v3_path, proj)
            self.assertEqual(code, 0, report)
            res = run_cli("rules", "to-script", str(v3_path),
                          "--scene", str(proj / "scenes" / "main.mtscene"))
            self.assertEqual(res.returncode, 0, res.stderr)
            self.assertIn("(mathot-rules-v3)", res.stdout)
            self.assertIn("rule_var_get(RuleVar.VAR_CAN_MOVE) == 1", res.stdout)
            self.assertIn("rule_var_get(RuleVar.VAR_HP) <= 500000", res.stdout)
            out_mt2 = root / "v3_exported.mt2"
            out_mt2.write_text(res.stdout, encoding="utf-8")
            chk = run_lsp("--check", str(out_mt2), "--root", str(proj))
            self.assertEqual(chk.returncode, 0, chk.stdout)

    def test_c_python_byte_parity(self) -> None:
        c_bin = os.environ.get("MATHOT_EDITOR_RULES_BIN", "")
        if not c_bin or not Path(c_bin).is_file():
            self.skipTest("MATHOT_EDITOR_RULES_BIN not set")

        with tempfile.TemporaryDirectory(prefix="mathot_rules_parity_") as td:
            root = Path(td)
            proj = build_project(root)
            scene_path = proj / "scenes" / "main.mtscene"
            scene_nodes = rb.parse_scene_node_names(scene_path.read_bytes())

            cases = [
                ("v1", [
                    rb.RuleEntry(0, 0, 1, 0, 3.0, 0, ""),
                    rb.RuleEntry(1, 1, 1, 2, 0.0, 0, "assets/hit.wav"),
                    rb.RuleEntry(1, 5, 1, 2, 0.0, 0, "keys+=1"),
                    rb.RuleEntry(1, 6, 1, 2, 0.0, 0, "keys>=1:restart"),
                    rb.RuleEntry(2, 3, 1, 0, 0.0, 250, ""),
                ], False, False),
                ("v2", [
                    rb.RuleEntry(0, 0, 1, 0, 3.0, 0, ""),
                    rb.RuleEntry(1, 8, 1, 2, 0.0, 0,
                                 "scripts/main.mt2#on_hit(10, true, $score)"),
                    rb.RuleEntry(1, 7, 1, 2, 0.0, 0, "GotKey"),
                ], True, False),
                ("v3", [
                    rb.RuleEntry(0, 0, 1, 0, 4.5, 0, "",
                                 rb.parse_condition("var:can_move:bool==true")),
                    rb.RuleEntry(1, 2, 1, 2, 0.0, 0, "restart",
                                 rb.parse_condition("var:keys#4:int>=-2")),
                    rb.RuleEntry(2, 3, 1, 0, 0.0, 250, "",
                                 rb.parse_condition("var:alive:bool!=false")),
                    rb.RuleEntry(3, 3, 1, 0, 0.0, 0, "",
                                 rb.parse_condition("var:hp#2:float<=-1.25")),
                    rb.RuleEntry(1, 8, 1, 2, 0.0, 0,
                                 "scripts/main.mt2#on_hit(10, true, $var:keys)",
                                 rb.parse_condition("var:phase:str==boss_1")),
                    rb.RuleEntry(1, 5, 1, 2, 0.0, 0, "keys-=1",
                                 rb.parse_condition("always")),
                ], False, True),
            ]
            for label, entries, fv2, fv3 in cases:
                _ver, py_doc = rb.format_rules_bytes(entries, force_v2=fv2,
                                                     force_v3=fv3)
                doc_path = root / f"{label}.rules"
                doc_path.write_bytes(py_doc)

                c_rt = subprocess.run(
                    [c_bin, "--parity-roundtrip", str(doc_path)],
                    capture_output=True, check=False, timeout=20)
                self.assertEqual(c_rt.returncode, 0, f"{label} C roundtrip failed")
                self.assertEqual(c_rt.stdout, py_doc,
                                 f"{label} C vs Python document bytes diverged")

                # Upgrade to v3 byte-for-byte parity.
                _v3, py_v3 = rb.format_rules_bytes(rb.upgrade_rules_v3(entries),
                                                   force_v3=True)
                c_up = subprocess.run(
                    [c_bin, "--parity-roundtrip", str(doc_path), "v3"],
                    capture_output=True, check=False, timeout=20)
                self.assertEqual(c_up.returncode, 0, f"{label} C v3 upgrade failed")
                self.assertEqual(c_up.stdout, py_v3,
                                 f"{label} C vs Python v3 upgrade bytes diverged")

                # Script 2.0 export byte-for-byte parity (with and without scene).
                py_script = rb.export_rules_to_script2(entries).encode("utf-8")
                c_sc = subprocess.run(
                    [c_bin, "--parity-to-script", str(doc_path)],
                    capture_output=True, check=False, timeout=20)
                self.assertEqual(c_sc.returncode, 0, f"{label} C to-script failed")
                self.assertEqual(c_sc.stdout, py_script,
                                 f"{label} C vs Python Script 2.0 bytes diverged")

                py_script_s = rb.export_rules_to_script2(
                    entries, scene_nodes).encode("utf-8")
                c_scs = subprocess.run(
                    [c_bin, "--parity-to-script", str(doc_path), str(scene_path)],
                    capture_output=True, check=False, timeout=20)
                self.assertEqual(c_scs.returncode, 0,
                                 f"{label} C to-script --scene failed")
                self.assertEqual(c_scs.stdout, py_script_s,
                                 f"{label} C vs Python Script 2.0+scene diverged")

            # Negative parity corpus: both C and Python must reject every case.
            def mk_doc(tag: str, body: str) -> bytes:
                b = body.encode("utf-8")
                return f"{tag}\nchecksum={rb.fnv1a_64(b)}\n".encode("ascii") + b

            bad_docs = [
                ("bad_sum", b"mathot-rules-v3\nchecksum=0000000000000000\nrule|0|0|1|0|3.0000|0|always|\n"),
                ("v4", mk_doc("mathot-rules-v4", "rule|0|0|1|0|3.0000|0|always|\n")),
                ("v3_8cols", mk_doc("mathot-rules-v3", "rule|0|0|1|0|3.0000|0|\n")),
                ("var_chg_always", mk_doc("mathot-rules-v3", "rule|3|3|1|0|0.0000|0|always|\n")),
                ("double_cond", mk_doc("mathot-rules-v3", "rule|1|6|1|2|0.0000|0|var:keys:int>=1|keys>=1:restart\n")),
                ("bool_lt", mk_doc("mathot-rules-v3", "rule|1|3|1|2|0.0000|0|var:a:bool<true|\n")),
                ("bad_set_var", mk_doc("mathot-rules-v3", "rule|1|5|1|2|0.0000|0|always|nope\n")),
                ("bad_set_var_v1", mk_doc("mathot-rules-v1", "rule|1|5|1|2|0.0000|0|nope\n")),
                ("bad_if_scene_v1", mk_doc("mathot-rules-v1", "rule|1|6|1|2|0.0000|0|keys>=1:../evil.mtscene\n")),
                ("bad_if_scene_v2", mk_doc("mathot-rules-v2", "rule|1|6|1|2|0.0000|0|not_a_cond\n")),
                ("trav_audio", mk_doc("mathot-rules-v3", "rule|1|1|1|2|0.0000|0|always|../evil.wav\n")),
                ("overflow_65", mk_doc("mathot-rules-v3", "rule|2|3|1|0|0.0000|250|always|\n" * 65)),
            ]
            for name, raw_bad in bad_docs:
                bad_path = root / f"bad_{name}.rules"
                bad_path.write_bytes(raw_bad)
                with self.assertRaises(ValueError, msg=f"Python accepted {name}"):
                    rb.parse_rules_bytes(raw_bad)
                c_res = subprocess.run(
                    [c_bin, "--parity-roundtrip", str(bad_path)],
                    capture_output=True, check=False, timeout=20)
                self.assertNotEqual(c_res.returncode, 0,
                                    f"C accepted invalid case {name}")

    def test_ui_v1_v2_migration_and_lsp_diagnostics(self) -> None:
        with tempfile.TemporaryDirectory(prefix="mathot_ui_lsp_") as tmp:
            root = Path(tmp)
            proj = build_project(root)
            ui_v1 = (
                "mathot-ui-v1\ncount=2\nlocale=en\ntext_scale=1.00\n"
                "widget=1|0|1|0|10.00|10.00|120.00|24.00|0.00|100.00|"
                "141A26|E6EDF7|1|0|ScoreLbl|bind:score|Score 0\n"
                "widget=2|0|3|0|10.00|40.00|120.00|16.00|0.00|100.00|"
                "141A26|E6EDF7|1|0|HpBar|bind:hp|HP\n"
            ).encode("utf-8")
            ver1, w1, b1 = rb.parse_ui_bytes(ui_v1)
            self.assertEqual((ver1, len(w1), len(b1)), (1, 2, 3))

            ui_v2 = (
                "mathot-ui-v2\ncount=1\nlocale=en\ntext_scale=1.00\n"
                "widget=1|0|1|0|10.00|10.00|120.00|24.00|0.00|100.00|"
                "141A26|E6EDF7|1|0|ScoreLbl||Score 0\n"
                "bind=1|text|1|score|0|Score {value}\n"
            ).encode("utf-8")
            ver2, w2, b2 = rb.parse_ui_bytes(ui_v2)
            self.assertEqual((ver2, len(w2), len(b2)), (2, 1, 1))

            bad_uis = [
                ("v3_header", b"mathot-ui-v3\ncount=0\n"),
                ("v1_bind_line",
                 b"mathot-ui-v1\ncount=1\n"
                 b"widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A||B\n"
                 b"bind=1|text|1|score|0|Score {value}\n"),
                ("bad_legacy_bind",
                 b"mathot-ui-v1\ncount=1\n"
                 b"widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A|bind:123bad|B\n"),
                ("dup_widget_id",
                 b"mathot-ui-v1\ncount=2\n"
                 b"widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A||B\n"
                 b"widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|C||D\n"),
                ("orphan_bind",
                 b"mathot-ui-v2\ncount=1\n"
                 b"widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A||B\n"
                 b"bind=99|text|1|score|0|Score {value}\n"),
                ("nul_byte", b"mathot-ui-v1\ncount=0\x00\n"),
            ]
            for label, payload in bad_uis:
                with self.assertRaises(ValueError, msg=f"parse_ui_bytes accepted {label}"):
                    rb.parse_ui_bytes(payload)

            # LSP check on valid v1 .ui passes with 0 errors and does not touch disk.
            ui_path = proj / "scenes" / "main.mtscene.ui"
            ui_path.write_bytes(ui_v1)
            res_ok = subprocess.run(
                [sys.executable, str(LSP), "--check", str(ui_path), "--root", str(proj)],
                capture_output=True, text=True, check=False, timeout=20)
            self.assertEqual(res_ok.returncode, 0, res_ok.stdout + res_ok.stderr)
            self.assertEqual(ui_path.read_bytes(), ui_v1)

            # LSP check rejects bad legacy bind: and bad v1 rules without writing files.
            ui_path.write_bytes(bad_uis[2][1])
            res_bad_ui = subprocess.run(
                [sys.executable, str(LSP), "--check", str(ui_path), "--root", str(proj)],
                capture_output=True, text=True, check=False, timeout=20)
            self.assertNotEqual(res_bad_ui.returncode, 0)
            self.assertEqual(ui_path.read_bytes(), bad_uis[2][1])

            rules_path = proj / "scenes" / "main.mtscene.rules"
            bad_v1_rule = b"rule|1|6|1|2|0.0000|0|keys>=1:../evil.mtscene\n"
            bad_v1_doc = (
                f"mathot-rules-v1\nchecksum={rb.fnv1a_64(bad_v1_rule)}\n".encode("ascii")
                + bad_v1_rule
            )
            rules_path.write_bytes(bad_v1_doc)
            res_bad_rule = subprocess.run(
                [sys.executable, str(LSP), "--check", str(rules_path), "--root", str(proj)],
                capture_output=True, text=True, check=False, timeout=20)
            self.assertNotEqual(res_bad_rule.returncode, 0)
            self.assertEqual(rules_path.read_bytes(), bad_v1_doc)


if __name__ == "__main__":
    unittest.main(verbosity=2)

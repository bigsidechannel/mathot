"""Kullanıcı projesini Linux veya Windows için bağımsız çalıştırılabilir paketle."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import stat
import tarfile
import tempfile
import zipfile

from package_notices import stage_notices


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def is_safe_rel_path(rel: str, prefix: str = "") -> bool:
    if not rel or rel.startswith(("/", "\\")) or "\\" in rel or ":" in rel:
        return False
    if any(ord(c) < 32 for c in rel):
        return False
    if prefix and (not rel.startswith(prefix) or len(rel) <= len(prefix)):
        return False
    parts = rel.split("/")
    return all(part not in ("", ".", "..") for part in parts)


def check_tree(directory: Path, *, project: bool = False) -> None:
    """Kopyalama sırasında dışarı taşacak bağlantıları okumadan reddet."""
    if directory.is_symlink() or getattr(directory, "is_junction", lambda: False)():
        raise ValueError(f"Bağlantı paketlenemez: {directory}")
    for child in directory.iterdir():
        if project and child.name == "dist":
            continue
        mode = child.lstat().st_mode
        if stat.S_ISDIR(mode):
            check_tree(child)
        elif not stat.S_ISREG(mode):
            raise ValueError(f"Normal dosya veya klasör bekleniyor: {child}")


def parse_checksummed_lines(path: Path, tag: str) -> list[str]:
    if not path.is_file():
        raise SystemExit(f"Hata: Dosya bulunamadı veya düzenli dosya değil: {path}")
    raw = path.read_bytes()
    if b"\x00" in raw:
        raise SystemExit(f"Hata: Bozuk ikili içerik (NUL baytı): {path}")
    hdr = f"{tag}\nchecksum=".encode("utf-8")
    if not raw.startswith(hdr) or len(raw) < len(hdr) + 17:
        raise SystemExit(f"Hata: Geçersiz dosya başlığı ({tag} bekleniyordu): {path}")
    sum_bytes = raw[len(hdr):len(hdr) + 16]
    if raw[len(hdr) + 16:len(hdr) + 17] != b"\n":
        raise SystemExit(f"Hata: Geçersiz sağlama toplamı satırı: {path}")
    hex_digits = b"0123456789abcdefABCDEF"
    if not all(b in hex_digits for b in sum_bytes):
        raise SystemExit(f"Hata: Geçersiz sağlama toplamı biçimi: {path}")
    body = raw[len(hdr) + 17:]
    if body and not body.endswith(b"\n"):
        raise SystemExit(f"Hata: Eksik satır sonu veya bozuk dosya: {path}")
    if fnv1a_64(body) != sum_bytes.decode("ascii").lower():
        raise SystemExit(f"Hata: Sağlama toplamı uyuşmuyor veya bozuk dosya: {path}")
    try:
        text = body.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise SystemExit(f"Hata: Geçersiz UTF-8 içeriği: {path}") from exc
    return text.splitlines()


def parse_rules_lines(path: Path) -> tuple[str, list[str]]:
    """mathot-rules-v1, v2 ve v3 belgelerini aynı denetimlerle okur."""
    if not path.is_file():
        raise SystemExit(f"Hata: Dosya bulunamadı veya düzenli dosya değil: {path}")
    raw = path.read_bytes()
    for tag in ("mathot-rules-v1", "mathot-rules-v2", "mathot-rules-v3"):
        if raw.startswith(f"{tag}\nchecksum=".encode("utf-8")):
            return tag, parse_checksummed_lines(path, tag)
    raise SystemExit(
        f"Hata: Geçersiz kural başlığı (mathot-rules-v1/v2/v3 bekleniyordu): {path}"
    )


_RULE_ARG_MAX = 8
_RULE_PATH_MAX = 128
_INT64_MAX = (1 << 63) - 1
_INT64_MIN = -(1 << 63)
_FIXED_SCALE = 1000000


def _rule_ident_ok(name: str) -> bool:
    if not name or len(name) > 31:
        return False
    if not (name[0].isascii() and (name[0].isalpha() or name[0] == "_")):
        return False
    return all(c.isascii() and (c.isalnum() or c == "_") for c in name[1:])


def _rule_script_path_ok(path: str) -> bool:
    if not path:
        return False
    try:
        data = path.encode("utf-8")
    except UnicodeEncodeError:
        return False
    if len(data) + 1 >= _RULE_PATH_MAX:
        return False
    if data[0:1] in (b"/", b"\\"):
        return False
    for c in data:
        if c < 32 or c == 127 or c in (0x7C, 0x5C, 0x3A):
            return False
    parts = data.split(b"/")
    if any(not part or part == b".." for part in parts):
        return False
    last = parts[-1]
    if last.endswith(b".mt2"):
        ext = 4
    elif last.endswith(b".mtscript"):
        ext = 9
    else:
        return False
    return len(last) > ext


def _rule_parse_i64(text: str) -> int:
    if not text:
        raise ValueError("boş tamsayı")
    body = text
    neg = body[0] == "-"
    if body[0] in "+-":
        body = body[1:]
    if not body:
        raise ValueError("boş tamsayı")
    limit = (_INT64_MAX + 1) if neg else _INT64_MAX
    mag = 0
    for c in body:
        if c < "0" or c > "9":
            raise ValueError("geçersiz tamsayı")
        d = ord(c) - 48
        if mag > (limit - d) // 10:
            raise ValueError("tamsayı taşması")
        mag = mag * 10 + d
    if neg:
        return _INT64_MIN if mag == _INT64_MAX + 1 else -mag
    return mag


def _rule_parse_fixed(text: str) -> int:
    body = text
    neg = body[:1] == "-"
    if body[:1] in ("+", "-"):
        body = body[1:]
    dot = body.find(".")
    if dot < 0:
        raise ValueError("sabit için ondalık nokta gerekli")
    ip, fp = body[:dot], body[dot + 1:]
    if not ip or not fp or len(fp) > 6:
        raise ValueError("geçersiz sabit")
    if not (ip + fp).isascii() or not (ip + fp).isdigit():
        raise ValueError("geçersiz sabit")
    limit = (_INT64_MAX + 1) if neg else _INT64_MAX
    mag = 0
    for c in ip:
        d = ord(c) - 48
        if mag > (limit - d) // 10:
            raise ValueError("sabit taşması")
        mag = mag * 10 + d
    if mag > limit // _FIXED_SCALE:
        raise ValueError("sabit taşması")
    mag *= _FIXED_SCALE
    frac = int(fp) * (10 ** (6 - len(fp)))
    if mag > limit - frac:
        raise ValueError("sabit taşması")
    mag += frac
    if neg:
        return _INT64_MIN if mag == _INT64_MAX + 1 else -mag
    return mag


def _rule_arg_ok(token: str) -> bool:
    if not token:
        return False
    if token in ("true", "false", "$source_id", "$target_id", "$score", "$dx", "$dy"):
        return True
    if token.startswith("$var:"):
        return _rule_ident_ok(token[5:])
    try:
        if "." in token:
            _rule_parse_fixed(token)
        else:
            _rule_parse_i64(token)
    except ValueError:
        return False
    return True


def _rule_var_name_ok(name: str) -> bool:
    if not name or len(name) >= 64:
        return False
    if not (name[0].isascii() and (name[0].isalpha() or name[0] == "_")):
        return False
    return all(c.isascii() and (c.isalnum() or c == "_") for c in name[1:])


def _rule_float_ok(text: str) -> bool:
    if not text:
        return False
    body = text[1:] if text[0] in "+-" else text
    if not body:
        return False
    parts = body.split(".")
    if len(parts) > 2:
        return False
    if not parts[0].isascii() or not parts[0].isdigit():
        return False
    if len(parts) == 2 and (not parts[1].isascii() or not parts[1].isdigit()):
        return False
    try:
        v = float(text)
    except ValueError:
        return False
    return v == v and v not in (float("inf"), float("-inf"))


def _validate_rule_condition(cond: str) -> bool:
    """mathot-rules-v3 koşul alanını doğrular; değişken koşulu ise True döner."""
    def bad(reason: str) -> SystemExit:
        return SystemExit(f"Hata: Geçersiz kural koşulu ({reason}): {cond}")

    if not cond or len(cond.encode("utf-8")) >= 192:
        raise bad("boş veya çok uzun")
    if cond == "always":
        return False
    if not cond.startswith("var:"):
        raise bad("'always' veya 'var:' bekleniyordu")
    sep = cond.find(":", 4)
    if sep <= 4 or sep + 1 >= len(cond):
        raise bad("değişken/tür ayracı eksik")
    left = cond[4:sep]
    if "#" in left:
        name, id_s = left.split("#", 1)
        if not id_s.isascii() or not id_s.isdigit() or int(id_s) <= 0:
            raise bad("geçersiz değişken kimliği")
    else:
        name = left
    if not _rule_var_name_ok(name):
        raise bad(f"geçersiz değişken adı: {name}")
    rhs = cond[sep + 1:]
    for vtype in ("bool", "int", "float", "str"):
        if rhs.startswith(vtype):
            rhs = rhs[len(vtype):]
            break
    else:
        raise bad("geçersiz değişken türü")
    for op in ("==", "!=", "<=", ">=", "<", ">"):
        if rhs.startswith(op):
            lit = rhs[len(op):]
            break
    else:
        raise bad("geçersiz karşılaştırma işleci")
    if vtype == "bool":
        if op not in ("==", "!=") or lit not in ("true", "false"):
            raise bad("geçersiz bool koşulu")
    elif vtype == "int":
        try:
            _rule_parse_i64(lit)
        except ValueError as exc:
            raise bad("geçersiz tamsayı değeri") from exc
    elif vtype == "float":
        if not _rule_float_ok(lit):
            raise bad("geçersiz ondalık değer")
    else:
        if op not in ("==", "!=") or len(lit.encode("utf-8")) >= 64:
            raise bad("geçersiz metin koşulu")
        if any(ord(c) < 32 or ord(c) == 127 or c == "|" for c in lit):
            raise bad("metin koşulunda geçersiz karakter")
    return True


def _validate_rule_var_assign(payload: str) -> None:
    eq = payload.find("=")
    if eq <= 0:
        raise SystemExit(f"Hata: Geçersiz SET_VAR yükü: {payload}")
    nlen = eq - 1 if payload[eq - 1] in "+-" else eq
    if not _rule_ident_ok(payload[:nlen]):
        raise SystemExit(f"Hata: Geçersiz SET_VAR değişkeni: {payload}")
    try:
        _rule_parse_i64(payload[eq + 1:])
    except ValueError as exc:
        raise SystemExit(f"Hata: Geçersiz SET_VAR değeri: {payload}") from exc


def _validate_rule_var_scene(payload: str) -> None:
    colon = payload.find(":")
    if colon <= 0 or colon + 1 >= len(payload):
        raise SystemExit(f"Hata: Geçersiz IF_VAR_SCENE yükü: {payload}")
    op_pos, op_len = -1, 0
    for i in range(colon):
        if i + 1 < colon and payload[i:i + 2] in (">=", "<=", "=="):
            op_pos, op_len = i, 2
            break
        if payload[i] in (">", "<"):
            op_pos, op_len = i, 1
            break
    if op_pos <= 0 or not _rule_ident_ok(payload[:op_pos]):
        raise SystemExit(f"Hata: Geçersiz IF_VAR_SCENE koşulu: {payload}")
    try:
        _rule_parse_i64(payload[op_pos + op_len:colon])
    except ValueError as exc:
        raise SystemExit(f"Hata: Geçersiz IF_VAR_SCENE değeri: {payload}") from exc
    if not is_safe_rel_path(payload[colon + 1:]):
        raise SystemExit(f"Hata: Güvensiz IF_VAR_SCENE sahnesi: {payload}")


def _validate_rule_script_call(payload: str) -> str:
    """<yol>#<işlev>(<argümanlar>) çağrısını doğrular ve göreli yolu döndürür."""
    def bad(reason: str) -> SystemExit:
        return SystemExit(f"Hata: Geçersiz kural betik çağrısı ({reason}): {payload}")

    if not payload:
        raise bad("boş")
    if len(payload) > 512:
        raise bad("çok uzun")
    for c in payload:
        if ord(c) < 32 or ord(c) == 127 or c == "|":
            raise bad("kontrol karakteri veya '|'")
    hash_at = payload.find("#")
    if hash_at <= 0 or hash_at >= _RULE_PATH_MAX:
        raise bad("yol#işlev biçimi gerekli")
    script_path = payload[:hash_at]
    if not _rule_script_path_ok(script_path):
        raise bad(f"güvensiz betik yolu: {script_path}")
    lparen = payload.find("(", hash_at + 1)
    if lparen < 0 or lparen < hash_at + 2:
        raise bad("işlev adı gerekli")
    if payload[-1] != ")" or lparen + 1 > len(payload) - 1:
        raise bad("')' ile bitmeli")
    if not _rule_ident_ok(payload[hash_at + 1:lparen]):
        raise bad("geçersiz işlev adı")
    inner = payload[lparen + 1:len(payload) - 1].strip(" \t")
    if inner:
        args = inner.split(",")
        if len(args) > _RULE_ARG_MAX:
            raise bad("çok fazla argüman")
        for arg in args:
            token = arg.strip(" \t")
            if not _rule_arg_ok(token):
                raise bad(f"geçersiz argüman: {token}")
    return script_path


def _validate_ui_binding_line(line: str, path: Path) -> int:
    """mathot-ui-v2 bind= satırını mt_hud_parse_binding ile birebir doğrular."""
    def bad(reason: str) -> SystemExit:
        return SystemExit(f"Hata: Geçersiz UI bağlama satırı ({reason}): {path}")

    parts = line[5:].split("|")
    if len(parts) < 6:
        raise bad("eksik alan")
    try:
        wid = int(parts[0])
        var_id = int(parts[2])
        owner_id = int(parts[4])
    except ValueError as exc:
        raise bad("geçersiz kimlik") from exc
    if (not parts[0].isascii() or not parts[0].isdigit() or wid <= 0 or
            wid > 0xFFFFFFFF or not parts[2].isascii() or not parts[2].isdigit() or
            var_id < 0 or not parts[4].isascii() or not parts[4].isdigit() or
            owner_id < 0):
        raise bad("kimlik aralık dışı")
    kind = parts[1]
    if kind not in ("text", "bar", "visible"):
        raise bad(f"geçersiz tür: {kind}")
    vname = parts[3]
    if var_id == 0:
        if not _rule_var_name_ok(vname):
            raise bad(f"geçersiz değişken adı: {vname}")
    elif vname and not _rule_var_name_ok(vname):
        raise bad(f"geçersiz değişken adı: {vname}")
    if kind == "text":
        if (len(parts) != 6 or len(parts[5].encode("utf-8")) >= 128 or
                any(ord(c) < 32 or ord(c) == 127 or c == "|" for c in parts[5])):
            raise bad("geçersiz metin biçimi")
        return wid
    if kind == "bar":
        if len(parts) != 7 or not _rule_float_ok(parts[5]) or not _rule_float_ok(parts[6]):
            raise bad("geçersiz çubuk aralığı")
        if float(parts[6]) - float(parts[5]) <= 0.0:
            raise bad("çubuk üst sınırı alt sınırdan büyük olmalı")
        return wid
    mode = parts[5]
    if mode == "bool":
        if len(parts) != 7 or parts[6] not in ("0", "1"):
            raise bad("geçersiz bool görünürlük")
        return wid
    if mode == "cmp":
        if len(parts) != 9:
            raise bad("eksik karşılaştırma alanı")
        vtype, op, lit = parts[6], parts[7], parts[8]
        if vtype not in ("bool", "int64", "float", "string"):
            raise bad("geçersiz karşılaştırma türü")
        if op not in ("==", "!=", "<", "<=", ">", ">="):
            raise bad("geçersiz karşılaştırma işleci")
        if vtype == "bool":
            if op not in ("==", "!=") or lit not in ("true", "false"):
                raise bad("geçersiz bool sabiti")
        elif vtype == "int64":
            try:
                _rule_parse_i64(lit)
            except ValueError as exc:
                raise bad("geçersiz int64 sabiti") from exc
        elif vtype == "float":
            if not _rule_float_ok(lit):
                raise bad("geçersiz float sabiti")
        else:
            if (op not in ("==", "!=") or len(lit.encode("utf-8")) >= 64 or
                    any(ord(c) < 32 or ord(c) == 127 or c == "|" for c in lit)):
                raise bad("geçersiz metin sabiti")
        return wid
    raise bad(f"geçersiz görünürlük kipi: {mode}")


def _validate_ui_file(path: Path) -> list[str]:
    """mathot-ui-v1/v2 dosyasını doğrular; varsa assets/... yollarını döndürür."""
    if not path.is_file():
        raise SystemExit(f"Hata: UI yolu düzenli dosya değil: {path}")
    raw = path.read_bytes()
    if not raw or len(raw) > 1024 * 1024 or b"\x00" in raw:
        raise SystemExit(f"Hata: Bozuk veya boş UI dosyası: {path}")
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise SystemExit(f"Hata: Geçersiz UTF-8 UI dosyası: {path}") from exc
    lines = text.splitlines()
    if not lines or len(lines[0].encode("utf-8")) >= 511:
        raise SystemExit(f"Hata: Bozuk UI başlığı: {path}")
    hdr = lines[0].strip(" \t\r")
    if hdr == "mathot-ui-v1":
        file_ver = 1
    elif hdr == "mathot-ui-v2":
        file_ver = 2
    else:
        raise SystemExit(f"Hata: Desteklenmeyen UI sürümü ({hdr}): {path}")
    widget_ids: set[int] = set()
    widgets: list[tuple[int, int, str, str]] = []
    bind_keys: set[tuple[int, str]] = set()
    has_count = False
    declared_count = 0
    for line in lines[1:]:
        if len(line.encode("utf-8")) >= 511:
            raise SystemExit(f"Hata: UI satırı çok uzun: {path}")
        if not line or line.startswith("#"):
            continue
        if line.startswith("count="):
            try:
                cnt = _rule_parse_i64(line[6:].strip(" \t"))
            except ValueError as exc:
                raise SystemExit(f"Hata: Bozuk UI count= satırı: {path}") from exc
            if has_count or cnt < 0 or cnt > 4096:
                raise SystemExit(f"Hata: Geçersiz UI count= değeri: {path}")
            has_count = True
            declared_count = cnt
        elif line.startswith("locale="):
            loc = line[7:]
            if not loc or "|" in loc or len(loc.encode("utf-8")) >= 16:
                raise SystemExit(f"Hata: Geçersiz UI locale= değeri: {path}")
        elif line.startswith("text_scale="):
            ts_s = line[11:].strip(" \t")
            if not _rule_float_ok(ts_s) or not (0.75 <= float(ts_s) <= 2.0):
                raise SystemExit(f"Hata: Geçersiz UI text_scale= değeri: {path}")
        elif line.startswith("loc="):
            parts = line[4:].split("|")
            if len(parts) != 3 or not parts[0] or not parts[1]:
                raise SystemExit(f"Hata: Geçersiz UI loc= satırı: {path}")
        elif line.startswith("widget="):
            parts = line[7:].split("|")
            if len(parts) != 17:
                raise SystemExit(f"Hata: Bozuk UI widget satırı: {path}")
            try:
                wid = int(parts[0].strip(" \t"))
                pid = int(parts[1].strip(" \t"))
                kind = _rule_parse_i64(parts[2].strip(" \t"))
                anchor = _rule_parse_i64(parts[3].strip(" \t"))
                bg = int(parts[10].strip(" \t"), 16)
                fg = int(parts[11].strip(" \t"), 16)
                vis = _rule_parse_i64(parts[12].strip(" \t"))
                foc = _rule_parse_i64(parts[13].strip(" \t"))
            except ValueError as exc:
                raise SystemExit(f"Hata: Bozuk UI widget alanı: {path}") from exc
            if (wid <= 0 or wid > 0xFFFFFFFF or wid in widget_ids or pid < 0 or
                    not (0 <= kind < 5) or not (0 <= anchor < 5) or
                    not all(_rule_float_ok(parts[k].strip(" \t")) for k in range(4, 10)) or
                    float(parts[6]) <= 0.0 or float(parts[7]) <= 0.0 or
                    float(parts[9]) <= 0.0 or not (0 <= bg <= 0xFFFFFF) or
                    not (0 <= fg <= 0xFFFFFF) or vis not in (0, 1) or foc not in (0, 1)):
                raise SystemExit(f"Hata: Geçersiz UI widget değeri: {path}")
            widget_ids.add(wid)
            widgets.append((wid, kind, parts[15], parts[16]))
        elif file_ver >= 2 and line.startswith("bind="):
            wid = _validate_ui_binding_line(line, path)
            bkind = line[5:].split("|")[1]
            if (wid, bkind) not in bind_keys and len(bind_keys) >= 64:
                raise SystemExit(f"Hata: UI bağlama kapasitesi aşıldı: {path}")
            bind_keys.add((wid, bkind))
        else:
            raise SystemExit(f"Hata: Beklenmeyen UI satırı: {path}")
    if has_count and len(widgets) != declared_count:
        raise SystemExit(f"Hata: UI count= değeri widget sayısıyla uyuşmuyor: {path}")
    if file_ver >= 2:
        for wid, _ in bind_keys:
            if wid not in widget_ids:
                raise SystemExit(f"Hata: UI bağlaması olmayan widget'a işaret ediyor ({wid}): {path}")
    asset_refs: list[str] = []
    for wid, kind, action, wtext in widgets:
        if action.startswith("bind:"):
            vname = action[5:]
            if not _rule_var_name_ok(vname):
                raise SystemExit(f"Hata: Geçersiz eski UI bind: değişkeni ({action}): {path}")
            need = (0 if (wid, "text") in bind_keys else 1) + (
                0 if (kind != 3 or (wid, "bar") in bind_keys) else 1
            )
            if len(bind_keys) + need > 64:
                raise SystemExit(f"Hata: UI v1 göçünde bağlama kapasitesi aşıldı: {path}")
            bind_keys.add((wid, "text"))
            if kind == 3:
                bind_keys.add((wid, "bar"))
        if kind == 4 and wtext.startswith("assets/"):
            if not is_safe_rel_path(wtext, "assets/"):
                raise SystemExit(f"Hata: Geçersiz UI varlık yolu ({wtext}): {path}")
            asset_refs.append(wtext)
    return asset_refs


_META_PROFILES = ("legacy", "smooth_2d", "pixel_art")
_META_COLOR_SPACES = ("srgb", "linear")
_META_ALPHA_MODES = ("straight", "premultiplied")
_META_MIP_MODES = ("off", "on")
_UINT64_MAX = (1 << 64) - 1


def _validate_project_meta(proj_dir: Path) -> None:
    meta_path = proj_dir / "project.meta"
    if not meta_path.exists() and not meta_path.is_symlink():
        return
    if meta_path.is_symlink() or not meta_path.is_file():
        raise SystemExit(f"Hata: project.meta düzenli dosya değil: {meta_path}")
    raw = meta_path.read_bytes()
    if not raw or len(raw) > 4 * 1024 * 1024 or b"\x00" in raw:
        raise SystemExit(f"Hata: Bozuk veya boş project.meta: {meta_path}")
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise SystemExit(f"Hata: Geçersiz UTF-8 project.meta: {meta_path}") from exc
    lines = text.splitlines()
    if not lines or lines[0] != "mathot-assets-v1":
        raise SystemExit(f"Hata: Desteklenmeyen project.meta başlığı: {meta_path}")
    seen_ids: dict[int, int] = {}
    seen_paths: set[str] = set()
    seen_imports: set[int] = set()
    for line in lines[1:]:
        if len(line.encode("utf-8")) >= 512:
            raise SystemExit(f"Hata: project.meta satırı çok uzun: {meta_path}")
        if not line or line.startswith("#"):
            continue
        if line.startswith("next="):
            val_s = line[5:].strip(" \t")
            if not val_s.isascii() or not val_s.isdigit():
                raise SystemExit(f"Hata: Geçersiz project.meta next= satırı: {meta_path}")
            nxt = int(val_s)
            if nxt <= 0 or nxt > _UINT64_MAX:
                raise SystemExit(f"Hata: project.meta next= aralık dışı: {meta_path}")
        elif line.startswith("asset="):
            parts = line[6:].split("|")
            if len(parts) != 5:
                raise SystemExit(f"Hata: Bozuk project.meta asset= satırı: {meta_path}")
            aid_s, kind_s, hash_s, mtime_s, rel = parts
            if (not aid_s.isascii() or not aid_s.isdigit() or
                    not kind_s.isascii() or not kind_s.isdigit() or
                    not hash_s.isascii() or not hash_s.isdigit()):
                raise SystemExit(f"Hata: Bozuk project.meta asset= alanı: {meta_path}")
            try:
                _rule_parse_i64(mtime_s)
            except ValueError as exc:
                raise SystemExit(f"Hata: Bozuk project.meta mtime alanı: {meta_path}") from exc
            aid = int(aid_s)
            kind = int(kind_s)
            chash = int(hash_s)
            if (aid <= 0 or aid > _UINT64_MAX or chash > _UINT64_MAX or
                    not (0 <= kind <= 4) or len(rel.encode("utf-8")) >= 192 or
                    "|" in rel or "\\" in rel or not is_safe_rel_path(rel) or
                    aid in seen_ids or rel in seen_paths):
                raise SystemExit(f"Hata: Geçersiz project.meta asset= kaydı: {meta_path}")
            seen_ids[aid] = kind
            seen_paths.add(rel)
        elif line.startswith("import="):
            if any(ord(c) < 32 or ord(c) == 127 for c in line):
                raise SystemExit(f"Hata: project.meta import= kontrol karakteri içeriyor: {meta_path}")
            parts = line[7:].split("|")
            if len(parts) != 5:
                raise SystemExit(f"Hata: Bozuk project.meta import= satırı: {meta_path}")
            aid_s, prof, cspace, alpha, mips = parts
            if (not aid_s or not aid_s.isascii() or not aid_s.isdigit() or
                    (len(aid_s) > 1 and aid_s[0] == "0")):
                raise SystemExit(f"Hata: Geçersiz project.meta import= kimliği: {meta_path}")
            aid = int(aid_s)
            if (aid <= 0 or aid > _UINT64_MAX or aid not in seen_ids or
                    seen_ids[aid] != 0 or aid in seen_imports):
                raise SystemExit(f"Hata: Geçersiz veya eşleşmeyen project.meta import= kimliği: {meta_path}")
            if prof not in _META_PROFILES:
                raise SystemExit(f"Hata: Bilinmeyen varlık içe aktarma profili ({prof}): {meta_path}")
            if cspace not in _META_COLOR_SPACES:
                raise SystemExit(f"Hata: Bilinmeyen varlık renk uzayı ({cspace}): {meta_path}")
            if alpha not in _META_ALPHA_MODES:
                raise SystemExit(f"Hata: Bilinmeyen varlık alfa kipi ({alpha}): {meta_path}")
            if mips not in _META_MIP_MODES:
                raise SystemExit(f"Hata: Bilinmeyen varlık mip tercihi ({mips}): {meta_path}")
            seen_imports.add(aid)
        else:
            raise SystemExit(f"Hata: Beklenmeyen project.meta satırı: {meta_path}")


def validate_project_for_package(proj_dir: Path) -> None:
    proj_file = proj_dir / "project.mtproj"
    if not proj_dir.is_dir() or not proj_file.is_file():
        raise SystemExit(f"Hata: {proj_dir} içinde project.mtproj bulunamadı.")
    check_tree(proj_dir, project=True)
    _validate_project_meta(proj_dir)
    fields: dict[str, str] = {}
    for line in parse_checksummed_lines(proj_file, "mathot-project-v1"):
        if "=" not in line:
            raise SystemExit(f"Hata: Bozuk proje üstveri satırı: {proj_file}")
        key, val = line.split("=", 1)
        fields[key] = val
    for req in ("name", "engine", "main_scene"):
        if not fields.get(req):
            raise SystemExit(f"Hata: Proje üstverisinde eksik alan ({req}): {proj_file}")
    main_scene = fields["main_scene"]
    if (not is_safe_rel_path(main_scene) or main_scene.startswith("dist/") or
            not (proj_dir / main_scene).is_file()):
        raise SystemExit(f"Hata: Ana sahne eksik veya geçersiz: {main_scene}")

    scenes_dir = proj_dir / "scenes"
    if not scenes_dir.is_dir():
        raise SystemExit(f"Hata: Sahne dizini (scenes) bulunamadı: {scenes_dir}")
    assets_dir = proj_dir / "assets"
    disk_assets = (
        {p.relative_to(proj_dir).as_posix() for p in assets_dir.rglob("*") if p.is_file()}
        if assets_dir.is_dir()
        else set()
    )

    for sc in sorted(scenes_dir.glob("*.mtscene")):
        if not sc.is_file():
            raise SystemExit(f"Hata: Sahne yolu düzenli dosya değil: {sc}")
        rel_sc = sc.relative_to(proj_dir).as_posix()
        for line in parse_checksummed_lines(sc, "mathot-scene-v1"):
            parts = line.split("|")
            if len(parts) != 10 or not parts[8].strip() or parts[7] not in ("0", "1"):
                raise SystemExit(f"Hata: Bozuk sahne düğüm satırı: {sc}")
            asset = parts[9].strip()
            if asset:
                if not is_safe_rel_path(asset):
                    raise SystemExit(f"Hata: Geçersiz sahne varlık yolu ({asset}): {sc}")
                if asset.startswith("assets/") and asset not in disk_assets:
                    raise SystemExit(
                        f"Hata: Pakette eksik veya harf uyumsuz varlık: {asset} ({rel_sc})"
                    )
        rules = Path(str(sc) + ".rules")
        if rules.exists():
            if not rules.is_file():
                raise SystemExit(f"Hata: Kural yolu düzenli dosya değil: {rules}")
            tag, rule_lines = parse_rules_lines(rules)
            is_v3 = tag == "mathot-rules-v3"
            for line in rule_lines:
                parts = line.split("|")
                if is_v3:
                    if len(parts) != 9 or parts[0] != "rule":
                        raise SystemExit(f"Hata: Bozuk v3 kural satırı: {rules}")
                else:
                    if len(parts) not in (7, 8) or parts[0] != "rule":
                        raise SystemExit(f"Hata: Bozuk kural satırı: {rules}")
                trig_s = parts[1].strip()
                eff_s = parts[2].strip()
                if trig_s not in (("0", "1", "2", "3") if is_v3 else ("0", "1", "2")):
                    raise SystemExit(f"Hata: Geçersiz kural tetikleyicisi ({trig_s}): {rules}")
                has_cond = False
                if is_v3:
                    has_cond = _validate_rule_condition(parts[7])
                    if trig_s == "3" and not has_cond:
                        raise SystemExit(f"Hata: VAR_CHANGED tetikleyicisi değişken koşulu gerektirir: {rules}")
                    if eff_s == "6" and has_cond:
                        raise SystemExit(f"Hata: IF_VAR_SCENE ek v3 koşuluyla birleştirilemez: {rules}")
                    payload = parts[8].strip()
                else:
                    payload = parts[7].strip() if len(parts) == 8 else ""
                if eff_s == "8":
                    if tag not in ("mathot-rules-v2", "mathot-rules-v3") or (not is_v3 and len(parts) != 8):
                        raise SystemExit(
                            "Hata: effect 8 yalnızca mathot-rules-v2/v3 içinde "
                            f"kullanılabilir: {rules}"
                        )
                    script_path = _validate_rule_script_call(payload)
                    script_file = proj_dir / script_path
                    if script_file.is_symlink() or not script_file.is_file():
                        raise SystemExit(
                            "Hata: Kural betiği bulunamadı veya düzenli dosya "
                            f"değil ({script_path}): {rules}"
                        )
                    continue
                if eff_s == "5":
                    _validate_rule_var_assign(payload)
                elif eff_s == "6":
                    _validate_rule_var_scene(payload)
                if payload.startswith("assets/"):
                    if not is_safe_rel_path(payload, "assets/"):
                        raise SystemExit(f"Hata: Geçersiz kural varlık yolu ({payload}): {rules}")
                    if payload not in disk_assets:
                        raise SystemExit(
                            f"Hata: Pakette eksik veya harf uyumsuz varlık: {payload} ({rel_sc})"
                        )
                elif payload.startswith(("../", "/")) or "/../" in payload:
                    raise SystemExit(f"Hata: Güvensiz kural yolu ({payload}): {rules}")
        ui_side = Path(str(sc) + ".ui")
        if ui_side.exists():
            for ui_asset in _validate_ui_file(ui_side):
                if ui_asset not in disk_assets:
                    raise SystemExit(
                        f"Hata: Pakette eksik veya harf uyumsuz UI varlığı: {ui_asset} ({rel_sc})"
                    )


def build_package(args: argparse.Namespace) -> Path:
    root = Path(__file__).resolve().parents[1]
    version = (root / "VERSION").read_text(encoding="utf-8").strip()
    if (not args.name or args.name in (".", "..") or
            any(ch in args.name for ch in ("/", "\\", ":")) or
            any(ord(ch) < 32 for ch in args.name)):
        raise SystemExit(f"Hata: Geçersiz paket adı: {args.name}")

    proj_dir = Path(args.project).resolve()
    validate_project_for_package(proj_dir)

    player_bin = Path(args.player).resolve()
    if not player_bin.is_file():
        raise SystemExit(f"Hata: Oyuncu ikilisi bulunamadı: {player_bin}")
    if args.target == "linux" and os.name == "posix" and not os.access(player_bin, os.X_OK):
        raise SystemExit(f"Hata: Oyuncu ikilisi çalıştırılabilir değil: {player_bin}")

    editor_data = Path(args.editor_data).resolve()
    if not editor_data.is_dir():
        raise SystemExit(f"Hata: editor-data dizini bulunamadı: {editor_data}")
    check_tree(editor_data)

    sdl_dll = None
    if args.sdl_dll:
        sdl_dll = Path(args.sdl_dll).resolve()
        if not sdl_dll.is_file():
            raise SystemExit(f"Hata: SDL3.dll bulunamadı: {sdl_dll}")

    out_dir = Path(args.out).resolve()
    if out_dir.exists() and not out_dir.is_dir():
        raise SystemExit(f"Hata: Çıktı yolu bir dizin değil: {out_dir}")
    if out_dir.is_relative_to(editor_data) or (
        out_dir.is_relative_to(proj_dir) and not out_dir.is_relative_to(proj_dir / "dist")
    ):
        raise ValueError("Çıktıyı proje dışına veya projenin dist klasörüne yazın.")

    pkg_name = f"{args.name}-{version}-{args.target}-x86_64"
    archive_name = f"{pkg_name}.tar.gz" if args.target == "linux" else f"{pkg_name}.zip"
    archive = out_dir / archive_name
    sha_path = out_dir / f"{archive_name}.sha256"
    for item in (archive, sha_path):
        if item.is_symlink() or (item.exists() and not item.is_file()) or item in (player_bin, sdl_dll):
            raise ValueError(f"Geçersiz arşiv veya özet hedefi: {item}")
    editor_state = (".mtscene.selection", ".mtscene.autosave")

    def skip_editor_state(directory: str, names: list[str]) -> list[str]:
        folder = Path(directory)
        scenes = folder.is_relative_to(proj_dir / "scenes")
        skipped = []
        for name in names:
            temporary = ".so.hot." in name or ".dll.hot." in name
            if folder == proj_dir and name == "dist":
                skipped.append(name)
            elif (temporary or (scenes and name.endswith(editor_state))) and (folder / name).is_file():
                skipped.append(name)
        return skipped

    out_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out_dir, prefix=f".{pkg_name}.tmp.") as tmp_root_str:
        tmp_root = Path(tmp_root_str)
        stage = tmp_root / pkg_name
        stage.mkdir(parents=True)

        dst_name = "mathot-player" if args.target == "linux" else "mathot-player.exe"
        shutil.copy2(player_bin, stage / dst_name)
        shutil.copytree(editor_data, stage / "editor-data")
        shutil.copytree(proj_dir, stage / "project", ignore=skip_editor_state)

        if args.target == "windows" and sdl_dll is not None:
            shutil.copy2(sdl_dll, stage / "SDL3.dll")
        stage_notices(root, stage)

        (stage / "VERSION.txt").write_text(
            f"game={args.name}\nmathot={version}\ntarget={args.target}\n",
            encoding="utf-8",
        )

        tmp_archive = tmp_root / archive_name
        if args.target == "linux":
            launcher = stage / "oyna.sh"
            launcher.write_text(
                "#!/usr/bin/env sh\n"
                "set -eu\n"
                'DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"\n'
                'if [ ! -x "$DIR/mathot-player" ]; then\n'
                '  echo "Hata: mathot-player eksik. Paketi eksiksiz açın." >&2\n'
                "  exit 2\n"
                "fi\n"
                'if [ ! -d "$DIR/editor-data" ] || [ ! -f "$DIR/project/project.mtproj" ]; then\n'
                '  echo "Hata: editor-data veya project/project.mtproj eksik. Arşivi eksiksiz açın." >&2\n'
                "  exit 3\n"
                "fi\n"
                'if command -v ldd >/dev/null 2>&1; then\n'
                '  MISSING="$(ldd "$DIR/mathot-player" 2>/dev/null | grep "not found" || true)"\n'
                '  if [ -n "$MISSING" ]; then\n'
                '    echo "Hata: Eksik sistem kitaplıkları:" >&2\n'
                '    echo "$MISSING" >&2\n'
                '    echo "Çözüm: SDL3 ve Vulkan yükleyicisini (vulkan-loader) kurun." >&2\n'
                "    exit 4\n"
                "  fi\n"
                "fi\n"
                'cd "$DIR"\n'
                'exec ./mathot-player --project "$DIR/project" "$@"\n',
                encoding="utf-8",
            )
            launcher.chmod(launcher.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
            with tarfile.open(tmp_archive, "w:gz") as tf:
                tf.add(stage, arcname=pkg_name)
        else:
            launcher = stage / "oyna.bat"
            launcher.write_text(
                "@echo off\r\n"
                "setlocal\r\n"
                'set "DIR=%~dp0"\r\n'
                'if not exist "%DIR%mathot-player.exe" (\r\n'
                "  echo Hata: mathot-player.exe eksik. Paketi eksiksiz acin.\r\n"
                "  exit /b 2\r\n"
                ")\r\n"
                'if not exist "%DIR%SDL3.dll" (\r\n'
                "  echo Hata: SDL3.dll eksik. Paketi eksiksiz acin.\r\n"
                "  exit /b 3\r\n"
                ")\r\n"
                'if not exist "%DIR%editor-data" (\r\n'
                "  echo Hata: editor-data klasoru eksik. Paketi eksiksiz acin.\r\n"
                "  exit /b 4\r\n"
                ")\r\n"
                'cd /d "%DIR%"\r\n'
                '"%DIR%mathot-player.exe" --project "%DIR%project" %*\r\n',
                encoding="utf-8",
            )
            with zipfile.ZipFile(tmp_archive, "w", zipfile.ZIP_DEFLATED) as zf:
                for item in sorted(stage.rglob("*")):
                    zf.write(item, item.relative_to(tmp_root))

        tmp_sha = tmp_root / f"{archive_name}.sha256"
        tmp_sha.write_text(f"{sha256_file(tmp_archive)}  {archive_name}\n", encoding="utf-8")
        tmp_archive.replace(archive)
        tmp_sha.replace(sha_path)

    print(f"PAKET_OK {archive}")
    return archive


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--target", choices=["linux", "windows"], required=True)
    p.add_argument("--project", required=True)
    p.add_argument("--player", required=True)
    p.add_argument("--editor-data", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--name", default="mathot-oyun")
    p.add_argument("--sdl-dll", default="")
    try:
        build_package(p.parse_args())
    except (ValueError, OSError) as exc:
        raise SystemExit(f"Hata: {exc}") from None


if __name__ == "__main__":
    main()

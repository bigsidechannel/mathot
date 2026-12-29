"""Yerel Markdown bağlantılarını ve son sürüm kaydını doğrula."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import unicodedata
from urllib.parse import unquote

VERSION_RE = re.compile(
    r"^(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)(?:-[A-Za-z0-9._-]+)?$"
)
HTTPS_RE = re.compile(r"^https://[^\s/$.?#].[^\s]*$")
SCHEME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9+.-]*:")
BLOCKED_SYS_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
RESERVED_WIN_NAMES = (
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
SCAN_PATTERNS = (
    ".agents/skills/*/SKILL.md",
    "*.md",
    "docs/**/*.md",
    "src/**/README.md",
    "examples/**/README.md",
    "include/mathot/**/README.md",
    "tools/README.md",
    "third_party/README.md",
)
SCAN_SUBDIRS = (".agents", "docs", "src", "examples", "include", "tools", "third_party")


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
    if normalized == "/" or normalized in ("/dev", "/proc", "/sys") or normalized.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    if path == Path("/"):
        return True
    return any(path == sys_root or path.is_relative_to(sys_root) for sys_root in BLOCKED_SYS_ROOTS)


def _validate_root(raw: Path | str | None) -> Path:
    if raw is None:
        root_raw = Path(__file__).resolve().parents[1]
        root_text = str(root_raw)
    else:
        root_raw, root_text = _require_safe_path_str(raw, "Kök dizin")
    if _is_blocked_system_path(root_raw, root_text):
        raise ValueError(f"Sistem veya aygıt yolu kök olarak kullanılamaz: {root_raw}")
    try:
        st = os.lstat(root_raw)
    except OSError as exc:
        raise ValueError(f"Kök dizin bulunamadı: {root_raw}") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"Kök dizin sembolik bağlantı olamaz: {root_raw}")
    if not stat.S_ISDIR(st.st_mode):
        raise ValueError(f"Kök dizin bir klasör değil: {root_raw}")
    resolved = root_raw.resolve(strict=True)
    if _is_blocked_system_path(resolved, root_text):
        raise ValueError(f"Sistem veya aygıt yolu kök olarak kullanılamaz: {root_raw}")
    return resolved


def _has_symlink_between(root_resolved: Path, target_raw: Path) -> bool:
    norm_text = os.path.normpath(str(target_raw))
    candidate = Path(norm_text)
    if not candidate.is_absolute():
        candidate = Path(os.path.normpath(str(root_resolved / candidate)))
    try:
        rel = candidate.relative_to(root_resolved)
    except ValueError:
        return True
    current = root_resolved
    for part in rel.parts:
        current = current / part
        try:
            st = os.lstat(current)
        except OSError:
            return False
        if stat.S_ISLNK(st.st_mode):
            return True
    return False


def _read_regular_utf8(
    path: Path,
    root_resolved: Path,
    label: str,
    *,
    allow_empty: bool = False,
) -> tuple[str | None, str | None]:
    if _has_symlink_between(root_resolved, path):
        return None, f"{label} sembolik bağlantı olamaz."
    try:
        st = os.lstat(path)
    except OSError:
        return None, f"{label} bulunamadı."
    if stat.S_ISLNK(st.st_mode):
        return None, f"{label} sembolik bağlantı olamaz."
    if not stat.S_ISREG(st.st_mode):
        return None, f"{label} normal dosya değil."
    if not allow_empty and st.st_size <= 0:
        return None, f"{label} boş olamaz."
    try:
        raw = path.read_bytes()
    except OSError as exc:
        return None, f"{label} okunamadı: {exc}"
    if not allow_empty and not raw:
        return None, f"{label} boş olamaz."
    if b"\x00" in raw:
        return None, f"{label} NUL baytı içeriyor."
    try:
        return raw.decode("utf-8", errors="strict"), None
    except UnicodeDecodeError:
        return None, f"{label} geçerli UTF-8 değil."


def _extract_markdown_anchors(md_text: str) -> set[str]:
    anchors = set(re.findall(r'<a\s+[^>]*(?:id|name)\s*=\s*["\']([^"\']+)["\']', md_text, re.I))
    counts: dict[str, int] = {}
    for line in md_text.splitlines():
        match = re.match(r"^#{1,6}\s+(.+?)\s*#*$", line)
        if not match:
            continue
        title = match.group(1)
        title = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", title)
        title = title.replace("`", "").strip().lower()
        cleaned = []
        for ch in title:
            cat = unicodedata.category(ch)
            if cat.startswith(("L", "N")) or ch in ("-", "_"):
                cleaned.append(ch)
            elif ch.isspace():
                cleaned.append("-")
        slug = "".join(cleaned)
        if not slug:
            continue
        seen = counts.get(slug, 0)
        counts[slug] = seen + 1
        anchors.add(slug if seen == 0 else f"{slug}-{seen}")
    return anchors


def _fetch_issue(gh_bin: str, number: str) -> dict:
    output = subprocess.check_output(
        [gh_bin, "api", f"repos/bigsidechannel/mathot/issues/{number}"],
        timeout=30,
        stderr=subprocess.PIPE,
    )
    data = json.loads(output.decode("utf-8"))
    if not isinstance(data, dict) or str(data.get("number")) != str(number):
        raise ValueError(f"Beklenmeyen GitHub API yanıtı: #{number}")
    return data


def _scan_tree_safety(root_resolved: Path) -> list[str]:
    errors: list[str] = []
    for entry in sorted(root_resolved.iterdir()):
        if entry.name.endswith(".md"):
            try:
                st = os.lstat(entry)
            except OSError:
                continue
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                errors.append(f"{entry.name} sembolik bağlantı veya normal olmayan dosya.")
    for sub in SCAN_SUBDIRS:
        base = root_resolved / sub
        if not os.path.lexists(base):
            continue
        st = os.lstat(base)
        if stat.S_ISLNK(st.st_mode):
            errors.append(f"{sub} sembolik bağlantı olamaz.")
            continue
        if not stat.S_ISDIR(st.st_mode):
            continue
        for dirpath, dirnames, filenames in os.walk(base, topdown=True, followlinks=False):
            dirnames.sort()
            filenames.sort()
            parent = Path(dirpath)
            keep_dirs = []
            for dname in dirnames:
                dp = parent / dname
                dst = os.lstat(dp)
                if stat.S_ISLNK(dst.st_mode):
                    errors.append(f"{dp.relative_to(root_resolved).as_posix()} sembolik bağlantı olamaz.")
                elif stat.S_ISDIR(dst.st_mode):
                    keep_dirs.append(dname)
            dirnames[:] = keep_dirs
            for fname in filenames:
                if not fname.endswith(".md"):
                    continue
                fp = parent / fname
                fst = os.lstat(fp)
                if stat.S_ISLNK(fst.st_mode) or not stat.S_ISREG(fst.st_mode):
                    errors.append(f"{fp.relative_to(root_resolved).as_posix()} sembolik bağlantı veya normal olmayan dosya.")
    return errors


def _validate_docs(root_resolved: Path, tag: str | None, canli: bool) -> tuple[str | None, list[str], list[str]]:
    errors: list[str] = []
    messages: list[str] = []

    version_text, ver_err = _read_regular_utf8(root_resolved / "VERSION", root_resolved, "VERSION")
    version: str | None = None
    if ver_err:
        errors.append(ver_err)
    else:
        lines = [line.strip() for line in (version_text or "").splitlines() if line.strip()]
        candidate = lines[0] if len(lines) == 1 else ""
        if not candidate or not VERSION_RE.fullmatch(candidate):
            errors.append(f"Geçersiz VERSION değeri: {(version_text or '').strip()!r}")
        else:
            version = candidate

    log_text, log_err = _read_regular_utf8(root_resolved / "CHANGELOG.md", root_resolved, "CHANGELOG.md")
    if log_err:
        errors.append(log_err)
    elif version is not None:
        raw_headings = re.findall(r"^## ([0-9][^\n]*)$", log_text or "", re.M)
        parsed_versions: list[str] = []
        for heading in raw_headings:
            token = heading.split()[0]
            if not VERSION_RE.fullmatch(token):
                errors.append(f"CHANGELOG.md içinde geçersiz sürüm başlığı: {heading}")
            else:
                parsed_versions.append(token)
        seen_versions: set[str] = set()
        for tok in parsed_versions:
            if tok in seen_versions:
                errors.append(f"CHANGELOG.md içinde yinelenen sürüm kaydı: {tok}")
            seen_versions.add(tok)
        if not parsed_versions or parsed_versions[0] != version:
            errors.append(f"Son sürüm kaydı {version} ile uyuşmuyor.")

    consumer_text, consumer_err = _read_regular_utf8(
        root_resolved / "examples/consumer/CMakeLists.txt",
        root_resolved,
        "examples/consumer/CMakeLists.txt",
    )
    if consumer_err:
        errors.append(consumer_err)
    elif version is not None:
        required = re.findall(r"^set\(required_version\s+(\S+)\)$", consumer_text or "", re.M)
        if required != [version]:
            errors.append(f"Bağımsız tüketicinin required_version değeri {version} olmalı.")

    if tag is not None:
        if (
            not isinstance(tag, str)
            or not tag.strip()
            or any(ord(c) < 32 or ord(c) == 127 or c.isspace() for c in tag)
            or version is None
            or tag != "v" + version
        ):
            errors.append("Etiket ile proje sürümü uyuşmuyor.")

    errors.extend(_scan_tree_safety(root_resolved))

    page_set: set[Path] = set()
    for pattern in SCAN_PATTERNS:
        for candidate in root_resolved.glob(pattern):
            rel_candidate = candidate.relative_to(root_resolved)
            if _has_symlink_between(root_resolved, rel_candidate):
                continue
            try:
                st = os.lstat(candidate)
            except OSError:
                continue
            if stat.S_ISREG(st.st_mode):
                page_set.add(candidate)
    pages = sorted(page_set)
    if not pages:
        errors.append("Taranacak Markdown belgesi bulunamadı.")

    anchor_cache: dict[Path, set[str]] = {}
    text_cache: dict[Path, str] = {}

    def get_anchors(md_path: Path) -> tuple[set[str] | None, str | None]:
        resolved = md_path.resolve()
        if resolved in anchor_cache:
            return anchor_cache[resolved], None
        if resolved in text_cache:
            anchors = _extract_markdown_anchors(text_cache[resolved])
            anchor_cache[resolved] = anchors
            return anchors, None
        body, err = _read_regular_utf8(resolved, root_resolved, resolved.relative_to(root_resolved).as_posix())
        if err:
            return None, err
        text_cache[resolved] = body or ""
        anchors = _extract_markdown_anchors(body or "")
        anchor_cache[resolved] = anchors
        return anchors, None

    for page in pages:
        rel_page = page.relative_to(root_resolved).as_posix()
        content, read_err = _read_regular_utf8(page, root_resolved, rel_page)
        if read_err:
            errors.append(read_err)
            continue
        text = content or ""
        text_cache[page.resolve()] = text
        for label, number in re.findall(
            r"\[#(\d+)\b[^\]\n]*\]\(https://github\.com/bigsidechannel/mathot/issues/(\d+)\)",
            text,
        ):
            if label != number:
                errors.append(f"{page.name} içinde #{label} bağlantısı #{number} işine gidiyor.")
        for link in re.findall(r"\]\(([^)\n]*)\)", text):
            if (
                not link
                or link != link.strip()
                or any(ord(c) < 32 or ord(c) == 127 for c in link)
                or "\\" in link
            ):
                errors.append(f"{page.name} → {link}")
                continue
            if "://" in link or SCHEME_RE.match(link):
                if not HTTPS_RE.match(link):
                    errors.append(f"{page.name} → {link}")
                continue
            target_part, sep, fragment = link.partition("#")
            if sep == "#" and not fragment:
                errors.append(f"{page.name} → {link}")
                continue
            if target_part:
                if target_part.startswith("/"):
                    errors.append(f"{page.name} → {link}")
                    continue
                raw_dest = page.parent / target_part
                if not os.path.lexists(raw_dest):
                    errors.append(f"{page.name} → {link}")
                    continue
                try:
                    raw_st = os.lstat(raw_dest)
                except OSError:
                    errors.append(f"{page.name} → {link}")
                    continue
                if stat.S_ISLNK(raw_st.st_mode):
                    errors.append(f"{page.name} → {link}")
                    continue
                dest = raw_dest.resolve()
                if (
                    _is_blocked_system_path(dest, target_part)
                    or not dest.is_relative_to(root_resolved)
                    or _has_symlink_between(root_resolved, raw_dest)
                ):
                    errors.append(f"{page.name} → {link}")
                    continue
                try:
                    dest_st = os.lstat(dest)
                except OSError:
                    errors.append(f"{page.name} → {link}")
                    continue
                if not stat.S_ISREG(dest_st.st_mode):
                    errors.append(f"{page.name} → {link}")
                    continue
            else:
                dest = page.resolve()
            if sep == "#" and dest.suffix.lower() == ".md":
                anchors, a_err = get_anchors(dest)
                decoded = unquote(fragment)
                if a_err or anchors is None or decoded not in anchors:
                    errors.append(f"{page.name} → {link}")

    status_text, status_err = _read_regular_utf8(root_resolved / "docs/DURUM.md", root_resolved, "docs/DURUM.md")
    if status_err:
        errors.append(status_err)
    else:
        sections = re.findall(r"^## Sıradaki iş\n(.*?)(?=^## |\Z)", status_text or "", re.M | re.S)
        first = sections[0].strip().split("\n")[0] if len(sections) == 1 and sections[0].strip() else ""
        task = re.match(
            r"\[#(\d+)\b[^\]]*\]\(https://github\.com/bigsidechannel/mathot/issues/\1\)",
            first,
        )
        waiting_ok = first.startswith("Beklemede — ") and len(first.removeprefix("Beklemede — ").strip()) > 0
        if not task and not waiting_ok:
            errors.append("DURUM.md içinde tek bir sıradaki iş bağlantısı veya bekleme gerekçesi gerekli.")
        elif task and canli:
            number = task[1]
            gh_bin = shutil.which("gh")
            if gh_bin is None:
                errors.append("GitHub kaydı doğrulanamadı. gh bulunamadı.")
            else:
                try:
                    current = _fetch_issue(gh_bin, number)
                    if current.get("state") != "open" or "pull_request" in current:
                        errors.append(f"#{number} açık bir iş kaydı değil.")
                    prereq = re.search(r"^## Önkoşul\s*([^\n.]+)", current.get("body") or "", re.M)
                    for dependency in re.findall(r"#(\d+)", prereq[1] if prereq else ""):
                        previous = _fetch_issue(gh_bin, dependency)
                        if previous.get("state") != "closed" or previous.get("state_reason") != "completed":
                            errors.append(f"#{number} önkoşulu #{dependency} tamamlanmamış.")
                    if not errors:
                        messages.append(f"#{number} açık. Yorumları ve kabul kanıtını ayrıca incele.")
                except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError) as exc:
                    errors.append(f"GitHub kaydı doğrulanamadı. {exc}")

    return version, errors, messages


def main(argv: list[str] | None = None) -> None:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("tag", nargs="?", default=None)
    parser.add_argument("--canli", action="store_true", help="Sıradaki işi GitHub üzerinden doğrula")
    parser.add_argument("--root", type=str, default=None, help="Doğrulanacak depo kök dizini")
    args = parser.parse_args(argv)
    try:
        root_resolved = _validate_root(args.root)
    except ValueError as exc:
        sys.exit(f"Hata: {exc}")
    version, errors, messages = _validate_docs(root_resolved, args.tag, args.canli)
    if errors:
        sys.exit("\n".join(errors))
    for msg in messages:
        print(msg)
    print(f"Belge bağlantıları ve sürüm kaydı geçerli: {version}")


if __name__ == "__main__":
    main()

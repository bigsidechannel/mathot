#!/usr/bin/env python3
"""Build the bilingual Mathot documentation with Python's standard library."""

from __future__ import annotations

import argparse
import hashlib
import html
import json
from pathlib import Path
import posixpath
import re
import shutil
import tempfile
import unicodedata
from urllib.parse import quote, unquote, urlsplit

if __package__:
    from .docs_catalog import PAGES, PLAYGROUND_TEXT, TEXT
else:
    from docs_catalog import PAGES, PLAYGROUND_TEXT, TEXT

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "tools" / "docs_site"
REPO = "https://github.com/melihbaha/mathot"
IMAGES = ("first-game-start.png", "first-game-finish.png", "editor.png", "editor-compact.png", "editor-kural-sayaci.png",
          "editor-temas-puani.png", "scenes.png", "sprites.png", "console.png")
LANGUAGES = ("en", "tr")
SOURCES = {page.source: (lang, key) for lang in LANGUAGES for key, page in PAGES[lang].items()}
LINK_RE = re.compile(r"(!?)\[([^\]]+)\]\(([^)]+)\)")
CODE_SPAN_RE = re.compile(r"`([^`]+)`")
BOLD_RE = re.compile(r"\*\*([^*]+)\*\*")
ESC = html.escape


def route(lang: str, key: str = "home") -> str:
    prefix = "tr/" if lang == "tr" else ""
    return prefix + ("index" if key == "home" else PAGES[lang][key].slug) + ".html"


def relative(page: str, target: str) -> str:
    """Paths must work under a project subdirectory and over file://."""
    return posixpath.relpath(target, posixpath.dirname(page) or ".")


def _rewrite_href(href: str, is_img: bool, source: str, page: str) -> str:
    if href.startswith("#"):
        return href
    parts = urlsplit(href)
    if parts.scheme or parts.netloc:
        return href if parts.scheme in ("https", "http", "mailto") else "#"
    path = posixpath.normpath(posixpath.join(posixpath.dirname(source), unquote(parts.path)))
    if path.startswith(("../", "/")) or path in ("..", "."):
        raise ValueError(f"Link escapes repository in {source}: {href}")
    if is_img and path.startswith("docs/") and path[5:] in IMAGES:
        dest = relative(page, "img/" + path[5:])
    elif path in SOURCES:
        dest = relative(page, route(*SOURCES[path]))
    elif path == "docs/atlas/index.html":
        dest = relative(page, "atlas/index.html")
    elif path in ("docs/llms.txt", "docs/sdk-manifest.json"):
        dest = relative(page, path[5:])
    else:
        kind = "tree" if (ROOT / path).is_dir() else "blob"
        dest = f"{REPO}/{kind}/main/{quote(path)}"
    return dest + ("?" + parts.query if parts.query else "") + ("#" + parts.fragment if parts.fragment else "")


def _render_inline(text: str, source: str, page: str) -> str:
    spans: list[str] = []

    def stash(match: re.Match[str]) -> str:
        spans.append(f"<code>{ESC(match[1])}</code>")
        return f"\x00{len(spans) - 1}\x00"

    def link(match: re.Match[str]) -> str:
        image = bool(match[1])
        target = ESC(_rewrite_href(html.unescape(match[3]), image, source, page))
        if image:
            label = re.sub(r"\x00(\d+)\x00", lambda m: spans[int(m[1])][6:-7], match[2])
            return f'<img src="{target}" alt="{label}" loading="lazy">'
        return f'<a href="{target}">{match[2]}</a>'

    work = ESC(CODE_SPAN_RE.sub(stash, text))
    work = BOLD_RE.sub(r"<strong>\1</strong>", LINK_RE.sub(link, work))
    return re.sub(r"\x00(\d+)\x00", lambda m: spans[int(m[1])], work)


def anchor(title: str, used: dict[str, int]) -> str:
    title = LINK_RE.sub(r"\2", title).lower()
    base = "".join("-" if c.isspace() else c for c in title
                   if c.isspace() or c in "-_" or unicodedata.category(c)[0] in "LN") or "section"
    count = used.get(base, 0)
    used[base] = count + 1
    return base + (f"-{count}" if count else "")


def render_markdown(md_text: str, source: str = "docs/GETTING_STARTED.md",
                    page: str = "index.html", toc: list | None = None) -> str:
    """Render the documented Markdown subset, including wrapped prose and lists."""
    def inline(s: str) -> str:
        return _render_inline(s, source, page)

    lines = md_text.splitlines()
    out: list[str] = []
    ids: dict[str, int] = {}
    i = 0
    block = re.compile(r"^(?:#{1,6}\s|```|>\s?|[-*]\s+|\d+\.\s+|\||---$)")

    def cells(row: str, tag: str) -> str:
        parts = re.split(r"(?<!\\)\|", row.strip()[1:-1])
        values = (inline(part.strip().replace(r"\|", "|")) for part in parts)
        return "<tr>" + "".join(f"<{tag}>{v}</{tag}>" for v in values) + "</tr>"

    def wrapped(start: str) -> str:
        nonlocal i
        parts = [start]
        while i < len(lines) and (line := lines[i].strip()) and not block.match(line):
            parts.append(line)
            i += 1
        return inline(" ".join(parts))

    while i < len(lines):
        line = lines[i].strip()
        i += 1
        if not line:
            continue
        if line.startswith("```"):
            language = line[3:].strip()
            code = []
            while i < len(lines) and lines[i].strip() != "```":
                code.append(lines[i])
                i += 1
            if i == len(lines):
                raise ValueError(f"Unclosed code fence in {source}")
            i += 1
            cls = f' class="lang-{ESC(language)}"' if language else ""
            out.append(f"<pre><code{cls}>{ESC(chr(10).join(code))}</code></pre>")
        elif line == "---":
            out.append("<hr>")
        elif match := re.match(r"^(#{1,6})\s+(.*)$", line):
            level, title = len(match[1]), match[2]
            key = anchor(title, ids)
            if toc is not None and level == 2:
                toc.append((key, LINK_RE.sub(r"\2", title).replace("`", "").replace("**", "")))
            out.append(f'<h{level} id="{key}">{inline(title)}</h{level}>')
        elif line.startswith("|") and i < len(lines) and re.fullmatch(
                r"\|(?:\s*:?-+:?\s*\|)+", lines[i].strip()):
            i += 1
            out.append('<div class="table-wrap"><table><thead>' + cells(line, "th") + "</thead><tbody>")
            while i < len(lines) and lines[i].strip().startswith("|"):
                out.append(cells(lines[i], "td"))
                i += 1
            out.append("</tbody></table></div>")
        elif line.startswith(">"):
            if line[1:].strip():
                out.append("<blockquote>" + inline(line[1:].strip()) + "</blockquote>")
        elif match := re.match(r"^([-*]|\d+\.)\s+(.+)", line):
            ordered = match[1].endswith(".")
            tag = "ol" if ordered else "ul"
            item = re.compile(r"^\d+\.\s+(.+)" if ordered else r"^[-*]\s+(.+)")
            start = f' start="{int(match[1][:-1])}"' if ordered and match[1] != "1." else ""
            out.append(f"<{tag}{start}>")
            out.append("<li>" + wrapped(match[2]) + "</li>")
            while i < len(lines) and (nxt := item.match(lines[i].strip())):
                i += 1
                out.append("<li>" + wrapped(nxt[1]) + "</li>")
            out.append(f"</{tag}>")
        else:
            out.append("<p>" + wrapped(line) + "</p>")
    return "\n".join(out)


def _home(lang: str, version: str) -> str:
    t = TEXT[lang]
    pages = PAGES[lang]
    cards = []
    for n, p in enumerate(pages.values(), 1):
        cards.append(f'<a class="card" href="{p.slug}.html"><span class="ordinal">{n:02d}</span>'
                     f'<h3>{ESC(p.title)}</h3><p>{ESC(p.summary)}</p></a>')
    return f"""
<section class="hero">
  <div><p class="kicker">Mathot {ESC(version)} · {t["docs"]}</p>
    <h1>{t["headline"]}</h1><p>{t["intro"]}</p>
    <div class="hero-actions">
      <a class="start" href="{pages['start'].slug}.html">{t["cta"]} <span aria-hidden="true">→</span></a>
      <a class="start secondary" href="{pages['playground'].slug}.html">{t["pg_cta"]}</a>
    </div>
  </div>
  <a class="preview" href="{pages['studio'].slug}.html">
    <img src="{relative(route(lang), 'img/editor.png')}" alt="{t['alt']}">
  </a>
</section>
<h2 class="quick">{t["quick"]}</h2>
<pre><code class="lang-bash">python3 tools/mathot_cli.py new platformer my-first-game
./build-gpu/mathot-editor my-first-game/project.mtproj</code></pre>
<h2>{t["guide"]}</h2>
<div class="cards">{''.join(cards)}</div>
"""


def _playground_widget(lang: str) -> str:
    p = PLAYGROUND_TEXT[lang]
    ui_json = ESC(json.dumps(p, ensure_ascii=False))
    return f"""<section id="pg-root" class="pg-workbench" aria-label="{ESC(p['label'])}" data-ui="{ui_json}">
  <div class="pg-toolbar">
    <label for="pg-preset">{ESC(p['preset'])}</label>
    <select id="pg-preset"></select>
    <button type="button" id="pg-run" class="pg-primary">{ESC(p['run'])}</button>
    <button type="button" id="pg-pause">{ESC(p['pause'])}</button>
    <button type="button" id="pg-step">{ESC(p['step'])}</button>
    <button type="button" id="pg-reset">{ESC(p['reset'])}</button>
    <button type="button" id="pg-pulse" disabled>{ESC(p['pulse'])}</button>
    <button type="button" id="pg-snap">{ESC(p['snapshot'])}</button>
    <button type="button" id="pg-rollback" disabled>{ESC(p['rollback'])}</button>
  </div>
  <div class="pg-grid">
    <div class="pg-pane">
      <label class="pg-label" for="pg-editor">{ESC(p['editor'])}</label>
      <textarea id="pg-editor" class="pg-editor" spellcheck="false" autocomplete="off" autocapitalize="off"></textarea>
      <p id="pg-msg" class="pg-msg" role="status" aria-live="polite" hidden></p>
    </div>
    <div class="pg-pane">
      <span class="pg-label">{ESC(p['canvas'])}</span>
      <canvas id="pg-canvas" class="pg-canvas" width="360" height="240" tabindex="0"></canvas>
      <div class="pg-meta">
        <span>{ESC(p['status_label'])}: <strong id="pg-status">-</strong></span>
        <span>{ESC(p['frame_label'])}: <strong id="pg-frame">0</strong></span>
        <span>{ESC(p['steps_label'])}: <strong id="pg-steps">0</strong></span>
        <span>{ESC(p['draws_label'])}: <strong id="pg-draws">0</strong></span>
      </div>
      <div class="pg-pad" role="group" aria-label="{ESC(p['pad'])}">
        <button type="button" data-pad="left" aria-label="Left">←</button>
        <button type="button" data-pad="up" aria-label="Up">↑</button>
        <button type="button" data-pad="down" aria-label="Down">↓</button>
        <button type="button" data-pad="right" aria-label="Right">→</button>
        <button type="button" data-pad="action">{ESC(p['action'])}</button>
      </div>
    </div>
  </div>
  <div class="pg-inspect">
    <div class="pg-box"><span class="pg-label">{ESC(p['vars'])}</span><div id="pg-vars"></div></div>
    <div class="pg-box"><span class="pg-label">{ESC(p['log'])}</span><pre id="pg-log" class="pg-log"></pre></div>
  </div>
</section>"""


def _page_shell(lang: str, key: str, current: str, content: str, version: str,
                has_api: bool, toc: list, resources: dict[str, str], extra_scripts: str = "") -> str:
    pages, t = PAGES[lang], TEXT[lang]
    other = "tr" if lang == "en" else "en"
    home = key == "home"
    title = t["docs"] if home else pages[key].title
    desc = t["intro"] if home else pages[key].summary

    def url(path: str) -> str:
        return relative(current, path)

    def asset(path: str) -> str:
        return url(path) + "?v=" + resources[path]

    def link(topic: str) -> str:
        label = t["home"] if topic == "home" else pages[topic].title
        state = ' aria-current="page"' if key == topic else ""
        return f'<a href="{url(route(lang, topic))}"{state}>{ESC(label)}</a>'

    nav = [link("home")]
    for topic in pages:
        if topic in ("start", "api"):
            heading = t["guide"] if topic == "start" else t["reference"]
            nav.append(f'<h2>{heading}</h2>')
        nav.append(link(topic))
    nav.append(f'<h2>{t["resources"]}</h2><a href="{url("atlas/index.html")}">{t["atlas"]}</a>')
    if has_api:
        nav.append(f'<a href="{url("api/index.html")}">{t["api"]}</a>')
    nav.append(f'<a href="{REPO}/releases">{t["download"]} ↗</a>')
    nav.append(f'<a href="{REPO}">GitHub ↗</a>')
    variants = "".join(f'<link rel="alternate" hreflang="{code}" href="{url(route(code, key))}">'
                       for code in LANGUAGES)
    bottom = ""
    top = ""
    if not home:
        topics = list(pages)
        index = topics.index(key)
        for offset, label in ((-1, t["prev"]), (1, t["next"])):
            if 0 <= index + offset < len(topics):
                next_key = topics[index + offset]
                bottom += (f'<a href="{url(route(lang, next_key))}"><small>{label}</small>'
                           f'{ESC(pages[next_key].title)}</a>')
        top = (f'<div class="crumb"><a href="{url(route(lang))}">{t["docs"]}</a> / {ESC(title)}'
               f'<a class="source" href="{REPO}/blob/main/{pages[key].source}">{t["view"]} ↗</a></div>')
        bottom = f'<div class="pager">{bottom}</div><a class="back" href="#top">{t["top"]} ↑</a>'
    contents = ""
    if len(toc) > 2:
        items = "".join(f'<li><a href="#{a}">{ESC(name)}</a></li>' for a, name in toc)
        contents = f'<details class="toc"><summary>{t["onpage"]}</summary><ul>{items}</ul></details>'
    if key == "playground":
        content = content.replace("</h1>", "</h1>" + _playground_widget(lang) + contents, 1)
    elif contents:
        content = content.replace("</h1>", "</h1>" + contents, 1)
    main_cls = "home" if home else ("article pg-wide" if key == "playground" else "article")
    return f"""<!doctype html>
<html lang="{lang}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="description" content="{ESC(desc)}">
<title>{ESC(title)} · Mathot {ESC(version)}</title>
{variants}
<link rel="stylesheet" href="{asset('style.css')}">
</head>
<body id="top" data-copy="{t['copy']}" data-copied="{t['copied']}" data-fallback="{t['fallback']}">
<a class="skip" href="#content">{t['skip']}</a>
<header><div class="bar">
  <a class="brand" href="{url(route(lang))}">
    <svg viewBox="0 0 32 32" width="30" height="30" aria-hidden="true">
      <path fill="currentColor" d="M1 27 7 5h4l5 11 5-11h4l6 22h-6l-3-12-5 11h-2l-5-11-3 12z"/>
    </svg>{t['brand']}</a>
  <span class="version">v{ESC(version)}</span>
  <div class="locale" role="group" aria-label="{t['lang']}">
    <a rel="alternate" lang="{other}" hreflang="{other}" href="{url(route(other, key))}">{t['other']}</a>
  </div>
</div></header>
<div class="layout">
  <aside>
    <div class="search">
      <label for="search" class="sr">{t['search']}</label>
      <input type="search" id="search" placeholder="{t['search']}" autocomplete="off" aria-controls="search-results">
      <kbd aria-hidden="true">/</kbd>
      <section id="search-results" aria-live="polite" aria-label="{t['results']}" data-empty="{t['empty']}" hidden></section>
    </div>
    <details class="menu" open><summary>{t['menu']}</summary>
      <nav aria-label="{t['menu']}">{''.join(nav)}</nav>
    </details>
  </aside>
  <main id="content" class="{main_cls}" tabindex="-1">{top}
  {content}
  {bottom}</main>
</div>
<script defer src="{asset(('tr/' if lang == 'tr' else '') + 'search-index.js')}"></script>
<script defer src="{asset('search.js')}"></script>{extra_scripts}
</body>
</html>
"""


def _generate(out: Path, api_dir: Path | None, playground_dir: Path | None) -> None:
    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    if list(PAGES["en"]) != list(PAGES["tr"]) or len(SOURCES) != sum(map(len, PAGES.values())):
        raise ValueError("Each topic needs one distinct source per language in the same order.")
    (out / "img").mkdir()
    (out / "tr").mkdir()
    for name in IMAGES:
        shutil.copy2(ROOT / "docs" / name, out / "img" / name)
    for name in ("style.css", "search.js", "playground.js", "globe.svg"):
        shutil.copy2(ASSETS / name, out / name)
    for name in ("llms.txt", "sdk-manifest.json"):
        shutil.copy2(ROOT / "docs" / name, out / name)
    shutil.copytree(ROOT / "docs/atlas", out / "atlas")
    if api_dir is not None:
        if not (api_dir / "index.html").is_file():
            raise ValueError(f"Missing Doxygen index: {api_dir}")
        shutil.copytree(api_dir, out / "api")
    has_wasm = False
    if playground_dir is not None:
        wasm_js = playground_dir / "playground-wasm.js"
        if wasm_js.is_symlink() or not wasm_js.is_file():
            raise ValueError(f"Missing playground-wasm.js in {playground_dir}")
        data = wasm_js.read_bytes()
        if not data or b"MathotPlaygroundWasm" not in data:
            raise ValueError(f"Invalid playground-wasm.js in {playground_dir}")
        (out / "playground-wasm.js").write_bytes(data)
        has_wasm = True
    (out / ".nojekyll").touch()
    # The old English search and the bilingual search use different formats.
    # Version the static resources independently of the engine release number.
    hashed = ["style.css", "search.js", "playground.js"]
    if has_wasm:
        hashed.append("playground-wasm.js")
    resources = {name: hashlib.sha256((out / name).read_bytes()).hexdigest()[:12]
                 for name in hashed}
    for lang in LANGUAGES:
        index = []
        articles = []
        folder = out / posixpath.dirname(route(lang))
        for key, p in PAGES[lang].items():
            raw = (ROOT / p.source).read_text(encoding="utf-8")
            if not raw.strip():
                raise ValueError(f"Empty source: {p.source}")
            filenames = [route(lang, key)]
            if lang == "tr" and key in ("start", "game"):
                # Keep pre-localization bookmarks useful even without JavaScript.
                filenames.append(p.slug + ".html")
            for filename in filenames:
                toc: list[tuple[str, str]] = []
                body = render_markdown(raw, p.source, filename, toc)
                articles.append((key, filename, body, toc))
            plain = html.unescape(re.sub(r"<[^>]+>", " ", body))
            index.append({"title": p.title, "url": p.slug + ".html", "summary": p.summary,
                          "text": " ".join(plain.split())})
        (folder / "search-index.js").write_text(
            "window.MATHOT_SEARCH_INDEX = " + json.dumps(index, ensure_ascii=False) + ";\n", encoding="utf-8")
        idx = folder / "search-index.js"
        resources[idx.relative_to(out).as_posix()] = hashlib.sha256(idx.read_bytes()).hexdigest()[:12]
        articles.append(("home", route(lang), _home(lang, version), []))
        for key, filename, body, toc in articles:
            path = out / filename
            if path.exists():
                raise ValueError(f"Duplicate page: {filename}")
            extra = ""
            if key == "playground":
                if has_wasm:
                    extra += f'\n<script defer src="{relative(filename, "playground-wasm.js")}?v={resources["playground-wasm.js"]}"></script>'
                extra += f'\n<script defer src="{relative(filename, "playground.js")}?v={resources["playground.js"]}"></script>'
            page = _page_shell(lang, key, filename, body, version, api_dir is not None, toc, resources, extra)
            path.write_text(page, encoding="utf-8")


def build_site(out_dir: Path, api_dir: Path | None = None, playground_dir: Path | None = None) -> Path:
    """Stage the site before replacement. Never delete an unrelated directory."""
    out = out_dir.resolve()
    if out_dir.is_symlink() or out == ROOT or out in ROOT.parents:
        raise ValueError(f"Unsafe output path: {out_dir}")
    if out.exists() and (not out.is_dir() or (any(out.iterdir()) and
            not all((out / f).is_file() for f in (".nojekyll", "search-index.js", "index.html")))):
        raise ValueError(f"Use an empty directory or an existing Mathot site: {out}")
    if api_dir and (api_dir.resolve().is_relative_to(out) or out.is_relative_to(api_dir.resolve())):
        raise ValueError("The API directory must be outside the site output.")
    if playground_dir and (playground_dir.is_symlink() or playground_dir.resolve().is_relative_to(out) or
                           out.is_relative_to(playground_dir.resolve())):
        raise ValueError("The playground directory must be outside the site output.")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent, prefix=".mathot-site-") as tmp:
        stage = Path(tmp) / "site"
        stage.mkdir()
        _generate(stage, api_dir, playground_dir)
        previous = Path(tmp) / "previous"
        if out.exists():
            out.rename(previous)
        try:
            stage.rename(out)
        except OSError:
            if previous.exists():
                previous.rename(out)
            raise
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Build the English and Turkish Mathot documentation.")
    ap.add_argument("--out", type=Path, default=Path("dist/site"), help="Output directory")
    ap.add_argument("--api-dir", type=Path, help="Doxygen HTML directory to include under api/")
    ap.add_argument("--playground-dir", type=Path, help="Directory containing playground-wasm.js")
    args = ap.parse_args(argv)
    try:
        print(f"Built Mathot documentation site at {build_site(args.out, args.api_dir, args.playground_dir)}")
    except (ValueError, OSError) as exc:
        ap.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Build a self-contained, searchable static documentation site for Mathot.

Zero external dependencies (Python 3 stdlib only). Renders core guides and
reference Markdown files into an Obsidian-Dark HTML documentation portal,
copies screenshots and the Progress Atlas, and optionally embeds Doxygen HTML
under `api/`.
"""

from __future__ import annotations

import argparse
import html
import json
from pathlib import Path
import re
import shutil

ROOT = Path(__file__).resolve().parents[1]

PAGES: list[tuple[str, str, str, str]] = [
    ("getting-started", "Getting Started", "docs/GETTING_STARTED.md", "Quick installation, build commands, and CLI overview."),
    ("first-2d-game", "Your First 2D Game", "docs/FIRST_2D_GAME.md", "Step-by-step 10-minute tutorial from starter template to standalone game."),
    ("baslangic", "Başlangıç (Türkçe)", "docs/BASLANGIC.md", "Hızlı kurulum, derleme komutları ve CLI özeti (Türkçe)."),
    ("ilk-2d-oyun", "İlk 2D Oyununuz (Türkçe)", "docs/ILK_2D_OYUN.md", "Şablondan bağımsız oyuna adım adım 10 dakikalık rehber (Türkçe)."),
    ("c23-sdk-vscode", "C23 SDK & VS Code", "docs/C23_SDK_VSCODE.md", "Write hot-reloadable C23 gameplay modules with mathot_sdk2d.h and VS Code."),
    ("studio", "Mathot Studio & Player", "apps/studio/README.md", "Visual 2D editor panels, shortcuts, and standalone player CLI."),
    ("api-guide", "API Reference Guide", "docs/API.md", "Public C23 headers, stability guarantees, and module boundaries."),
    ("architecture", "Architecture", "docs/MIMARI.md", "Pure-C23 2D engine architecture, Vulkan 1.3 renderer, and runtime layers."),
    ("modules", "Module Map", "docs/MODUL_HARITASI.md", "Directory-by-directory map of all engine and Studio modules."),
    ("future-goals", "Future Vision (2.1 → 3.0+)", "docs/GELECEK_HEDEFLERI.md", "20 strategic engineering domains and 180 advanced future goals for Mathot."),
    ("changelog", "Changelog", "CHANGELOG.md", "Release history including Mathot 2.0.0."),
]

IMAGES = (
    "docs/editor.png",
    "docs/editor-compact.png",
    "docs/editor-kural-sayaci.png",
    "docs/editor-temas-puani.png",
    "docs/scenes.png",
    "docs/sprites.png",
    "docs/console.png",
)

LINK_RE = re.compile(r"(!?)\[([^\]]+)\]\(([^)]+)\)")
CODE_SPAN_RE = re.compile(r"`([^`]+)`")
BOLD_RE = re.compile(r"\*\*([^*]+)\*\*")

DOC_LINK_MAP = {
    "GETTING_STARTED.md": "getting-started.html",
    "docs/GETTING_STARTED.md": "getting-started.html",
    "FIRST_2D_GAME.md": "first-2d-game.html",
    "BASLANGIC.md": "baslangic.html",
    "docs/BASLANGIC.md": "baslangic.html",
    "ILK_2D_OYUN.md": "ilk-2d-oyun.html",
    "docs/ILK_2D_OYUN.md": "ilk-2d-oyun.html",
    "docs/FIRST_2D_GAME.md": "first-2d-game.html",
    "C23_SDK_VSCODE.md": "c23-sdk-vscode.html",
    "docs/C23_SDK_VSCODE.md": "c23-sdk-vscode.html",
    "apps/studio/README.md": "studio.html",
    "API.md": "api-guide.html",
    "docs/API.md": "api-guide.html",
    "MIMARI.md": "architecture.html",
    "MODUL_HARITASI.md": "modules.html",
    "GELECEK_HEDEFLERI.md": "future-goals.html",
    "docs/GELECEK_HEDEFLERI.md": "future-goals.html",
    "CHANGELOG.md": "changelog.html",
}


def _rewrite_href(href: str, is_img: bool) -> str:
    if href.startswith(("http://", "https://", "#")):
        return href
    clean = href.split("#", 1)[0]
    if is_img:
        return f"img/{Path(clean).name}"
    if clean in DOC_LINK_MAP:
        return DOC_LINK_MAP[clean]
    if clean.endswith(".md") or clean.endswith(".h"):
        return f"https://github.com/melihbaha/mathot/blob/main/{clean.lstrip('./')}"
    return href


def _render_inline(text: str) -> str:
    # Protect inline code spans first
    code_tokens: list[str] = []

    def _stash_code(match: re.Match[str]) -> str:
        code_tokens.append(f"<code>{html.escape(match.group(1))}</code>")
        return f"\x00CODE{len(code_tokens) - 1}\x00"

    work = CODE_SPAN_RE.sub(_stash_code, text)
    work = html.escape(work)

    def _sub_link(match: re.Match[str]) -> str:
        bang, label, href = match.group(1), match.group(2), match.group(3)
        target = _rewrite_href(html.unescape(href), is_img=(bang == "!"))
        if bang == "!":
            return f'<img src="{html.escape(target)}" alt="{label}" loading="lazy" />'
        return f'<a href="{html.escape(target)}">{label}</a>'

    work = LINK_RE.sub(_sub_link, work)
    work = BOLD_RE.sub(r"<strong>\1</strong>", work)
    for idx, snippet in enumerate(code_tokens):
        work = work.replace(f"\x00CODE{idx}\x00", snippet)
    return work


def render_markdown(md_text: str) -> str:
    lines = md_text.splitlines()
    out: list[str] = []
    in_code = False
    code_lang = ""
    code_lines: list[str] = []
    in_ul = False
    in_ol = False
    in_table = False

    def close_lists() -> None:
        nonlocal in_ul, in_ol, in_table
        if in_ul:
            out.append("</ul>")
            in_ul = False
        if in_ol:
            out.append("</ol>")
            in_ol = False
        if in_table:
            out.append("</tbody></table>")
            in_table = False

    i = 0
    while i < len(lines):
        line = lines[i]
        if line.startswith("```"):
            if not in_code:
                close_lists()
                in_code = True
                code_lang = line[3:].strip()
                code_lines = []
            else:
                cls = f' class="lang-{html.escape(code_lang)}"' if code_lang else ""
                out.append(f"<pre><code{cls}>{html.escape(chr(10).join(code_lines))}</code></pre>")
                in_code = False
            i += 1
            continue
        if in_code:
            code_lines.append(line)
            i += 1
            continue

        stripped = line.strip()
        if not stripped:
            close_lists()
            i += 1
            continue

        # Table detection
        if stripped.startswith("|") and stripped.endswith("|") and i + 1 < len(lines):
            nxt = lines[i + 1].strip()
            if not in_table and nxt.startswith("|") and set(nxt.replace("|", "").replace(":", "").replace("-", "").strip()) == set():
                close_lists()
                headers = [c.strip() for c in stripped.strip("|").split("|")]
                out.append("<table><thead><tr>" + "".join(f"<th>{_render_inline(h)}</th>" for h in headers) + "</tr></thead><tbody>")
                in_table = True
                i += 2
                continue
        if in_table and stripped.startswith("|") and stripped.endswith("|"):
            cells = [c.strip() for c in stripped.strip("|").split("|")]
            out.append("<tr>" + "".join(f"<td>{_render_inline(c)}</td>" for c in cells) + "</tr>")
            i += 1
            continue
        if in_table:
            close_lists()

        # Headings
        hm = re.match(r"^(#{1,4})\s+(.*)$", stripped)
        if hm:
            close_lists()
            lvl = len(hm.group(1))
            out.append(f"<h{lvl}>{_render_inline(hm.group(2))}</h{lvl}>")
            i += 1
            continue

        # Blockquote
        if stripped.startswith("> "):
            close_lists()
            out.append(f"<blockquote>{_render_inline(stripped[2:])}</blockquote>")
            i += 1
            continue

        # Unordered list
        if re.match(r"^[-*]\s+", stripped):
            if in_ol:
                out.append("</ol>")
                in_ol = False
            if not in_ul:
                out.append("<ul>")
                in_ul = True
            out.append(f"<li>{_render_inline(stripped[2:])}</li>")
            i += 1
            continue

        # Ordered list
        om = re.match(r"^\d+\.\s+(.*)$", stripped)
        if om:
            if in_ul:
                out.append("</ul>")
                in_ul = False
            if not in_ol:
                out.append("<ol>")
                in_ol = True
            out.append(f"<li>{_render_inline(om.group(1))}</li>")
            i += 1
            continue

        close_lists()
        out.append(f"<p>{_render_inline(stripped)}</p>")
        i += 1

    close_lists()
    return "\n".join(out)


STYLE_CSS = """
:root {
  --bg: #0f1117;
  --panel: #161a24;
  --border: #262c3d;
  --text: #e6eaf2;
  --muted: #98a2b8;
  --accent: #5fa8ff;
  --accent-bg: rgba(95, 168, 255, 0.12);
}
* { box-sizing: border-box; }
body {
  margin: 0;
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Inter, sans-serif;
  background: var(--bg);
  color: var(--text);
  line-height: 1.65;
}
.layout { display: grid; grid-template-columns: 260px 1fr; min-height: 100vh; }
aside {
  background: var(--panel);
  border-right: 1px solid var(--border);
  padding: 20px 16px;
  position: sticky;
  top: 0;
  height: 100vh;
  overflow-y: auto;
}
.brand { font-size: 1.15rem; font-weight: 700; color: #fff; text-decoration: none; display: block; margin-bottom: 4px; }
.ver { font-size: 0.8rem; color: var(--muted); margin-bottom: 14px; }
#search {
  width: 100%;
  padding: 8px 10px;
  border-radius: 6px;
  border: 1px solid var(--border);
  background: var(--bg);
  color: var(--text);
  margin-bottom: 14px;
}
nav a {
  display: block;
  padding: 7px 10px;
  border-radius: 6px;
  color: var(--muted);
  text-decoration: none;
  font-size: 0.93rem;
  margin-bottom: 2px;
}
nav a:hover, nav a.active { background: var(--accent-bg); color: #fff; }
main { max-width: 900px; padding: 36px 44px; width: 100%; }
h1, h2, h3 { color: #fff; line-height: 1.3; }
h1 { margin-top: 0; border-bottom: 1px solid var(--border); padding-bottom: 10px; }
h2 { margin-top: 28px; }
a { color: var(--accent); }
code {
  background: #1c2230;
  padding: 2px 6px;
  border-radius: 4px;
  font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  font-size: 0.9em;
}
pre {
  background: #0b0e14;
  border: 1px solid var(--border);
  padding: 14px 16px;
  border-radius: 8px;
  overflow-x: auto;
}
pre code { background: none; padding: 0; }
blockquote {
  border-left: 3px solid var(--accent);
  margin: 14px 0;
  padding: 8px 14px;
  background: var(--panel);
  border-radius: 0 6px 6px 0;
}
table { width: 100%; border-collapse: collapse; margin: 16px 0; }
th, td { border: 1px solid var(--border); padding: 8px 12px; text-align: left; }
th { background: var(--panel); }
img { max-width: 100%; border-radius: 8px; border: 1px solid var(--border); margin: 12px 0; }
.cards { display: grid; grid-template-columns: repeat(auto-fit, minmax(240px, 1fr)); gap: 14px; margin: 20px 0; }
.card {
  display: block;
  background: var(--panel);
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 16px;
  text-decoration: none;
  color: var(--text);
}
.card:hover { border-color: var(--accent); }
.card h3 { margin: 0 0 6px 0; font-size: 1.02rem; }
.card p { margin: 0; font-size: 0.9rem; color: var(--muted); }
#search-results { margin-bottom: 16px; }
@media (max-width: 820px) {
  .layout { grid-template-columns: 1fr; }
  aside { position: static; height: auto; border-right: none; border-bottom: 1px solid var(--border); }
  main { padding: 22px 18px; }
}
""".strip()

SEARCH_JS = """
(function () {
  const input = document.getElementById('search');
  const box = document.getElementById('search-results');
  if (!input || !box || !window.MATHOT_SEARCH_INDEX) return;
  input.addEventListener('input', function () {
    const q = input.value.trim().toLowerCase();
    if (!q) { box.innerHTML = ''; return; }
    const hits = window.MATHOT_SEARCH_INDEX.filter(
      (item) => item.title.toLowerCase().includes(q) || item.text.toLowerCase().includes(q)
    ).slice(0, 8);
    if (!hits.length) {
      box.innerHTML = '<p style="color:#98a2b8">No matching pages.</p>';
      return;
    }
    box.innerHTML = '<div class="cards">' + hits.map((h) =>
      '<a class="card" href="' + h.url + '"><h3>' + h.title + '</h3><p>' + h.summary + '</p></a>'
    ).join('') + '</div>';
  });
})();
""".strip()


def _page_shell(title: str, active_slug: str, body_html: str, version: str, has_api: bool) -> str:
    nav_items = [f'<a href="index.html" class="{"active" if active_slug == "index" else ""}">Home</a>']
    for slug, label, _src, _desc in PAGES:
        cls = "active" if slug == active_slug else ""
        nav_items.append(f'<a href="{slug}.html" class="{cls}">{html.escape(label)}</a>')
    nav_items.append('<a href="atlas/index.html">Progress Atlas</a>')
    if has_api:
        nav_items.append('<a href="api/index.html">Doxygen C23 API</a>')
    nav_items.append('<a href="https://github.com/melihbaha/mathot/releases/latest">Download Releases</a>')

    return (
        "<!doctype html>\n"
        '<html lang="en">\n<head>\n'
        '  <meta charset="utf-8" />\n'
        '  <meta name="viewport" content="width=device-width, initial-scale=1" />\n'
        f"  <title>{html.escape(title)} · Mathot {html.escape(version)}</title>\n"
        '  <link rel="stylesheet" href="style.css" />\n'
        "</head>\n<body>\n"
        '<div class="layout">\n'
        "  <aside>\n"
        '    <a class="brand" href="index.html">Mathot 2D Engine</a>\n'
        f'    <div class="ver">v{html.escape(version)} · Pure C23 + Vulkan 1.3</div>\n'
        '    <input id="search" type="search" placeholder="Search docs..." aria-label="Search docs" />\n'
        f'    <nav>{"".join(nav_items)}</nav>\n'
        "  </aside>\n"
        "  <main>\n"
        '    <div id="search-results"></div>\n'
        f"    {body_html}\n"
        "  </main>\n"
        "</div>\n"
        '<script src="search-index.js"></script>\n'
        '<script src="search.js"></script>\n'
        "</body>\n</html>\n"
    )


def build_site(out_dir: Path, api_dir: Path | None = None) -> Path:
    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    out = out_dir.resolve()
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True, exist_ok=True)
    (out / "img").mkdir(exist_ok=True)

    # Copy images
    for rel in IMAGES:
        src = ROOT / rel
        if src.is_file():
            shutil.copy2(src, out / "img" / src.name)

    # Copy Progress Atlas
    atlas_src = ROOT / "docs" / "atlas"
    if atlas_src.is_dir():
        shutil.copytree(atlas_src, out / "atlas")

    # Optionally embed Doxygen HTML API
    has_api = False
    if api_dir and api_dir.is_dir():
        shutil.copytree(api_dir, out / "api")
        has_api = True

    (out / "style.css").write_text(STYLE_CSS + "\n", encoding="utf-8")
    (out / "search.js").write_text(SEARCH_JS + "\n", encoding="utf-8")
    (out / ".nojekyll").write_text("", encoding="utf-8")

    search_index: list[dict[str, str]] = []
    cards_html: list[str] = []

    for slug, title, rel_path, summary in PAGES:
        src = ROOT / rel_path
        if not src.is_file():
            continue
        md_text = src.read_text(encoding="utf-8")
        body = render_markdown(md_text)
        (out / f"{slug}.html").write_text(
            _page_shell(title, slug, body, version, has_api),
            encoding="utf-8",
        )
        plain = re.sub(r"[`#*_\[\]()>|]", " ", md_text)
        plain = re.sub(r"\s+", " ", plain).strip()[:4000]
        search_index.append(
            {
                "title": title,
                "url": f"{slug}.html",
                "summary": summary,
                "text": plain,
            }
        )
        cards_html.append(
            f'<a class="card" href="{slug}.html"><h3>{html.escape(title)}</h3>'
            f"<p>{html.escape(summary)}</p></a>"
        )

    hero_html = (
        f"<h1>Mathot {html.escape(version)} Documentation</h1>\n"
        "<p>Pure-2D, C23 game engine with a visual Studio (<code>mathot-editor</code>), "
        "standalone Player (<code>mathot-player</code>), starter project templates, and "
        "Linux / Windows / macOS / WebAssembly (Itch.io) export.</p>\n"
        "<pre><code>python3 tools/mathot_cli.py new platformer my-first-game\n"
        "mathot-editor my-first-game/project.mtproj</code></pre>\n"
        f'<div class="cards">{"".join(cards_html)}</div>\n'
        '<h2>Mathot Studio</h2>\n'
        '<img src="img/editor.png" alt="Mathot Studio Obsidian Dark" />\n'
    )
    (out / "index.html").write_text(
        _page_shell("Home", "index", hero_html, version, has_api),
        encoding="utf-8",
    )
    (out / "search-index.js").write_text(
        "window.MATHOT_SEARCH_INDEX = " + json.dumps(search_index, ensure_ascii=False) + ";\n",
        encoding="utf-8",
    )
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Build Mathot static documentation site.")
    parser.add_argument("--out", default="dist/site", help="Output directory (default: dist/site).")
    parser.add_argument("--api-dir", default=None, help="Optional Doxygen HTML directory to embed under api/.")
    args = parser.parse_args(argv)
    out = build_site(Path(args.out), Path(args.api_dir) if args.api_dir else None)
    print(f"Built Mathot documentation site at {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

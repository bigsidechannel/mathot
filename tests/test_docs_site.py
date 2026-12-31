"""Regression checks for both languages, direct links and offline builds."""

from __future__ import annotations

from html.parser import HTMLParser
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import build_docs_site as site  # noqa: E402


class Document(HTMLParser):
    def __init__(self, path: Path) -> None:
        super().__init__()
        self.tags: list[tuple[str, dict]] = []
        self.feed(path.read_text(encoding="utf-8"))

    def handle_starttag(self, tag, attrs):
        self.tags.append((tag, dict(attrs)))

    def get(self, name):
        return [attrs for tag, attrs in self.tags if tag == name]


class SiteTests(unittest.TestCase):
    playground_dir: Path | None = None

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix="mathot-site-")
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.base = Path(cls.tmp.name)
        api = cls.base / "generated"
        api.mkdir()
        (api / "index.html").write_text("API", encoding="utf-8")
        cls.out = site.build_site(cls.base / "nested" / "site", api, cls.playground_dir)
        cls.docs = {path: Document(path) for lang in site.LANGUAGES
                    for path in (cls.out / ("tr" if lang == "tr" else "")).glob("*.html")}

    def test_language_pairs_and_metadata(self):
        self.assertEqual(set(site.PAGES["en"]), set(site.PAGES["tr"]))
        for lang, other in (("en", "tr"), ("tr", "en")):
            for key in ("home", *site.PAGES[lang]):
                path = self.out / site.route(lang, key)
                doc = self.docs[path]
                self.assertEqual(doc.get("html")[0]["lang"], lang, path)
                alternates = {a["hreflang"]: (path.parent / a["href"]).resolve()
                              for a in doc.get("link") if a.get("rel") == "alternate"}
                self.assertEqual(alternates[lang], path)
                self.assertEqual(alternates[other], self.out / site.route(other, key))
                switches = [a for a in doc.get("a") if a.get("rel") == "alternate"]
                self.assertEqual(len(switches), 1)
                self.assertEqual(switches[0]["lang"], other)
                self.assertEqual((path.parent / switches[0]["href"]).resolve(), alternates[other])
                self.assertEqual(len([a for a in doc.get("a") if a.get("aria-current") == "page"]), 1)
                self.assertEqual(doc.get("input")[0]["placeholder"], site.TEXT[lang]["search"])

    def test_links_assets_and_fragments(self):
        for path, doc in self.docs.items():
            ids = [a["id"] for _, a in doc.tags if "id" in a]
            self.assertEqual(len(set(ids)), len(ids), path)
            for _, attrs in doc.tags:
                link = attrs.get("href") or attrs.get("src")
                if not link:
                    continue
                parts = urlsplit(link)
                if parts.scheme:
                    self.assertIn(parts.scheme, ("https", "http", "mailto"))
                    continue
                self.assertFalse(parts.path.startswith("/"), (path, link))
                target = (path.parent / unquote(parts.path)).resolve() if parts.path else path
                self.assertTrue(target.is_relative_to(self.out) and target.is_file(), (path, link))
                if parts.fragment and target in self.docs:
                    self.assertIn(unquote(parts.fragment),
                                  {a["id"] for _, a in self.docs[target].tags if "id" in a},
                                  (path, link))

    def test_bookmarks_and_search_indexes(self):
        for name in ("baslangic", "ilk-2d-oyun"):
            legacy = self.docs[self.out / f"{name}.html"]
            self.assertEqual(legacy.get("html")[0]["lang"], "tr")
            self.assertEqual(urlsplit(legacy.get("script")[0]["src"]).path, "tr/search-index.js")
        for lang in site.LANGUAGES:
            folder = (self.out / site.route(lang)).parent
            raw = (folder / "search-index.js").read_text(encoding="utf-8")
            index = json.loads(raw.split(" = ", 1)[1].rstrip(";\n"))
            self.assertEqual([entry["url"] for entry in index],
                             [p.slug + ".html" for p in site.PAGES[lang].values()])
            if lang == "tr":
                self.assertIn("Kopya", (self.out / "tr/baslangic.html").read_text(encoding="utf-8"))
                self.assertIn("GH-20.08", next(x["text"] for x in index if x["url"] == "gelecek.html"))
                self.assertNotIn("No matching pages", raw)

    def test_cached_resources_follow_their_content(self):
        for path, doc in self.docs.items():
            sources = [a["src"] for a in doc.get("script") if "src" in a]
            sources += [a["href"] for a in doc.get("link") if a.get("rel") == "stylesheet"]
            self.assertGreaterEqual(len(sources), 3)
            for source in sources:
                parts = urlsplit(source)
                digest = hashlib.sha256((path.parent / parts.path).read_bytes()).hexdigest()[:12]
                self.assertEqual(parts.query, "v=" + digest, (path, source))

    def test_source_relative_links_and_escaping(self):
        raw = "# Başlık\n\nİlk satır\nve devamı\n\n[link](../apps/studio/README.md#import-an-ldtk-or-tiled-map)"
        html = site.render_markdown(raw, "docs/GETTING_STARTED.md", "getting-started.html")
        self.assertIn('id="başlık"', html)
        self.assertIn("İlk satır ve devamı", html)
        self.assertIn('href="studio.html#import-an-ldtk-or-tiled-map"', html)
        self.assertIn("blob/main/docs/kararlar/005-harita-aktarimi.md",
                      site.render_markdown("[map](kararlar/005-harita-aktarimi.md)"))
        self.assertNotIn("<script>", site.render_markdown("`<script>`"))
        self.assertNotIn("javascript:", site.render_markdown("[test](javascript:alert)"))
        with self.assertRaises(ValueError):
            site.render_markdown("```c\nint main(void) {")
        with self.assertRaises(ValueError):
            site.render_markdown("[bad](../../other.md)")

    def test_staging_no_api_and_preservation(self):
        out = self.base / "standalone"
        site.build_site(out)
        first = (out / "tr/index.html").read_bytes()
        self.assertNotIn(b'api/index.html', first)
        site.build_site(out)
        self.assertEqual(first, (out / "tr/index.html").read_bytes())
        with self.assertRaises(ValueError):
            site.build_site(out, self.base / "missing")
        self.assertEqual(first, (out / "tr/index.html").read_bytes())
        with self.assertRaises(ValueError):
            site.build_site(self.base / "generated/subdir", self.base / "generated")
        other = self.base / "unrelated"
        other.mkdir()
        (other / "keep").write_text("untouched", encoding="utf-8")
        with self.assertRaises(ValueError):
            site.build_site(other)
        self.assertEqual((other / "keep").read_text(encoding="utf-8"), "untouched")


    def test_playground_pages_and_validation(self):
        en_pg = (self.out / "playground.html").read_text(encoding="utf-8")
        tr_pg = (self.out / "tr/oyun-alani.html").read_text(encoding="utf-8")
        self.assertIn('id="pg-root"', en_pg)
        self.assertIn("Script source", en_pg)
        self.assertIn('id="pg-root"', tr_pg)
        self.assertIn("Script kaynak kodu", tr_pg)
        if self.playground_dir is not None:
            self.assertIn("playground-wasm.js?v=", en_pg)
            self.assertIn("../playground-wasm.js?v=", tr_pg)
        out = self.base / "pg-bundle"
        pg = self.base / "pg-mock"
        pg.mkdir()
        (pg / "playground-wasm.js").write_text("var MathotPlaygroundWasm = function(){};\n", encoding="utf-8")
        site.build_site(out, None, pg)
        self.assertTrue((out / "playground-wasm.js").is_file())
        first = (out / "tr/oyun-alani.html").read_bytes()
        self.assertIn(b"../playground-wasm.js?v=", first)
        self.assertIn(b"../playground.js?v=", first)
        bad_pg = self.base / "pg-bad"
        bad_pg.mkdir()
        (bad_pg / "playground-wasm.js").write_text("invalid\n", encoding="utf-8")
        with self.assertRaises(ValueError):
            site.build_site(out, None, bad_pg)
        self.assertEqual(first, (out / "tr/oyun-alani.html").read_bytes())


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--playground-dir":
        SiteTests.playground_dir = Path(sys.argv[2]).resolve()
        del sys.argv[1:3]
    unittest.main()

"""Geçmiş olmadan görev seçimi ve mimari grafiğin gerçek kaynaklarla eşliği."""
from pathlib import Path
import runpy
import unittest

root = Path(__file__).resolve().parents[1]
api = runpy.run_path(str(root / "scripts/gorev.py"))
cases = {
    "architecture": "Player bağımlılık sınırını ayır",
    "c23": "Eski C23 tüketicisini derle",
    "conduct": "İki ajanlı koordinasyon planla",
    "documentation": "Devir belgesini güncelle",
    "editor": "Sahne seçimini geri al",
    "implement": "Atanan düzeltmeyi uygula",
    "memory": "Kapanışta bellek sızıntısı bul",
    "performance": "10000 nesnede kare gecikmesini ölç",
    "review": "Yamayı salt okunur incele",
    "testing": "Yeni regresyon testi yaz",
    "ui-design": "Inspector panelinde ikon hizasını düzelt",
    "verify": "Teslim kabul kanıtını doğrula",
    "vulkan": "Wayland sunum sorununu çöz",
}


# Her görevde ilgili kabul veya yetki koşulunun da yeni oturuma ulaşması gerekir.
expected = dict(zip(cases, (
    "kalite-kontrol.py", "Migration", "yayın izni", "--canli", "editor.studio_scale",
    "commit veya push yapma", "ASan+UBSan", "ortanca", "Salt okunur",
    "--no-tests=error", "960×660", "uzak CI", "Wayland ve X11",
), strict=True))


class Context(unittest.TestCase):
    def test_tasks(self):
        self.assertEqual(set(cases), set(api["TASKS"]))
        for key, text in cases.items():
            with self.subTest(text=text):
                self.assertEqual(api["select"](text)[0], key)
                packet = api["context"](text)
                self.assertIn(expected[key], packet[2])
                self.assertIn("görev izni vermez", packet[0])
                self.assertLessEqual(len(packet), 5)
                _, src, test = api["TASKS"][key]
                for path in (src, test, f".agents/skills/mathot-{key}/SKILL.md"):
                    self.assertTrue((root / path).is_file(), path)
        self.assertFalse(api["context"]("???"))
        self.assertEqual(len(api["context"]("C23 API sahne bellek GPU panel doğrula")), 5)

    def test_graph(self):
        graph = set(api["edges"]())
        self.assertIn(("mathot_player", "mathot_studio_runtime"), graph)
        self.assertIn(("src/editor/scene.c", "src/editor/include/mathot/editor_scene.h"), graph)
        self.assertNotIn(("mathot_player", "apps/studio/panels.c"), graph)


if __name__ == "__main__":
    unittest.main()

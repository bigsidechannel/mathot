"""Kontrollerin hatalı örnekleri gerçekten reddettiğini sınar."""
from pathlib import Path
import runpy
import tempfile
import unittest
import shutil

root = Path(__file__).resolve().parents[1]
checks = runpy.run_path(str(root / 'scripts/kalite-kontrol.py'))


class Quality(unittest.TestCase):
    def test_dependency(self):
        for path, header in [('src/core/test.c', 'SDL3/SDL.h'),
                             ('src/math/a.c', 'mathot/editor_scene.h'),
                             ('include/mathot/a.h', '../../examples/studio/studio.h')]:
            with self.subTest(path=path):
                self.assertTrue(checks['boundaries'](path, f'# include "{header}"'))
        self.assertFalse(checks['boundaries']('src/editor/a.c', '#include <mathot/editor_scene.h>'))

    def test_panel(self):
        self.assertTrue(checks['boundaries']('examples/studio/view.c', 'color = 0xABCDEFu;'))
        self.assertFalse(checks['boundaries']('examples/studio/theme.c', 'color = 0xABCDEFu;'))

    def test_player(self):
        source = (root / 'CMakeLists.txt').read_text(encoding='utf8')
        self.assertFalse(checks['targets'](source))
        for target in ('mathot_player', 'mathot_studio_runtime'):
            self.assertTrue(checks['targets'](source + f'\ntarget_sources({target} PRIVATE examples/studio/panels.c)'))

    def test_missing_skill(self):
        with tempfile.TemporaryDirectory() as tmp:
            clone = Path(tmp).resolve()
            for path in ('docs/MODUL_HARITASI.md', 'AGENTS.md'):
                (clone / path).parent.mkdir(exist_ok=True)
                shutil.copyfile(root / path, clone / path)
            self.assertIn('Eksik beceri mathot-editor', checks['guides'](clone))


if __name__ == '__main__':
    unittest.main()

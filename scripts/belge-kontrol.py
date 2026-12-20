"""Yerel Markdown bağlantılarını ve son sürüm kaydını doğrula."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
errors = []
version = (root / "VERSION").read_text(encoding="utf-8").strip()
log = (root / 'CHANGELOG.md').read_text(encoding='utf-8')
latest = re.search(r'^## ([0-9]\S*) ', log, re.M)
if not latest or latest[1] != version:
    errors.append(f'Son sürüm kaydı {version} ile uyuşmuyor.')
consumer = (root / 'examples/consumer/CMakeLists.txt').read_text(encoding='utf-8')
required = re.findall(r'^set\(required_version\s+(\S+)\)$', consumer, re.M)
if required != [version]:
    errors.append(f'Bağımsız tüketicinin required_version değeri {version} olmalı.')
if len(sys.argv) > 1 and sys.argv[1] != 'v' + version:
    errors.append('Etiket ile proje sürümü uyuşmuyor.')
for page in [*root.glob('*.md'), *root.glob('docs/**/*.md'), *root.glob('src/**/README.md'), *root.glob('include/mathot/**/README.md')]:
    for link in re.findall(r'\]\(([^)]+)\)', page.read_text(encoding='utf-8')):
        target = link.split('#')[0]
        if target and '://' not in target and not (page.parent / target).is_file():
            errors.append(f'{page.name} → {link}')
if errors:
    sys.exit('\n'.join(errors))
print(f'Belge bağlantıları ve sürüm kaydı geçerli: {version}')

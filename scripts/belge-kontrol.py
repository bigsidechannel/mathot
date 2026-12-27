"""Yerel Markdown bağlantılarını ve son sürüm kaydını doğrula."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('tag', nargs='?')
parser.add_argument('--canli', action='store_true', help='Sıradaki işi GitHub üzerinden doğrula')
args = parser.parse_args()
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
if args.tag and args.tag != 'v' + version:
    errors.append('Etiket ile proje sürümü uyuşmuyor.')
patterns = ('.agents/skills/*/SKILL.md', '*.md', 'docs/**/*.md', 'src/**/README.md', 'examples/**/README.md',
            'include/mathot/**/README.md', 'tools/README.md', 'third_party/README.md')
for page in (p for pattern in patterns for p in root.glob(pattern)):
    content = page.read_text(encoding='utf-8')
    for label, number in re.findall(
        r'\[#(\d+)\b[^\]\n]*\]\(https://github\.com/bigsidechannel/mathot/issues/(\d+)\)', content
    ):
        if label != number:
            errors.append(f'{page.name} içinde #{label} bağlantısı #{number} işine gidiyor.')
    for link in re.findall(r'\]\(([^)]+)\)', content):
        target = link.split('#')[0]
        if target and '://' not in target and not (page.parent / target).is_file():
            errors.append(f'{page.name} → {link}')


def issue(number):
    data = subprocess.check_output(
        ['gh', 'api', f'repos/bigsidechannel/mathot/issues/{number}'], timeout=30
    )
    return json.loads(data)


status = (root / 'docs/DURUM.md').read_text(encoding='utf-8')
sections = re.findall(r'^## Sıradaki iş\n(.*?)(?=^## |\Z)', status, re.M | re.S)
first = sections[0].strip().split('\n')[0] if len(sections) == 1 else ''
task = re.match(r'\[#(\d+)\b[^\]]*\]\(https://github\.com/bigsidechannel/mathot/issues/\1\)', first)
if not task and not first.startswith('Beklemede — '):
    errors.append('DURUM.md içinde tek bir sıradaki iş bağlantısı veya bekleme gerekçesi gerekli.')
elif task and args.canli:
    number = task[1]
    try:
        current = issue(number)
        if current['state'] != 'open' or 'pull_request' in current:
            errors.append(f'#{number} açık bir iş kaydı değil.')
        prereq = re.search(r'^## Önkoşul\s*([^\n.]+)', current['body'] or '', re.M)
        for dependency in re.findall(r'#(\d+)', prereq[1] if prereq else ''):
            previous = issue(dependency)
            if previous['state'] != 'closed' or previous['state_reason'] != 'completed':
                errors.append(f'#{number} önkoşulu #{dependency} tamamlanmamış.')
        if not errors:
            print(f'#{number} açık. Yorumları ve kabul kanıtını ayrıca incele.')
    except (OSError, subprocess.SubprocessError, ValueError, KeyError) as exc:
        errors.append(f'GitHub kaydı doğrulanamadı. {exc}')

if errors:
    sys.exit('\n'.join(errors))
print(f'Belge bağlantıları ve sürüm kaydı geçerli: {version}')

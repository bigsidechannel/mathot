"""D18.16: reject Turkish-specific letters in public header comments."""
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
HEADERS = REPO / "include" / "mathot"
COMMENT = re.compile(r"/\*.*?\*/", re.S)
TURKISH = re.compile("[\u015f\u011f\u0131\u00f6\u00fc\u00e7"
                     "\u015e\u011e\u0130\u00d6\u00dc\u00c7]")


def main() -> int:
    failures = []
    for path in sorted(HEADERS.glob("*.h")):
        text = path.read_text(encoding="utf-8")
        for match in COMMENT.finditer(text):
            comment = match.group(0)
            for offset, char in enumerate(comment):
                if TURKISH.match(char):
                    line = text.count("\n", 0, match.start() + offset) + 1
                    failures.append(
                        f"{path.relative_to(REPO)}:{line}: {char!r}")
    if failures:
        print("\n".join(failures))
        return 1
    print("public header comments contain no Turkish-specific letters")
    return 0


if __name__ == "__main__":
    sys.exit(main())

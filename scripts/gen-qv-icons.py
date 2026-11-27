"""Generate QVLauncher's outline icon themes (qv_dark, qv_light) from Lucide icons.

Usage: python scripts/gen-qv-icons.py <dir with lucide svgs + map.txt + LICENSE>
map.txt lines: "<launcher icon name> <lucide icon name>".
Lucide is ISC licensed; its LICENSE is copied next to each theme.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent / "launcher" / "resources"
# stroke colour per theme: qv_dark is drawn on dark surfaces, qv_light on light ones
THEMES = {"qv_dark": ("#C7C7CD", "QVLauncher Outline (Light strokes)"), "qv_light": ("#2C2C32", "QVLauncher Outline (Dark strokes)")}


def main(src: Path) -> None:
    pairs = [line.split() for line in (src / "map.txt").read_text().splitlines() if line.strip()]
    for theme, (color, title) in THEMES.items():
        out = ROOT / theme
        (out / "scalable").mkdir(parents=True, exist_ok=True)
        files = []
        for name, lucide in pairs:
            svg = (src / f"{lucide}.svg").read_text(encoding="utf-8")
            svg = re.sub(r"<!--.*?-->\s*", "", svg, flags=re.S)
            svg = re.sub(r'\s*class="[^"]*"', "", svg)
            svg = svg.replace('stroke="currentColor"', f'stroke="{color}"').replace('stroke-width="2"', 'stroke-width="1.75"')
            (out / "scalable" / f"{name}.svg").write_text(svg, encoding="utf-8")
            files.append(f"scalable/{name}.svg")
        (out / "LICENSE").write_text((src / "LICENSE").read_text(encoding="utf-8"), encoding="utf-8")
        (out / "index.theme").write_text(
            f"[Icon Theme]\nName={title}\nComment=Outline icons based on Lucide (ISC)\nInherits=multimc\nDirectories=scalable\n\n"
            "[scalable]\nSize=48\nType=Scalable\nMinSize=16\nMaxSize=256\n",
            encoding="utf-8",
        )
        entries = "\n".join(f"        <file>{f}</file>" for f in ["index.theme", *files])
        (out / f"{theme}.qrc").write_text(
            f'<!DOCTYPE RCC>\n<RCC version="1.0">\n    <qresource prefix="/icons/{theme}">\n{entries}\n    </qresource>\n</RCC>\n',
            encoding="utf-8",
        )
        print(theme, len(files), "icons")


if __name__ == "__main__":
    main(Path(sys.argv[1]))

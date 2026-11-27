"""Generate the QVLauncher logo (SVG, PNG, ICO, ICNS) from one geometry definition.

Run: uvx --with pillow python program_info/genlogo.py
"""
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).parent
BG, FG = "#0B0B0B", "#F4F4F4"
# All geometry in a 256 unit box: a rounded tile, a ring ("Q") and a chevron tail ("V").
TILE_R = 58
RING_C, RING_R, RING_W = (128, 118), 60, 20
V = [(140, 150), (168, 150), (182, 178), (196, 150), (224, 150), (196, 210), (168, 210)]

SVG = f"""<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
  <rect width="256" height="256" rx="{TILE_R}" fill="{BG}"/>
  <circle cx="{RING_C[0]}" cy="{RING_C[1]}" r="{RING_R}" fill="none" stroke="{FG}" stroke-width="{RING_W}"/>
  <polygon points="{' '.join(f'{x},{y}' for x, y in V)}" fill="{BG}" stroke="{BG}" stroke-width="16" stroke-linejoin="round"/>
  <polygon points="{' '.join(f'{x},{y}' for x, y in V)}" fill="{FG}"/>
</svg>
"""


def render(size: int) -> Image.Image:
    s = 8 * size / 256  # supersample, then downscale for clean edges
    big = round(256 * s)
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, big - 1, big - 1), radius=TILE_R * s, fill=BG)
    cx, cy = RING_C
    outer, inner = RING_R + RING_W / 2, RING_R - RING_W / 2
    d.ellipse([(cx - outer) * s, (cy - outer) * s, (cx + outer) * s, (cy + outer) * s], fill=FG)
    d.ellipse([(cx - inner) * s, (cy - inner) * s, (cx + inner) * s, (cy + inner) * s], fill=BG)
    pts = [(x * s, y * s) for x, y in V]
    d.line(pts + [pts[0]], fill=BG, width=round(16 * s), joint="curve")  # gap between ring and tail
    d.polygon(pts, fill=FG)
    return img.resize((size, size), Image.LANCZOS)


if __name__ == "__main__":
    (HERE / "org.qvlauncher.QVLauncher.svg").write_text(SVG, encoding="utf-8")
    render(256).save(HERE / "org.qvlauncher.QVLauncher_256.png")
    render(256).save(HERE / "qvlauncher.ico", sizes=[(n, n) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)])
    render(1024).save(HERE / "qvlauncher.icns")
    print("logo written")

#!/usr/bin/env python3
"""Generate the Strata Engine brand SVGs (original CLL artwork) and optionally
rasterise them with PySide6 QtSvg.

    LD_LIBRARY_PATH=/tmp/egl-root/usr/lib/x86_64-linux-gnu QT_QPA_PLATFORM=offscreen \
        python3 Scripts/generate_branding.py [--raster]

Wordmark letters are drawn as stroked geometric paths so rendering does not
depend on installed fonts.
"""
import os, sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Resources", "Branding")

DARK, PANEL, BORDER = "#202124", "#292B30", "#41444B"
ORANGE, COPPER, SAND, TEXT, STEEL = "#E87942", "#B8683C", "#CDBFA6", "#E6E6E6", "#5A5E66"

# --- glyphs on a 10x14 grid; each glyph is a list of polylines ---------------
G = {
 "S": [[(10,0),(0,0),(0,7),(10,7),(10,14),(0,14)]],
 "T": [[(0,0),(10,0)],[(5,0),(5,14)]],
 "R": [[(0,14),(0,0),(10,0),(10,7),(0,7)],[(4,7),(10,14)]],
 "A": [[(0,14),(5,0),(10,14)],[(2,9.5),(8,9.5)]],
 "E": [[(10,0),(0,0),(0,14),(10,14)],[(0,7),(8,7)]],
 "N": [[(0,14),(0,0),(10,14),(10,0)]],
 "G": [[(10,0),(0,0),(0,14),(10,14),(10,7),(5,7)]],
 "I": [[(5,0),(5,14)]],
 "B": [[(0,0),(9,0),(9,7),(0,7)],[(0,7),(10,7),(10,14),(0,14)],[(0,0),(0,14)]],
 "Y": [[(0,0),(5,7),(10,0)],[(5,7),(5,14)]],
 "C": [[(10,0),(0,0),(0,14),(10,14)]],
 "O": [[(0,0),(10,0),(10,14),(0,14),(0,0)]],
 "L": [[(0,0),(0,14),(10,14)]],
 "K": [[(0,0),(0,14)],[(10,0),(0,8)],[(3,6),(10,14)]],
}

def text_paths(s, x, y, h, color, weight=0.17, track=0.42):
    """Return SVG for text s, cap height h, top-left at (x,y). Returns (svg, width)."""
    k = h / 14.0
    sw = h * weight
    cursor, parts = x, []
    for ch in s:
        if ch == " ":
            cursor += 6 * k + track * 10 * k
            continue
        for pl in G[ch]:
            pts = " ".join(f"{cursor + px*k:.2f},{y + py*k:.2f}" for px, py in pl)
            parts.append(f'<polyline points="{pts}"/>')
        cursor += 10 * k + track * 10 * k
    width = cursor - x - track * 10 * k
    svg = (f'<g fill="none" stroke="{color}" stroke-width="{sw:.2f}" '
           f'stroke-linecap="butt" stroke-linejoin="miter" stroke-miterlimit="1.5">' + "".join(parts) + "</g>")
    return svg, width


def faulted_bands(x0, x1, ys, h, fault_top, fault_bot, y_top, y_bot, slip, fills, cls=None):
    """Bands as explicit polygons split by a slanted fault; left block slips down.
    No clipPath so every SVG renderer agrees."""
    def fx(y):
        return fault_top + (fault_bot - fault_top) * (y - y_top) / (y_bot - y_top)
    out = []
    for y, c in zip(ys, fills):
        a, b = y, y + h
        attr = f'class="{cls}"' if cls else f'fill="{c}"'
        out.append(f'<polygon {attr} points="{fx(a):.2f},{a} {x1},{a} {x1},{b} {fx(b):.2f},{b}"/>')
        out.append(f'<polygon {attr} points="{x0},{a+slip} {fx(a):.2f},{a+slip} {fx(b):.2f},{b+slip} {x0},{b+slip}"/>')
    return "".join(out)

# --- the mark (64x64 design grid) --------------------------------------------
# Four cut strata slabs, displaced by a diagonal fault: the left block has
# slipped down relative to the right block. Orange is limited to one band.
def mark_body(cols, uid="m"):
    return faulted_bands(8, 56, (12, 23, 34, 45), 8, 36, 30, 12, 53, 4, cols)

def mark_tile(uid="m"):
    return (f'<rect x="1" y="1" width="62" height="62" rx="9" fill="{DARK}" stroke="{BORDER}" stroke-width="2"/>'
            + mark_body((SAND, COPPER, ORANGE, STEEL), uid))

def svg(w, h, inner, title, extra=""):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
            f'role="img"{extra}>\n<title>{title}</title>\n{inner}\n</svg>\n')

def write(name, content):
    with open(os.path.join(OUT, name), "w") as f:
        f.write(content)

def main():
    os.makedirs(OUT, exist_ok=True)
    write("strata-mark.svg", svg(64, 64, mark_tile("m"), "Strata Engine mark"))

    # horizontal: dark plate, mark, wordmark, optional byline
    W, H = 540, 96
    t1, w1 = text_paths("STRATA ENGINE", 104, 26, 30, TEXT, 0.16, 0.38)
    t2, w2 = text_paths("BY CANYON LAKE LABS", 104, 68, 9, ORANGE, 0.2, 0.55)
    inner = (f'<rect x="0.5" y="0.5" width="{W-1}" height="{H-1}" rx="12" fill="{DARK}" stroke="{BORDER}"/>'
             f'<g transform="translate(16,16) scale(1.0)">{mark_tile("h")}</g>' + t1 + t2)
    write("strata-logo-horizontal.svg", svg(W, H, inner, "Strata Engine by Canyon Lake Labs"))

    # mono: single ink, light/dark safe via prefers-color-scheme
    style = ('<style>.i{fill:#202124}.s{stroke:#202124}'
             '@media (prefers-color-scheme:dark){.i{fill:#E6E6E6}.s{stroke:#E6E6E6}}</style>')
    mm = faulted_bands(8, 56, (12, 23, 34, 45), 8, 36, 30, 12, 53, 4, [None]*4, cls="i")
    tm, _ = text_paths("STRATA ENGINE", 84, 17, 30, "#202124", 0.16, 0.38)
    tm = tm.replace('stroke="#202124"', 'class="s" stroke="#202124"')
    mono = (f'<svg xmlns="http://www.w3.org/2000/svg" width="480" height="64" viewBox="0 0 480 64" role="img">\n'
            f'<title>Strata Engine (single colour)</title>\n{style}\n'
            f'{mm}{tm}\n</svg>\n')
    write("strata-logo-mono.svg", mono)

    # banner 1280x320
    BW, BH = 1280, 320
    lines = faulted_bands(0, BW, (236, 256, 276, 296), 12, 900, 860, 0, BH, 8,
                          [SAND, COPPER, ORANGE, STEEL])
    lines = f'<g opacity=".4">{lines}</g>'
    tb1, _ = text_paths("STRATA ENGINE", 300, 102, 64, TEXT, 0.15, 0.36)
    tb2, _ = text_paths("BY CANYON LAKE LABS", 302, 196, 14, ORANGE, 0.2, 0.55)
    grid = "".join(f'<line x1="{x}" y1="0" x2="{x}" y2="{BH}" stroke="{BORDER}" stroke-width="1" opacity=".35"/>'
                   for x in range(40, BW, 80))
    inner = (f'<rect width="{BW}" height="{BH}" fill="{DARK}"/>'
             f'<rect y="0" width="{BW}" height="{BH}" fill="{PANEL}" opacity=".0"/>{grid}{lines}'
             f'<g transform="translate(96,76) scale(2.5)">{mark_tile("b")}</g>' + tb1 + tb2 +
             f'<rect x="0.5" y="0.5" width="{BW-1}" height="{BH-1}" fill="none" stroke="{BORDER}"/>')
    write("strata-banner.svg", svg(BW, BH, inner, "Strata Engine, by Canyon Lake Labs"))

    if "--raster" in sys.argv:
        from PySide6.QtGui import QGuiApplication, QImage, QPainter
        from PySide6.QtSvg import QSvgRenderer
        app = QGuiApplication([])
        r = QSvgRenderer(os.path.join(OUT, "strata-mark.svg"))
        for name, n in (("strata-mark-512.png", 512), ("strata-mark-128.png", 128), ("strata-icon-32.png", 32)):
            img = QImage(n, n, QImage.Format_ARGB32); img.fill(0)
            p = QPainter(img); p.setRenderHint(QPainter.Antialiasing); r.render(p); p.end()
            assert img.save(os.path.join(OUT, name)), name

if __name__ == "__main__":
    main()

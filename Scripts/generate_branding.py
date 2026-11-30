#!/usr/bin/env python3
"""Generate the Strata Engine brand SVGs (original CLL artwork) and optionally
rasterise them with PySide6 QtSvg.

    LD_LIBRARY_PATH=/tmp/egl-root/usr/lib/x86_64-linux-gnu QT_QPA_PLATFORM=offscreen \
        python3 Scripts/generate_branding.py [--raster]

The wordmark is set in Liberation Sans Bold (SIL OFL 1.1, metric-compatible with
Arial). Glyph outlines are stored in Scripts/branding_glyphs.json so the SVGs
render identically without any installed font. To rebuild that file from a font:

    python3 Scripts/generate_branding.py --extract-glyphs /path/to/LiberationSans-Bold.ttf
"""
import json, os, sys, math

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Resources", "Branding")
GLYPHS = os.path.join(HERE, "branding_glyphs.json")

DARK = "#202124"
RED, BLUE, OFFWHITE = "#E5484D", "#2F6FED", "#E6E6E6"

# --- the mark (64x64 design grid) ---------------------------------------------
# Two flat triangular strata wedges: red above, blue below, with a clean gap.
TRIANGLES = [
    ((20, 5), (58, 5), (20, 22)),
    ((6, 42), (44, 42), (44, 25)),
]
MARK_COLORS = (RED, BLUE)
MARK_CANVAS = 84
MARK_SCALE = 1.28
MARK_ROTATE = 15.0
MARK_SHIFT = 8.0
MARK_GAP = 2.8

def _mark_points(idx, pts):
    a = math.radians(MARK_ROTATE)
    ca, sa = math.cos(a), math.sin(a)
    out = []
    for x, y in pts:
        x0 = 32 + (x - 32) * MARK_SCALE
        y0 = 32 + (y - 32) * MARK_SCALE
        xr = 32 + (x0 - 32) * ca - (y0 - 32) * sa
        yr = 32 + (x0 - 32) * sa + (y0 - 32) * ca
        out.append((xr + MARK_SHIFT, yr + MARK_SHIFT + (MARK_GAP if idx == 0 else -MARK_GAP)))
    return out

def mark_shapes(colors=MARK_COLORS, cls=None, dx=0, dy=0, s=1.0):
    out = []
    for idx, (pts, c) in enumerate(zip(TRIANGLES, colors)):
        a = f'class="{cls}"' if cls else f'fill="{c}"'
        coords = " ".join(f"{(x*s+dx):g},{(y*s+dy):g}" for x, y in _mark_points(idx, pts))
        out.append(f'<polygon {a} points="{coords}"/>')
    return "".join(out)

# --- glyph outlines ------------------------------------------------------------
def extract_glyphs(font_path):
    from PySide6.QtGui import QGuiApplication, QFont, QFontDatabase, QFontMetricsF, QPainterPath
    app = QGuiApplication([])
    fid = QFontDatabase.addApplicationFont(font_path)
    assert fid >= 0, "cannot load font"
    fam = QFontDatabase.applicationFontFamilies(fid)[0]
    f = QFont(fam); f.setPixelSize(1000); f.setBold(True)
    fm = QFontMetricsF(f)
    data = {}
    for ch in "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz":
        p = QPainterPath(); p.addText(0, 0, f, ch)
        cmds, i = [], 0
        while i < p.elementCount():
            e = p.elementAt(i)
            if e.type == QPainterPath.MoveToElement: cmds.append(["M", round(e.x, 1), round(e.y, 1)])
            elif e.type == QPainterPath.LineToElement: cmds.append(["L", round(e.x, 1), round(e.y, 1)])
            elif e.type == QPainterPath.CurveToElement:
                a, b = p.elementAt(i + 1), p.elementAt(i + 2)
                cmds.append(["C", round(e.x, 1), round(e.y, 1), round(a.x, 1), round(a.y, 1), round(b.x, 1), round(b.y, 1)])
                i += 2
            i += 1
        data[ch] = {"adv": round(fm.horizontalAdvance(ch), 1), "cmds": cmds}
    data[" "] = {"adv": round(fm.horizontalAdvance(" "), 1), "cmds": []}
    data["_capheight"] = round(fm.capHeight(), 1)
    with open(GLYPHS, "w") as fh:
        json.dump(data, fh, separators=(",", ":"))
    print("wrote", GLYPHS)

_G = None
def glyphs():
    global _G
    if _G is None:
        with open(GLYPHS) as fh:
            _G = json.load(fh)
    return _G

def _n(v):
    return f"{v:.2f}".rstrip("0").rstrip(".")

def text_width(s, cap, track=0.0):
    """Width of s with cap height `cap` and tracking in em (no trailing track)."""
    g = glyphs(); k = cap / g["_capheight"]  # scale from 1000-unit em
    return sum(g[c]["adv"] for c in s) * k + track * (cap / g["_capheight"]) * 1000 * (len(s) - 1)

def text_path(s, x, baseline, cap, track=0.0, fill=None, cls=None):
    """Return an SVG <path> for s; left edge at x, baseline at `baseline`."""
    g = glyphs(); k = cap / g["_capheight"]; cur = x; d = []
    for c in s:
        for cmd in g[c]["cmds"]:
            v = cmd[1:]
            pts = " ".join(f"{_n(cur + v[i]*k)} {_n(baseline + v[i+1]*k)}" for i in range(0, len(v), 2))
            d.append(cmd[0] + pts)
        cur += g[c]["adv"] * k + track * 1000 * k
    # close each subpath: Qt outlines are closed contours
    path = "".join(d).replace("M", "Z M")[2:] + "Z"
    a = f'class="{cls}"' if cls else f'fill="{fill}"'
    return f'<path {a} d="{path}"/>'

# --- layouts -------------------------------------------------------------------
# Lockup on the mark's 64-unit grid: STRATA cap top aligns with the top triangle,
# ENGINE baseline with the bottom triangle.
STRATA_CAP, ENGINE_CAP, ENGINE_TRACK, TEXT_X = 33, 14, 0.16, 94

def lockup(dx, dy, s, c_main=OFFWHITE, c_sub=OFFWHITE, colors=MARK_COLORS, cls_main=None, cls_sub=None, cls_mark=None):
    w_strata = text_width("STRATA", STRATA_CAP, 0.02)
    w_engine = text_width("ENGINE", ENGINE_CAP, ENGINE_TRACK)
    track_e = ENGINE_TRACK
    parts = [mark_shapes(colors, cls_mark, dx, dy, s)]
    # transform text coordinates through a group so path data stays on the 64 grid
    t = (f'<g transform="translate({_n(dx)} {_n(dy)}) scale({_n(s)})">'
         + text_path("STRATA", TEXT_X, 6 + STRATA_CAP, STRATA_CAP, 0.02, c_main, cls_main)
         + text_path("ENGINE", TEXT_X, 58, ENGINE_CAP, track_e, c_sub, cls_sub) + "</g>")
    return parts[0] + t, TEXT_X + max(w_strata, w_engine)

def svg(w, h, inner, title, extra=""):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
            f'role="img">\n<title>{title}</title>\n{extra}{inner}\n</svg>\n')

def write(name, content):
    with open(os.path.join(OUT, name), "w") as f:
        f.write(content)

def main():
    os.makedirs(OUT, exist_ok=True)
    write("strata-mark.svg", svg(MARK_CANVAS, MARK_CANVAS, mark_shapes(), "Strata Engine mark"))

    body, w = lockup(0, 0, 1.0)
    W = int(w + 0.999)
    write("strata-logo-horizontal.svg", svg(W, MARK_CANVAS, body, "Strata Engine"))

    style = ('<style>.i{fill:#202124}@media (prefers-color-scheme:dark){.i{fill:#E6E6E6}}</style>\n')
    body, _ = lockup(0, 0, 1.0, cls_main="i", cls_sub="i", cls_mark="i")
    write("strata-logo-mono.svg", svg(W, MARK_CANVAS, body, "Strata Engine (single colour)", style))

    # banner 1280x320: logo at 2.5x, centred; byline below, left-aligned with the mark
    BW, BH, S = 1280, 320, 2.5
    lw = w * S
    x0, y0 = (BW - lw) / 2, 60
    body, _ = lockup(x0, y0, S)
    by = text_path("by Canyon Lake Labs", x0 + TEXT_X * S, y0 + 64 * S + 40, 16, 0.06, "#9AA0A8")
    write("strata-banner.svg", svg(BW, BH, f'<rect width="{BW}" height="{BH}" fill="{DARK}"/>{body}{by}',
                                   "Strata Engine, by Canyon Lake Labs"))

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
    if "--extract-glyphs" in sys.argv:
        extract_glyphs(sys.argv[sys.argv.index("--extract-glyphs") + 1])
    else:
        main()

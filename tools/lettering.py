"""Draw Mist's panel type. Only needed when changing the supplied TTF.

Run with uv run --with fonttools==4.69.1 --with shapely==2.2.0 tools/lettering.py
The normal build uses the finished font and Pillow.
"""
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.basePen import BasePen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path
from fontTools import agl
from shapely import LineString, union_all
from shapely.geometry.polygon import orient

# Centrelines on a 100-unit cap grid. The bowl flattens gently at the poles.
bowl = "M40 0 C10 0 0 12 0 50 S10 100 40 100 S80 88 80 50 S70 0 40 0 Z"
roundel = "M33 26 C10 26 0 36 0 63 S10 100 33 100 S66 90 66 63 S56 26 33 26 Z"
paths = {
    'A': "M0 100 L33 9 Q40 -9 47 9 L80 100 M20 66 H66",
    'B': "M0 100 V0 H42 Q68 0 68 24 Q68 48 41 48 H1 M41 48 Q73 48 73 74 Q73 100 46 100 H0",
    'C': "M71 2 Q63 0 42 0 C12 0 0 12 0 50 S12 100 42 100 Q63 100 72 98",
    'D': "M0 100 V0 H35 C68 0 78 14 78 50 S68 100 35 100 Z",
    'E': "M66 0 H32 Q0 0 0 32 V68 Q0 100 32 100 H66 M1 49 H56",
    'F': "M0 100 V30 Q0 0 30 0 H66 M2 49 H54",
    'G': "M73 2 Q60 0 43 0 C12 0 0 12 0 50 S12 100 43 100 H60 Q77 100 77 83 V55 H46",
    'H': "M0 0 V100 M0 49 H74 M74 0 V100",
    'I': "M0 0 V100",
    'J': "M0 97 Q13 100 26 100 Q60 100 60 66 V0",
    'K': "M0 0 V100 M70 0 L17 48 H0 M22 45 L73 100",
    'L': "M0 0 V72 Q0 100 28 100 H62",
    'M': "M0 100 V7 Q0 -6 8 5 L43 60 Q47 67 51 60 L86 5 Q94 -6 94 7 V100",
    'N': "M0 100 V8 Q0 -6 9 6 L67 94 Q76 106 76 92 V0",
    'O': bowl,
    'P': "M0 100 V0 H39 Q72 0 72 31 Q72 62 39 62 H2",
    'Q': bowl + " M50 71 L85 106",
    'R': "M0 100 V0 H40 Q72 0 72 29 Q72 58 40 58 H2 M38 58 L75 100",
    'S': "M66 2 Q57 0 33 0 Q1 0 1 24 C1 62 70 33 70 74 Q70 100 34 100 Q10 100 0 98",
    'T': "M0 0 H76 M38 0 V100",
    'U': "M0 0 V61 Q0 100 38 100 Q76 100 76 61 V0",
    'V': "M0 0 L33 91 Q40 109 47 91 L80 0",
    'W': "M0 0 L20 93 Q24 108 30 93 L55 18 Q57 12 59 18 L84 93 Q90 108 94 93 L114 0",
    'X': "M0 0 L74 100 M73 0 L0 100",
    'Y': "M0 0 L39 56 V100 M39 56 L78 0",
    'Z': "M0 0 H66 Q75 0 68 9 L3 91 Q-4 100 5 100 H72",
    '0': "M34 0 C7 0 0 11 0 50 S7 100 34 100 S68 89 68 50 S61 0 34 0 Z",
    '1': "M0 19 L24 2 Q29 -2 29 5 V100",
    '2': "M2 4 Q17 0 36 0 Q67 0 67 25 C67 59 0 45 0 91 V100 H68",
    '3': "M1 2 Q14 0 34 0 Q65 0 65 24 Q65 48 35 48 H19 M36 48 Q69 48 69 74 Q69 100 34 100 Q15 100 0 98",
    '4': "M44 0 L2 62 Q-3 70 6 70 H79 M61 35 V100",
    '5': "M65 0 H4 V43 Q17 41 34 41 Q69 41 69 70 Q69 100 34 100 Q18 100 0 97",
    '6': "M60 0 H41 Q0 0 0 51 V65 Q0 100 34 100 Q69 100 69 70 Q69 42 36 42 Q12 42 0 56",
    '7': "M0 0 H65 Q72 0 68 9 L22 100",
    '8': "M34 48 Q4 48 4 24 Q4 0 34 0 Q64 0 64 24 Q64 48 34 48 Q0 48 0 74 Q0 100 34 100 Q68 100 68 74 Q68 48 34 48 Z",
    '9': "M9 100 H28 Q69 100 69 49 V35 Q69 0 35 0 Q0 0 0 30 Q0 58 33 58 Q57 58 69 44",
    'a': roundel + " M66 26 V100",
    'b': roundel + " M0 -3 V100",
    'c': "M56 28 Q46 26 33 26 Q0 26 0 63 Q0 100 33 100 Q46 100 56 98",
    'd': roundel + " M66 -3 V100",
    'e': "M1 61 H58 Q65 61 65 55 Q65 26 33 26 Q0 26 0 63 Q0 100 35 100 Q51 100 61 98",
    'f': "M13 100 V25 Q13 -3 40 -3 H48 M0 31 H42",
    'g': roundel + " M66 26 V102 Q66 133 32 133 Q18 133 7 131",
    'h': "M0 -3 V100 M0 54 Q4 26 33 26 Q64 26 64 57 V100",
    'i': "M0 26 V100 M0 -4 V-1",
    'j': "M20 26 V108 Q20 133 0 133 M20 -4 V-1",
    'k': "M0 -3 V100 M57 26 L15 61 H1 M17 60 L59 100",
    'l': "M0 -3 V82 Q0 100 15 100",
    'm': "M0 26 V100 M0 50 Q4 26 27 26 Q54 26 54 54 V100 M54 53 Q56 26 81 26 Q108 26 108 54 V100",
    'n': "M0 26 V100 M0 54 Q4 26 33 26 Q64 26 64 57 V100",
    'o': roundel,
    'p': roundel + " M0 26 V133",
    'q': roundel + " M66 26 V133",
    'r': "M0 26 V100 M0 59 Q0 26 39 26 H44",
    's': "M54 27 Q43 26 28 26 Q1 26 1 44 C1 74 58 51 58 81 Q58 100 29 100 Q11 100 0 98",
    't': "M14 5 V75 Q14 100 40 100 H47 M0 29 H43",
    'u': "M0 26 V69 Q0 100 31 100 Q60 100 64 72 M64 26 V100",
    'v': "M0 26 L28 93 Q34 107 40 93 L68 26",
    'w': "M0 26 L19 94 Q22 106 27 94 L50 35 L73 94 Q78 106 81 94 L100 26",
    'x': "M0 26 L63 100 M63 26 L0 100",
    'y': "M0 26 L32 98 M66 26 L27 116 Q17 136 1 132",
    'z': "M0 26 H60 L0 100 H60",
    '.': "M0 97 V100", ',': "M4 97 L0 115", ':': "M0 34 V37 M0 94 V97",
    ';': "M5 34 V37 M5 94 L0 113", '!': "M0 0 V64 M0 97 V100",
    '?': "M0 6 Q12 0 29 0 Q58 0 58 22 C58 48 27 44 27 65 M27 97 V100",
    '#': "M26 5 L12 98 M62 5 L48 98 M4 37 H74 M0 66 H70",
    '%': "M4 100 L75 0 M16 0 Q0 0 0 18 Q0 36 16 36 Q32 36 32 18 Q32 0 16 0 Z M63 64 Q47 64 47 82 Q47 100 63 100 Q79 100 79 82 Q79 64 63 64 Z",
    '&': "M83 100 L20 40 Q-6 0 34 0 C65 0 59 31 33 42 Q0 57 0 75 Q0 100 32 100 Q76 100 76 53",
    '(': "M21 -9 Q0 6 0 55 Q0 103 21 119", ')': "M0 -9 Q21 6 21 55 Q21 103 0 119",
    '[': "M22 -8 H0 V116 H22", ']': "M0 -8 H22 V116 H0",
    "'": "M4 0 L0 20", '"': "M0 0 V20 M30 0 V20", '*': "M22 0 V49 M0 12 L44 37 M0 37 L44 12",
    '/': "M0 109 L47 -7", '\\': "M47 109 L0 -7", '-': "M0 60 H43",
    '+': "M0 55 H62 M31 24 V86", '=': "M0 39 H58 M0 71 H58",
    '<': "M48 21 L0 55 L48 89", '>': "M0 21 L48 55 L0 89",
    '^': "M0 32 L25 0 L50 32", '_': "M0 115 H68", '|': "M0 -10 V120",
    '$': "M59 9 Q49 7 30 7 Q1 7 1 28 C1 59 62 39 62 70 Q62 92 30 92 Q10 92 0 90 M31 -9 V108",
    '@': "M77 103 Q67 110 50 110 Q0 110 0 54 Q0 0 54 0 Q109 0 109 52 C109 92 77 92 77 68 V32 M77 55 Q77 32 54 32 Q31 32 31 55 Q31 79 54 79 Q77 79 77 55",
    '{': "M30 -9 Q9 -9 12 22 Q14 53 0 53 Q14 53 12 84 Q9 116 30 116",
    '}': "M0 -9 Q21 -9 18 22 Q16 53 30 53 Q16 53 18 84 Q21 116 0 116",
    '~': "M0 60 C20 30 42 81 62 51", chr(96): "M0 -6 L12 6",
}


class StrokePen(BasePen):
    def __init__(self):
        super().__init__()
        self.strokes = []

    def _moveTo(self, p):
        self.strokes.append([p])

    def _lineTo(self, p):
        self.strokes[-1].append(p)

    def _curveToOne(self, p1, p2, p3):
        p0 = self.strokes[-1][-1]
        for i in range(1, 17):
            t = i / 16
            u = 1 - t
            self._lineTo(tuple(u**3*a + 3*t*u*u*b + 3*t*t*u*c + t**3*d
                               for a, b, c, d in zip(p0, p1, p2, p3)))


def draw(c):
    pen = TTGlyphPen(None)
    if c in (' ', '.notdef'):
        return pen.glyph(), (315, 0)
    centre = StrokePen()
    parse_path(paths[c], centre)
    weight = 8.3 if c not in '%#@$&' else 7.0
    shape = union_all([LineString(p).buffer(weight, quad_segs=6) for p in centre.strokes])
    left, _, right, _ = shape.bounds
    bearing = 7.5 if c not in "ilI1" else 11
    for poly in getattr(shape, 'geoms', [shape]):
        poly = orient(poly.simplify(.20), sign=1)
        for contour in [poly.exterior, *poly.interiors]:
            pts = [(round(6*(x-left+bearing)), round(6*(107.5-y))) for x,y in contour.coords[:-1]]
            pen.moveTo(pts[0])
            for pt in pts[1:]:
                pen.lineTo(pt)
            pen.closePath()
    return pen.glyph(), (round(6*(right-left+2*bearing)), 6*bearing)


if __name__ == "__main__":
    builder = FontBuilder(1000, isTTF=True)
    builder.font.recalcTimestamp = False
    builder.font["head"].created = builder.font["head"].modified = 3800000000
    cmap = {n: agl.UV2AGL[n] for n in range(32, 127)}
    glyphs = {'.notdef': draw('.notdef'), **{name: draw(chr(n)) for n, name in cmap.items()}}
    builder.setupGlyphOrder(list(glyphs))
    builder.setupCharacterMap(cmap)
    builder.setupGlyf({name: g[0] for name, g in glyphs.items()})
    builder.setupHorizontalMetrics({name: g[1] for name, g in glyphs.items()})
    builder.setupHorizontalHeader(ascent=800, descent=-250)
    builder.setupNameTable(dict(familyName="Mist Current", styleName="Regular",
                                fullName="Mist Current Regular", psName="MistCurrent-Regular",
                                uniqueFontIdentifier="Mist Current Regular 1.0",
                                version="Version 1.0", copyright="Copyright 2026 hdslave"))
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-250, usWinAscent=800, usWinDescent=250,
                     sxHeight=534, sCapHeight=690)
    builder.setupPost()
    builder.setupMaxp()
    builder.save(Path(__file__).resolve().parents[1]/'assets'/'MistCurrent-Regular.ttf')

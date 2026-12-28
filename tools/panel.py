"""Compile Mist's artwork and gel control surfaces at native panel resolution."""
import json
from math import hypot
from PIL import Image


def emit(f, name, image):
    w, h = image.size
    f.write(f'constexpr uint32_t {name}[{h}][{w}] = {{\n')
    for y in range(h):
        row = (image.getpixel((x, y)) for x in range(w))
        f.write('{' + ','.join(f'0x{a:02x}{r:02x}{g:02x}{b:02x}' for r, g, b, a in row) + '},\n')
    f.write('};\n')


def mix(c, d, k):
    k = max(0, min(1, k))
    return tuple(round(a + (b-a)*k) for a,b in zip(c,d))


def button(w, h, lit=False, tab=False):
    """Dark glass or mint gel, with the reflections confined to the bevel."""
    # Tabs always sit on solid ink, so bake their corners for direct row copies.
    ink = (9, 6, 39)
    image = Image.new('RGBA', (w, h), (*ink, 255) if tab else (0, 0, 0, 0))
    radius = min(h*.33, 14) if not tab else 11
    base = (111, 255, 235) if lit else ((19, 21, 62) if tab else (7, 10, 41))
    for j in range(h):
        for i in range(w):
            u, v = (i+.5)*2/w-1, (j+.5)*2/h-1
            edge = radius - hypot(max(0, (abs(u)-1)*w/2+radius), max(0, (abs(v)-1)*h/2+radius))
            if edge < -.5:
                continue
            # The left shoulder catches lilac light, the opposite edge catches blue.
            t = .5 + .27*u + .31*v
            rim = mix((192, 146, 255), (56, 224, 252), t)
            c = mix(base, (14, 139, 218) if lit else (63, 56, 138), .30*v*v+.08*u*u)
            c = mix(c, (213, 240, 255), max(0, -v-.47)*.32)
            c = mix(c, rim, (.98-v*v)*max(0, 1-edge/4)*.49)
            # Narrow arcs leave a matte window across the centre for the label.
            sheen = max(0, 1-abs(v+.79-.14*u*u)*10)
            c = mix(c, (235, 248, 255), sheen*(.18-.15*u))
            glow = mix((142, 99, 240), (77, 250, 251), .52+.55*u)
            c = mix(c, glow, max(0, 1-abs(v-.87+.19*u*u)*11)*(.24+.11*u))
            if lit:
                c = mix(c, (33, 159, 232), max(0, v-.52)*.65)
                c = mix(c, (248, 255, 255), max(0, -v-.52)*.81)
                rim = mix((235, 255, 255), (11, 174, 220), t)
            else:
                rim = mix((30, 17, 83), rim, .30+.22*abs(u-v))
            c = mix(c, rim, 1-abs(edge-.8))
            c = mix(c, (251, 255, 255), max(0, 1-abs(edge-1.8)) * max(0, -u-v-.91))
            c = mix(c, (11, 4, 47), (.66-edge)*.9)
            a = min(1, edge+.5)
            if tab:
                c, a = mix(ink, c, a), 1
            image.putpixel((i, j), (*c, round(255*a)))
    return image


def lane(live=False, disabled=False):
    """One complete step channel, including the three recessed level slots."""
    image = Image.new('RGB', (42, 193))
    for y in range(193):
        for x in range(42):
            u = abs(x-20.5)/21
            c = mix((7, 5, 35), (38, 35, 90), max(0, 1-y/160)**2)
            if live and y:
                c = mix(c, (169, 29, 132), (1-.84*y/193)*(.6+.4*u**4))
            if y == 0:
                c = (120, 113, 194)
            for k in (33.5, 77.5, 121.5):
                edge = 5-hypot(max(0, abs(x-20.5)-11), max(0, abs(y-k)-13))
                if edge <= -1.5:
                    continue
                c = mix(c, (7, 4, 33) if y < k else (65, 60, 122), edge+1.5)
                well = (20, 19, 49) if disabled else (34, 36, 74)
                c = mix(c, well, edge+.5)
            image.putpixel((x,y), c)
    return image.convert('RGBA')


def segment(live):
    """Small rounded level with matching end caps at every gate width."""
    h = 36
    image = Image.new('RGBA', (32, h))
    for y in range(h):
        for x in range(32):
            edge = 4-hypot(max(0, abs(x-15.5)-12), max(0, abs(y-(h-1)/2)-(h/2-4)))
            a, b = ((255, 186, 237), (238, 55, 171)) if live else ((117, 255, 236), (17, 160, 220))
            c = mix(a, b, y/(h-1))
            c = mix(c, (255, 255, 255), .58 if y == 1 else .22 if y == 2 else 0)
            c = mix(c, a, .65 if y == h-2 else .19 if y == h-3 else 0)
            c = mix((34, 36, 74), c, edge+.5)
            image.putpixel((x,y), (*c, 255))
    return image


def touch_wave(root, f):
    """Bake only the two moving crests, including normals and iridescent light."""
    f.write('struct Glint { int8_t x, y, dx, dy; uint32_t colour; };\n')
    f.write('constexpr Glint wave[] = {\n')
    offsets, bounds, frames = [0], [], []
    # The smaller moving tip shares its expanding radius with the two
    # sides of the wake. Only the tip needs a complete ring.
    taps = 14
    wake = (11, 16, 20, 23, 26, 29, 31, 33, 34)
    for phase in range(1, taps + len(wake) + 1):
        moving = phase > taps
        age = phase - taps - 1
        if moving:
            t = age/len(wake)
            radius = wake[age]
            fade = (1-t)**1.5
        else:
            t = phase/15
            radius = 6 + 51*(1-(1-t)**1.65)
            fade = (1-t*t)**1.7
        points, extent = [], 0
        for j in range(-50, 51):
            for i in range(-60, 61):
                y = j/.83
                r = hypot(i, y)
                if r < 1:
                    continue
                # A sloping rim faces the blue light. A second, finer ring
                # follows behind it, separating from the first as it travels.
                d = r-radius
                trail = d + 5+8*t
                if abs(d) > (5.5 if moving else 2.3) and abs(trail)>1.5:
                    continue
                nx, ny = i/r, y/r
                highlight = (.74*nx+.67*ny)**4
                if moving:
                    front = max(0, 1-abs(d)*.76)
                    echo = max(0, 1-abs(d+4.5))*(.31+.32*highlight) if age < 4 else 0
                    trough = max(0, 1-abs(d+1.05)*1.35)*.38 if age < 4 else 0
                else:
                    front = max(0, 1-abs(d)*.69)
                    echo = max(0, 1-abs(trail))*min(.62,t*2.7)
                    trough = max(0, 1-abs(d+1.35))*.46
                light = max(front, echo)*(.55+.51*highlight)
                dark = trough > light
                amount = round(238*fade*max(light, trough))
                if amount < 6:
                    continue
                c = mix((86, 227, 255), (217, 135, 255), .5+.5*nx)
                c = (14, 15, 72) if dark else mix(c, (246, 255, 255), highlight)
                # A one-pixel offset bends reflections at the leading edge.
                strength = (1 if dark else -1) if (t < .62 and front > .12 and not echo) else 0
                dx, dy = round(nx*strength), round(ny*strength)
                f.write('{%d,%d,%d,%d,0x%02x%02x%02x%02x},' % (i,j,dx,dy,amount,*c))
                points.extend((i,j,dx,dy,amount,*c))
                extent = max(extent, abs(i), abs(j))
            f.write('\n')
        frames.append(points)
        offsets.append(offsets[-1]+len(points)//8)
        bounds.append(extent)
    # The offline player consumes the same points as the native screen.
    (root/'build'/'wave.json').write_text(json.dumps(dict(taps=taps, wake=wake, frames=frames), separators=(',',':')))
    f.write('};\nconstexpr int offsets[] = {' + ','.join(map(str, offsets)) + '};\n')
    f.write('constexpr int taps = %d;\n' % taps)
    f.write('constexpr int wake[] = {' + ','.join(map(str, wake)) + '};\n')
    f.write('constexpr int radii[] = {' + ','.join(map(str, bounds)) + '};\n')


def glass(root, f):
    """The dark pane behind a picture, and the coverage of its rounded corners."""
    with Image.open(root/'assets'/'pool.png') as src:
        pool = src.convert('RGBA').resize((780,244), Image.Resampling.LANCZOS)
    pane = Image.new('RGBA', (780,187))
    for y in range(187):
        dark = .80 + .09*min(1, y/70)
        for x in range(780):
            c = mix(pool.getpixel((x,y+53))[:3], (9, 6, 39), dark)
            pane.putpixel((x,y), (*mix(c, (120, 110, 214), .10*max(0, 1-y/46)**2), 255))
    emit(f, 'glass', pane)
    pane.save(root/'build'/'glass.png')  # Same background under the interactive guide's traces.
    f.write('struct Shoulder { int edge, outside; };\nconstexpr Shoulder shoulder[11][11] = {\n')
    for y in range(11):
        f.write('{')
        for x in range(11):
            r = hypot(10.5-x, 10.5-y)
            edge = max(0, 1-abs(r-10)) if max(x, y) < 11 else 0
            f.write('{%d,%d},' % (round(210*edge), round(256*max(0, min(1, r-10)))))
        f.write('},\n')
    f.write('};\n')


def generate(root, f):
    f.write('namespace mist::art {\n')
    for name, file, size in [('pool','pool.png',(780,244)), ('title','mist.png',(136,48)),
                             ('bead','gel.png',(31,31)), ('pearl','gel.png',(19,19))]:
        with Image.open(root/'assets'/file) as src:
            emit(f, name, src.convert('RGBA').resize(size, Image.Resampling.LANCZOS))
    for key, w, h in [('step',38,42), ('pad',91,92), ('tab',63,38), ('patch',185,54),
                      ('mode',100,44), ('layout',120,88), ('wide',120,40), ('small',60,40),
                      ('choice',124,43), ('third',124,60), ('half',61,43), ('tall',40,60), ('cell',40,35)]:
        emit(f, key, button(w, h, tab=key=='tab'))
        emit(f, key+'On', button(w, h, lit=True, tab=key=='tab'))
    emit(f, 'status', button(140,40))
    glass(root, f)
    emit(f, 'lane', lane())
    emit(f, 'playing', lane(live=True))
    emit(f, 'inactive', lane(disabled=True))
    emit(f, 'level', segment(False))
    emit(f, 'current', segment(True))

    touch_wave(root, f)

    f.write('}\n')

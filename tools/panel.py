"""Compile Mist's artwork and gel control surfaces at native panel resolution."""
import json
from math import cos, hypot, radians, sin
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


def crest(x, y, radii, aspect):
    """An elliptical ripple with a shadow, a narrow crest and a fading wake."""
    r = hypot(x * aspect, y)
    if not r:
        return (0, 0, 0, 0)
    light = .48 + .46 * cos(5*x*aspect/r + .22*r + y/r)
    tint = mix((133, 113, 255), (105, 248, 255), .5 + .5*sin(.21*r + x*.04))
    for size, strength in radii:
        distance = r - size
        if abs(distance) > 2.8:
            continue
        glint = max(0, 1-abs(distance-.3)*.85)
        shadow = max(0, 1-abs(distance+1.1)*.72)
        c = mix(tint, (238, 247, 255), light*.54) if glint > shadow else (8, 5, 44)
        return (*c, round(255*strength * (.29+.71*light) * max(glint, shadow)))
    return (0, 0, 0, 0)


def ripples():
    """Reflection under a dial. The face and its pointer remain clear."""
    tile = Image.new('RGBA', (130, 40))
    for y in range(40):
        for x in range(130):
            r,g,b,a = crest(x-64.5, y-18, [(8,.66), (13,.63), (19,.33)], .35)
            fade = min(1, y/5, (39-y)/5, x/14, (129-x)/14)
            tile.putpixel((x,y), (r,g,b,round(a*fade)))
    return tile


def field(reverse):
    """A single recessed readout. Leave the centre quiet under both lines of type."""
    image = Image.new('RGB', (130, 54))
    for j in range(54):
        for i in range(130):
            u = abs(i-64.5)/65
            top = max(0, 1-j/39)
            c = mix((7, 7, 36), (43, 37, 101), top**2)
            c = mix(c, (35, 59, 122), u**5 * (.13+.19*top))
            x = 129-i if reverse else i
            f = crest(x+.5, j-23, [(6,.21), (12,.20), (18,.18), (25,.12)], .23)
            c = mix(c, f, f[3]/255 * (1-x/130)**1.35)
            if i in (0, 129):
                c = mix(c, (104, 99, 171) if i == 0 else (4, 4, 22), .85*max(0, 1-((j-25)/23)**2))
            image.putpixel((i, j), c)
    return image.convert('RGBA')


def lane(live=False, disabled=False):
    """One complete step channel, including the three recessed level slots."""
    image = Image.new('RGB', (42, 118))
    for y in range(118):
        for x in range(42):
            u = abs(x-20.5)/21
            c = mix((7, 5, 35), (38, 35, 90), max(0, 1-y/94)**2)
            if live and y:
                c = mix(c, (169, 29, 132), (1-.84*y/118)*(.6+.4*u**4))
            if y == 0:
                c = (120, 113, 194)
            for k in (23, 46, 69):
                edge = 5-hypot(max(0, abs(x-20.5)-11), max(0, abs(y-k)-3.5))
                if edge <= -1.5:
                    continue
                c = mix(c, (7, 4, 33) if y < k else (65, 60, 122), edge+1.5)
                well = (20, 19, 49) if disabled else (34, 36, 74)
                c = mix(c, well, edge+.5)
            image.putpixel((x,y), c)
    return image.convert('RGBA')


def segment(live):
    """Small rounded level with matching end caps at every gate width."""
    image = Image.new('RGBA', (32, 17))
    for y in range(17):
        for x in range(32):
            edge = 4-hypot(max(0, abs(x-15.5)-12), max(0, abs(y-8)-4.5))
            a, b = ((255, 186, 237), (238, 55, 171)) if live else ((117, 255, 236), (17, 160, 220))
            c = mix(a, b, y/16)
            c = mix(c, (255, 255, 255), .58 if y == 1 else .22 if y == 2 else 0)
            c = mix(c, a, .65 if y == 15 else .19 if y == 14 else 0)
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


def generate(root, f):
    f.write('namespace riptide::art {\n')
    for name, file, size in [('pool','pool.png',(780,190)), ('title','mist.png',(176,62)),
                             ('drop','gel.png',(78,78)), ('arrow','gel.png',(44,44)),
                             ('pearl','gel.png',(19,19))]:
        with Image.open(root/'assets'/file) as src:
            emit(f, name, src.convert('RGBA').resize(size, Image.Resampling.LANCZOS))
    for key, w, h in [('step',38,31), ('pad',91,54), ('tab',63,38), ('patch',185,63)]:
        emit(f, key, button(w, h, tab=key=='tab'))
        emit(f, key+'On', button(w, h, lit=True, tab=key=='tab'))
    emit(f, 'readout', button(196,46))
    emit(f, 'status', button(106,48))
    emit(f, 'fieldLeft', field(True))
    emit(f, 'fieldRight', field(False))
    emit(f, 'ripples', ripples())
    emit(f, 'lane', lane())
    emit(f, 'playing', lane(live=True))
    emit(f, 'inactive', lane(disabled=True))
    emit(f, 'level', segment(False))
    emit(f, 'current', segment(True))

    touch_wave(root, f)

    # Translucent annulus beneath the dial markings.
    ring = Image.new('RGBA',(104,104))
    for j in range(104):
        for i in range(104):
            r = hypot(i-51.5,j-51.5)
            a = round(233 * min(1, max(0, 51-r)))
            ring.putpixel((i,j),(8,6,48,a))
    emit(f, 'ring', ring)
    # Fixed mark positions keep trigonometry out of display updates.
    f.write('struct Point {int x, y;};\nconstexpr Point positions[] = {\n')
    for i in range(121):
        a = radians(-144+288*i/120)
        f.write('{%d,%d},' % (round(1024*sin(a)), round(-1024*cos(a))))
    f.write('};\n}\n')

# The pictures the interface needs beyond the ones in Asset Production: a strip
# of masking tape to write names on, the map without the strips painted on it,
# the backpack with its pockets empty, what was in them, and the zombie's head. Normal Python with numpy, no window:
# python Scripts/interface/make_textures.py
import os, struct, zlib
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.join(HERE, '..', '..')
SOURCE = os.path.join(PROJECT, '..', 'Asset Production', 'Interface', 'Interface')
OUT = os.path.join(PROJECT, 'Saved', 'Automation', 'InterfaceTextures')

def read(path):
    data = open(path, 'rb').read(); at = 8; body = b''
    while at < len(data):
        size, kind = struct.unpack('>I4s', data[at:at + 8]); chunk = data[at + 8:at + 8 + size]; at += size + 12
        if kind == b'IHDR': w, h, depth, colour, _, _, interlace = struct.unpack('>IIBBBBB', chunk)
        if kind == b'IDAT': body += chunk
    channels = {0: 1, 2: 3, 4: 2, 6: 4}[colour]
    if depth != 8 or interlace: raise SystemExit('cannot read ' + path)
    raw = np.frombuffer(zlib.decompress(body), np.uint8).reshape(h, w * channels + 1)
    out = np.zeros((h, w * channels), np.uint8); up = np.zeros(w * channels, np.uint8)
    for y in range(h):
        kind, line = raw[y, 0], raw[y, 1:].copy()
        if kind == 2: line = line + up
        elif kind == 1:
            for c in range(channels): line[c::channels] = np.cumsum(line[c::channels], dtype=np.uint8)
        elif kind in (3, 4):
            line = line.astype(int).tolist(); above = up.astype(int).tolist()
            for x in range(len(line)):
                a = line[x - channels] if x >= channels else 0; b = above[x]
                if kind == 3: guess = (a + b) // 2
                else:
                    c = above[x - channels] if x >= channels else 0; p = a + b - c
                    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                    guess = a if pa <= pb and pa <= pc else b if pb <= pc else c
                line[x] = (line[x] + guess) & 255
            line = np.array(line, np.uint8)
        out[y] = up = line
    return out.reshape(h, w, channels)[:, :, :3].astype(float) / 255

def write(name, image):
    os.makedirs(OUT, exist_ok=True)
    a = (np.clip(image, 0, 1) * 255 + .5).astype(np.uint8); h, w, c = a.shape
    raw = b''.join(b'\0' + a[y].tobytes() for y in range(h))
    def chunk(kind, body): return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    with open(os.path.join(OUT, name + '.png'), 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, {3: 2, 4: 6}[c], 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
    print(name, w, h)

def smooth(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

# --- The tape and the map under it ---
city = read(os.path.join(SOURCE, 'fundos', 'mapa.png'))
strip = city[118:184, 1014:1184]
light = strip.mean(axis=2)
write('Tape', np.dstack([strip * 1.1, smooth(.16, .26, light)]))

# --- The dawn board: the shadow across its paper is lifted, or nothing written there can be read ---
dawn = read(os.path.join(SOURCE, 'fundos', 'quadro_amanhecer.png'))
H, W = dawn.shape[:2]; k = W / 1280
yy, xx = np.mgrid[0:H, 0:W] / k
def side(ax, ay, bx, by): return ((bx - ax) * (yy - ay) - (by - ay) * (xx - ax)) / np.hypot(bx - ax, by - ay)
paper = np.minimum.reduce([side(958, 82, 1211, 91), side(1211, 91, 1200, 424), side(1200, 424, 946, 415), side(946, 415, 958, 82)])
paper = smooth(.5, 2.5, paper) * smooth(.0, 6, np.hypot(xx - 1070, yy - 105) - 24)
dim = dawn.mean(axis=2)
for axis in (0, 1):
    kernel = np.hanning(int(18 * k) | 1); dim = np.apply_along_axis(lambda r: np.convolve(np.pad(r, len(kernel) // 2, mode='edge'), kernel / kernel.sum(), 'valid'), axis, dim)
lift = np.clip(.36 / np.maximum(dim, .02), 1, 5) ** .8
warm = np.array([1.12, 1.0, .82])
lit_paper = dawn * lift[..., None] * (1 + (warm - 1) * smooth(1.3, 2.5, lift)[..., None])
write('Dawn', dawn * (1 - paper[..., None]) + lit_paper * paper[..., None])

def patch(x, y, w, h, dx, dy, edge=10):
    yy, xx = np.mgrid[0:h, 0:w]
    a = np.minimum.reduce([smooth(0, edge, xx), smooth(0, edge, w - 1 - xx), smooth(0, edge, yy), smooth(0, edge, h - 1 - yy)])[..., None]
    city[y:y + h, x:x + w] = city[y:y + h, x:x + w] * (1 - a) + clean[y + dy:y + dy + h, x + dx:x + dx + w] * a
clean = city.copy()
patch(236, 198, 186, 82, -176, -76)
patch(628, 292, 162, 80, 14, -200)
for y in (114, 198, 282): patch(996, y, 214, 72, 0, 40 - y if y == 114 else 34 - y)
write('Map', city)

# --- The backpack: the empty pockets of the second row, in place of the first ---
bag = read(os.path.join(SOURCE, 'fundos', 'mochila.png'))
full = bag.copy()
def blur(a, n):
    for axis in (0, 1):
        a = sum(np.roll(a, k, axis) for k in range(-n, n + 1)) / (2 * n + 1)
    return a
for x, w, dx in ((72, 246, 0), (330, 246, 0), (586, 250, -256)):
    y, h, edge = 68, 276, 8
    yy, xx = np.mgrid[0:h, 0:w]
    a = np.minimum.reduce([smooth(0, edge, xx), smooth(0, edge, w - 1 - xx), smooth(0, edge, yy), smooth(0, edge, h - 1 - yy)])[..., None]
    bag[y:y + h, x:x + w] = bag[y:y + h, x:x + w] * (1 - a) + full[y + 276:y + 276 + h, x + dx:x + dx + w] * a
write('Backpack', bag)
# What differs from the empty pocket, inside a line drawn around each thing.
def inside(points, w, h):
    yy, xx = np.mgrid[0:h, 0:w]; hit = np.zeros((h, w), bool); n = len(points)
    for i in range(n):
        (ax, ay), (bx, by) = points[i], points[(i + 1) % n]
        if ay != by: hit ^= ((yy < ay) != (yy < by)) & (xx < (bx - ax) * (yy - ay) / (by - ay) + ax)
    return hit.astype(float)
for name, x, y, w, h, line_ in (
    ('Item_Crowbar', 100, 80, 220, 240, [(16, 214), (16, 232), (44, 232), (72, 205), (176, 66), (176, 52), (202, 52), (204, 20), (188, 8), (160, 10), (140, 28), (126, 62), (30, 192)]),
    ('Item_Bottle', 370, 92, 160, 250, [(12, 30), (22, 16), (66, 8), (80, 16), (128, 150), (142, 196), (148, 224), (142, 250), (112, 250), (106, 208), (80, 190), (44, 140), (12, 60)]),
    ('Item_Bait', 600, 92, 232, 222, [(6, 46), (166, 8), (190, 24), (212, 164), (214, 184), (54, 218), (44, 206)])):
    a = blur(np.abs(full[y:y + h, x:x + w] - bag[y:y + h, x:x + w]).max(axis=2), 1)
    solid = blur(inside(line_, w, h), 2)
    core = {'Item_Bait': [(14, 48), (166, 12), (204, 166), (54, 204)], 'Item_Bottle': [(22, 40), (74, 20), (112, 110), (126, 176), (106, 188), (92, 172), (50, 106)],
            'Item_Crowbar': [(34, 206), (150, 48), (166, 24), (186, 22), (196, 40), (184, 34), (168, 38), (156, 62), (48, 210)]}[name]
    a = a + inside(core, w, h)
    write(name, np.dstack([full[y:y + h, x:x + w], np.clip(smooth(.03, .10, a), 0, 1) * solid]))

# --- Two things nobody drew: each a height, lit from the upper left ---
def lit(name, w, h, parts):
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    rng = np.random.default_rng(7); rough = blur(rng.random((h, w)), 2); rough = (rough - rough.mean()) / rough.std()
    rgb = np.zeros((h, w, 3)); alpha = np.zeros((h, w))
    for shape, colour, wear in parts:
        d, z = shape(xx, yy)                                  # distance outside, height inside
        gy, gx = np.gradient(z); light = np.clip(.62 + (gx + gy) * .55, .18, 1.35)[..., None]
        streak = blur(rng.random((h, w)), 1); streak = (streak - streak.mean()) / streak.std()
        c = np.array(colour)[None, None] * light * (1 + wear * (.6 * rough + .5 * streak))[..., None]
        a = 1 - smooth(-1.2, .6, d)
        rgb = rgb * (1 - a[..., None]) + np.clip(c, 0, 1) * a[..., None]; alpha = np.maximum(alpha, a)
    shade = np.roll(np.roll(blur(alpha, 5), 7, 0), 7, 1) * .6
    out = np.maximum(alpha, shade); write(name, np.dstack([rgb * (alpha / np.maximum(out, 1e-6))[..., None], out]))
def bar(ax, ay, bx, by, r0, r1=None, flat=.0):
    r1 = r0 if r1 is None else r1
    def f(x, y):
        l2 = (bx - ax) ** 2 + (by - ay) ** 2; t = np.clip(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / l2, 0, 1)
        d = np.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay)); r = r0 + (r1 - r0) * t
        return d - r, np.sqrt(np.clip(r ** 2 - np.minimum(d, r) ** 2, 0, None)) * (1 - flat)
    return f
def disc(cx, cy, rx, ry, height):
    def f(x, y):
        q = np.hypot((x - cx) / rx, (y - cy) / ry); return (q - 1) * min(rx, ry), height * np.sqrt(np.clip(1 - np.minimum(q, 1) ** 2.6, 0, None))
    return f
lit('Item_Hammer', 220, 240, [
    (bar(38, 208, 138, 66, 10, 8), (.33, .19, .09), .16),
    (bar(38, 208, 74, 157, 11.5, 11), (.10, .09, .08), .10),
    (bar(92, 38, 158, 84, 15, 15, .2), (.34, .33, .31), .12),
    (bar(160, 85, 178, 98, 19, 19, .3), (.42, .41, .38), .12),
    (bar(90, 36, 52, 26, 13, 4), (.33, .32, .30), .12)])
lit('Item_Brick', 220, 200, [
    (bar(56, 142, 158, 66, 44, 20, .15), (.33, .13, .08), .22),
    (bar(66, 122, 142, 65, 17, 6), (.27, .10, .06), .16)])
lit('Item_Canteen', 220, 240, [
    (bar(96, 34, 104, 58, 14), (.16, .16, .15), .10),
    (disc(108, 142, 82, 84, 46), (.30, .32, .19), .10),
    (disc(108, 142, 58, 60, 14), (.34, .36, .22), .12),
    (bar(92, 24, 98, 38, 19, 19, .3), (.13, .13, .12), .08)])

# --- The head: a pen drawing, as an alpha ---
N = 256
yy, xx = (np.mgrid[0:N, 0:N] + .5) / N
ink = np.zeros((N, N))
def line(points, thick=.02):
    global ink
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        t = np.clip(((xx - ax) * (bx - ax) + (yy - ay) * (by - ay)) / max((bx - ax) ** 2 + (by - ay) ** 2, 1e-9), 0, 1)
        d = np.hypot(xx - ax - t * (bx - ax), yy - ay - t * (by - ay)); ink = np.maximum(ink, 1 - smooth(thick * .7, thick * 1.2, d))
def ring(cx, cy, rx, ry, a0=0, a1=360, wobble=.0, thick=.02):
    t = np.radians(np.linspace(a0, a1, 40)); r = 1 + wobble * np.sin(t * 5 + 1)
    line(list(zip(cx + np.cos(t) * rx * r, cy + np.sin(t) * ry * r)), thick)
ring(.5, .43, .29, .27, 150, 390, .03)                       # skull
line([(.25, .56), (.29, .66), (.35, .70), (.36, .86), (.50, .91), (.64, .86), (.65, .70), (.71, .66), (.75, .56)])
ring(.39, .47, .075, .07, wobble=.06); ring(.62, .48, .065, .075, wobble=.06)
for cx, cy in ((.39, .47), (.62, .48)): ring(cx, cy, .014, .014, thick=.022)
line([(.50, .56), (.47, .63), (.53, .63)], .016)
line([(.38, .73), (.62, .73)], .016); line([(.39, .82), (.61, .82)], .016)
for x in (.43, .48, .53, .58): line([(x, .73), (x + .004, .82)], .013)
for x, y, dx, dy in ((.30, .24, -.06, -.10), (.38, .18, -.03, -.12), (.47, .155, -.005, -.13), (.56, .16, .03, -.12), (.65, .20, .05, -.11), (.72, .28, .08, -.08)): line([(x, y), (x + dx, y + dy)], .016)
line([(.60, .22), (.66, .30), (.63, .35)], .013); line([(.25, .38), (.32, .36)], .012)
write('Head', np.dstack([np.ones((N, N, 3)), ink]))


# The pictures the interface needs beyond the ones in Asset Production: a strip
# of masking tape to write names on, the map without the strips painted on it,
# and the zombie's head. Normal Python with numpy, no window:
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

def patch(x, y, w, h, dx, dy, edge=10):
    yy, xx = np.mgrid[0:h, 0:w]
    a = np.minimum.reduce([smooth(0, edge, xx), smooth(0, edge, w - 1 - xx), smooth(0, edge, yy), smooth(0, edge, h - 1 - yy)])[..., None]
    city[y:y + h, x:x + w] = city[y:y + h, x:x + w] * (1 - a) + clean[y + dy:y + dy + h, x + dx:x + dx + w] * a
clean = city.copy()
patch(236, 198, 186, 82, -176, -76)
patch(628, 292, 162, 80, 14, -200)
for y in (114, 198, 282): patch(996, y, 214, 72, 0, 40 - y if y == 114 else 34 - y)
write('Map', city)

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

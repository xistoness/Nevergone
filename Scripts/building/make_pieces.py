# Pieces of the building kit that are made here and not in Asset Production:
# what is broken (glass, the hole in a wall, the hole in a roof), the rubble
# under it and the key of a locked room. Same names, pivots, slots and
# collision as the ones they stand for; import_kit.py takes these instead.
# And what Asset Production has none of: flower beds, and what tells the way
# out from the other doors.
# Everything is said in Unreal's axes and in cm, and turned over on the way out.
# Run: blender --background --python Scripts/building/make_pieces.py -- <output folder>
import math, os, random, sys
import bmesh, bpy
from mathutils import Matrix, Vector
from mathutils.geometry import tessellate_polygon
OUT = os.path.abspath(sys.argv[sys.argv.index('--') + 1])
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
H, W = 300, 9


class Body:
    """Triangles with a slot each, in Unreal's axes; `own` keeps a UV that is not to scale."""
    def __init__(self, *slots): self.slots, self.v, self.f = slots, [], []
    def add(self, points, faces, slot, uv=None):
        n = len(self.v); self.v += [tuple(p) for p in points]
        for k, f in enumerate(faces): self.f.append(([n + i for i in f], slot, uv[k] if uv else None))
    def prism(self, rings, slots, axis=0, uv=None):
        """Rings of as many points, one after the other: closed at both ends. slots: first end, last end, sides."""
        at = lambda p, h: (h, p[0], p[1]) if axis == 0 else (p[0], p[1], h)
        n = len(rings[0][1]); pts = [at(p, h) for h, ring in rings for p in ring]; middle = Vector((0, 0, 0))
        for r in range(len(rings) - 1): self.add(pts, [(r * n + k, r * n + (k + 1) % n, (r + 1) * n + (k + 1) % n, (r + 1) * n + k) for k in range(n)], slots[2])
        for end, slot in ((0, slots[0]), (len(rings) - 1, slots[1])):
            ring = rings[end][1]; tris = tessellate_polygon([[Vector((p[0], p[1], 0)) for p in ring]]); self.add([at(p, rings[end][0]) for p in ring], tris, slot)
    def holed(self, outer, hole_a, hole_b, a, b, slots, axis=0, rings=()):
        """A slab from a to b with a hole in it, that need not be the same on both sides. slots: side a, side b, edges."""
        at = lambda p, h: (h, p[0], p[1]) if axis == 0 else (p[0], p[1], h)
        for ring, h, slot in ((hole_a, a, slots[0]), (hole_b, b, slots[1])):
            flat = [Vector((p[0], p[1], 0)) for p in outer], [Vector((p[0], p[1], 0)) for p in ring]; self.add([at(p, h) for p in list(outer) + list(ring)], tessellate_polygon(list(flat)), slot)
        n = len(outer); self.add([at(p, a) for p in outer] + [at(p, b) for p in outer], [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], slots[2])
        layers = [(a, hole_a)] + list(rings) + [(b, hole_b)]
        for (h0, r0), (h1, r1) in zip(layers, layers[1:]): n = len(r0); self.add([at(p, h0) for p in r0] + [at(p, h1) for p in r1], [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], slots[2])
    def lump(self, middle, size, slot, q, turn=None, rough=.28, uv=None):
        """A box with its corners knocked about: a stone, or a brick with rough=0."""
        M = Matrix.Translation(Vector(middle)) @ (turn or (Matrix.Rotation(q.uniform(0, 6.3), 4, 'Z') @ Matrix.Rotation(q.uniform(-.5, .5), 4, 'X') @ Matrix.Rotation(q.uniform(-.4, .4), 4, 'Y')))
        c = [M @ Vector([s * d / 2 * (1 - q.uniform(0, rough)) for s, d in zip(k, size)]) for k in ((-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1), (-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1))]
        self.add(c, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], slot, uv)
        return c
    def rod(self, path, r, slot, n=6):
        P = [Vector(p) for p in path]; pts = []
        for k, p in enumerate(P):
            d = (P[min(k + 1, len(P) - 1)] - P[max(k - 1, 0)]).normalized(); a = d.cross(Vector((0, 0, 1)) if abs(d.z) < .9 else Vector((1, 0, 0))).normalized(); b = d.cross(a)
            pts += [p + (a * math.cos(t) + b * math.sin(t)) * r for t in (2 * math.pi * i / n for i in range(n))]
        m = len(P); self.add(pts, [(k * n + i, k * n + (i + 1) % n, (k + 1) * n + (i + 1) % n, (k + 1) * n + i) for k in range(m - 1) for i in range(n)] + [tuple(range(n)), tuple((m - 1) * n + i for i in range(n))], slot)


def export(name, body, boxes=()):
    # Unreal's Y is the file's, the other way.
    turn = lambda p: Vector((p[0], -p[1], p[2])) * .01
    bm = bmesh.new(); keys = bm.faces.layers.int.new('own'); vs = [bm.verts.new(turn(p)) for p in body.v]; kept = []
    for idx, slot, uv in body.f:
        try: f = bm.faces.new([vs[i] for i in idx])
        except ValueError: continue
        f.material_index = slot
        if uv: kept.append(uv); f[keys] = len(kept)
    # Each solid on its own: its faces look away from it.
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6); bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    layer = bm.loops.layers.uv.new('UVMap')
    for f in bm.faces:
        n = f.normal; a = (abs(n.x), abs(n.y), abs(n.z)); k = a.index(max(a)); f.smooth = False; mine = kept[f[keys] - 1] if f[keys] else None
        for i, l in enumerate(f.loops):
            c = l.vert.co; l[layer].uv = mine[i % len(mine)] if mine else [t / 3 for t in (((-c.y if n.x > 0 else c.y), c.z) if k == 0 else ((c.x if n.y < 0 else -c.x), c.z) if k == 1 else (c.x, c.y))]
    bm.faces.layers.int.remove(keys)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); ob = bpy.data.objects.new('SM_' + name, me); bpy.context.scene.collection.objects.link(ob)
    for s in body.slots: me.materials.append(bpy.data.materials.get('M_' + s) or bpy.data.materials.new('M_' + s))
    all_ = [ob]
    for i, (x0, x1, y0, y1, z0, z1) in enumerate(boxes):
        b = bmesh.new(); c = [b.verts.new(turn(p)) for p in ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))]
        for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)): b.faces.new([c[j] for j in f])
        bmesh.ops.recalc_face_normals(b, faces=b.faces); m = bpy.data.meshes.new('u'); b.to_mesh(m); b.free(); u = bpy.data.objects.new('UCX_SM_%s_%02d' % (name, i), m); bpy.context.scene.collection.objects.link(u); u.parent = ob; all_.append(u)
    bpy.ops.object.select_all(action='DESELECT')
    for o in all_: o.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'SM_%s.fbx' % name), use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', use_tspace=True, add_leaf_bones=False, bake_anim=False)
    print('MADE', name, len(me.polygons), 'faces')


# --- Glass: straight cracks from where it was hit, and what the frame still holds ---
def split(poly, p, d):
    """A convex polygon cut by the line through p along d."""
    n = (-d[1], d[0]); side = [(q[0] - p[0]) * n[0] + (q[1] - p[1]) * n[1] for q in poly]; out = ([], [])
    for k, q in enumerate(poly):
        a, b = side[k], side[(k + 1) % len(poly)]; r = poly[(k + 1) % len(poly)]
        if a >= 0: out[0].append(q)
        if a <= 0: out[1].append(q)
        if a * b < 0: t = a / (a - b); m = (q[0] + (r[0] - q[0]) * t, q[1] + (r[1] - q[1]) * t); out[0].append(m); out[1].append(m)
    return [o for o in out if len(o) > 2 and area(o) > .6]
def area(o): return abs(sum(o[k][0] * o[(k + 1) % len(o)][1] - o[(k + 1) % len(o)][0] * o[k][1] for k in range(len(o)))) / 2
def centre(o): return sum(p[0] for p in o) / len(o), sum(p[1] for p in o) / len(o)
def pane(body, y0, y1, z0, z1, seed, lost, turn=None, thick=.35):
    q = random.Random(seed); w, h = y1 - y0, z1 - z0; hit = (y0 + w * q.uniform(.3, .7), z0 + h * q.uniform(.35, .7)); parts = [[(y0, z0), (y1, z0), (y1, z1), (y0, z1)]]
    # A few cracks right through, never evenly, and none quite in the same point.
    angle = q.uniform(0, 3.1)
    for k in range(q.randint(5, 7)):
        angle += q.uniform(.16, .95); p = hit[0] + q.uniform(-.05, .05) * w, hit[1] + q.uniform(-.05, .05) * h; parts = [s for o in parts for s in split(o, p, (math.cos(angle), math.sin(angle)))]
    # And across them, at whatever distance each part gave way.
    reach = max(w, h); far = lambda o: math.hypot((centre(o)[0] - hit[0]) / w, (centre(o)[1] - hit[1]) / h); out = []
    for o in parts:
        a = math.atan2(centre(o)[1] - hit[1], centre(o)[0] - hit[0]); pieces = [o]; r = 0
        for _ in range(q.randint(1, 3)):
            r += q.uniform(.10, .34) * reach; t = a + math.pi / 2 + q.uniform(-.75, .75); p = hit[0] + math.cos(a) * r, hit[1] + math.sin(a) * r; pieces = [s for x in pieces for s in split(x, p, (math.cos(t), math.sin(t)))]
        out += pieces
    edge = lambda o: any(abs(p[0] - y0) < .01 or abs(p[0] - y1) < .01 or abs(p[1] - z0) < .01 or abs(p[1] - z1) < .01 for p in o)
    # Nothing hangs in the air: from the hit outwards until enough of it is gone, but for what sits at the foot of the frame.
    low = lambda o: .16 if min(p[1] for p in o) < z0 + .01 else 0; out.sort(key=lambda o: far(o) + low(o) + q.uniform(-.10, .10)); gone = 0; stay = []
    for o in out:
        if gone < lost * w * h or not edge(o) or area(o) < 9: gone += area(o)
        else: stay.append(o)
    at = lambda x, p: turn @ Vector((x, p[0], p[1])) if turn else Vector((x, p[0], p[1]))
    for o in stay:
        c = centre(o); s = [(c[0] + (p[0] - c[0]) * (1 - .10 / max(1, math.hypot(p[0] - c[0], p[1] - c[1]))), c[1] + (p[1] - c[1]) * (1 - .10 / max(1, math.hypot(p[0] - c[0], p[1] - c[1])))) for p in o]; lean = q.uniform(-.5, .5); n = len(s)
        pts = [at(x + lean * (1 - min(1, abs(p[1] - c[1]) / h)) * .3, p) for x in (-thick, thick) for p in s]; body.add(pts, [tuple(range(n)), tuple(range(n, 2 * n))] + [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], 0)
    return q
def whole(body, y0, y1, z0, z1, x=.3): body.prism([(-x, [(y0, z0), (y1, z0), (y1, z1), (y0, z1)]), (x, [(y0, z0), (y1, z0), (y1, z1), (y0, z1)])], (0, 0, 0))
def shards(body, q, count, y, z, deep):
    """What fell on the sill, flat."""
    for _ in range(count):
        c = q.choice((-1, 1)) * q.uniform(*deep), q.uniform(-y, y); r = q.uniform(2, 6.5); a = sorted(q.uniform(0, 6.28) for _ in range(q.randint(3, 4)))
        if min((a[(k + 1) % len(a)] - a[k]) % 6.283 for k in range(len(a))) < .5: continue
        ring = [(c[0] + math.cos(t) * r * q.uniform(.6, 1) * .7, c[1] + math.sin(t) * r) for t in a]; body.prism([(z, ring), (z + .35, ring)], (0, 0, 0), axis=2)

g = Body('Glass')
for k, (a, b, c, d) in enumerate([(a, b, c, d) for a, b in ((-52.2, -2.8), (2.8, 52.2)) for c, d in ((6.8, 70.2), (73.4, 101.2))]):
    if k == 3: whole(g, a, b, c, d)
    else: pane(g, a, b, c, d, 311 + k, (.62, .55, .86)[k])
shards(g, random.Random(5), 9, 48, 1.7, (4, 10)); export('Window_GlassBroken', g)

g = Body('Glass')
SHOP = [(y0, y1, z0, z1) for z0, z1 in ((5.4, 154.6), (160.4, 204.6)) for y0, y1 in ((-124.6, -44.4), (-39.6, 39.6), (44.4, 124.6))]
for k, p in enumerate(SHOP):
    if k in (3, 5): whole(g, *p)
    else: pane(g, *p, 420 + k, {0: .84, 1: .58, 2: .72, 4: .5}[k])
shards(g, random.Random(8), 16, 118, .5, (5, 11)); export('ShopWindow_GlassBroken', g)

g = Body('Glass'); lean = Matrix.Translation((0, 0, 5)) @ Matrix.Rotation(math.radians(-24), 4, 'Y') @ Matrix.Translation((0, 0, -5))
for k, y in enumerate((-60, 0, 60)): pane(g, y - 26, y + 26, 5.6, 54.4, 520 + k, (.55, .8, .42)[k], lean if k == 1 else None)
export('HighWindow_GlassBroken', g)

# --- The hole in a wall: two skins of brick, each broken where it gave way, under plaster that came off further out ---
BRICK_L, BRICK_H = 25.0, 7.5
def of_a_brick(q, tall=False):
    """The faces of one brick, on one brick of the texture, 12 by 40 in its 300 cm."""
    r, c = q.randrange(40), q.randrange(11); u0, v0 = (c + (.5 if r % 2 else 0) + .06) / 12, (r + .10) / 40; u1, v1 = u0 + .88 / 12, v0 + .80 / 40; long_ = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]; end = [(u0, v0), (u0 + .4 / 12, v0), (u0 + .4 / 12, v1), (u0, v1)]
    return [long_, long_, end, long_, end, long_]
def courses(q, left, right, top):
    """The steps the bricks leave, up one side and down the other: from the floor to the last course that is missing."""
    n = int(top / BRICK_H); up, down = [], []; l, r = left, right
    for k in range(n):
        t = k / n; close = max(0, t - .52) / .48; half = (k % 2) * BRICK_L / 2; snap = lambda y: round((y - half) / BRICK_L) * BRICK_L + half
        # It leans to one side as it closes, and a brick more or less stays in each course.
        a = snap(left + close**1.7 * (right - left) * .56 + q.uniform(-13, 9)); b = snap(right - close**1.9 * (right - left) * .34 + q.uniform(-8, 14))
        if b - a < 26: break
        # What people go through is free up to the head of whoever crouches.
        if (k + 1) * BRICK_H < 131: a, b = min(a, 75), max(b, 225)
        up.append((max(20, a), k)); down.append((min(280, b), k))
    ring = []
    for y, k in up: ring += [(y, k * BRICK_H), (y, (k + 1) * BRICK_H)]
    for y, k in reversed(down): ring += [(y, (k + 1) * BRICK_H), (y, k * BRICK_H)]
    ring[0] = (ring[0][0], -.5); ring[-1] = (ring[-1][0], -.5); out = []
    for p in ring:
        if not out or math.dist(out[-1], p) > .01: out.append(p)
    return out, up, down
def ragged(q, up, down, wide):
    """Where the plaster ends: round the hole, further from it here and there, with no straight run."""
    path = [(y, (k + .5) * BRICK_H, -1) for y, k in up[::2]] + [((up[-1][0] + down[-1][0]) / 2, (up[-1][1] + 1) * BRICK_H, 0)] + [(y, (k + .5) * BRICK_H, 1) for y, k in reversed(down[::2])]; mid = ((up[0][0] + down[0][0]) / 2, 40); out = []; far = q.uniform(*wide)
    for y, z, s in path:
        far = min(wide[1], max(wide[0], far + q.uniform(-9, 9))); d = Vector((y - mid[0], (z - mid[1]) * (.55 if z > 40 else 0))); d = d.normalized() if d.length > 1 else Vector((s, 0)); out.append((min(288, max(12, y + d.x * far + q.uniform(-3, 3))), max(3, z + d.y * far + q.uniform(-3, 3))))
    out[0] = (out[0][0], -.5); out[-1] = (out[-1][0], -.5); fine = []
    for a, b in zip(out, out[1:]):
        fine.append(a)
        for t in (.33, .67):
            fine.append((a[0] + (b[0] - a[0]) * t + q.uniform(-2.4, 2.4), max(1, a[1] + (b[1] - a[1]) * t + q.uniform(-2.4, 2.4))))
    return fine + [out[-1]]
def outline(ring):
    """The wall round a hole that reaches the floor."""
    return [(0, 0), (ring[0][0], 0)] + list(ring[1:-1]) + [(ring[-1][0], 0), (300, 0), (300, H), (0, H)]

q = random.Random(23); wall = Body('Outside', 'Inside', 'Edge'); skin = 1.3; core = W - skin
sides = [courses(q, 58, 236, 172), courses(q, 66, 244, 165)]
for (ring, up, down), (a, b) in zip(sides, ((-core, -.0), (.0, core))): wall.prism([(a, outline(ring)), (b, outline(ring))], (2, 2, 2))
for (ring, up, down), (a, b), slot, wide in ((sides[1], (core, W), 0, (3, 20)), (sides[0], (-W, -core), 1, (9, 34))): r = outline(ragged(q, up, down, wide)); wall.prism([(a, r), (b, r)], (2, slot, 2) if slot == 0 else (slot, 2, 2))
# Bricks that came loose and stayed, and those that did not.
flat = lambda t, rx=0, ry=0: Matrix.Rotation(t, 4, 'Z') @ Matrix.Rotation(rx, 4, 'X') @ Matrix.Rotation(ry, 4, 'Y')
for (ring, up, down), x in zip(sides, (-core / 2, core / 2)):
    for row, s in ((up, 1), (down, -1)):
        for y, k in row:
            if k > 1 and q.random() < .42 and (k * BRICK_H > 126 or (y > 82 and s < 0) or y < 218): out = q.uniform(-7, 3 if k * BRICK_H < 130 else 9); wall.lump((x + q.uniform(-1.5, 1.5), y + s * out, (k + .5) * BRICK_H), (7.2, 24, 6.5), 2, q, flat(q.uniform(-.13, .13), q.uniform(-.07, .07)), 0, of_a_brick(q))
for _ in range(46):
    s = q.choice((-1, 1)); y = 150 + s * abs(q.gauss(62, 24)); x = q.gauss(0, 17); wall.lump((x, min(262, max(38, y)), 3.2 + (q.uniform(3, 8) if q.random() < .28 and abs(y - 150) > 45 else 0)), (11.2, 24 if q.random() < .5 else q.uniform(9, 15), 6.6), 2, q, flat(q.uniform(0, 6.3), q.uniform(-.25, .25), q.uniform(-.2, .2)), .06, of_a_brick(q))
for _ in range(90): r = q.uniform(1.5, 5); wall.lump((q.gauss(0, 24), min(278, max(22, q.gauss(150, 58))), r * .35), (r * 1.5, r * 1.3, r), q.choice((1, 2, 2)), q)
export('Wall_Broken', wall, [(-W, W, 0, 76, 0, H), (-W, W, 224, 300, 0, H), (-W, W, 76, 224, 128, H)])

# --- The hole in a slab: concrete that broke in planes, the tiles further back, and the bars that held it ---
q = random.Random(41); slab = Body('Top', 'Under', 'Edge', 'Rebar'); n = 26
angles = [2 * math.pi * (k + q.uniform(-.42, .42)) / n for k in range(n)]; reach = [72 + 13 * math.sin(a * 2 + 1.1) + 9 * math.sin(a * 3 + 4) + q.uniform(-7, 7) for a in angles]
ring = lambda grow, jitter: [(150 + math.cos(a) * min(97, r + grow + q.uniform(-jitter, jitter)) * 1.04, 150 + math.sin(a) * min(97, r + grow + q.uniform(-jitter, jitter))) for a, r in zip(angles, reach)]
square = [(0, 0), (300, 0), (300, 300), (0, 300)]; mid_, top_ = ring(-4, 5), ring(2, 3)
slab.holed(square, ring(1, 4), top_, -18.4, 0, (2, 0, 2), axis=2, rings=[(-12, mid_), (-6, ring(-2, 5))])
under = [(150 + math.cos(a) * min(118, r + 16 + 8 * math.sin(a * 4 + 2) + q.uniform(-4, 4)), 150 + math.sin(a) * min(118, r + 15 + 9 * math.sin(a * 3) + q.uniform(-4, 4))) for a, r in zip(angles, reach)]
slab.holed(square, under, under, -20, -18.4, (1, 2, 2), axis=2)
edge_at = lambda t, ax: max((abs((p[ax] - 150)) for p in mid_ if abs(p[1 - ax] - t) < 16), default=40)
for ax in (0, 1):
    for t in range(72, 240, 21):
        t += q.uniform(-3, 3); r = edge_at(t, ax); z = -10.5 + ax * 1.7; line = lambda along, dz: ((150 + along, t, z + dz) if ax == 0 else (t, 150 + along, z + dz))
        if q.random() < .22 and abs(t - 150) > 24: slab.rod([line(a * r / 4.5, -(1 - (a / 5.4)**2) * q.uniform(7, 12)) for a in range(-5, 6)], .75, 3); continue
        for s in (-1, 1):
            if q.random() < .16: continue
            g_, d = q.uniform(10, 46), q.uniform(3, 22); slab.rod([line(s * (r + 9), 0), line(s * (r - 5), 0), line(s * (r - 5 - g_ * .5), -d * .28), line(s * (r - 5 - g_ * .85), -d * .7), line(s * (r - 5 - g_), -d)], .75, 3)
# A piece of it still hangs from two bars.
hang = [(58 + 30 * math.cos(a) * u, 128 + 24 * math.sin(a) * u) for a, u in [(2 * math.pi * k / 7, q.uniform(.7, 1)) for k in range(7)]]; b4 = len(slab.v); slab.prism([(-30, hang), (-20, [(x * .97 + 1.5, y * .98 + 2) for x, y in hang])], (1, 0, 2), axis=2); M = Matrix.Translation((66, 128, -18)) @ Matrix.Rotation(math.radians(24), 4, 'Y') @ Matrix.Translation((-58, -128, 20)); slab.v[b4:] = [tuple(M @ Vector(p)) for p in slab.v[b4:]]
for y in (118, 139): slab.rod([(40, y, -10), (56, y, -11), (70, y, -17), (84, y, -27)], .75, 3)
export('Floor_Broken', slab, [(0, 300, 0, 52, -20, 0), (0, 300, 248, 300, -20, 0), (0, 52, 52, 248, -20, 0), (248, 300, 52, 248, -20, 0)])

# --- What came down with it: low enough to walk over ---
q = random.Random(77); pile = Body('Edge', 'Under', 'Rebar')
for _ in range(120):
    a, r = q.uniform(0, 6.28), abs(q.gauss(0, 48)); r = min(r, 112); s = q.uniform(3, 9) if r > 55 or q.random() < .6 else q.uniform(10, 24); pile.lump((math.cos(a) * r, math.sin(a) * r, s * .22 + max(0, 9 - r * .16) * q.random()), (s * 1.4, s * 1.1, s * .62), 0 if q.random() < .8 else 1, q)
for _ in range(9): a = q.uniform(0, 6.28); r = q.uniform(15, 80); pile.lump((math.cos(a) * r, math.sin(a) * r, 2 + q.uniform(0, 5)), (q.uniform(24, 42), q.uniform(18, 30), 5), q.choice((0, 1)), q, Matrix.Rotation(q.uniform(0, 6.3), 4, 'Z') @ Matrix.Rotation(q.uniform(-.16, .16), 4, 'X'), .4)
for _ in range(5): a = q.uniform(0, 6.28); c = Vector((q.uniform(-45, 45), q.uniform(-45, 45), 7)); d = Vector((math.cos(a), math.sin(a), .05)); pile.rod([c - d * 30, c, c + d * 22 + Vector((0, 0, 6)), c + d * 36 + Vector((0, 0, 16))], .75, 2)
export('Rubble_Low', pile)

# --- The key of a room, on a ring with its tag ---
key = Body('Metal', 'Tag'); circle = lambda x, y, r, n=16: [(x + math.cos(2 * math.pi * k / n) * r, y + math.sin(2 * math.pi * k / n) * r) for k in range(n)]
key.holed(circle(0, 0, 2.6), circle(-.3, 0, 1.2), circle(-.3, 0, 1.2), .2, .75, (0, 0, 0), axis=2); key.prism([(.2, [(2.3, -.55), (9.2, -.55), (9.2, .55), (2.3, .55)]), (.75, [(2.3, -.55), (9.2, -.55), (9.2, .55), (2.3, .55)])], (0, 0, 0), axis=2)
for x, w, l in ((8.5, .7, 1.7), (7.3, .5, 1.3), (6.3, .6, 1.6)): t = [(x - w / 2, -.5), (x + w / 2, -.5), (x + w / 2, -.5 - l), (x - w / 2, -.5 - l)]; key.prism([(.25, t), (.7, t)], (0, 0, 0), axis=2)
key.rod([(-2.6 + math.cos(t) * 2.0, math.sin(t) * 2.0, .5 + .35 * math.sin(t)) for t in (2 * math.pi * k / 18 for k in range(19))], .17, 0, 5)
tag = [(-4.4, .6), (-5.2, 1.6), (-10.6, 2.6), (-11.4, -.9), (-6.0, -1.9), (-4.7, -.9)]; key.prism([(.05, tag), (.5, tag)], (1, 1, 1), axis=2)
export('RoomKey', key)

# --- Raised flower beds, that nobody waters any more ---
for long in (300, 150):
    q = random.Random(long); bed = Body('Brick', 'Cap', 'Soil', 'Stalk'); a, t, top = 30, 11, 100
    loop = lambda d, z0, z1: [(z0, [(-a + d, d), (a - d, d), (a - d, long - d), (-a + d, long - d)]), (z1, [(-a + d, d), (a - d, d), (a - d, long - d), (-a + d, long - d)])]
    ring = lambda d: loop(d, 0, 1)[0][1]
    bed.holed(ring(1.5), ring(t), ring(t), 0, top - 6, (0, 0, 0), axis=2); bed.holed(ring(0), ring(t + .5), ring(t + .5), top - 6, top, (1, 1, 1), axis=2); bed.prism(loop(t - 1, 78, 86), (2, 2, 2), axis=2)
    for _ in range(long // 6): r = q.uniform(3, 9); bed.lump((q.uniform(-14, 14), q.uniform(t + 6, long - t - 6), 86), (r * 1.6, r * 1.3, r * .7), 2, q)
    for _ in range(long // 7):
        x, y = q.uniform(-13, 13), q.uniform(t + 8, long - t - 8); h, lean = q.uniform(14, 44), (q.uniform(-.3, .3), q.uniform(-.45, .45)); at = lambda u: (max(-26, min(26, x + lean[0] * h * u * u)), max(4, min(long - 4, y + lean[1] * h * u * u)), 85 + h * u)
        bed.rod([at(u / 4) for u in range(5)], .55, 3, 5)
        for _ in range(q.randint(1, 4)): u = q.uniform(.35, .95); p, s = at(u), q.choice((-1, 1)); w = q.uniform(5, 11); bed.rod([p, (max(-28, min(28, p[0] + q.uniform(-4, 4))), max(2, min(long - 2, p[1] + s * w * .6)), p[2] + w * .5), (max(-28, min(28, p[0] + q.uniform(-5, 5))), max(2, min(long - 2, p[1] + s * w)), p[2] + w * .35)], .35, 3, 4)
    export('Planter_%d' % long, bed, [(-a, a, 0, long, 0, top)])

# --- The way out: seen from -X, about the middle of its opening ---
box = lambda body, x0, x1, y0, y1, z0, z1, slot: body.prism([(x0, [(y0, z0), (y1, z0), (y1, z1), (y0, z1)]), (x1, [(y0, z0), (y1, z0), (y1, z1), (y0, z1)])], (slot, slot, slot))
sign = Body('Case', 'Board', 'Letters'); box(sign, -14, -9, -37, 37, 217, 243, 0); box(sign, -14.4, -14, -35, 35, 219, 241, 1)
text = bpy.data.curves.new('t', 'FONT'); text.body = 'EXIT'; text.size = 24; text.extrude = .3; text.offset = .55; text.space_character = 1.12; text.align_x = 'CENTER'; text.align_y = 'CENTER'; o = bpy.data.objects.new('t', text); bpy.context.scene.collection.objects.link(o)
bpy.context.view_layer.update(); letters = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); ys = [v.co.x for v in letters.vertices]; zs = [v.co.y for v in letters.vertices]; my, mz = (min(ys) + max(ys)) / 2, (min(zs) + max(zs)) / 2
sign.add([(-14.7 - v.co.z, v.co.x - my, 230 + v.co.y - mz) for v in letters.vertices], [tuple(p.vertices) for p in letters.polygons], 2); bpy.data.objects.remove(o)
export('ExitSign', sign)
bar = Body('Metal')
for y in (-44, 44): box(bar, -9, -2.5, y - 4, y + 4, 94, 106, 0)
box(bar, -11, -7.5, -48, 48, 97.5, 102.5, 0); export('ExitBar', bar)
# What of the day gets in between the leaf and its frame.
day = Body('Day'); box(day, -3.3, -2.9, -59, 59, 0, 1.6, 0); box(day, -1, 0, -60, 60, 199.2, 203, 0)
for s in (-1, 1): box(day, -3.2, -2.8, min(s * 59.2, s * 60.4), max(s * 59.2, s * 60.4), 0, 203, 0)
export('ExitDay', day)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'pieces.blend'))
print('DONE pieces')

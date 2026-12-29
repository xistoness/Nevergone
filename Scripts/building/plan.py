# The test building of the kit: which modules stand where, and which room each
# is. No engine here: build_map.py places what this returns, furniture.py
# checks it. Unreal's axes, in cm. The street runs along Y, in front of X = 0.
# The furniture is not here: that is furniture.py.
M, STOREY, HALF = 300, 320, 9     # a module, floor to floor, half a wall

# A block: where it stands, how many modules, and one grid of rooms per storey,
# rows along Y, one letter per module along X. A '+' tier is a second wall over
# the rooms of a hall, with nothing between.
BLOCKS = [
    {'name': 'A', 'at': (0, 0), 'storeys': [
        ['SSTT', 'SSTT', 'cccc', 'KKLL', 'KKLL'],
        ['OOWW', 'OOWW', 'CCCC', 'BBHH', 'BBHH']],
     'halls': '', 'roof': 'slopes'},
    {'name': 'B', 'at': (0, 2000), 'storeys': [
        ['GGGRRR', 'GGGRRR', 'PPPEEE', 'PPPEEE']],
     'halls': 'GR', 'roof': 'flat'},
]
KINDS = {'S': 'shop', 'T': 'storage', 'K': 'kitchen', 'L': 'living', 'O': 'office', 'W': 'ward', 'B': 'bedroom', 'H': 'bathroom',
         'G': 'garage', 'R': 'warehouse', 'P': 'police', 'E': 'lab', 'c': None, 'C': None}
# What is not a plain wall: block, storey, the wall's axis ('x': it stands at an
# X and runs along Y), its line and its module along it, in modules.
OPENINGS = {
    ('A', 0, 'x', 0, 0): 'shopfront', ('A', 0, 'x', 0, 1): 'door', ('A', 0, 'x', 0, 2): 'door',
    ('A', 0, 'x', 2, 1): 'door', ('A', 0, 'y', 2, 2): 'door', ('A', 0, 'y', 3, 0): 'door', ('A', 0, 'y', 3, 2): 'door',
    ('A', 0, 'x', 0, 4): 'shopfront',
    ('A', 1, 'y', 2, 0): 'door', ('A', 1, 'y', 2, 2): 'door', ('A', 1, 'y', 3, 0): 'door', ('A', 1, 'y', 3, 2): 'door',
    ('A', 1, 'x', 0, 0): 'shopfront', ('A', 1, 'x', 0, 3): 'shopfront',
    ('B', 0, 'x', 0, 1): 'open', ('B', 0, 'x', 3, 0): 'door', ('B', 0, 'y', 2, 4): 'door',
    ('B', 0, 'x', 0, 2): 'door', ('B', 0, 'x', 3, 2): 'door',
}
HOLES = {('A', 1, 1, 2)}                 # block, storey, module: the slab with the stairs' opening
# The manual says -130; there a body of 190 meets the slab with its head, 187 over the ramp.
# 30 further on it fits, and the last tread goes into the next slab, 1 cm under its top.
STAIRS = (-100, 80, -1)                 # from that slab's pivot, on the floor below
# Lamps of the corridors: block, storey, x, y. Every room has its own in the middle.
CORRIDOR_LAMPS = [('A', 0, 800, 750), ('A', 0, 80, 750), ('A', 1, 800, 750), ('A', 1, 150, 750)]
COLLAPSES = [('A', 0, 3, 2)]             # the closed end of the ground floor's corridor


def kit():
    """Every piece of the building: (piece, x, y, z, yaw, group)."""
    out = []
    def put(piece, x, y, z, yaw, group): out.append((piece, x, y, z, yaw % 360, group))
    for b in BLOCKS:
        ox, oy = b['at']; name = b['name']; storeys = b['storeys']
        rows, cols = len(storeys[0]), len(storeys[0][0])
        tiers = [(grid, s, s * STOREY, False) for s, grid in enumerate(storeys)]
        if b['halls']: tiers.append(([''.join(c if c in b['halls'] else ' ' for c in r) for r in storeys[0]], 0, M, True))
        for grid, s, z, upper in tiers:
            room = lambda i, j: grid[j][i] if 0 <= i < cols and 0 <= j < rows else ' '
            ends = {}
            def wall(axis, line, k, low, high):
                # low, high: the rooms on the lesser and the greater side. The outside, or the lesser room, is the outer face.
                if low == high: return
                what = 'wall' if upper else OPENINGS.get((name, s, axis, line, k), 'wall')
                for e in (k, k + 1): ends.setdefault((line, e) if axis == 'x' else (e, line), set()).add((axis, e == k) if what != 'open' else ('open', axis, e == k))
                if what == 'open': return
                piece = {'wall': 'Wall_300', 'door': 'Wall_Door', 'shopfront': 'Wall_Shopfront'}[what]
                out_is_low = low == ' ' or high != ' '
                if axis == 'x': x, y, yaw = (line * M, (k + 1) * M, 180) if out_is_low else (line * M, k * M, 0)
                else: x, y, yaw = (k * M, line * M, -90) if out_is_low else ((k + 1) * M, line * M, 90)
                group = 'inside' if ' ' not in (low, high) else 'outside/hall' if (low + high).strip() in b['halls'] else 'outside'
                put(piece, ox + x, oy + y, z, yaw, group)
                mx, my = (line * M, k * M + 150) if axis == 'x' else (k * M + 150, line * M)
                if what == 'door': put('RoomDoor_Frame', ox + mx, oy + my, z, yaw, 'openings')
                if what == 'shopfront':
                    for p in ('ShopWindow_Frame', 'ShopWindow_Glass' if s == 0 and k == 0 or s else 'ShopWindow_GlassBroken'): put(p, ox + mx, oy + my, z + 40, yaw, 'openings')
            for j in range(rows):
                for line in range(cols + 1): wall('x', line, j, room(line - 1, j), room(line, j))
            for i in range(cols):
                for line in range(rows + 1): wall('y', line, i, room(i, line - 1), room(i, line))
            for (i, j), arms in ends.items():
                # A post wherever walls do not just run on.
                if arms not in ({('x', True), ('x', False)}, {('y', True), ('y', False)}): put('Wall_Post', ox + i * M, oy + j * M, z, 0, 'posts')
            if not upper:
                for j in range(rows):
                    for i in range(cols):
                        put('Floor_Hole' if (name, s, i, j) in HOLES else 'Floor_300', ox + i * M, oy + j * M, z, 0, 'floors/%s' % KINDS[grid[j][i]])
        for (n, s, i, j) in HOLES:
            if n == name: put('Stairs', ox + i * M + STAIRS[0], oy + j * M + STAIRS[1], (s - 1) * STOREY + STAIRS[2], 0, 'stairs')
        for (n, s, i, j) in COLLAPSES:
            if n == name: put('Collapse_300', ox + i * M + 150, oy + j * M, s * STOREY, 0, 'stairs')
        top = len(storeys) * STOREY
        for j in range(rows):
            for i in range(cols):
                hall = storeys[-1][j][i] in (b['halls'] or '-')
                put('Floor_300', ox + i * M, oy + j * M, 2 * M + 20 if hall else top, 0, 'roof')
        if b['roof'] == 'slopes':
            for j in range(rows):
                for k in range(cols // 2):
                    put('Roof_300', ox + k * M, oy + j * M, top + 130 * k, 0, 'roof')
                    put('Roof_300', ox + (cols - k) * M, oy + (j + 1) * M, top + 130 * k, 180, 'roof')
    return out


def rooms():
    """Every furnished place: dict(kind, at (x, y, z), size, doors [(x, y, side)] in its own axes)."""
    out = []
    for b in BLOCKS:
        ox, oy = b['at']
        for s, grid in enumerate(b['storeys']):
            for letter in sorted(set(''.join(grid))):
                if not KINDS[letter]: continue
                cells = [(i, j) for j, r in enumerate(grid) for i, c in enumerate(r) if c == letter]
                i0, i1, j0, j1 = min(c[0] for c in cells), max(c[0] for c in cells) + 1, min(c[1] for c in cells), max(c[1] for c in cells) + 1
                doors = []
                for (n, st, axis, line, k), what in OPENINGS.items():
                    if n != b['name'] or st != s or what == 'shopfront': continue
                    if axis == 'x' and line in (i0, i1) and j0 <= k < j1: doors.append(((line - i0) * M, (k - j0) * M + 150, 'x0' if line == i0 else 'x1', 150 if what == 'open' else 60))
                    if axis == 'y' and line in (j0, j1) and i0 <= k < i1: doors.append(((k - i0) * M + 150, (line - j0) * M, 'y0' if line == j0 else 'y1', 150 if what == 'open' else 60))
                out.append(dict(kind=KINDS[letter], at=(ox + i0 * M, oy + j0 * M, s * STOREY), size=((i1 - i0) * M, (j1 - j0) * M), doors=doors, high=600 if letter in b['halls'] else 300))
    return out

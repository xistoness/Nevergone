# Checks the furniture of every room against its plan, without the engine:
# nothing floats, nothing goes through a wall or another piece, the doors stay
# clear, and there is a passage 110 cm wide from door to door and to every piece
# on the floor. Run: python Scripts/building/check_plan.py
import math, sys
from kit_list import SOLID
from furniture import LISTS, PIECES, furniture, places, turn
from plan import BLOCKS, HALF, HOLES, M, OPENINGS, STAIRS, STOREY

PASSAGE, STEP, TOUCH = 110, 5, 1.5
# Joined on purpose: what is held by the piece it goes through.
TUCKED = {frozenset(p) for p in (('Desk', 'OfficeChair'), ('FrontDesk', 'OfficeChair'), ('CarLift', 'Sedan_Body'), ('CarLift_Arms', 'Sedan_Body'), ('Bed', 'Nightstand'))}
# Their pivot is on the floor, they are not: one hangs on its hinge, the other on the wall.
HUNG = ('FrontDesk_Gate', 'CellBunk')
faults = []


def corners(p):
    x0, x1, y0, y1, z0, z1 = PIECES[p['piece']]['box']
    pts = [turn(x, y, p['yaw']) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    if abs(p['roll']) == 180: pts = [turn(x, -y, p['yaw']) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]; z0, z1 = -z1, -z0
    return [(p['x'] + a, p['y'] + b) for a, b in pts], p['z'] + z0, p['z'] + z1

def depth(a, b):
    # How far two footprints go into each other; 0 or less when they do not.
    least = 1e9
    for shape in (a, b):
        for i in range(2):
            ax, ay = shape[i + 1][0] - shape[i][0], shape[i + 1][1] - shape[i][1]; n = math.hypot(ax, ay) or 1; ax, ay = ax / n, ay / n
            p, q = [x * ax + y * ay for x, y in a], [x * ax + y * ay for x, y in b]
            least = min(least, min(max(p), max(q)) - max(min(p), min(q)))
    return least

def gap(shape, x, y):
    # From a point to a footprint; 0 inside.
    inside, best = True, 1e9
    for i in range(4):
        (ax, ay), (bx, by) = shape[i], shape[(i + 1) % 4]; ex, ey = bx - ax, by - ay
        if ex * (y - ay) - ey * (x - ax) < 0: inside = False
        t = max(0, min(1, ((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey or 1))); best = min(best, math.hypot(x - ax - t * ex, y - ay - t * ey))
    return 0 if inside else best


for room in places():
    kind, (w, d) = room['kind'], room['size']
    said = lambda t: faults.append('%s: %s' % (kind, t))
    if tuple(LISTS[kind]['size']) != tuple(room['size']): said('the list is for %s, the room has %s' % (LISTS[kind]['size'], room['size']))
    items = LISTS[kind]['items']; all_of_it = furniture(kind); shape = [corners(p) for p in all_of_it]
    outside = LISTS[kind].get('outside'); wall = 0 if outside else HALF
    for p, (foot, z0, z1) in zip(all_of_it, shape):
        out = max([wall - x for x, _ in foot] + [x - (w - wall) for x, _ in foot] + [wall - y for _, y in foot] + [y - (d - wall) for _, y in foot])
        if out > TOUCH: said('%s goes %.0f cm into a wall' % (p['piece'], out))
        if z1 > room['high']: said('%s is %.0f high' % (p['piece'], z1))
        # Something under it, unless it hangs on a wall or belongs to what does.
        it = items[p['item']]; first = next(q for q in all_of_it if q['item'] == p['item'])
        if p is first and 'z' not in it and 'socket' not in it:
            under = [0 if 'on' not in it else None] + [t1 for q, (f2, _, t1) in zip(all_of_it, shape) if q['item'] != p['item'] and depth(foot, f2) > 4]
            low = min(b for q, (_, b, _) in zip(all_of_it, shape) if q['item'] == p['item'])
            if p['piece'] not in HUNG and min(abs(low - u) for u in under if u is not None) > 9: said('%s stands on nothing at %.0f' % (p['piece'], low))
        if 'z' in it and p is first and 'wall' not in it and not any(q['item'] != p['item'] and q['piece'].split('_')[0] == p['piece'].split('_')[0] and depth(foot, f2) > -TOUCH and min(z1, t1) - max(z0, t0) > -TOUCH for q, (f2, t0, t1) in zip(all_of_it, shape)): said('%s hangs on nothing' % p['piece'])
    for a in range(len(all_of_it)):
        for b in range(a):
            p, q = all_of_it[a], all_of_it[b]
            if p['item'] == q['item'] or p['of'] == q['item'] or q['of'] == p['item'] or frozenset((p['piece'], q['piece'])) in TUCKED: continue
            family = lambda r: (r['piece'].split('_')[0])
            if family(p) == family(q) and family(p) in ('Rack', 'Pipe', 'Cell', 'Fence', 'Sedan'): continue
            if {family(p), family(q)} == {'CarLift', 'Sedan'}: continue
            (f1, a0, a1), (f2, b0, b1) = shape[a], shape[b]
            deep = min(depth(f1, f2), min(a1, b1) - max(a0, b0))
            if deep > TOUCH: said('%s and %s go %.0f cm into each other' % (p['piece'], q['piece'], deep))
    # Where a body with half a passage of room on every side can be: what stands in the way is below a head.
    solid = [(p, f) for p, (f, z0, z1) in zip(all_of_it, shape) if z0 < 190 and z1 > 20 and p['piece'] in SOLID and p['piece'] != 'CarLift']
    # Only the feet of these stand on the floor.
    r = PASSAGE / 2 - 1; free = {}
    nx, ny = int(w / STEP) + 1, int(d / STEP) + 1
    def can(i, j):
        if (i, j) not in free:
            x, y = i * STEP, j * STEP
            free[i, j] = 0 <= i < nx and 0 <= j < ny and (outside or wall + r <= x <= w - wall - r and wall + r <= y <= d - wall - r) and all(gap(f, x, y) >= r for _, f in solid)
        return free[i, j]
    starts = []
    for x, y, side, half in room['doors']:
        into = r + wall + 2; at = {'x0': (x + into, y), 'x1': (x - into, y), 'y0': (x, y + into), 'y1': (x, y - into)}[side]
        cell = (round(at[0] / STEP), round(at[1] / STEP)); near = [(cell[0] + a, cell[1] + b) for a in range(-1, 2) for b in range(-1, 2)]
        cell = next((c for c in near if can(*c)), None)
        if not cell:
            who = sorted({p['piece'] for p, f in solid if gap(f, *at) < r}); said('something in front of the door at %s: %s' % ((x, y, side), who))
        else: starts.append(cell)
    if outside and not starts: starts = [next((i, j) for i in range(1, nx) for j in range(1, ny) if can(i, j))]
    if not starts: continue
    seen, todo = {starts[0]}, [starts[0]]
    while todo:
        i, j = todo.pop()
        for c in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
            if c not in seen and can(*c): seen.add(c); todo.append(c)
    # Where a visitor stands: the list says it, and it has to be in the passage.
    stand = LISTS[kind].get('stand')
    if not stand or (round(stand[0] / STEP), round(stand[1] / STEP)) not in seen: said('nobody can stand at %s; %s would do' % (stand, [STEP * v for v in min(seen, key=lambda c: math.hypot(c[0] * STEP - w / 2, c[1] * STEP - d / 2))]))
    for s in starts[1:]:
        if s not in seen: said('no passage of %d cm between its doors' % PASSAGE)
    for p, (foot, z0, z1) in zip(all_of_it, shape):
        first = next(q for q in all_of_it if q['item'] == p['item'])
        if p is not first or z0 > 20 or outside or p['of'] is not None: continue
        near = min(gap(foot, i * STEP, j * STEP) for i, j in seen)
        if near > 100: said('%s is %.0f cm from any passage' % (p['piece'], near))
    print('%-10s %2d items, %3d pieces, %3.0f%% of it is passage' % (kind, len(items), len(all_of_it), 100.0 * len(seen) * STEP * STEP / (w * d)))
# The stairs: the opening is over two modules, and a body going up the ramp does not meet the slab before it.
RADIUS, BODY, SLAB, OPEN_BEFORE = 42, 192, 20, 150
for b, s, i, j in HOLES:
    row = next(k for k in BLOCKS if k['name'] == b)['storeys'][s][j]
    if i < 1 or i + 1 >= len(row) or len({row[i - 1], row[i], row[i + 1]}) != 1: faults.append('stairs of %s: not three modules of one room' % b)
    # The opening runs along the lower side of its modules: a door there gives on it.
    faults += ['stairs of %s: a door gives on them' % b for k in (i - 1, i) if OPENINGS.get((b, s, 'y', j, k)) == 'door']
    last = RADIUS - OPEN_BEFORE                                  # the last of the way with the slab over the head
    head = STAIRS[2] + (last - STAIRS[0]) * STOREY / 320 + RADIUS * (math.sqrt(2) - 1) + BODY
    if head > STOREY - SLAB: faults.append('stairs of %s: the head is %.0f into the slab' % (b, head - STOREY + SLAB))
for f in faults: print('FAULT ' + f)
print('PLAN CHECK: %s (%d faults)' % ('FAIL' if faults else 'PASS', len(faults)))
sys.exit(1 if faults else 0)

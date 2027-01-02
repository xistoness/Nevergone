# The generated buildings as data, without the engine: how the furniture opens,
# what goes together, the kinds of room, the key rooms and the versions.
# build_data.py writes it in the engine (DA_Building and the levels of the key
# rooms); BuildingPlanner.cpp reads it. A new version is one more entry of
# VERSIONS, and needs no code.
import math
from furniture import PIECES, SETS as TOGETHER, turn
from kit_list import BOX, SOLID

# --- What moves when it opens, by the manuals: ('yaw' or 'pitch', degrees) or ('x' or 'y', cm) ---
MOVES = {
    'Fridge_DoorTop': ('yaw', -110), 'Fridge_DoorLow': ('yaw', -110), 'MedCabinet_Door': ('yaw', -110), 'Locker_Door': ('yaw', -110), 'Cooler_Door': ('yaw', -110),
    'FirstAid_Door': ('yaw', -110), 'Washer_Door': ('yaw', -110), 'GunLocker_Door': ('yaw', -110), 'EvidenceRack_Door': ('yaw', -110), 'SampleFreezer_Door': ('yaw', -115),
    # Hung on both sides: the one upside down opens the other way.
    'Cupboard_Door': ('yaw', -105), 'Wardrobe_Door': ('yaw', -105), 'TVStand_Door': ('yaw', -105), 'LabBench_Door': ('yaw', -105),
    'Toolbox_Lid': ('pitch', 105), 'Dumpster_Lid': ('pitch', 105), 'Stove_Door': ('pitch', -85),
    'FileCabinet_Drawer': ('x', 45), 'Desk_Drawer': ('x', 38), 'MedTrolley_Drawer': ('x', 34), 'Till_Drawer': ('x', 22), 'Dresser_Drawer': ('x', 32), 'Nightstand_Drawer': ('x', 24), 'ToolCart_Drawer': ('x', 36),
    'Yard_Crate_Lid': ('y', 46),
}
# Only some of a whole row of drawers and doors open, each a little less than the one below.
ROW = {'FileCabinet_Drawer': (1.0, 0, .55, 0), 'Dresser_Drawer': (1.0, .6, 0, .35), 'ToolCart_Drawer': (1.0, 0, .6, 0, 0, .4), 'Desk_Drawer': (1.0, .5, 0), 'MedTrolley_Drawer': (1.0, .5, 0), 'EvidenceRack_Door': (0, 1.0, 0, 1.0, 0, 0, 0, 1.0, 0)}

# What somebody can search, and the piece its body is.
LOOKS = {n: n for n in 'Fridge Stove Counter CounterSink MedCabinet Locker FileCabinet Toolbox Desk Cooler MedTrolley FirstAid Dumpster TVStand Wardrobe Dresser Nightstand Washer GunLocker EvidenceRack ToolCart LabBench SampleFreezer'.split()}
LOOKS['Crate'] = 'Yard_Crate'
# The ones a padlock hangs on.
LOCKABLE = ('Locker', 'FileCabinet', 'Toolbox')

def attached(piece):
    """What comes with a piece: (mesh, on, socket, offset, move or None, share of it), 'on' being the place in this list, or -1 for the piece."""
    out = []
    def add(p, on):
        for socket, what in TOGETHER.get(p, {}).items():
            if socket == '':
                for w in what:
                    w, up = w if isinstance(w, tuple) else (w, 0); out.append((w, on, '', (0, 0, up), MOVES.get(w), 1.0)); add(w, len(out) - 1)
                continue
            names = [n for n in PIECES[p]['sockets'] if n == socket or socket.endswith('*') and n.startswith(socket[:-1])]
            for k, n in enumerate(names):
                row = ROW.get(what); share = row[k % len(row)] if row else 1.0; out.append((what, on, n, (0, 0, 0), MOVES.get(what) if share else None, share)); add(what, len(out) - 1)
    add(piece, -1); return out

def move_of(part):
    """(pitch, yaw, roll), (x, y, z)"""
    mesh, on, socket, offset, move, share = part
    if not move: return (0, 0, 0), (0, 0, 0)
    how, much = move; much *= share
    return ((much, 0, 0) if how == 'pitch' else (0, much, 0) if how == 'yaw' else (0, 0, 0)), ((much, 0, 0) if how == 'x' else (0, much, 0) if how == 'y' else (0, 0, 0))

# --- What is in the way of a body, and of the eyes: boxes in the piece's own axes ---
W, H = 9, 300
def holed(a, b, low, high, length=300):
    return [(-W, W, 0, a, 0, H), (-W, W, b, length, 0, H)] + ([(-W, W, a, b, 0, low)] if low else []) + ([(-W, W, a, b, high, H)] if high < H else [])
WALLS = {
    'Wall_300': [(-W, W, 0, 300, 0, H)], 'Wall_150': [(-W, W, 0, 150, 0, H)], 'Wall_Post': [(-10, 10, -10, 10, 0, H)],
    'Wall_Door': holed(90, 210, 0, 204), 'Wall_150_Door': holed(15, 135, 0, 204, 150), 'Wall_DoorDouble': holed(30, 270, 0, 204), 'Wall_Wide': holed(30, 270, 0, 240), 'Wall_Garage': holed(20, 280, 0, 250),
    'Wall_Window': holed(90, 210, 95, 205), 'Wall_WindowHigh': holed(60, 240, 200, 260), 'Wall_Shopfront': holed(20, 280, 40, 250), 'Wall_Hatch': holed(75, 225, 108, 205),
    'Wall_WindowPair': [(-W, W, 0, 300, 0, 95), (-W, W, 0, 300, 205, H), (-W, W, 0, 19, 95, 205), (-W, W, 139, 161, 95, 205), (-W, W, 281, 300, 95, 205)],
    # Low enough only for somebody who crouches: no path goes through it.
    'Wall_Broken': holed(76, 224, 0, 128),
    'Planter_300': [(-30, 30, 0, 300, 0, 100)], 'Planter_150': [(-30, 30, 0, 150, 0, 100)], 'Column': [(-23, 23, -23, 23, 0, H)],
    'Collapse_300': [(-137, 132, 0, 300, 0, 237)],
}
def blocks(piece):
    if piece in WALLS: return WALLS[piece]
    s = SOLID.get(piece)
    return [] if s is None else [tuple(PIECES[piece]['box'])] if s == BOX else [tuple(b) for b in s]

def turned(box, at, yaw):
    x0, x1, y0, y1, z0, z1 = box; pts = [turn(x, y, yaw) for x in (x0, x1) for y in (y0, y1)]
    return (min(p[0] for p in pts) + at[0], max(p[0] for p in pts) + at[0], min(p[1] for p in pts) + at[1], max(p[1] for p in pts) + at[1], z0 + at[2], z1 + at[2])

def rotate(v, r):
    """A vector turned by (pitch, yaw, roll), as the engine does."""
    p, y, l = (math.radians(a) for a in r); sp, cp, sy, cy, sr, cr = math.sin(p), math.cos(p), math.sin(y), math.cos(y), math.sin(l), math.cos(l)
    m = ((cp * cy, cp * sy, sp), (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp), (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp))
    return tuple(sum(v[i] * m[i][k] for i in range(3)) for k in range(3))

def standing_open(piece):
    """The parts of a piece as left by somebody who took everything: (mesh, at, (pitch, yaw, roll))."""
    out, poses = [], []
    for part in attached(piece):
        mesh, on, socket, offset, move, share = part; base, base_at = (piece, None) if on < 0 else (attached_name(out, on), poses[on])
        s = PIECES[base]['sockets'].get(socket) if socket else None
        at = tuple(a + b for a, b in zip(s[:3] if s else (0, 0, 0), offset)); yaw, roll = (s[3], s[5]) if s else (0, 0)
        (pitch, dyaw, _), slide = move_of(part)
        if base_at: (bx, by, bz), (bp, byaw, br) = base_at; d = rotate(at, (bp, byaw, br)); at = (bx + d[0], by + d[1], bz + d[2]); yaw += byaw; pitch += bp; roll += br
        # Upside down, its own turn is seen the other way round.
        d = rotate(slide, (0, yaw, roll)); at = tuple(a + b for a, b in zip(at, d)); r = (pitch, yaw + (-dyaw if abs(roll) == 180 else dyaw), roll)
        poses.append((at, r)); out.append((mesh, at, r))
    return out
def attached_name(out, k): return out[k][0]

# --- Sets: furniture that goes together. Its front is +X; one for a wall has the wall's face at X = 0. ---
# An item is (piece, x, y, z, yaw), or with 'shut' after it for doors that stay closed, or 'tipped' for what lies on
# its side, its top to -X (only what has no parts). 'look' is the first item with that name. x None puts its back
# on the wall. Who uses a set has to have something to look at: 'view' is the way they look, in degrees, and there
# is floor ahead of them; 'faces' is the set of the same room they look at. 'middle' keeps it away from the walls:
# low, it is cover to cross a room behind, with a way round it on all sides.
def one(piece, **more): return dict(wall=True, items=[(piece, None, 0, 0, 0)], **more)
def hung(piece, z, **more): return dict(wall=True, items=[(piece, None, 0, z, 0)], **more)
FURNITURE = {
    # Kitchens and washing
    'Kitchen': dict(wall=True, look='Fridge', items=[('Fridge', None, -108, 0, 0), ('Stove', None, -47, 0, 0), ('CounterSink', None, 23, 0, 0), ('Counter', None, 104, 0, 0), ('WallCupboard', None, 23, 145, 0), ('WallCupboard', None, 104, 145, 0, 'shut')]),
    'Counters': dict(wall=True, look='CounterSink', items=[('CounterSink', None, -40, 0, 0), ('Counter', None, 41, 0, 0), ('WallCupboard', None, -40, 145, 0), ('WallCupboard', None, 41, 145, 0, 'shut')]),
    'Fridge': one('Fridge', look='Fridge'), 'Washer': one('Washer', look='Washer'),
    'Toilet': one('Toilet'), 'Basin': dict(wall=True, look='MedCabinet', items=[('Basin', None, 0, 0, 0), ('MedCabinet', None, 0, 135, 0)]), 'BasinPlain': one('Basin'), 'Bathtub': dict(wall=True, items=[('Bathtub', None, 0, 0, 0), ('TowelRail', None, 20, 140, 0)]),
    'MopBucket': dict(wall=True, items=[('MopBucket', 45, 0, 0, 70)]),
    # Offices and schools
    'Desk': dict(wall=False, view=180, look='Desk', items=[('Desk', 0, 0, 0, 0), ('OfficeChair', 88, 92, 0, 215), ('Monitor', -10, 10, 76, 0), ('Keyboard', 20, 10, 76, 4), ('Phone', -8, -50, 76, 10)]),
    'DeskBare': dict(wall=True, look='Desk', items=[('Desk', None, 0, 0, 0), ('Keyboard', 55, 30, 76, 40), ('OfficeChair', 118, -30, 0, 130)]),
    'FileCabinets': dict(wall=True, look='FileCabinet', items=[('FileCabinet', None, 0, 0, 0), ('FileCabinet', None, 47, 0, 0)]), 'FileCabinet': one('FileCabinet', look='FileCabinet'),
    'Bookcase': one('Bookcase'), 'Bookcases': dict(wall=True, items=[('Bookcase', None, -51, 0, 0), ('Bookcase', None, 51, 0, 0)]), 'Copier': one('Copier'), 'WaterCooler': one('WaterCooler'),
    # The teacher sits between the board and the class, and the class looks at the board.
    'Board': dict(wall=True, look='Desk', items=[('Blackboard', None, 0, 85, 0), ('Desk', 205, 40, 0, 180), ('WoodChair', 118, 128, 0, -35)]),
    'BoardOnly': hung('Blackboard', 85), 'SchoolDesks': dict(wall=False, view=0, faces='Board', items=[('SchoolDesk', x, y, 0, a) for x, y, a in ((-75, -65, 0), (-75, 65, 4), (75, -65, -3), (72, 65, 0))]),
    'SchoolDesksLost': dict(wall=False, view=0, faces='Board', items=[('SchoolDesk', -55, -48, 0, 14), ('SchoolDesk', 50, 45, 0, -11)]),
    'Lockers': dict(wall=True, look='Locker', items=[('Locker', None, -40, 0, 0, 'shut'), ('Locker', None, 0, 0, 0), ('Locker', None, 40, 0, 0)]), 'LockersPlain': dict(wall=True, items=[('Locker', None, y, 0, 0, s) for y, s in ((-60, 'shut'), (-20, ''), (20, ''), (60, 'shut'))]),
    'LabBench': dict(wall=True, look='LabBench', items=[('LabBench', None, 0, 0, 0), ('Microscope', 43, 70, 91, 195), ('Centrifuge', 43, -26, 91, 0), ('LabStool', 105, 40, 0, 0), ('LabStool', 108, -50, 0, 30)]), 'FumeHood': one('FumeHood'), 'SampleFreezer': one('SampleFreezer', look='SampleFreezer'),
    # Clinics
    'ClinicBed': dict(wall=True, items=[('ClinicBed', None, 0, 0, 0), ('IVStand', 38, -66, 0, 0)]), 'ClinicBedScreen': dict(wall=True, items=[('ClinicBed', None, 0, 0, 0), ('IVStand', 38, 66, 0, 0), ('PrivacyScreen', 110, -86, 0, 90)]),
    'MedTrolley': one('MedTrolley', look='MedTrolley'), 'MedCabinets': dict(wall=True, look='MedCabinet', items=[('MedCabinet', None, -22, 125, 0), ('MedCabinet', None, 22, 125, 0)]), 'FirstAid': hung('FirstAid', 125, look='FirstAid'),
    'Wheelchair': dict(wall=True, items=[('Wheelchair', 58, 0, 0, 25)]), 'PrivacyScreen': dict(wall=False, items=[('PrivacyScreen', 0, 0, 0, 0)]),
    # Homes
    'Bed': dict(wall=True, look='Nightstand', items=[('Bed', None, 0, 0, 0), ('Nightstand', None, 142, 0, 0)]), 'Wardrobe': one('Wardrobe', look='Wardrobe'), 'Dresser': one('Dresser', look='Dresser'),
    'Sofa': one('Sofa'), 'Armchair': dict(wall=True, items=[('Armchair', 52, 0, 0, 14)]), 'SofaTable': dict(wall=True, items=[('Sofa', None, 0, 0, 0), ('CoffeeTable', 165, 6, 0, 4)]),
    # The sofa looks at the TV, with its back to the room.
    'Lounge': dict(wall=True, look='TVStand', items=[('TVStand', None, 0, 0, 0), ('TV', 24, 0, 52, 0), ('CoffeeTable', 216, 6, 0, 4), ('Sofa', 314, 0, 0, 180)]), 'Dining': dict(wall=False, items=[('DiningTable', 0, 0, 0, 0), ('WoodChair', 0, -98, 0, 86), ('WoodChair', 62, 30, 0, 184), ('WoodChair', -72, 20, 0, 12)]),
    'DiningFallen': dict(wall=False, items=[('DiningTable', 0, 0, 0, 0), ('WoodChair', 72, 50, 0, 150)]), 'FloorLamp': dict(wall=True, items=[('FloorLamp', 32, 0, 0, 0)]),
    # Shops
    'Gondola': dict(wall=False, items=[('Gondola', 0, 0, 0, 0)] + [('Can', 18 + a, b, z, 0) for a, b, z in ((0, 38, 76), (6, 30, 76), (-3, -10, 45), (2, -44, 106))]), 'Gondolas': dict(wall=False, items=[('Gondola', 0, -62, 0, 0), ('Gondola', 0, 62, 0, 0)] + [('Can', a, b, z, 0) for a, b, z in ((18, 90, 76), (20, 30, 45), (-20, -40, 76), (-16, -90, 106))]),
    # Whoever is at the till has the wall behind, and room to stand.
    'Till': dict(wall=True, deep=True, items=[('ShopCounter', 170, 0, 0, 0), ('Till', 168, -30, 100, 180)]), 'Coolers': dict(wall=True, look='Cooler', items=[('Cooler', None, -35, 0, 0), ('Cooler', None, 35, 0, 0)]), 'Vending': one('Vending'), 'ShoppingCart': dict(wall=True, items=[('ShoppingCart', 60, 0, 0, 20)]),
    # Police
    'GunLocker': one('GunLocker', look='GunLocker'), 'EvidenceRack': one('EvidenceRack', look='EvidenceRack'), 'CellBunk': one('CellBunk'), 'Chairs': dict(wall=True, items=[('WoodChair', None, y, 0, 0) for y in (-46, 0, 46)]),
    # Workshops and stores
    'MetalShelf': dict(wall=True, items=[('MetalShelf', None, 0, 0, 0), ('CardBox_B', 22, 24, 12, 8), ('CardBox_B', 22, -20, 56, -6), ('Can', 24, 10, 100, 0), ('Can', 20, 22, 100, 0)]), 'MetalShelves': dict(wall=True, items=[('MetalShelf', None, -52, 0, 0), ('MetalShelf', None, 52, 0, 0), ('CardBox_B', 22, 60, 56, 8), ('CardBox_B', 22, -50, 100, -6), ('CardBox_B', 22, -70, 12, 0)]),
    'Crate': dict(wall=True, look='Crate', items=[('Yard_Crate', None, 0, 0, 0)]), 'CrateBoxes': dict(wall=True, look='Crate', items=[('Yard_Crate', None, -30, 0, 0), ('CardBox_A', 34, 45, 0, 84), ('CardBox_B', 34, 45, 40, 70)]),
    'Boxes': dict(wall=True, items=[('CardBox_A', 34, -26, 0, 80), ('CardBox_B', 34, 22, 0, 12), ('CardBox_B', 33, -26, 40, 30)]), 'BoxOpen': dict(wall=True, items=[('CardBox_Open', 48, 0, 0, 12)]), 'BoxPallet': dict(wall=False, items=[('BoxPallet', 0, 0, 0, 0)]),
    'ToolCart': one('ToolCart', look='ToolCart'), 'Toolbox': dict(wall=True, look='Toolbox', items=[('Yard_Crate', None, 0, 0, 0, 'shut'), ('Toolbox', 46, 0, 58, 0)]), 'Compressor': one('Compressor'), 'TyreRack': one('TyreRack'),
    'Tyres': dict(wall=True, items=[('Yard_Tyre', 40, 0, 0, 0), ('Yard_Tyre', 42, 0, 21, 40), ('Yard_Tyre', 38, 3, 42, 15)]), 'Cylinders': dict(wall=True, items=[('Yard_Cylinder', None, -13, 0, 0), ('Yard_Cylinder', None, 13, 0, 0)]), 'HandTruck': one('HandTruck'), 'StepLadder': dict(wall=True, items=[('StepLadder', 52, 0, 0, 80)]),
    # Two: a third is more than a body steps up, and crooked ones are stairs to the paths.
    'Pallets': dict(wall=True, items=[('Yard_Pallet', 64, 0, 0, 0), ('Yard_Pallet', 62, 3, 15, 4)]), 'Car': dict(wall=False, items=[('Sedan_Body', 0, 0, 0, 0, 'shut')]), 'CarOnLift': dict(wall=False, items=[('CarLift', 0, 0, 0, 0), ('Sedan_Body', 0, 0, 0, 0)]), 'EngineHoist': dict(wall=False, items=[('EngineHoist', 0, 0, 0, 0), ('Engine', 56, 0, 140, 0)]),
    'Rack': dict(wall=True, items=[('Rack_Upright', None, y, 0, 0) for y in (-138, 138)] + [('Rack_Beams', 58, -138, z, 0) for z in (60, 190)] + [('Yard_Pallet', 58, -58, 62, 0), ('CardBox_A', 50, -70, 77, 0), ('CardBox_B', 60, -30, 77, 14), ('Yard_Crate', 58, 58, 62, 0, 'shut'), ('Yard_Pallet', 58, 60, 192, 0), ('CardBox_A', 58, 50, 207, 90)]),
    'Spool': dict(wall=False, items=[('Yard_Spool', 0, 0, 0, 0)]), 'Bins': dict(wall=True, items=[('Yard_Bin', None, -35, 0, 0), ('Yard_Bin', None, 35, 0, 6)]), 'Bags': dict(wall=True, items=[('Yard_Bag', 40, -30, 0, 0), ('Yard_Bag', 42, 34, 0, 130)]), 'Dumpster': one('Dumpster', look='Dumpster'),
    'Bench': one('StreetBench'), 'Plant': dict(wall=True, items=[('PlantPot', 30, 0, 0, 0)]), 'PlantBroken': dict(wall=True, items=[('PlantPot_Broken', 32, 0, 0, 40)]), 'Scaffold': dict(wall=True, items=[('Scaffold', 66, 0, 0, 90)]), 'Column': dict(wall=False, items=[('Column', 0, 0, 0, 0)]),
    # Low, for the middle of a room
    'TableTipped': dict(wall=False, middle=True, items=[('DiningTable', 36, 0, 0, 0, 'tipped'), ('WoodChair', 74, 48, 0, 150)]),
    'CounterIsland': dict(wall=False, middle=True, items=[('Counter', 0, y, 0, 0, 'shut') for y in (-81, 0, 81)]),
    # What is low has a use where it stands: whoever works there stands at it.
    'Reception': dict(wall=False, middle=True, items=[('FrontDesk', 0, 0, 0, 0), ('OfficeChair', -78, 24, 0, -160), ('Monitor', -10, -30, 75, 180), ('Phone', -14, 50, 75, 170)]),
    'SinkRow': dict(wall=False, middle=True, items=[('CounterSink', 0, y, 0, 0, 'shut') for y in (-41, 41)]),
    'CareDesk': dict(wall=False, middle=True, items=[('Counter', 0, y, 0, 0, 'shut') for y in (-41, 41)] + [('Monitor', -2, -44, 95, 0), ('CardBox_B', 2, 36, 95, 20)]),
    'CopyDesk': dict(wall=False, middle=True, items=[('Counter', 0, y, 0, 0, 'shut') for y in (-92, -11)] + [('Copier', -3, 86, 0, 0), ('CardBox_B', 2, -90, 95, 75)]),
    'SofaPair': dict(wall=False, middle=True, items=[('Sofa', 47, 0, 0, 0), ('Sofa', -47, 0, 0, 180)]), 'BenchPair': dict(wall=False, middle=True, items=[('StreetBench', 37, 0, 0, 0), ('StreetBench', -37, 0, 0, 180)]),
    'BoxStack': dict(wall=False, middle=True, items=[('CardBox_A', x, y, z, a) for x, y, z, a in ((-21, -31, 0, 90), (-21, 31, 0, 92), (21, -31, 0, 88), (21, 31, 0, 90), (-21, -30, 40, 86), (-20, 32, 40, 91), (21, 28, 40, 88))] + [('CardBox_B', 20, -34, 40, 20)]),
    'CrateStack': dict(wall=False, middle=True, items=[('Yard_Crate', x, y, z, 0, 'shut') for x, y, z in ((0, -34, 0), (0, 34, 0), (2, -32, 60), (-3, 35, 60))]), 'PalletPair': dict(wall=False, middle=True, items=[('BoxPallet', 0, -62, 0, 0), ('BoxPallet', 2, 62, 0, 180)]),
    'LabIsland': dict(wall=False, middle=True, items=[('LabBench', 40, 0, 0, 0, 'shut'), ('LabBench', -40, 0, 0, 180, 'shut'), ('Microscope', 43, 60, 91, 170), ('Centrifuge', -43, 30, 91, 180), ('LabStool', 104, 50, 0, 0), ('LabStool', -106, -40, 0, 20)]),
    'Gurney': dict(wall=False, middle=True, items=[('ClinicBed', 0, 0, 0, 0), ('IVStand', -60, 72, 0, 0)]), 'BookIsland': dict(wall=False, middle=True, items=[('Bookcase', x, y, 0, a) for x, a in ((17, 0), (-17, 180)) for y in (-51, 51)]),
    'TyreStacks': dict(wall=False, middle=True, items=[('Yard_Tyre', x, y, z, a) for y in (-68, 0, 68) for x, z, a in ((0, 0, 0), (2, 21, 40), (-2, 42, 15), (1, 63, 70))]), 'Tank': dict(wall=False, middle=True, items=[('Tank', 0, 0, 0, 0)]), 'Forklift': dict(wall=False, middle=True, items=[('Forklift', 0, 0, 0, 0)]),
    # And as tall as a wall: what breaks a hall in parts.
    'RackRow': dict(wall=False, middle=True, items=[('Rack_Upright', 0, y, 0, 0) for y in (-138, 138)] + [('Rack_Beams', 0, -138, z, 0) for z in (125, 250)] + [('BoxPallet', 0, -62, 0, 0), ('BoxPallet', 2, 62, 0, 180), ('Yard_Pallet', 0, -60, 127, 0), ('Yard_Pallet', 0, 60, 127, 0),
        ('CardBox_A', -26, -80, 142, 90), ('CardBox_A', 24, -58, 142, 84), ('CardBox_A', -10, -24, 142, 4), ('Yard_Crate', 0, 74, 142, 0, 'shut'), ('CardBox_B', 6, 28, 142, 20), ('Yard_Pallet', 0, -50, 252, 0), ('CardBox_A', 6, -60, 267, 10), ('CardBox_A', -8, -14, 267, -6)]),
    # What somebody put between themselves and the door, facing it, and where they sleep.
    'Barricade': dict(wall=False, items=[('DiningTable', 62, 0, 0, 0, 'tipped'), ('BoxPallet', -28, -76, 0, 4), ('Yard_Crate', -30, 28, 0, 0, 'shut'), ('Yard_Crate', -28, 94, 0, 6, 'shut'), ('Yard_Crate', -29, 60, 60, -4, 'shut'), ('CardBox_A', -34, 0, 56, 80), ('Yard_Tyre', 78, -104, 0, 0), ('Yard_Tyre', 80, -102, 21, 30)]),
    'Camp': dict(wall=True, items=[('Yard_Pallet', 53, -62, 0, 90), ('Yard_Pallet', 53, 60, 0, 89), ('Yard_Bag', 50, -96, 15, 80), ('Yard_Crate', 36, 158, 0, 90, 'shut'), ('Can', 28, 148, 57, 0), ('Can', 40, 152, 57, 0), ('Supply_Food', 34, 172, 57, 30), ('Supply_Medicine', 54, 166, 57, 12), ('CardBox_Open', 56, 226, 0, 15)]),
    'RoomKey': dict(wall=True, items=[('CardBox_A', 24, 0, 0, 86)], device=('RoomKey', (24, 0, 41), 20)),
    # Lockers, file cabinets and single shelves stand with their backs to a wall. What stands free is an
    # aisle: BookIsland in a library, the back-to-back shelves of the pharmacy and the racks of a store.
    # And out from a wall, to cross a passage from one to the next
    'BoxesOut': dict(wall=True, items=[('CardBox_A', x, y, z, a) for x, y, z, a in ((34, 0, 0, 2), (34, 2, 40, -3), (100, -2, 0, -2), (98, 1, 40, 4))]),
    'BenchesOut': dict(wall=True, items=[('StreetBench', 84, -37, 0, 270), ('StreetBench', 84, 37, 0, 90)]), 'PalletOut': dict(wall=True, items=[('BoxPallet', None, 0, 0, 0)]),
    'CratesOut': dict(wall=True, items=[('Yard_Crate', x, 0, z, 0, 'shut') for x, z in ((46, 0), (137, 0), (48, 60))]), 'CounterOut': dict(wall=True, items=[('Counter', x, 0, 0, 90, 'shut') for x in (42, 123)]),
    # Where a device goes: the device itself is an actor.
    'Generator': dict(wall=True, items=[], device=('Generator', (36, 0, 0), 0)), 'Radio': dict(wall=True, items=[('Yard_Crate', None, 0, 0, 0, 'shut')], device=('Radio', (46, 0, 58), 0)),
    # And what there is to take (LOOSE), at a height where it is seen.
    **{k: dict(wall=True, items=[('CardBox_A', 24, 0, 0, 86)], device=(k, (24, 3, 40 - PIECES['Throw_' + k]['box'][4]), a)) for k, a in (('Bottle', 0), ('Bait', 40), ('Brick', 65))},
}

def expand(piece, x, y, z, yaw, how=''):
    """A piece with what comes with it: (mesh, at, (pitch, yaw, roll))."""
    if how == 'tipped':
        if attached(piece): raise ValueError(piece + ' has parts, and cannot lie on its side')
        return [(piece, (x, y, z - PIECES[piece]['box'][0]), (90, yaw, 0))]
    out = [(piece, (x, y, z), (0, yaw, 0))]
    if how == 'shut' or piece == 'Sedan_Body': parts = shut(piece)
    else: parts = standing_open(piece)
    for mesh, at, r in parts: dx, dy = turn(at[0], at[1], yaw); out.append((mesh, (x + dx, y + dy, z + at[2]), (r[0], r[1] + yaw, r[2])))
    return out
def shut(piece):
    keep = dict(MOVES); MOVES.clear()
    try: return standing_open(piece)
    finally: MOVES.update(keep)

def tip(box, piece):
    """A box of a piece that lies on its side, before it is turned and placed."""
    x0, x1, y0, y1, z0, z1 = box; low = PIECES[piece]['box'][0]; return (-z1, -z0, y0, y1, x0 - low, x1 - low)
def laid(piece, how=''):
    """Its boxes, as it lies."""
    return [tip(b, piece) for b in blocks(piece)] if how == 'tipped' else blocks(piece)
def merge(boxes): return tuple((min if k % 2 == 0 else max)(b[k] for b in boxes) for k in range(6))
def made(name):
    """A set ready for the engine: wall, items, look, look_at, look_yaw, space, blocks, device, view, faces, middle."""
    s = FURNITURE[name]; look = s.get('look'); out = dict(wall=s['wall'], items=[], look=look, look_at=(0, 0, 0), look_yaw=0, blocks=[], device=None); space = []
    for it in s['items']:
        piece, x, y, z, yaw = it[:5]; laid = (lambda b: tip(b, piece)) if it[5:] == ('tipped',) else (lambda b: b)
        if x is None: x = 1 - PIECES[piece]['box'][0]
        space.append(turned(laid(PIECES[piece]['box']), (x, y, z), yaw)); mine = [turned(laid(b), (x, y, z), yaw) for b in blocks(piece)]
        if look and LOOKS[look] == piece and out['look_at'] == (0, 0, 0): out['look_at'] = (x, y, z); out['look_yaw'] = yaw
        else: out['items'] += expand(piece, x, y, z, yaw, it[5] if len(it) > 5 else '')
        out['blocks'] += mine
    if 'device' in s:
        what, at, yaw = s['device']; out['device'] = (what, at, yaw); b = turned(PIECES[what if what in PIECES else 'Throw_' + what]['box'], at, yaw); space.append(b)
        if at[2] == 0: out['blocks'].append(b)
    # Nothing goes into the wall: what is turned a little stands a little further from it.
    out['space'] = merge(space)
    # The room behind it is part of it.
    if s.get('deep'): out['space'] = (.5,) + out['space'][1:]
    out['view'] = turn(1, 0, s['view']) if 'view' in s else (0, 0); out['faces'] = s.get('faces'); out['middle'] = s.get('middle', False)
    off = max(0, .5 - out['space'][0]) if s['wall'] else 0
    if off:
        push = lambda b: (b[0] + off, b[1] + off) + tuple(b[2:]); step = lambda a: (a[0] + off,) + tuple(a[1:])
        out['space'] = push(out['space']); out['blocks'] = [push(b) for b in out['blocks']]; out['items'] = [(m, step(a), r) for m, a, r in out['items']]; out['look_at'] = step(out['look_at'])
        if out['device']: out['device'] = (out['device'][0], step(out['device'][1]), out['device'][2])
    return out
def emptied(look):
    """What somebody left of it, about its own pivot."""
    piece = LOOKS[look]; return dict(items=expand(piece, 0, 0, 0, 0), blocks=blocks(piece), space=tuple(PIECES[piece]['box']))

# --- Kinds of room: wall, floor, how full, and (set, chance, most) with a '!' for what goes in first ---
def kind(wall, floor, fill, sets, ceiling=True, small=False):
    return dict(small=small, wall=wall, floor=floor, fill=fill, ceiling=ceiling, sets=[(n.rstrip('!'), float(o), int(m), n.endswith('!')) for n, o, m in (t.split(':') for t in sets.split())])
# A '!' puts one in before anything else: said twice, two. The most is for rooms of 9 to 25 modules.
KINDS = {
    'Hallway': kind('Institution', 'Linoleum', .8, 'BoxesOut!:2:4 BenchPair!:2:4 PalletOut:1:3 LockersPlain:3:9 Chairs:2:5 Bins:1:5 Plant:1:5 PlantBroken:1:4 WaterCooler:1:2 Boxes:2:7 BoxOpen:1:4 Bench:2:5 Wheelchair:.4:2 SchoolDesksLost:3:7 TableTipped:3:6 BoxStack:1:3'),
    'Classroom': kind('Institution', 'Linoleum', 1.4, 'Board!:1:1 SchoolDesks!:5:6 TableTipped!:1:2 BoxStack!:1:2 SchoolDesksLost:3:4 Bookcase:2:4 Lockers:2:4 FileCabinet:1:2 Plant:1:2 Boxes:1:3 BoxOpen:.6:2 Bins:.6:2'),
    'ScienceRoom': kind('Institution', 'Linoleum', 1.4, 'LabIsland!:3:4 LabIsland!:3:2 BoardOnly!:1:1 LabBench!:2:4 SampleFreezer:1:2 FumeHood:1:3 Bookcase:1:3 FirstAid:1:1 Lockers:1:3 Cylinders:1:3 Boxes:1:3 Bins:.6:2 TableTipped:1:2'),
    'Library': kind('Institution', 'FloorWood', 1.5, 'BookIsland!:4:6 BookIsland!:3:3 BoxStack!:1:2 FileCabinet!:1:2 Bookcases!:3:6 Bookcase:3:6 Dining:1:3 Desk:1:2 Boxes:2:4 TableTipped:1:3 Copier:.6:1'),
    'Office': kind('Plaster', 'FloorWood', 1.5, 'CopyDesk!:1:2 Desk!:2:5 FileCabinets!:2:4 Bookcase:2:4 Copier:1:1 WaterCooler:1:1 Plant:1:3 FirstAid:.5:1 PlantBroken:.6:2 Boxes:1:4 BoxOpen:1:2 Chairs:.6:2 TableTipped:1:2 BoxStack:1:2'),
    'StaffRoom': kind('Institution', 'Linoleum', 1.4, 'CounterIsland!:1:2 Counters!:1:2 Dining!:2:3 SofaPair!:1:2 Vending:1:2 Sofa:1:2 Lockers:1:4 Fridge:1:1 Bins:1:3 Boxes:1:3 WaterCooler:.6:1 TableTipped:1:2 Plant:.6:2'),
    'Washroom': kind('WallTile', 'FloorTile', 1.4, 'SinkRow!:1:3 SinkRow!:1:1 Basin!:1:2 Toilet!:3:7 BasinPlain:2:5 MopBucket:1:1 Bins:.5:2 Lockers:1:3 Bench:.6:2 Boxes:.4:2', small=True),
    'Store': kind('Plaster', 'Concrete', 1.4, 'CrateStack!:2:4 RackRow!:1:2 CrateBoxes!:1:2 MetalShelf!:2:4 BoxStack:2:4 Toolbox:1:2 FileCabinet:1:2 MetalShelves:2:4 Crate:1:2 Boxes:2:5 StepLadder:1:1 HandTruck:1:1 Cylinders:.6:2 BoxOpen:1:2 MopBucket:.6:1 PalletPair:1:2'),
    'Ward': kind('Institution', 'Linoleum', 1.4, 'Gurney!:2:4 CareDesk!:1:2 MedTrolley!:1:2 ClinicBedScreen!:2:4 ClinicBed:2:5 MedCabinets:1:2 Wheelchair:1:3 FirstAid:1:1 BasinPlain:1:2 PrivacyScreen:2:5 Bins:.6:2 Boxes:.6:2 Chairs:.6:2'),
    'Exam': kind('Institution', 'Linoleum', 1.4, 'Gurney!:1:2 CareDesk!:1:2 MedCabinets!:1:2 ClinicBed!:1:3 Desk:1:2 MedTrolley:1:2 FirstAid:1:1 BasinPlain:1:2 PrivacyScreen:2:3 Chairs:1:2 FileCabinet:1:2 Wheelchair:.6:2 Boxes:.6:2'),
    'Pharmacy': kind('Institution', 'FloorTile', .95, 'Reception!:1:2 Till!:1:2 Coolers!:1:3 Gondola!:3:7 Gondolas!:3:7 CounterIsland!:1:3 PalletPair!:1:2 FirstAid:1:1 Chairs:1:3 Vending:.6:2 ShoppingCart:.8:4 Boxes:1:4 BoxPallet:1:3 Bins:.6:3 TableTipped:.6:2'),
    'Clinic': kind('Institution', 'Linoleum', .85, 'CounterOut!:2:5 BenchPair!:2:5 Reception!:1:1 BenchesOut:1:3 Chairs:2:5 Wheelchair:2:4 PlantBroken:1:2 Plant:1:4 Bins:1:4 Boxes:1:4 PrivacyScreen:2:5 ClinicBed:1:5'),
    'Bare': kind('Plaster', 'Concrete', 0, ''),
    'Service': kind('Plaster', 'Concrete', .8, 'CratesOut!:2:4 PalletOut:2:5 Boxes:2:5 CrateBoxes:1:2 MetalShelves:1:4 LockersPlain:1:2 MopBucket:1:1 HandTruck:1:2 Bins:1:2 BoxOpen:1:2 BoxPallet:2:5 BoxStack:2:4 Cylinders:.6:2'),
    'Hall': kind('Plaster', 'Linoleum', .6, 'BenchPair!:2:4 Reception!:1:2 BoxesOut!:1:3 BenchesOut!:1:2 Chairs:2:5 Plant:1:4 PlantBroken:1:2 WaterCooler:1:1 Bins:1:3 Boxes:1:2 BoxStack:1:2 TableTipped:1:3 Bench:1:2'),
    'Precinct': kind('Plaster', 'Linoleum', .8, 'BenchesOut!:2:4 BoxStack!:2:4 BoxesOut!:1:2 Chairs:2:5 LockersPlain:2:4 WaterCooler:1:2 Bins:1:3 Boxes:1:4 Plant:1:3 TableTipped:2:4 BenchPair:2:4 BoxPallet:1:2 Bench:1:2'),
    'LockerRoom': kind('WallTile', 'FloorTile', 1.35, 'BenchPair!:2:4 BenchPair!:2:1 Lockers!:3:5 LockersPlain:3:7 SinkRow!:1:2 Bench:2:3 Basin:1:2 BasinPlain:1:2 Bins:.6:2 Boxes:.6:2 TableTipped:.6:1'),
    'Evidence': kind('Plaster', 'Concrete', 1.4, 'BoxStack!:2:4 RackRow!:1:2 CrateStack!:1:3 EvidenceRack!:2:4 MetalShelves:2:5 FileCabinets:1:4 Boxes:2:5 CrateBoxes:1:2 PalletPair:1:2 Desk:.6:1'),
    'Armoury': kind('Plaster', 'Concrete', 1.35, 'CrateStack!:2:4 CounterIsland!:1:2 GunLocker!:2:4 EvidenceRack:1:3 MetalShelf:1:4 Toolbox:1:2 Crate:1:2 Boxes:1:4 LockersPlain:1:3 TableTipped:1:2 BoxStack:1:2'),
    'Cells': kind('Plaster', 'Concrete', 1.1, 'BenchPair!:1:3 CrateStack!:1:2 CellBunk!:2:5 Toilet!:1:2 Crate:1:2 Lockers:.7:2 Bags:.6:2 TableTipped:1:3 Boxes:1:3 Bins:.6:2 BenchPair:1:2'),
    'Market': kind('Plaster', 'FloorTile', .7, 'PalletPair!:2:5 BoxStack!:1:2 Coolers!:1:2 Till!:1:3 Coolers:2:5 Gondolas:3:8 Gondola:3:8 Vending:1:2 ShoppingCart:2:5 Boxes:1:5 BoxPallet:2:5 CratesOut:1:4 Crate!:1:3 Fridge:1:2 Bins:.6:3 CounterIsland!:1:3 BoxStack:1:3', False),
    'Dock': kind('Plaster', 'Concrete', 1.05, 'PalletPair!:2:3 RackRow!:1:2 Rack!:1:2 Crate!:1:2 Toolbox!:1:2 CrateStack!:2:4 Forklift!:1:1 BoxPallet:2:4 Pallets:1:3 HandTruck:1:2 CrateBoxes:1:2 Boxes:1:4 Cylinders:.7:2', False),
    # Low from one to the next all over the floor, and tall in between: nobody sees across it.
    'Workshop': kind('Plaster', 'Concrete', .85, 'RackRow!:2:4 RackRow!:2:2 CrateStack!:3:6 CrateStack!:2:2 PalletPair!:3:6 PalletPair!:2:2 TyreStacks!:3:6 TyreStacks!:2:2 Tank!:2:3 ToolCart!:1:2 TyreRack!:1:2 Toolbox!:2:2 CratesOut!:2:5 PalletOut!:2:5 Car:3:3 LockersPlain:.6:2 Lockers:1:2 Compressor:1:2 Tyres:1:4 EngineHoist:1:2 MetalShelves:1:4 Crate:1:2 Cylinders:1:3 Boxes:1:3', False),
    'Living': kind('Wallpaper', 'FloorWood', 1.4, 'SofaPair!:1:1 BoxStack!:1:2 Lounge!:1:1 Bookcase:1:3 Armchair:1:4 FloorLamp:1:2 Plant:1:2 Dining:1:1 Dresser:1:2 PlantBroken:.6:1 Boxes:1:2 TableTipped:1:2 Sofa:1:1'),
    'Kitchen': kind('Wallpaper', 'FloorTile', 1.35, 'CounterIsland!:1:2 Kitchen!:1:1 Counters:1:2 Dining!:2:2 Bins:1:2 MopBucket:.6:1 Boxes:1:3 Washer:.8:2 Fridge:.5:1 BoxOpen:.6:2 TableTipped:.6:1'),
    'Bedroom': kind('Wallpaper', 'FloorWood', 1.35, 'BoxStack!:1:2 Bed!:2:2 Wardrobe!:1:2 Dresser:2:2 Armchair:1:2 FloorLamp:1:2 Boxes:1:3 Bookcase:.6:2 TableTipped:.8:1 BoxOpen:.6:2'),
    'Bathroom': kind('WallTile', 'FloorTile', 1.25, 'SinkRow!:1:1 Basin!:1:2 Toilet!:1:2 Bathtub!:2:2 Washer:1:2 MopBucket:.6:1 Boxes:.4:2 Plant:.4:1 BasinPlain:1:1', small=True),
    'Hallroom': kind('Wallpaper', 'FloorWood', 1.1, 'TableTipped!:1:2 Dresser!:1:2 Chairs:1:2 Boxes:1:4 Plant:1:2 Bookcase:1:3 PlantBroken:.6:1 BoxStack!:1:2 BoxOpen:.6:2 SofaPair:.6:1', small=True),
    'Yard': kind('Brick', 'Concrete', 0, '', False),
    # Only its sets: the walls and the floor are of the room somebody shut themselves in.
    'Refuge': kind('Plaster', 'Concrete', .7, 'Camp!:1:1 CrateStack!:1:2 BoxStack!:1:2 Boxes:2:3 BoxOpen:1:2 Bags:1:2 TableTipped:1:1 PalletPair:1:1 Chairs:.6:1'),
}

# --- Key rooms: size in modules of 300, sides that open ((side, module)...; None is all), what is in them. ---
# Items as in the sets, by their own place; marks are (kind, what, x, y, z, yaw).
def placed(name, x, y, yaw=0):
    """A set of the middle, there."""
    out = []
    for it in FURNITURE[name]['items']: dx, dy = turn(it[1], it[2], yaw); out.append((it[0], x + dx, y + dy, it[3], it[4] + yaw) + tuple(it[5:]))
    return out
def bed(x, y, length=300, along='y'):
    """A raised flower bed that starts there."""
    return ('Planter_%d' % length, x, y, 0, 0 if along == 'y' else -90)
KEY_ROOMS = {
    # The school's patio: the ring sees all of it through its windows, and the flower beds hide who crosses.
    'Patio': dict(size=(5, 5), sky=True, items=[bed(430, 330), bed(1070, 330), bed(430, 870), bed(1070, 870), bed(600, 470, along='x'), bed(600, 1030, along='x'), ('Scaffold', 750, 750, 0, 0), ('StreetBench', 510, 480, 0, 0), ('StreetBench', 990, 1020, 0, 180), ('StreetBench', 990, 480, 0, 180),
        ('PlantPot', 430, 300, 0, 0), ('PlantPot', 1070, 1200, 0, 60), ('PlantPot_Broken', 1070, 290, 0, 20), ('PlantPot', 430, 1205, 0, 100), ('Yard_Spool', 260, 750, 0, 0), ('Yard_Bin', 1240, 700, 0, 0), ('Yard_Bag', 1230, 780, 0, 60), ('CardBox_A', 620, 900, 0, 20), ('Yard_Crate', 880, 610, 0, 0, 'shut')],
        opens=[(s, m) for s in range(4) for m in range(5)], marks=[('Body', '', 750, 620, 0, 70)]),
    # Medicine: shelves to hide behind, one way in from the corridor and one from the back.
    'Medicine': dict(size=(5, 5), sky=False, opens=[(s, m) for s in (0, 2, 3) for m in range(5) if (s, m) not in ((2, 4), (3, 4))], items=[('MetalShelf', x, y, 0, a) for x0, y0 in ((290, 330), (290, 850), (590, 300), (590, 1000), (900, 480), (900, 900)) for x, a in ((x0, 0), (x0 + 41, 180)) for y in (y0, y0 + 101)] +
        [('CardBox_B', 290, 430, 56, 10), ('CardBox_B', 331, 330, 100, 0), ('CardBox_B', 631, 1090, 56, 8), ('CardBox_B', 900, 500, 56, 4), ('ShopCounter', 1240, 640, 0, 180), ('ShopCounter', 1240, 783, 0, 180), ('Computer', 1244, 670, 100, 10)] + placed('CrateStack', 610, 700, 90) + placed('Gurney', 1140, 330, 90) + placed('BoxStack', 1130, 1140),
        marks=[('Search', 'SampleFreezer', 1459, 1220, 0, 180), ('Search', 'MedTrolley', 1467, 330, 0, 180)]),
    # The police hall: the desk in the middle and four columns.
    'Precinct': dict(size=(6, 5), sky=False, items=[('FrontDesk', x, 860, 0, -90) for x in (789, 1011)] + [('OfficeChair', 800, 935, 0, -80), ('OfficeChair', 1000, 950, 0, -120), ('Monitor', 770, 874, 75, 90), ('Phone', 870, 880, 75, 80), ('Monitor', 1040, 874, 75, 90)] + [('Column', x, y, 0, 0) for x in (470, 1330) for y in (420, 1080)] +
        placed('BenchPair', 640, 340) + placed('BenchPair', 1160, 340) + placed('CareDesk', 240, 850, 180) + placed('BoxStack', 1560, 640) + placed('BenchPair', 900, 450, 90) + placed('BenchPair', 420, 660) + placed('BenchPair', 1400, 860) + placed('TableTipped', 620, 1130, 180) + placed('BoxStack', 1190, 1160) +
        [('PlantPot_Broken', 1330, 370, 0, 0), ('CardBox_Open', 480, 1160, 0, 30)], marks=[('Body', '', 1060, 640, 0, 20)]),
    # The rows of the market.
    'Rows': dict(size=(8, 5), sky=False, doors=False, items=[('Gondola', x, y + (190 if k % 2 else 0), 0, 0) for k, x in enumerate((230, 620, 1010, 1400, 1790, 2180)) for y in (180, 304, 428, 830, 954, 1078)] + [('Can', x + 18, y, z, 0) for x, y, z in ((230, 190, 76), (230, 196, 76), (620, 634, 106), (1010, 960, 45), (1010, 930, 45), (1790, 190, 76))] +
        [('CanStack', 420, 320, 0, 0), ('CanStack', 1600, 1100, 0, 0), ('ShoppingCart', 820, 1290, 0, 80), ('ShoppingCart', 1980, 340, 0, 10)] + placed('BoxStack', 1205, 700) + placed('BoxStack', 2180, 740, 90) + placed('PalletPair', 230, 1340, 90), marks=[]),
    # The workshop's floor: two cars on their lifts, racks that cut it in parts, and something low every few
    # steps. No door leads straight to it.
    'Lift': dict(size=(8, 5), sky=False, doors=False, items=[(p, x, y, 0, a) for x, y, a in ((560, 420, 0), (1840, 1080, 180)) for p in ('CarLift', 'Sedan_Body')] + placed('RackRow', 1000, 330) + placed('RackRow', 1000, 1080) + placed('RackRow', 1440, 420) + placed('RackRow', 1440, 1170) + placed('RackRow', 420, 830, 90) + placed('RackRow', 1980, 660, 90) +
        placed('CrateStack', 200, 180) + placed('CrateStack', 1220, 760, 90) + placed('PalletPair', 700, 1080) + placed('PalletPair', 1700, 380) + placed('TyreStacks', 330, 1180, 90) + placed('TyreStacks', 2100, 300, 90) + placed('Tank', 1200, 1330) + placed('CrateStack', 770, 740, 90) + placed('CrateStack', 1660, 740, 90) + placed('CrateStack', 1220, 180, 90) +
        [('ToolCart', 870, 620, 0, 90), ('ToolCart', 1560, 880, 0, 90), ('EngineHoist', 2230, 1300, 0, 180), ('Yard_Spool', 160, 700, 0, 0), ('Yard_Tyre', 700, 1300, 0, 0)], marks=[]),
    # The yard between the two houses.
    'Backyard': dict(size=(9, 4), sky=True, opens=[(s, m) for s in (0, 1) for m in range(4)] + [(s, m) for s in (2, 3) for m in range(9)], items=[('SlatScreen', x, y, 0, a) for x, y, a in ((420, 600, 0), (780, 420, 90), (1130, 700, 0), (1130, 540, 0), (1620, 420, 0), (1620, 260, 0), (1960, 760, 90), (2300, 560, 0))] + [bed(560, 760, 300, 'x'), bed(1800, 440, 300, 'x'), bed(900, 330, 150), bed(1420, 860, 150)] +
        [('Sedan_Body', 1370, 540, 0, 90), ('Yard_Spool', 700, 590, 0, 0), ('Tank', 2160, 330, 0, 180), ('StreetBench', 980, 620, 0, 0), ('Yard_Bag', 300, 500, 0, 0), ('Yard_Bag', 310, 580, 0, 120), ('Yard_Pallet', 1660, 760, 0, 12), ('Yard_Tyre', 300, 850, 0, 0), ('Yard_Bin', 2420, 760, 0, 0)] + placed('CrateStack', 2030, 600) + placed('TyreStacks', 260, 300, 90),
        marks=[('Body', '', 1230, 330, 0, 130)]),
}

# A corridor is two modules wide: with furniture on one side, there is room to run past somebody who stands
# in the middle and catches at 100. A room is three at the least, and most are four by three or more.

# --- Versions. A sketch is letters on a grid, the street first; sizes and repeats have a digit for each column and row. ---
def zone(letter, kinds, most=0, least=2, shut=0, sky=False, passage=False, main=False): return dict(letter=letter, kinds=kinds.split(), most=most, least=least, shut=shut, sky=sky, passage=passage, main=main)
def link(a, b, kind='Door', least=1, most=1, inten=10, latched=False, far=False, once=False): return dict(a=a, b=b, kind=kind, least=least, most=most, inten=inten, latched=latched, far=far, once=once)
def post(duty, zones='', start=0): return dict(duty=duty, zones=zones, start=start)
RING = dict(
    zones=[zone('H', 'Hallway', passage=True), zone('C', 'Hallway', passage=True), zone('K', 'Yard', sky=True, passage=True), zone('F', 'Classroom Office Classroom StaffRoom', 18, 12), zone('L', 'Library Store', 25, 12, main=True), zone('R', 'ScienceRoom StaffRoom', 25, 12, main=True), zone('B', 'Classroom Washroom Store Office Classroom', 16, 12, main=True)],
    links=[link('H', ' ', 'Exit'), link('H', 'C', 'Wide'), link('C', 'K', 'Door', 2, 2, far=True), link('C', 'K', 'Window', 0, 0), link('F', 'C'), link('L', 'C'), link('R', 'C'), link('B', 'C'), link('F', 'F', 'Broken', inten=4), link('B', 'B', 'Broken', inten=4)])
# The way in is a room of its own, with a door to the hall and one to each wing: nobody is seen on arrival.
WINGS = dict(
    zones=[zone('H', 'Precinct', passage=True), zone('K', 'Hall', passage=True), zone('V', 'Precinct', passage=True), zone('W', 'Precinct', passage=True), zone('X', 'Store'), zone('A', 'Office Evidence Office', 20, 12), zone('B', 'LockerRoom Evidence Office', 20, 12), zone('D', 'Armoury Office Store', 16, 12, main=True), zone('E', 'Cells Evidence Office', 16, 12, main=True)],
    links=[link('H', ' ', 'Exit'), link('H', 'K'), link('H', 'A', once=True), link('H', 'B', once=True), link('V', 'K', once=True), link('W', 'K', once=True), link('X', 'K'), link('A', 'V', once=True), link('B', 'W', once=True), link('A', 'A'), link('B', 'B'), link('D', 'V'), link('E', 'W'), link('A', 'K', latched=True, far=True, once=True), link('B', 'K', latched=True, far=True, once=True), link('D', 'D', 'Broken', inten=4), link('E', 'E', 'Broken', inten=4)])
SHED = lambda floor: dict(
    zones=[zone('H', 'Service', passage=True), zone('G', floor, passage=True), zone('K', floor, passage=True), zone('O', 'Office'), zone('T', 'Store StaffRoom', 12, 9, main=True), zone('D', 'Dock', main=True)],
    links=[link('H', ' ', 'Exit', once=True), link('D', ' ', 'Exit', once=True), link('H', 'G'), link('H', 'O'), link('G', 'K', 'Open', 0, 0), link('O', 'G'), link('T', 'G'), link('D', 'G', 'Wide'), link('T', 'D', inten=8), link('T', 'T', 'Broken', inten=5)])
VERSIONS = {
    'Ring': dict(RING, name='School', sketches=[
            dict(rows=[f] * 4 + ['C' * 18] * 2 + ['LLLLCCKKKKKCCRRRRR'] * 5 + ['C' * 18] * 2 + ['B' * 18] * 4, cols='3' * 18) for f in ('FFFFFFFHHFFFFFFFFF', 'FFFFHHFFFFFFFFFFFF')],
        reserve=1, keys=['Patio'], outside='Brick', windows=['Wall_Window', 'Wall_WindowPair', 'Wall_WindowPair'], windows_in=6, boarded=4, holes=5, door='Wood', exit='Metal', containers=17,
        posts=[post('Patrol', 'C'), post('Guard', 'LRB'), post('Patrol', 'K'), post('Guard', 'LRB'), post('Guard', 'F'), post('Patrol', 'C')], zombies=(4, 6), devices=['Radio', 'Radio'], knocks='Bin CanStack MopBucket PlantPot'),
    'Corridor': dict(name='Pharmacy', sketches=[
            dict(rows=['S' * 13] * 4 + ['AAAACCDDDDDNN'] * 9 + ['BBBBCCKKKKKNN'] * 5, cols='3' * 13),
            dict(rows=['S' * 14] * 4 + ['AAAAACCDDDDDNN'] * 8 + ['BBBBBCCKKKKKNN'] * 5, cols='3' * 14)],
        zones=[zone('S', 'Pharmacy'), zone('C', 'Clinic', passage=True), zone('N', 'Service', passage=True), zone('A', 'Exam Ward Washroom Exam', 16, 12, shut=5), zone('D', 'Ward Exam Office Store', 20, 15, shut=5), zone('B', 'StaffRoom Office', 0), zone('K', 'Ward', main=True)],
        links=[link('S', ' ', 'Exit', once=True), link('C', 'S', once=True), link('N', 'S', once=True), link('K', 'C'), link('K', 'N'), link('A', 'C'), link('D', 'C'), link('B', 'C')],
        reserve=4, keys=['Medicine'], outside='Brick', windows=['Wall_Window', 'Wall_WindowHigh', 'Wall_Shopfront'], windows_in=4, boarded=6, holes=4, door='Wood', exit='Shop', containers=14,
        posts=[post('Guard', 'K'), post('Patrol', 'C'), post('Behind'), post('Guard', 'BAD', 5), post('Patrol', 'N')], zombies=(4, 5), devices=['Radio', 'Radio'], knocks='Bin CanStack IVStand PlantPot'),
    'Hall': dict(WINGS, name='Police', sketches=[
            dict(rows=['AAAAHHHHHHBBBB'] * 3 + ['AAAAKKKKKKBBBB'] * 5 + ['VVVVVVXXWWWWWW'] * 2 + ['D' * d + 'E' * (14 - d)] * 4, cols='3' * 14) for d in (7, 6, 8)],
        reserve=1, keys=['Precinct'], outside='Brick', windows=['Wall_Window', 'Wall_WindowHigh'], windows_in=4, boarded=4, holes=4, door='Metal', exit='Metal', containers=17,
        posts=[post('Patrol', 'K'), post('Guard', 'D'), post('Guard', 'E'), post('Guard', 'A'), post('Guard', 'B'), post('Patrol', 'VW')], zombies=(4, 6), devices=['Radio', 'Radio'], knocks='Bin CanStack FloorLamp PlantPot'),
    'Shed': dict(SHED('Market'), name='Market', sketches=[
            dict(rows=['OOOOHHHTTTTT'] * 3 + ['G' * 12] * 2 + ['GGKKKKKKKKGG'] * 5 + ['G' * 12] * 2 + ['TTTTTTDDDDDD'] * 3, cols='3' * 12),
            dict(rows=['OOOHHTTTT'] * 3 + ['G' * 9] * 2 + ['GGKKKKKGG'] * 8 + ['G' * 9] * 2 + ['TTTTTDDDD'] * 3, cols='3' * 9)],
        reserve=1, keys=['Rows'], outside='Corrugated', windows=['Wall_Shopfront', 'Wall_WindowHigh', 'Wall_WindowHigh'], windows_in=4, boarded=5, holes=8, door='Metal', exit='Shop', containers=14,
        posts=[post('Patrol', 'G'), post('Guard', 'OT'), post('Patrol', 'GK'), post('Guard', 'GD'), post('Guard', 'T')], zombies=(4, 6), devices=['Generator', 'Radio'], knocks='Bin CanStack TrafficCone'),
    'Workshop': dict(SHED('Workshop'), name='Workshop', sketches=[
            dict(rows=['OOOOHHHTTTTT'] * 3 + ['G' * 12] * 2 + ['GGKKKKKKKKGG'] * 5 + ['G' * 12] * 2 + ['TTTTTTDDDDDD'] * 3, cols='3' * 12)],
        reserve=1, keys=['Lift'], outside='Corrugated', windows=['Wall_WindowHigh'], windows_in=5, boarded=3, holes=8, door='Metal', exit='Metal', containers=14,
        posts=[post('Patrol', 'G'), post('Guard', 'OT'), post('Patrol', 'GK'), post('Guard', 'GD'), post('Guard', 'T')], zombies=(4, 6), devices=['Generator', 'Radio'], knocks='Bin CanStack TrafficCone'),
    'Homes': dict(name='Houses', sketches=[
            dict(rows=['A' * 9] * a + ['K' * 9] * 4 + ['B' * 9] * b, cols='3' * 9) for a, b in ((5, 5), (5, 6), (6, 5))],
        zones=[zone('A', 'Living Kitchen Hallroom Bathroom Bedroom', 14, 9), zone('B', 'Kitchen Bedroom Bathroom Living Hallroom', 14, 9, main=True), zone('K', 'Yard', sky=True, passage=True)],
        links=[link('A', ' ', 'Exit', once=True), link('A', 'A', 'Door', 1, 2), link('B', 'B', 'Door', 1, 2), link('A', 'K', 'Door', 2, 2, far=True, once=True), link('B', 'K', 'Door', 2, 2, far=True, once=True)],
        reserve=4, keys=['Backyard'], outside='Siding', windows=['Wall_Window'], windows_in=6, boarded=3, holes=6, door='Wood', exit='Wood', containers=14,
        posts=[post('Guard', 'B'), post('Patrol', 'K'), post('Guard', 'A'), post('Guard', 'B'), post('Patrol', 'K'), post('Guard', 'A')], zombies=(4, 6), devices=['Radio', 'Radio'], knocks='Bin CanStack FloorLamp PlantPot'),
}
# What only some visits have (FBuildingSurprises). Proposed numbers, not tuned.
SURPRISES = dict(return_odds=.33, lying_odds=.25, delay=2.0, unseen=700.0, clear=350.0, warning=2.0, infest=2,
                 lying=dict(wake_distance=260.0, rise_rate=1.4, ahead=100.0))

# What a shot brings in from the street (FBuildingHorde): by the first, the second...
# and after the last of them without end. Proposed numbers, not tuned.
HORDE = dict(brought=[1, 2, 3, 4], first_least=8.0, first_most=12.0, apart_least=1.0, apart_most=2.0, every_least=1.0, every_most=2.0,
             most_alive=15, most_dead=15, from_exit=1000.0)

# What there is to take, each on the box of its set, spread over the building: how many.
# The key is only where a door is locked.
LOOSE = {'Bottle': 7, 'Bait': 4, 'Brick': 6, 'RoomKey': 0}

# What falls over: (folder of Props, mesh, its noise, slower than this it stays up). Crouched is 150, a walk is 300.
KNOCKS = {'Bottle': ('HandItems', 'Throw_Bottle', 'FallGlass', 200), 'CanStack': ('Knockables', 'CanStack', 'FallCans', 200), 'FloorLamp': ('Knockables', 'FloorLamp', 'FallMetal', 200), 'PlantPot': ('Knockables', 'PlantPot', 'FallPot', 200),
          'TrafficCone': ('Knockables', 'TrafficCone', 'FallDull', 200), 'Bin': ('Yard', 'Yard_Bin', 'FallMetal', 200), 'IVStand': ('Clinic', 'IVStand', 'FallMetal', 200), 'MopBucket': ('Knockables', 'MopBucket', 'FallMetal', 200)}
# 27 m in the open, and half of it through each wall or closed door: heard in the next rooms.
KNOCK_LOUDNESS = 3.0
# How far a bait is smelled, through walls too.
BAIT_RADIUS = 1400.0
# What falls when somebody walks into it, where people pass: one for so many modules, and the fewest and the most.
KNOCK_ODDS = dict(modules=11, fewest=11, most=22)

# The dead of theirs that stay dead, one for so many modules: (animation, second of it). The first is how the one
# that is not dead lies, and half of them lie like it.
DEAD = dict(modules=20, fewest=7, most=13, poses=[('A_ZombieRest', 0), ('zom_3Death', 9), ('zom_3Crawl', 2.58)])

# What our zombies have of their own; the rest is of the project's (ZOMBIE_OF). They smell baits and
# no survivor, and take longer to be sure of whoever is far or crouched.
ZOMBIE_OF = {'Guard': ('EED_StationaryZombie', 'BP_StandingZombie'), 'Walker': ('EED_BasicZombie', 'BP_WanderingZombie')}
ZOMBIES = {'Guard': dict(time_to_confirm_seconds=2.7), 'Walker': dict(time_to_confirm_seconds=1.9)}
for z in ZOMBIES.values(): z.update(can_smell=True, smell_radius=0.0, far_confirm_scale=1.6, crouched_confirm_scale=1.5)

PLACES = {'School': 'Ring', 'Pharmacy': 'Corridor', 'PoliceStation': 'Hall', 'Market': 'Shed', 'Workshop': 'Workshop', 'Houses': 'Homes'}

def leaves_shut(k):
    """The ways into a key room, (side, module), whose leaf left open shuts part of it, hung on one side or the other."""
    W, H = k['size'][0] * 300, k['size'][1] * 300; nx, ny = W // 10 + 1, H // 10 + 1
    solid = [[False] * nx for _ in range(ny)]
    def block(c, b, room):
        for j in range(max(0, int((b[2] - room) // 10)), min(ny, int((b[3] + room) // 10) + 2)):
            for i in range(max(0, int((b[0] - room) // 10)), min(nx, int((b[1] + room) // 10) + 2)):
                if b[0] - room < i * 10 < b[1] + room and b[2] - room < j * 10 < b[3] + room: c[j][i] = True
    for b in ((-9, 9, 0, H), (W - 9, W + 9, 0, H), (0, W, -9, 9), (0, W, H - 9, H + 9)): block(solid, b, 55)
    for p, at, yaw, *how in [(i[0], i[1:4], *i[4:]) for i in k['items']] + [(m[1], m[2:5], m[5]) for m in k['marks'] if m[0] == 'Search']:
        for b in (turned(b, at, yaw) for b in laid(p, *how)):
            if b[4] < 192 and b[5] > 45: block(solid, b, 55)
    def flood(c, start):
        seen, todo = {start}, [start]
        while todo:
            i, j = todo.pop()
            for q in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
                if 0 <= q[0] < nx and 0 <= q[1] < ny and q not in seen and not c[q[1]][q[0]]: seen.add(q); todo.append(q)
        return seen
    whole = max((flood(solid, (i, j)) for j in range(6, ny, 7) for i in range(6, nx, 7) if not solid[j][i]), key=len)
    out = []
    for side, module in k.get('opens') or [(s, m) for s in range(4) for m in range(k['size'][1 if s < 2 else 0])]:
        middle, into = module * 300 + 150, 1 if side in (0, 2) else -1; wall = 0 if into > 0 else (W if side < 2 else H)
        for hinge in (middle - 60, middle + 60):
            run = sorted((wall, wall + into * 120)); c = [list(row) for row in solid]
            block(c, (run[0], run[1], hinge, hinge) if side < 2 else (hinge, hinge, run[0], run[1]), 47)
            start = (wall + into * 70, middle) if side < 2 else (middle, wall + into * 70); start = (start[0] // 10, start[1] // 10)
            left = [q for q in whole if not c[q[1]][q[0]]]
            if c[start[1]][start[0]] or len(flood(c, start)) < .97 * len(left): out.append((side, module)); break
    return out

if __name__ == '__main__':
    # What can be told without the engine.
    faults = []
    for n in FURNITURE:
        s = made(n)
        if s['look'] and s['look_at'] == (0, 0, 0) and n not in ('Desk',): faults.append('%s: no %s in it' % (n, s['look']))
        for p, at, r in s['items']:
            if p not in PIECES: faults.append('%s: no piece %s' % (n, p))
        if s['wall'] and s['space'][0] < -.5: faults.append('%s goes %.0f into the wall' % (n, -s['space'][0]))
    for k, v in KEY_ROOMS.items():
        for side, module in leaves_shut(v) if v.get('doors', True) else (): faults.append('%s: a door open on side %d, module %d shuts part of it' % (k, side, module))
    for k, v in KINDS.items():
        for s in v['sets']:
            if s[0] not in FURNITURE: faults.append('%s: no set %s' % (k, s[0]))
    for n, v in VERSIONS.items():
        letters = {z['letter'] for z in v['zones']}
        for z in v['zones']:
            for k in z['kinds']:
                if k not in KINDS: faults.append('%s: no kind %s' % (n, k))
        for l in v['links']:
            if l['a'] not in letters or l['b'] not in letters | {' '}: faults.append('%s: link %s%s' % (n, l['a'], l['b']))
        for s in v['sketches']:
            for r in s['rows']:
                if len(r) != len(s['cols']) or set(r) - letters - {' '}: faults.append('%s: row %s' % (n, r))
            if len(s.get('row_repeats', s['rows'])) != len(s['rows']) or len(s.get('row_sizes', s['rows'])) != len(s['rows']): faults.append('%s: repeats' % n)
        # No passage inside narrower than two modules.
        for s in v['sketches']:
            size = lambda t, n: [150 if c == '1' else 300 for c in t] if t else [300] * n
            wide, deep = size(s['cols'], 0), size(s.get('row_sizes'), len(s['rows']))
            def run(line, at, sizes):
                a = b = at
                while a and line[a - 1] == line[at]: a -= 1
                while b + 1 < len(line) and line[b + 1] == line[at]: b += 1
                return sum(sizes[a:b + 1])
            for j, r in enumerate(s['rows']):
                for i, c in enumerate(r):
                    if any(z['letter'] == c and z['passage'] and not z['sky'] for z in v['zones']) and min(run(r, i, wide), run([q[i] for q in s['rows']], j, deep)) < 600: faults.append('%s: %s is narrow at %d, %d' % (n, c, i, j))
        for k in v['knocks'].split():
            if k not in KNOCKS: faults.append('%s: no %s to knock over' % (n, k))
        for k in v['keys']:
            if k not in KEY_ROOMS: faults.append('%s: no key room %s' % (n, k))
    print('%d sets, %d looks, %d kinds, %d versions' % (len(FURNITURE), len(LOOKS), len(KINDS), len(VERSIONS)))
    print('\n'.join(faults) or 'DATA CHECK: PASS')

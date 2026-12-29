# The furniture of the test building, apart from its plan: rooms.json has one
# list per kind of room, in the room's own axes (0, 0 is its corner nearest the
# origin), and this turns a list into pieces with a place. No engine here:
# furnish_map.py places them, check_plan.py checks them.
#
# An item: "piece", and one of
#   "at": [x, y], "yaw"           free on the floor
#   "wall": side, "along": cm     its back on that wall ("off": cm away from it)
#   "on": id, "socket"            in a socket of another item
#   "on": id, "offset": [x, y]    on top of another item
# and maybe "z" (hung at that height), "slide" or "swing" (a leaf left open),
# "holds" (goes through what it holds), "flat" (the car's four tyres).
# "stand" is where a visitor of the room can stand.
import json, math, os
from plan import HALF, rooms
HERE = os.path.dirname(os.path.abspath(__file__))
YARDS = [('street', (-909, 0)), ('alley', (0, 1509))]    # what is outside, and its corner

with open(os.path.join(HERE, 'rooms.json'), encoding='utf-8') as f: LISTS = json.load(f)
with open(os.path.join(HERE, 'pieces.json'), encoding='utf-8') as f: PIECES = json.load(f)

# What comes with a piece, always: socket ('' for the same pivot), what goes in it.
SETS = {
    'Fridge': {'DoorLow': 'Fridge_DoorLow', 'DoorTop': 'Fridge_DoorTop'}, 'Stove': {'Door': 'Stove_Door'},
    'Counter': {'Door*': 'Cupboard_Door'}, 'CounterSink': {'Door*': 'Cupboard_Door'}, 'WallCupboard': {'Door*': 'Cupboard_Door'},
    'MedCabinet': {'Door': 'MedCabinet_Door'}, 'Locker': {'Door': 'Locker_Door'}, 'FileCabinet': {'Drawer*': 'FileCabinet_Drawer'}, 'Toolbox': {'Lid': 'Toolbox_Lid'},
    'Desk': {'Drawer*': 'Desk_Drawer'}, 'Monitor': {'': ['Monitor_Screen']}, 'Bookcase': {'Row0_0': 'Books_A', 'Row0_1': 'Books_C', 'Row1_0': 'Books_B', 'Row2_0': 'Books_C', 'Row2_1': 'Books_A', 'Row3_1': 'Books_B'},
    'WaterCooler': {'Bottle': 'WaterCooler_Bottle'}, 'Till': {'Drawer': 'Till_Drawer'}, 'Vending': {'': ['Vending_Glow', 'Vending_Glass']},
    'Cooler': {'': ['Cooler_Glow'], 'Door': 'Cooler_Door'}, 'Cooler_Door': {'': ['Cooler_Glass']}, 'MedTrolley': {'Drawer*': 'MedTrolley_Drawer'}, 'FirstAid': {'Door': 'FirstAid_Door'},
    'Pipe_Valve': {'Wheel': 'Pipe_Wheel'}, 'Dumpster': {'Lid*': 'Dumpster_Lid'}, 'StreetLamp': {'': ['StreetLamp_Lens']}, 'PowerBox': {'Door': 'PowerBox_Door'},
    'TV': {'': ['TV_Screen']}, 'TVStand': {'Door*': 'TVStand_Door'}, 'FloorLamp': {'': ['FloorLamp_Shade']}, 'MopBucket': {'Mop': 'Mop'},
    'Wardrobe': {'Door*': 'Wardrobe_Door'}, 'Dresser': {'Drawer*': 'Dresser_Drawer'}, 'Nightstand': {'Drawer': 'Nightstand_Drawer'},
    'Toilet': {'Seat': 'Toilet_Seat', 'Lid': 'Toilet_Lid'}, 'Washer': {'Door': 'Washer_Door'}, 'GunLocker': {'Door': 'GunLocker_Door'}, 'EvidenceRack': {'Door*': 'EvidenceRack_Door'},
    'CarLift': {'': ['CarLift_Arms']}, 'ToolCart': {'Drawer*': 'ToolCart_Drawer'}, 'LabBench': {'Door*': 'LabBench_Door'}, 'Centrifuge': {'Lid': 'Centrifuge_Lid'},
    'FumeHood': {'': ['FumeHood_Sash', 'FumeHood_Sash_Glass']}, 'SampleFreezer': {'Door': 'SampleFreezer_Door'}, 'Forklift': {'': ['Forklift_Forks']}, 'PalletJack': {'Handle': 'PalletJack_Handle'},
    'Sedan_Body': {'Bonnet': 'Sedan_Bonnet', 'Boot': 'Sedan_Boot', 'Wheel*': 'Sedan_Wheel', '': ['Sedan_Crack']},
    'Fence_300': {'': ['Fence_300_Mesh']}, 'Fence_Gate': {'': ['Fence_Gate_Mesh']}, 'Yard_Crate': {'': [('Yard_Crate_Lid', 56)]}, 'Yard_Bin': {'': [('Yard_Bin_Lid', 86)]},
}
BACK = {'x0': 0, 'x1': 180, 'y0': 90, 'y1': -90}    # a wall, and the yaw of what leans on it


def turn(x, y, yaw):
    a = math.radians(yaw); return x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)


def furniture(kind):
    """The pieces of one kind of room in its own axes, with what comes with each: dicts of piece, x, y, z, yaw, roll, of (the item it belongs to), item."""
    out, known = [], {}
    size = LISTS[kind]['size']
    def add(piece, x, y, z, yaw, roll, item, of, flat=False):
        me = dict(piece=piece, x=x, y=y, z=z, yaw=yaw, roll=roll, item=item, of=of); out.append(me)
        for socket, what in SETS.get(piece, {}).items():
            if socket == '':
                for w in what:
                    w, up = w if isinstance(w, tuple) else (w, 0); add(w, x, y, z + up, yaw, roll, item, of)
                continue
            for name, s in PIECES[piece]['sockets'].items():
                if name == socket or socket.endswith('*') and name.startswith(socket[:-1]):
                    dx, dy = turn(s[0], s[1], yaw); add('Sedan_WheelFlat' if flat and what == 'Sedan_Wheel' else what, x + dx, y + dy, z + s[2], yaw + s[3], roll + s[5], item, of)
        return me
    for n, it in enumerate(LISTS[kind]['items']):
        piece = it['piece']; box = PIECES[piece]['box']; z = it.get('z', 0); yaw = it.get('yaw', 0); of = None
        if 'wall' in it:
            side = it['wall']; yaw = BACK[side]; back = (HALF - box[0] if box[0] < 0 else HALF) + it.get('off', 0)
            if LISTS[kind].get('outside'): back += 1
            x, y = {'x0': (back, it['along']), 'x1': (size[0] - back, it['along']), 'y0': (it['along'], back), 'y1': (it['along'], size[1] - back)}[side]
        elif 'on' in it:
            p = known[it['on']]; of = p['item']
            if 'socket' in it:
                s = PIECES[p['piece']]['sockets'][it['socket']]; dx, dy = turn(s[0], s[1], p['yaw']); x, y, z = p['x'] + dx, p['y'] + dy, p['z'] + s[2]; yaw += p['yaw'] + s[3]
            else: dx, dy = turn(*it['offset'], p['yaw']); x, y, z = p['x'] + dx, p['y'] + dy, p['z'] + it.get('height', PIECES[p['piece']]['box'][5]); yaw += p['yaw']
            if 'slide' in it: dx, dy = turn(0, it['slide'], yaw); x += dx; y += dy
            yaw += it.get('swing', 0)
        else: x, y = it['at']
        if it.get('flat'): z -= 7.4
        me = add(piece, x, y, z, yaw, 0, n, of, it.get('flat', False))
        if 'id' in it: known[it['id']] = me
    return out


def places():
    """The rooms of the plan and what is outside."""
    return rooms() + [dict(kind=k, at=(x, y, -5), size=tuple(LISTS[k]['size']), doors=[], high=10000) for k, (x, y) in YARDS]

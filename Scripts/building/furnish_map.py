# The test building with its furniture (rooms.json), by day and by night:
# /Game/Cycle/BuildingKit/Maps/L_BuildingTest and L_BuildingTest_Night.
# Check the lists first: python Scripts/building/check_plan.py
# Run: bash Scripts/building/run-py.sh furnish_map.py
import os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'building'))
from build_map import building, cam, eas, log, mesh, new_level, rot, save, spawn, V
from furniture import LISTS, PIECES, furniture, places, turn
from kit_list import SOLID

def furnish():
    count = 0
    for room in places():
        kind = room['kind']; ox, oy, oz = room['at']; inside = not LISTS[kind].get('outside')
        for p in furniture(kind):
            piece = p['piece']; a = mesh(PIECES[piece]['path'], (ox + p['x'], oy + p['y'], oz + p['z']), rot(p['yaw'], 0, p['roll']), 'Furniture/' + kind, solid=piece in SOLID)
            a.set_editor_property('tags', ['Furniture', 'Piece.' + piece]); count += 1
        for t in (a for a in eas.get_all_level_actors() if a.actor_has_tag('Room.' + kind)):
            t.set_actor_location(V(ox + LISTS[kind]['stand'][0], oy + LISTS[kind]['stand'][1], oz + 100), False, False)
        if inside:
            # From the corner of a door, at the eyes' height, towards the far corner.
            w, d = room['size']; x, y, side, _ = room['doors'][0]
            at = {'x0': (25, y), 'x1': (w - 25, y), 'y0': (x, 25), 'y1': (x, d - 25)}[side]
            look = (w * .5, d * .5) if side in ('y0', 'y1') and abs(x - w / 2) < 60 else (w - at[0], d - at[1])
            cam('Room_' + kind, (ox + at[0], oy + at[1], oz + 175), (ox + look[0], oy + look[1], oz + 60), 95)
            cam('Above_' + kind, (ox + w * .06, oy + d * .06, oz + room['high'] - 25), (ox + w * .6, oy + d * .6, oz), 100)
    cam('Street', (-900, -200, 230), (-200, 1300, 60), 80); cam('Street_B', (-900, 3300, 230), (0, 2000, 80), 80); cam('Alley', (-250, 1750, 190), (700, 1750, 80), 80)
    return count

if __name__ == '__main__':
    for name, night in (('L_BuildingTest', False), ('L_BuildingTest_Night', True)):
        path = new_level(name); kit = building(night); log('%d pieces of the kit, %d of furniture' % (kit, furnish())); save(path)
    log('DONE')

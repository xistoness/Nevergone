# The test building of the kit (plan.py) as a level, without furniture:
# /Game/Cycle/BuildingKit/Maps/L_BuildingShell. The furnished ones are made by
# furnish_map.py, with what is here. In the shell, behind the building, stand
# the same walls three times: as they are, with the texture moved from one
# module to the next, and with decals.
# Run: bash Scripts/building/run-py.sh build_map.py
import math, os, random, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'building'))
from kit_list import ROOT
from plan import BLOCKS, CORRIDOR_LAMPS, M, STOREY, kit, rooms
def log(m): unreal.log('[night] ' + str(m))
EAL, V, R = unreal.EditorAssetLibrary, unreal.Vector, unreal.Rotator
MATERIALS = ROOT + '/Materials/MI_Surface_'
LIGHT = '/Game/Night/Props/Lights/SM_'
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def load(p):
    a = unreal.load_asset(p)
    if not a: raise RuntimeError('missing ' + p)
    return a
def rot(yaw=0, pitch=0, roll=0): return R(roll, pitch, yaw)

FOLDER = {'ShopWindow': 'Props/Openings', 'RoomDoor': 'Props/RoomDoors'}
def piece_path(piece): return '%s/%s/SM_%s' % (ROOT, FOLDER.get(piece.split('_')[0], 'Building'), piece)

def spawn(cls, loc, r=None, label=None, folder='Scene'):
    a = eas.spawn_actor_from_class(cls, V(*loc), r or rot())
    if label: a.set_actor_label(label)
    a.set_folder_path(folder); return a
def mesh(path, loc, r=None, folder='Kit', materials=None, solid=True, scale=None):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(*loc), r or rot()); c = a.static_mesh_component; c.set_static_mesh(load(path))
    for slot, m in (materials or {}).items(): c.set_material(slot, m)
    if scale: a.set_actor_scale3d(V(*scale))
    if not solid: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_editor_property('can_ever_affect_navigation', False)
    a.set_folder_path(folder); return a

FLOORS = {'kitchen': 'FloorTile', 'bathroom': 'FloorTile', 'ward': 'FloorTile', 'shop': 'FloorTile', 'living': 'FloorWood', 'bedroom': 'FloorWood', 'office': 'FloorWood'}
def wear(piece, group):
    # The slots that are not what the mesh came with.
    s = lambda n: load(MATERIALS + n); kind, _, rest = group.partition('/')
    if piece.startswith('Wall_') and kind == 'inside': return {0: s('Plaster')}
    if piece.startswith('Wall_') and rest == 'hall': return {0: s('Corrugated'), 1: s('Concrete')}
    if kind == 'floors': return {0: s(FLOORS.get(rest, 'Concrete'))}
    if kind == 'roof' and piece == 'Floor_300': return {0: s('Concrete')}
    return None

def shift(actor, du, dv):
    c = actor.static_mesh_component; c.set_default_custom_primitive_data_float(0, du); c.set_default_custom_primitive_data_float(1, dv)

WARM = unreal.Color(r=255, g=206, b=150, a=255)
def lamp(x, y, z, high, cd):
    a = spawn(unreal.PointLight, (x, y, z + high - 60), folder='Lights'); c = a.get_component_by_class(unreal.PointLightComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    for k, v in dict(intensity_units=unreal.LightUnits.CANDELAS, intensity=cd * (3 if high > 400 else 1), attenuation_radius=high * 3, light_color=WARM, cast_shadows=False).items(): c.set_editor_property(k, v)
    for part in ('Pendant', 'Pendant_Bulb'):
        # Off the lamp's channel, like the night's: a hand from its own light, the shade comes out white.
        c = mesh(LIGHT + part, (x, y, z + high), folder='Lights', solid=False).static_mesh_component
        ch = unreal.LightingChannels(); ch.set_editor_property('channel0', False); ch.set_editor_property('channel1', True); c.set_editor_property('lighting_channels', ch)

def cam(name, loc, look, fov=80):
    d = [look[i] - loc[i] for i in range(3)]
    a = spawn(unreal.CameraActor, loc, rot(math.degrees(math.atan2(d[1], d[0])), math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))), 'Cam_' + name, 'Cameras')
    a.set_editor_property('tags', ['Shot.' + name]); a.camera_component.set_editor_property('field_of_view', fov); a.camera_component.set_editor_property('constrain_aspect_ratio', False)

def daylight():
    a = spawn(unreal.DirectionalLight, (0, 0, 3000), rot(35, -48), 'Sun', 'Sky'); c = a.get_component_by_class(unreal.DirectionalLightComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property('intensity', 8.0); c.set_editor_property('atmosphere_sun_light', True)
    spawn(unreal.SkyAtmosphere, (0, 0, 0), None, 'Atmosphere', 'Sky')
    a = spawn(unreal.SkyLight, (0, 0, 1500), None, 'SkyLight', 'Sky'); c = a.get_component_by_class(unreal.SkyLightComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property('real_time_capture', True)

def new_level(name):
    path = '%s/Maps/%s' % (ROOT, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    if not les.new_level(path): raise RuntimeError('no new level ' + path)
    return path

def building(night=False):
    pieces = kit(); rnd = random.Random(11)
    for piece, x, y, z, yaw, group in pieces:
        a = mesh(piece_path(piece), (x, y, z), rot(yaw), 'Kit/' + group.split('/')[0], wear(piece, group), piece not in ('RoomDoor_Frame', 'ShopWindow_Frame', 'ShopWindow_GlassBroken'))
        # One number for all the sides of a wall: by what the bricks and the ribs repeat.
        if piece.startswith('Wall_') and piece != 'Wall_Post': shift(a, *SHIFTS['Brick'](rnd, 0))
    mesh('/Engine/BasicShapes/Cube', (600, 1600, -55), None, 'Scene', {0: load('/Game/Night/Materials/M_Ground')}, scale=(70, 80, 1))
    for r in rooms():
        lamp(r['at'][0] + r['size'][0] / 2, r['at'][1] + r['size'][1] / 2, r['at'][2], r['high'], 7 if night else 26)
        t = spawn(unreal.TargetPoint, (r['at'][0] + r['size'][0] / 2, r['at'][1] + r['size'][1] / 2, r['at'][2] + 100), None, 'Room_' + r['kind'], 'Rooms'); t.set_editor_property('tags', ['Room', 'Room.' + r['kind']])
    for b, s, x, y in CORRIDOR_LAMPS:
        at = next(k['at'] for k in BLOCKS if k['name'] == b); lamp(at[0] + x, at[1] + y, s * STOREY, 300, 4 if night else 14)
    if night: spawn(unreal.load_class(None, '/Script/Nevergone.NightSky'), (0, 0, 0), None, 'Sky', 'Sky')
    else: daylight()
    # Only for its navmesh: it makes one, and its bounds, when the level starts.
    sh = spawn(unreal.load_class(None, '/Script/Nevergone.NightShelter'), (0, 0, 0), None, 'Navmesh'); sh.set_editor_property('nav_extent', V(2600, 3700, 900))
    # In the project's grain of 10 by 10, a body of 192 does not fit under a doorway of 204,
    # and one of 42 loses its way half up the stairs, 120 wide.
    sh.set_editor_property('nav_cell', unreal.Vector2D(5, 5))
    spawn(unreal.PlayerStart, (-420, 700, 100), rot(0), 'Start')
    # The survivor of the excursion, with its cover and its camera, as in Level_01.
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    w.get_world_settings().set_editor_property('default_game_mode', EAL.load_blueprint_class('/Game/Blueprints/GameMode/BP_ExcursionGameMode'))
    cam('Kit_Front', (-1500, -350, 520), (500, 1100, 250)); cam('Kit_Back', (2900, -500, 700), (500, 1300, 200)); cam('Kit_Top', (-1700, 1600, 2600), (700, 1600, 0), 90)
    cam('Kit_Corner', (-260, -260, 170), (0, 0, 230), 60); cam('Kit_Storeys', (-330, 330, 200), (0, 600, 330), 60); cam('Kit_Hall', (-420, 1700, 240), (100, 2100, 330), 70)
    cam('Kit_Stairs', (30, 850, 165), (520, 660, 170), 85); cam('Kit_StairsTop', (1000, 850, 500), (400, 680, 330), 80); cam('Kit_Collapse', (610, 830, 165), (1050, 750, 110), 85)
    cam('Kit_Seam', (520, 830, 160), (700, 900, 160), 60)
    return len(pieces)

def save(path):
    log('saved %s %s, %d actors' % (path, les.save_current_level(), len(eas.get_all_level_actors())))

# --- The repetition: five modules of a wall, three ways ---
MARKS = {'Corrugated': ['Rust', 'Damp', 'Rust', 'Leaves'], 'Plaster': ['Damp', 'Peel', 'Crack', 'Soot'], 'Brick': ['Damp', 'Leaves', 'Soot', 'Damp']}
def walls_apart():
    rnd = random.Random(3)
    for n, surface in enumerate(MARKS):
        for way, how in enumerate(('Plain', 'Shift', 'Decals')):
            x, y = 3600 + 1500 * n, -1500 + 1900 * way
            for k in range(5):
                a = mesh(piece_path('Wall_300'), (x, y + k * M, -5), None, 'Repetition', {0: load(MATERIALS + surface)})
                if how == 'Shift': shift(a, *SHIFTS[surface](rnd, k))
                if how == 'Decals' and k < 4:
                    d = spawn(unreal.DecalActor, (x + 12, y + k * M + rnd.uniform(60, 330), rnd.uniform(60, 210)), rot(180, 0, rnd.choice((-8, 0, 6))), folder='Repetition')
                    c = d.decal; c.set_decal_material(load(ROOT + '/Materials/MI_Decal_' + MARKS[surface][k])); c.set_editor_property('decal_size', V(16, rnd.uniform(70, 130), rnd.uniform(70, 130)))
            cam('Repeat_%s_%s' % (surface, how), (x + 1050, y + 750, 260), (x, y + 750, 140), 75)
    mesh('/Engine/BasicShapes/Cube', (6000, 1200, -55), None, 'Repetition', {0: load('/Game/Night/Materials/M_Ground')}, scale=(60, 60, 1))
# In parts of 300 cm, by what each texture repeats of itself (its ribs, its courses), so that the pattern still meets at the edge.
SHIFTS = {'Corrugated': lambda r, k: (r.randrange(12) / 12, 0), 'Plaster': lambda r, k: (r.random(), r.random()), 'Brick': lambda r, k: (r.randrange(6) / 6, r.randrange(1, 10) * 0.1)}

if __name__ == '__main__':
    path = new_level('L_BuildingShell'); log('%d pieces of the kit' % building()); walls_apart(); save(path); log('DONE')

# The key rooms (Maps/Rooms/L_Room_<name>, each with its KR_<name>), the empty
# level the buildings are put in (Maps/L_Building) and DA_Building, all from
# building_data.py. Run import_kit.py, build_actors.py and build_lying.py first, then:
# bash Scripts/building/run-py.sh build_data.py
import os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'building'))
import building_data as B
from kit_list import ROOT, SURFACES
from build_map import daylight, load as need, mesh, new_level, rot, save, spawn
def log(m): unreal.log('[night] ' + str(m))
EAL, V, R = unreal.EditorAssetLibrary, unreal.Vector, unreal.Rotator
DATA, ACTORS = ROOT + '/Data', ROOT + '/Actors'

def data(name, folder, kind):
    path = '%s/%s' % (folder, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    c = unreal.load_class(None, '/Script/Nevergone.' + kind); f = unreal.DataAssetFactory(); f.set_editor_property('data_asset_class', c)
    a = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, c, f)
    if not a: raise RuntimeError('could not create ' + name)
    return a
def struct(cls, **k): s = cls(); s.set_editor_properties(k); return s
def rotator(r): return R(pitch=r[0], yaw=r[1], roll=r[2])
def box(b): return struct(unreal.Box, min=V(b[0], b[2], b[4]), max=V(b[1], b[3], b[5]), is_valid=True)
def soft(path): return unreal.SoftObjectPath('%s.%s' % (path, path.split('/')[-1]))
def asset(piece): return need(B.PIECES[piece]['path'])
def item(i): return struct(unreal.BuildingItem, piece=i[0], at=V(*i[1]), turn=rotator(i[2]))
def cls(path): return unreal.EditorAssetLibrary.load_blueprint_class(path)

# --- What opens ---
def look(name):
    parts = []
    for part in B.attached(B.LOOKS[name]):
        piece, on, socket, offset, move, share = part; turn, slide = B.move_of(part)
        parts.append(struct(unreal.ContainerPart, mesh=asset(piece), on=on, socket=socket or 'None', offset=V(*offset), turn=rotator(turn), slide=V(*slide)))
    return struct(unreal.ContainerLook, body=asset(B.LOOKS[name]), parts=parts, **(dict(padlock=asset('Padlock')) if name in B.LOCKABLE else {}))

def fixed(s):
    """A set of building_data.py, for the engine."""
    d = s.get('device')
    return struct(unreal.BuildingSet, wall=s.get('wall', True), items=[item(i) for i in s['items']], look=s.get('look') or 'None', look_at=V(*s.get('look_at', (0, 0, 0))), look_turn=rotator((0, s.get('look_yaw', 0), 0)),
                  space=box(s['space']), blocks=[box(b) for b in s['blocks']], **(dict(device=d[0], device_at=V(*d[1])) if d else {}))

def mark(kind, what, x, y, z, yaw): return struct(unreal.BuildingMark, kind=kind, what=what or 'None', at=struct(unreal.Vector3f, x=x, y=y, z=z), yaw=yaw)

# --- The key rooms ---
rooms = {}
for name, k in B.KEY_ROOMS.items():
    path = new_level('Rooms/L_Room_' + name); blocks = []
    for piece, x, y, z, yaw in k['items']:
        for p, at, r in B.expand(piece, x, y, z, yaw): mesh(B.PIECES[p]['path'], at, rotator(r), 'Room', solid=p == piece or bool(B.blocks(p)))
        blocks += [B.turned(b, (x, y, z), yaw) for b in B.blocks(piece)]
    save(path)
    rooms[name] = data('KR_' + name, DATA, 'BuildingKeyRoom')
    rooms[name].set_editor_properties(dict(level=soft(path), size=unreal.IntPoint(*k['size']), openings=[unreal.IntPoint(*o) for o in k.get('opens', [])], blocks=[box(b) for b in blocks], marks=[mark(*m) for m in k['marks']]))
    EAL.save_loaded_asset(rooms[name])

# --- The level any building is put in: the light, and the ground far around ---
path = new_level('L_Building')
mesh('/Engine/BasicShapes/Cube', (0, 1500, -80), None, 'Ground', {0: need(ROOT + '/Materials/MI_Surface_Asphalt')}, scale=(300, 300, 1), solid=False)
daylight()
# The sun comes in through what is broken; the rest is half dark, never black.
air = spawn(unreal.PostProcessVolume, (0, 0, 0), None, 'Air', 'Sky'); air.set_editor_property('unbound', True)
s = air.get_editor_property('settings')
for k, v in dict(lumen_skylight_leaking=.65, auto_exposure_min_brightness=-1.5, auto_exposure_max_brightness=9.0, auto_exposure_bias=0.4, vignette_intensity=.4).items():
    s.set_editor_property('override_' + k, True); s.set_editor_property(k, v)
air.set_editor_property('settings', s)
spawn(unreal.PlayerStart, (0, 0, 100), rot(90), 'Start')
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings().set_editor_property('default_game_mode', cls('/Game/Blueprints/GameMode/BP_ExcursionGameMode'))
save(path)

# --- The zombies: the project's, with our numbers ---
def zombie(name):
    numbers, body = B.ZOMBIE_OF[name]; mine = []
    for source, path in (('/Game/Data/ExplorationEnemyDefinition/' + numbers, '%s/ZD_%s' % (DATA, name)), ('/Game/Blueprints/Characters/ExplorationEnemies/' + body, '%s/Zombies/BP_Zombie_%s' % (ROOT, name))):
        if EAL.does_asset_exist(path): EAL.delete_asset(path)
        a = EAL.duplicate_asset(source, path)
        if not a: raise RuntimeError('no copy of ' + source)
        mine.append(a)
    definition, bp = mine
    definition.set_editor_properties(B.ZOMBIES[name]); EAL.save_loaded_asset(definition)
    made = unreal.get_default_object(cls(bp.get_path_name().split('.')[0])); made.set_editor_property('definition', definition)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp); EAL.save_loaded_asset(bp)
    c = cls(bp.get_path_name().split('.')[0])
    if unreal.get_default_object(c).get_editor_property('definition') != definition: raise RuntimeError('BP_Zombie_%s did not take its numbers' % name)
    return c

# --- DA_Building ---
# Third party, like the night's, until there is one of ours.
BLOOD = '/Game/BloodPack_SplattersAndFlowingsAdditionalMaterials/4096x4096/Splatters/MI_Splatter_Decal_1'
survivor = cls('/Game/Blueprints/Characters/NPC/BP_SurvivorNPC')
if not unreal.get_default_object(survivor).get_editor_property('dialogue_entry_points'): raise RuntimeError('the survivor has nothing to say')
D = unreal.EBuildingDuty if hasattr(unreal, 'EBuildingDuty') else unreal.BuildingDuty
O = unreal.EBuildingOpening if hasattr(unreal, 'EBuildingOpening') else unreal.BuildingOpening
def version(n, v):
    sketches = [struct(unreal.BuildingSketch, rows=s['rows'], column_sizes=s['cols'], row_sizes=s.get('row_sizes', ''), column_repeats=s.get('col_repeats', ''), row_repeats=s.get('row_repeats', '')) for s in v['sketches']]
    zones = [struct(unreal.BuildingZone, letter=z['letter'], kinds=z['kinds'], most=z['most'], least=z['least'], shut_in_ten=z['shut'], sky=z['sky'], passage=z['passage'], main=z['main']) for z in v['zones']]
    links = [struct(unreal.BuildingLink, to=l['b'], kind=getattr(O, l['kind'].upper()), least=l['least'], most=l['most'], InTen=l['inten'], latched=l['latched'], far=l['far'], once=l['once'], **{'From': l['a']}) for l in v['links']]
    posts = [struct(unreal.BuildingPost, duty=getattr(D, p['duty'].upper()), zones=p['zones'], **{'From': p['start']}) for p in v['posts']]
    return struct(unreal.BuildingVersion, name=unreal.Text(v['name']), sketches=sketches, zones=zones, links=links, key_rooms=[rooms[k] for k in v['keys']], outside=v['outside'], windows_in_ten=v['windows_in'], windows=v['windows'], boarded_in_ten=v['boarded'], holes=v['holes'],
                  door=v['door'], exit=v['exit'], two_ways=v.get('two_ways', True), containers=v['containers'], posts=posts, fewest_zombies=v['zombies'][0], most_zombies=v['zombies'][1], devices=v['devices'], reserve_seed=v.get('reserve', 1))
def kind(k): return struct(unreal.BuildingKind, wall=k['wall'], floor=k['floor'], small=k['small'], ceiling=k['ceiling'], fill=k['fill'], sets=[struct(unreal.BuildingSetOdds, set=s[0], odds=s[1], most=s[2], first=s[3]) for s in k['sets']])
da = data('DA_Building', DATA, 'BuildingConfig')
da.set_editor_properties(dict(
    pieces={p: struct(unreal.BuildingPieceInfo, mesh=asset(p), blocks=[box(b) for b in B.blocks(p)]) for p in sorted(B.PIECES)},
    surfaces={s: need('%s/Materials/MI_Surface_%s' % (ROOT, s)) for s in SURFACES},
    doors={k: cls('%s/BP_Door_%s' % (ACTORS, k)) for k in ('Wood', 'Metal', 'Shop')}, exits={k: cls('%s/BP_Exit_%s' % (ACTORS, k)) for k in ('Wood', 'Metal', 'Shop')},
    devices={k: cls('%s/BP_%s' % (ACTORS, k)) for k in ('Generator', 'Radio')}, knocks={k: cls('%s/BP_Knock_%s' % (ACTORS, k)) for k in ('Bottle', 'CanStack', 'FloorLamp', 'PlantPot', 'TrafficCone')},
    looks={n: look(n) for n in B.LOOKS}, emptied={n: fixed(B.emptied(n)) for n in B.LOOKS}, sets={n: fixed(B.made(n)) for n in B.FURNITURE}, kinds={n: kind(k) for n, k in B.KINDS.items()},
    decals={**{k: need('%s/Materials/MI_Decal_%s' % (ROOT, k)) for k in ('CrackLong', 'CrackCorner')}, **{k: need(BLOOD) for k in ('Blood', 'Drag')}}, cracked=['Plaster', 'Institution'], survivor=survivor,
    # Whoever of the group died there: the bodies of the night, in the order of Look (CycleNightLink), and its fall.
    bodies=[need(p) for p in ('/Game/Man/Mesh/Full/SK_Man_Full_04', '/Game/Urban_Nomad/Mesh/SKM_Urban_Nomad', '/Game/Man/Mesh/Full/SK_Man_Full_03')], fall=need('/Game/AnimStarterPack/Death_1'),
    sounds={**{k: need('%s/Audio/%sLoop' % (ROOT, k)) for k in ('Wind', 'Drip', 'Breath')}, **{k: need('%s/Audio/%s' % (ROOT, k)) for k in ('Creak1', 'Creak2', 'Creak3', 'CollapseWarn', 'Collapse')}}, wet=[k for k in ('Washroom', 'Kitchen', 'StaffRoom', 'Bathroom') if k in B.KINDS],
    surprises=struct(unreal.BuildingSurprises, **{k: v for k, v in B.SURPRISES.items() if k != 'lying'}, lying=struct(unreal.ExplorationLying, rest=need(ROOT + '/Animations/A_ZombieRest'), rise=need(ROOT + '/Animations/A_ZombieRise'), breath=need(ROOT + '/Audio/BreathLoop'), **B.SURPRISES['lying'])),
    versions={n: version(n, v) for n, v in B.VERSIONS.items()}, places=B.PLACES,
    loose={k: struct(unreal.BuildingLoose, item=need('%s/Items/ID_%s' % (ROOT, k)), count=n, at_start=s) for k, (n, s) in B.LOOSE.items()},
    guards=[zombie('Guard')], walkers=[zombie('Walker')]))
EAL.save_loaded_asset(da)
for k in ('pieces', 'surfaces', 'doors', 'looks', 'emptied', 'sets', 'kinds', 'versions', 'places', 'loose'): log('%s %d' % (k, len(da.get_editor_property(k))))
if not len(da.get_editor_property('versions')): raise RuntimeError('DA_Building took nothing')
log('DONE')

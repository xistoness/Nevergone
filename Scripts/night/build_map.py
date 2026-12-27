# L_Night from nothing: the shelter, its five posts, the perimeter, the yard
# and the four sides the horde comes from. +X is north, +Y is east, in cm.
import math, random, unreal
def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary
MAP = '/Game/Night/Maps/L_Night'
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if EAL.does_asset_exist(MAP): EAL.delete_asset(MAP)
log('new level %s' % les.new_level(MAP))

V, R = unreal.Vector, unreal.Rotator
def rot(yaw=0, pitch=0, roll=0): return R(roll, pitch, yaw)
def load(p):
    a = unreal.load_asset(p)
    if not a: raise RuntimeError('missing ' + p)
    return a
def mat(n): return load('/Game/Night/Materials/M_' + n)
CUBE = load('/Engine/BasicShapes/Cube'); CYL = load('/Engine/BasicShapes/Cylinder')
def night(name): return unreal.load_class(None, '/Script/Nevergone.Night' + name)

def spawn(cls, loc, r=None, label=None, folder='Night'):
    a = eas.spawn_actor_from_class(cls, V(*loc), r or rot())
    if label: a.set_actor_label(label)
    a.set_folder_path(folder); return a
def mesh(m, loc, scale=(1, 1, 1), yaw=0, material=None, pitch=0, roll=0, folder='Scenery', solid=True, name=None):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(*loc), rot(yaw, pitch, roll))
    c = a.static_mesh_component; c.set_static_mesh(m if not isinstance(m, str) else load(m)); a.set_actor_scale3d(V(*scale))
    if material:
        for i in range(max(1, c.get_num_materials())): c.set_material(i, material)
    if not solid: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_editor_property('can_ever_affect_navigation', False)
    a.set_folder_path(folder)
    if name: a.set_actor_label(name)
    return a
def block(x0, x1, y0, y1, z0, z1, material, folder='Shelter', solid=True):
    return mesh(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), ((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100), 0, material, folder=folder, solid=solid)

GROUND, CONCRETE, FLOOR, WOOD, METAL = mat('Ground'), mat('Concrete'), mat('Floor'), mat('Wood'), mat('Metal')
PANEL = '/Game/SD_Art/Industrial_Infrastructure/Assets/Wall_Panels/'
PROP = '/Game/IndustrialPropsPack/Mesh/SM_LowPoly/SM_GH_'
CARGO = '/Game/LevelPrototyping/IndustryPropsPack6/Meshes/SM_'
FURN = '/Game/FreeFurniturePack/Meshes/SM_'
LIGHT = '/Game/Night/Props/Lights/SM_'   # asset_list.py: what shines is its own mesh

log('Ground')
# --- Ground ---
block(-7500, 7500, -7500, 7500, -50, 0, GROUND, 'Ground')

log('Shelter: 14 x 20 m, plus an annex on the')
# --- Shelter: 14 x 20 m, plus an annex on the north-west corner ---
N, S, EA, W = 700, -700, 1000, -1000
T = 12        # half of a wall
HIGH = 360
def wall_x(x, y0, y1, z0=0, z1=HIGH): block(x - T, x + T, y0, y1, z0, z1, CONCRETE)
def wall_y(y, x0, x1, z0=0, z1=HIGH): block(x0, x1, y - T, y + T, z0, z1, CONCRETE)
def sheet(axis, at, a0, a1, side):
    # Corrugated panels over the outside of a plain wall, 4 m high.
    n = max(1, round((a1 - a0) / 200)); w = (a1 - a0) / n
    for i in range(n):
        if axis == 'x': mesh(PANEL + 'SM_Wall_Panel_4x2M', (at + side * (T + 7), a0 + (i + 1) * w, 0), (1, w / 200, .9), 0, solid=False)
        else: mesh(PANEL + 'SM_Wall_Panel_4x2M', (a0 + i * w, at + side * (T + 7), 0), (1, w / 200, .9), 90, solid=False)
LINTEL = 250
# South: gate post in the middle, steel door to the east.
for a, b in ((W, -200), (200, 600), (800, EA)): wall_x(S, a, b); sheet('x', S, a, b, -1)
wall_x(S, -200, 200, LINTEL); wall_x(S, 600, 800, LINTEL)
# North: loading dock to the east, steel door in the middle, annex to the west.
for a, b in ((W, -900), (-400, -200), (0, 250), (650, EA)): wall_x(N, a, b); sheet('x', N, a, b, 1)
wall_x(N, 250, 650, LINTEL); wall_x(N, -200, 0, LINTEL); wall_x(N, -900, -400, LINTEL)
# East window and west gun bay.
for a, b in ((S, -200), (200, N)): wall_y(EA, a, b); sheet('y', EA, a, b, 1); wall_y(W, a, b); sheet('y', W, a, b, -1)
wall_y(EA, -200, 200, LINTEL); wall_y(W, -200, 200, LINTEL)
# Annex: chest-high sides, open front to the north.
AX = 1200
wall_y(-900, N, AX, 0, 135); wall_y(-400, N, AX, 0, 135)
for y in (-900, -400):
    block(AX - 14, AX + 14, y - 14, y + 14, 0, 262, METAL)
block(N, AX + 40, -930, -370, 262, 274, METAL)
wall_x(AX, -900, -850, 0, 135); wall_x(AX, -450, -400, 0, 135)
# Roof with beams, floor a hair above the yard.
block(S - 40, N + 40, W - 40, EA + 40, HIGH, HIGH + 14, METAL)
for y in (-600, -200, 200, 600): block(S, N, y - 9, y + 9, HIGH - 32, HIGH, METAL, solid=False)
block(S, N, W, EA, 0, 2, FLOOR); block(N, AX, -900, -400, 0, 2, FLOOR)
for x in (-250, 250):
    for y in (-420, 420): block(x - 14, x + 14, y - 14, y + 14, 0, HIGH, METAL)

log('Inside: the depot in the middle, somewhe')
# --- Inside: the depot in the middle, somewhere people live around it ---
# Nothing within a body's width of the wall a steel door's leaf runs along.
spawn(night('Depot'), (0, 0, 2), rot(180), 'Depot', 'Inside')
for p, l, yaw, sc in ((FURN + 'Military_Bed', (-560, -780, 2), 0, 1), (FURN + 'Military_Bed_2', (-560, -560, 2), 0, 1), (FURN + 'Old_Table', (430, 780, 2), 90, 1), (FURN + 'Old_Chair', (330, 800, 2), 40, 1), (FURN + 'Classic_Leather_sofa_2', (-400, 470, 2), 90, 1),
        (PROP + 'IND_OilBarrel_Metal_A', (260, 940, 2), 0, 1), (PROP + 'PROP_JerryCan_Green_A', (340, 945, 2), 20, 1), (PROP + 'CNT_Pallet_Wood_A', (610, -300, 14), 5, 1), (CARGO + 'WaterTank01', (590, 870, 2), 0, 1), (PROP + 'PROP_OilLamp_Brown_A', (430, 780, 76), 0, 1)):
    for tail in ('', '_Low'):
        if EAL.does_asset_exist(p + tail): mesh(p + tail, l, (sc, sc, sc), yaw, folder='Inside'); break
    else: log('no ' + p)

def lamp(loc, colour, cd, radius, shadows=False, folder='Lights'):
    a = spawn(unreal.PointLight, loc, folder=folder); c = a.get_component_by_class(unreal.PointLightComponent)
    c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property('intensity_units', unreal.LightUnits.CANDELAS); c.set_editor_property('intensity', cd)
    c.set_editor_property('attenuation_radius', radius); c.set_editor_property('light_color', unreal.Color(*[int(v * 255) for v in reversed(colour)], 255)); c.set_editor_property('cast_shadows', shadows); return a
WARM = (1, .66, .36)
for x, y in ((0, -480), (0, 480)):
    # Hung from the ceiling; the light just under the shade, which would shadow the floor.
    lamp((x, y, 308), WARM, 16, 1100, True)
    for part in ('Pendant', 'Pendant_Bulb'):
        # Off the lamp's channel: centimetres from its own light, the shade came out white.
        c = mesh(LIGHT + part, (x, y, HIGH), folder='Lights', solid=False).static_mesh_component
        channels = unreal.LightingChannels(); channels.set_editor_property('channel0', False); channels.set_editor_property('channel1', True)
        c.set_editor_property('lighting_channels', channels)

# Neutral white, apart from the moon's blue and the shelter's orange. By name: in order, unreal.Color takes blue first.
FLOOD_WHITE = unreal.Color(r=255, g=244, b=232, a=255)
# No inverse square: whoever stood under it came out white and the fence stayed dark.
def flood(foot, yaw, pitch, power=1.5, cone=46, radius=3600):
    # foot: the arm's, on the roof. The head sits on its socket (23, 0, 80), and the light in front of the lens.
    fx, fy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); tilt = math.radians(pitch)
    head = (foot[0] + fx * 23, foot[1] + fy * 23, foot[2] + 80)
    loc = (head[0] + fx * math.cos(tilt) * 9, head[1] + fy * math.cos(tilt) * 9, head[2] + math.sin(tilt) * 9)
    mesh(LIGHT + 'Flood_Arm', foot, yaw=yaw, folder='Lights', solid=False)
    for part in ('Flood_Head', 'Flood_Lens'): mesh(LIGHT + part, head, yaw=yaw, pitch=pitch, folder='Lights', solid=False)
    a = spawn(unreal.SpotLight, loc, rot(yaw, pitch), folder='Lights'); c = a.get_component_by_class(unreal.SpotLightComponent)
    c.set_editor_property('intensity_units', unreal.LightUnits.UNITLESS); c.set_editor_property('use_inverse_squared_falloff', False); c.set_editor_property('light_falloff_exponent', 1.5)
    c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property('intensity', power); c.set_editor_property('attenuation_radius', radius)
    c.set_editor_property('outer_cone_angle', cone); c.set_editor_property('inner_cone_angle', cone * .4); c.set_editor_property('light_color', FLOOD_WHITE); c.set_editor_property('cast_shadows', False)
# One flood over each side, 12 cm in from the roof's edge, lighting out past the fence.
ROOF, ANNEX_ROOF, IN = HIGH + 14, 274, 40 - 12
flood((S - IN, 0, ROOF), 180, -17); flood((N + IN, 350, ROOF), 0, -17); flood((0, EA + IN, ROOF), 90, -17); flood((0, W - IN, ROOF), -90, -17); flood((AX + IN, -650, ANNEX_ROOF), 0, -12, 1.1)

log('Perimeter: chest-high concrete with ten ')
# --- Perimeter: chest-high concrete with ten stretches of boards ---
PN, PS, PE, PW = 2200, -2000, 2200, -2200
GAPS = {'S': [-1200, 0, 1200], 'N': [-1200, 0, 1200], 'E': [-1000, 900], 'W': [-1000, 900]}
def solid_run(points, lo, hi, make):
    at = lo
    for g in sorted(points): make(at, g - 200); at = g + 200
    make(at, hi)
# What stops bodies, shots and paths is plain blocks nobody sees, behind the broken stretches too.
def unseen(*box): block(*box, CONCRETE, 'Perimeter').static_mesh_component.set_visibility(False)
MODULE, HALF, PILLAR = 200, 100, 50
WALL = '/Game/Night/Props/Perimeter/SM_'
turns = random.Random(7)
wall = {'Perimeter_A': [], 'Perimeter_B': [], 'Perimeter_Half': [], 'Perimeter_Post': []}   # mesh: (x, y, yaw) of each
# The broken modules, by the wall's yaw and line (two walls share a line) and the middle of the module.
BROKEN = {(0, PS, -500), (0, PN, 500), (90, PE, -300), (90, PW, 100)}
def modules(place, line, a, b, yaw, corners):
    # From a to b along the line; pillars over both ends, a hair out of the last module, or on the corner itself.
    at, turned = a, turns.random() < .5
    while b - at >= HALF - 1:
        size = MODULE if b - at >= MODULE - 1 else HALF; middle = at + size / 2
        broken = size == MODULE and (yaw, line, middle) in BROKEN
        wall['Perimeter_B' if broken else 'Perimeter_A' if size == MODULE else 'Perimeter_Half'].append(place(middle) + (yaw + (180 if turned else 0),))
        if broken:
            x, y = place(middle); inwards = -1 if line > 0 else 1
            for off, along, spin in ((52, 10, 25), (-50, -30, 200)): mesh(WALL + 'Rubble', (x + inwards * off, y + along, 0) if yaw == 0 else (x + along, y + inwards * off, 0), yaw=spin, folder='Perimeter', solid=False)
        # Every other one is turned round, so half of them are.
        at += size; turned = not turned
    for end, into in ((a, 1), (b, -1)):
        if end not in corners: wall['Perimeter_Post'].append(place(end + into * (PILLAR / 2 - 1)) + (yaw,))
def low_x(x): return lambda a, b: (unseen(x - 15, x + 15, a, b, 0, 140), unseen(x - 22, x + 22, a, b, 140, 150), modules(lambda v: (x, v), x, a, b, 0, (PW, PE)))
def low_y(y): return lambda a, b: (unseen(a, b, y - 15, y + 15, 0, 140), unseen(a, b, y - 22, y + 22, 140, 150), modules(lambda v: (v, y), y, a, b, 90, (PS, PN)))
solid_run(GAPS['S'], PW, PE, low_x(PS)); solid_run(GAPS['N'], PW, PE, low_x(PN)); solid_run(GAPS['E'], PS, PN, low_y(PE)); solid_run(GAPS['W'], PS, PN, low_y(PW))
for x in (PS, PN):
    for y in (PW, PE): wall['Perimeter_Post'].append((x, y, 0))
subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
def instances(name, places):
    # One actor with one component that draws them all.
    a = spawn(unreal.Actor, (0, 0, 0), label=name, folder='Perimeter')
    p = unreal.AddNewSubobjectParams(); p.set_editor_property('parent_handle', subobjects.k2_gather_subobject_data_for_instance(a)[0]); p.set_editor_property('new_class', unreal.InstancedStaticMeshComponent)
    handle, why = subobjects.add_new_subobject(p)
    c = a.get_component_by_class(unreal.InstancedStaticMeshComponent)
    if not c: raise RuntimeError('no instances for %s: %s' % (name, why))
    c.set_static_mesh(load(WALL + name)); c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_editor_property('can_ever_affect_navigation', False)
    for x, y, yaw in places: c.add_instance(unreal.Transform(V(x, y, 0), rot(yaw), V(1, 1, 1)), True)
    if c.get_instance_count() != len(places): raise RuntimeError('%s has %d of %d' % (name, c.get_instance_count(), len(places)))
for name, places in wall.items(): instances(name, places)
log('wall: ' + ', '.join('%s %d' % (n, len(p)) for n, p in wall.items()))

def barrier(name, kind, x, y, yaw, width, height):
    a = spawn(night('Barrier'), (x, y, 130), rot(yaw), name)
    a.set_editor_property('kind', kind); a.set_editor_property('width', width); a.set_editor_property('height', height); a.rerun_construction_scripts() if hasattr(a, 'rerun_construction_scripts') else None
    return a
K = unreal.NightBarrierKind
for i, y in enumerate(GAPS['S']): barrier('Fence_S%d' % i, K.PERIMETER, PS, y, 180, 400, 145)
for i, y in enumerate(GAPS['N']): barrier('Fence_N%d' % i, K.PERIMETER, PN, y, 0, 400, 145)
for i, x in enumerate(GAPS['E']): barrier('Fence_E%d' % i, K.PERIMETER, x, PE, 90, 400, 145)
for i, x in enumerate(GAPS['W']): barrier('Fence_W%d' % i, K.PERIMETER, x, PW, -90, 400, 145)

log('Posts')
# --- Posts ---
def post(name, title, x, y, yaw, width, turret=False, head=LINTEL):
    f = V(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)
    b = barrier('Boards_' + name, K.POST, x, y, yaw, width, 118)
    back = 195 if turret else 120
    p = spawn(night('Post'), (x - f.x * back, y - f.y * back, 2), rot(yaw), 'Post_' + name)
    p.set_editor_property('barrier', b); p.set_editor_property('display_name', unreal.Text(title))
    if turret:
        g = spawn(night('Turret'), (x - f.x * 110, y - f.y * 110, 2), rot(yaw), 'Turret_' + name); p.set_editor_property('turret', g)
    # The lamp sits under whatever spans the opening, in the middle of the wall and along it.
    for part in ('PostLamp', 'PostLamp_Tubes'): mesh(LIGHT + part, (x, y, head), yaw=yaw, folder='Lights', solid=False)
    return p
posts = [post('1_Gate', 'South gate', S, 0, 180, 400), post('2_Dock', 'Loading dock', N, 450, 0, 400), post('3_Gun', 'Gun bay', 0, W, -90, 400, True), post('4_Window', 'East window', 0, EA, 90, 400), post('5_Annex', 'Annex', AX, -650, 0, 400, head=262)]
for name, x, y, yaw in (('South', S, 700, 180), ('North', N, -100, 0)): spawn(night('Door'), (x, y, 130), rot(yaw), 'Door_' + name)

log('Defences')
# --- Defences ---
# Points towards +X: each looks at who comes from outside.
spawn(night('Trap'), (S - 260, 0, 0), rot(180), 'Trap_South'); spawn(night('Trap'), (N + 260, 450, 0), rot(0), 'Trap_North')
def charge(name, loc, panel, facing):
    # The detonator's front turns to the inside of the shelter.
    a = spawn(night('Explosive'), loc, rot(0), name); a.set_editor_property('detonator_yaw', facing); a.set_editor_property('detonator_point', V(*panel)); return a
charge('Charge_East', (-1000, 2480, 0), (-330, 930, 2), -90); charge('Charge_South', (-2280, 1200, 0), (-640, 330, 2), 0)

log('Yard: things to look at that leave the w')
# --- Yard: things to look at that leave the ways open ---
# The red drums are the charge's own, so that red means it goes off: these stay the package's.
YARD = '/Game/Night/Props/Yard/SM_Yard_'
TANK, PALLET, TYRE, DRUM, ROADB = CARGO + 'WaterTank01', YARD + 'Pallet', YARD + 'Tyre', PROP + 'IND_OilBarrel_Metal_A', WALL + 'RoadBarrier'
def prop(p, loc, yaw=0, s=1):
    for tail in ('_Low', ''):
        if EAL.does_asset_exist(p + tail): return mesh(p + tail, loc, (s, s, s), yaw, folder='Yard')
    log('no ' + p)
for a in ((PALLET, (-1700, -620, 0), 15), (PALLET, (-1705, -610, 14.4), 40), (TYRE, (-1750, 620, 0), 0), (TYRE, (-1745, 625, 21), 30), (DRUM, (1900, 640, 0), 0), (DRUM, (1960, 590, 0), 40), (TANK, (1850, -1750, 0), 20, 1.5), (ROADB, (-300, 1900, 0), 80), (ROADB, (-85, 1880, 0), 95),
        (DRUM, (-1800, -1900, 0), 0), (PALLET, (300, -1950, 0), 0), (CARGO + 'Tarp01', (300, -1950, 15), 10), (TANK, (-1650, 1850, 0), 0, 1.4),
        # Against the wall, between two stretches of boards.
        (YARD + 'Spool', (-1940, -760, 0), 0), (YARD + 'Crate', (-1928, 740, 0), 0), (YARD + 'Crate_Lid', (-1928, 740, 56), 0), (YARD + 'Crate', (-300, -2142, 0), 4),
        (YARD + 'Cylinder', (1500, 2158, 0), 0), (YARD + 'Cylinder', (1527, 2156, 0), 70), (YARD + 'Bin', (2145, -620, 0), 0), (YARD + 'Bin_Lid', (2145, -620, 86), 20)): prop(*a)
for part, loc, yaw in (('Crate_Lid', (-196, -2126, 0), 30), ('Bag', (2140, -545, 0), 0), ('Bag', (2128, -695, 0), 130), ('Bag', (-1935, 640, 0), 60)): mesh(YARD + part, loc, yaw=yaw, folder='Yard', solid=False)

log('Outside: dark shapes for the horde to co')
# --- Outside: dark shapes for the horde to come between ---
BIG = '/Game/SD_Art/Industrial_Infrastructure/Assets/'
rnd = random.Random(4)
SIDES = {0: [(-5600, -900), (-5600, 900)], 1: [(5700, -900), (5700, 900)], 2: [(-600, 5700), (800, 5700)], 3: [(-600, -5700), (800, -5700)]}
def clear(x, y): return all(math.hypot(x - a, y - b) > 700 for s in SIDES.values() for a, b in s) and (abs(x) > 1300 or abs(y) < 100) and (abs(y) > 1300 or abs(x) < 100)
made = 0
while made < 46:
    x, y = rnd.uniform(-6900, 6900), rnd.uniform(-6900, 6900)
    if max(abs(x), abs(y)) < 3300 or not clear(x, y): continue
    k = rnd.random(); made += 1
    if k < .45:   # a dead trunk
        h = rnd.uniform(4, 9); mesh(CYL, (x, y, h * 50), (.28, .28, h), rnd.uniform(0, 360), WOOD, pitch=rnd.uniform(-7, 7), folder='Outside')
        for j in range(3): mesh(CYL, (x, y, h * rnd.uniform(45, 85)), (.09, .09, rnd.uniform(1.2, 2.6)), rnd.uniform(0, 360), WOOD, pitch=rnd.uniform(35, 65), folder='Outside', solid=False)
    elif k < .7:  # a container
        mesh(CUBE, (x, y, 125), (6, 2.4, 2.5), rnd.choice((0, 90, 20, -35)), METAL, folder='Outside')
    elif k < .85: prop(DRUM, (x, y, 0), rnd.uniform(0, 360))
    else: mesh(CUBE, (x, y, 60), (rnd.uniform(2, 5), .3, 1.2), rnd.uniform(0, 360), CONCRETE, folder='Outside')
# Far walls, so that the world does not end in view, and nobody leaves it.
for a in ((-7300, -7200, -7300, 7300), (7200, 7300, -7300, 7300), (-7300, 7300, -7300, -7200), (-7300, 7300, 7200, 7300)): block(*a, 0, 330, GROUND, 'Outside')

for side, spots in SIDES.items():
    for i, (x, y) in enumerate(spots):
        a = spawn(night('Arrival'), (x, y, 5), rot(math.degrees(math.atan2(-y, -x))), 'Arrival_%d_%d' % (side, i)); a.set_editor_property('side', side)

log('Rules, sky, navigation')
# --- Rules, sky, navigation ---
sh = spawn(night('Shelter'), (0, 0, 0), label='Shelter')
def box(x0, x1, y0, y1):
    b = unreal.Box(); b.set_editor_property('min', V(x0, y0, 0)); b.set_editor_property('max', V(x1, y1, 400)); b.set_editor_property('is_valid', True) if hasattr(b, 'is_valid') else None; return b
sh.set_editor_property('perimeter', box(PS, PN, PW, PE)); sh.set_editor_property('rooms', [box(S, N, W, EA), box(N, AX, -900, -400)])
spawn(night('Sky'), (0, 0, 0), label='Sky')
# The navmesh and its bounds are spawned by the shelter when the level starts.
start = spawn(unreal.PlayerStart, (0, 300, 100), label='Start')

log('Cameras for Scripts/shot.sh')
# --- Cameras for Scripts/shot.sh ---
def cam(name, loc, look, fov=80):
    d = [look[i] - loc[i] for i in range(3)]
    a = spawn(unreal.CameraActor, loc, rot(math.degrees(math.atan2(d[1], d[0])), math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))), 'Cam_' + name, 'Cameras')
    a.set_editor_property('tags', ['Shot.' + name]); a.camera_component.set_editor_property('field_of_view', fov); a.camera_component.set_editor_property('constrain_aspect_ratio', False)
cam('Map_Top', (-3600, -3200, 3600), (0, 0, 0)); cam('Map_Inside', (-620, -900, 230), (300, 500, 90), 90)
cam('Map_Broken', (-1620, -330, 175), (-2000, -500, 80), 75)
cam('Map_Post1_Gate', (-420, 60, 190), (-2000, 0, 60)); cam('Map_Post2_Dock', (400, 400, 190), (2200, 500, 60)); cam('Map_Post3_Gun', (90, -640, 200), (0, -2200, 60)); cam('Map_Post4_Window', (-60, 700, 190), (0, 2200, 60)); cam('Map_Post5_Annex', (860, -600, 190), (2200, -700, 60))

w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
w.get_world_settings().set_editor_property('default_game_mode', night('GameMode'))
log('saved %s, %d actors' % (les.save_current_level(), len(eas.get_all_level_actors())))
log('DONE')

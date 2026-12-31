# Everything the cycle needs that is not in the project: sounds, the strike's
# input and noise, the new items, what containers hold and DA_Cycle. The props
# come from Scripts/night/import_assets.py: run it before when one changes. The building kit too (Scripts/building: import_kit.py,
# build_actors.py, build_data.py). Run make_sounds.py (normal Python) first, then:
# bash Scripts/cycle/run-py.sh build_assets.py
# The code finds them through UCycleAssetSettings, in Config/DefaultGame.ini.
import os, unreal

def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/Cycle'
BUILDING = '/Game/Cycle/BuildingKit/Maps/L_Building.L_Building'
WAVS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Saved', 'Automation', 'CycleSounds')

def fresh(path):
    if EAL.does_asset_exist(path): EAL.delete_asset(path)

def need(path):
    a = unreal.load_asset(path)
    if not a: raise RuntimeError('missing ' + path)
    return a

def data_asset(name, folder, cls_path):
    fresh(f'{folder}/{name}')
    cls = unreal.load_class(None, cls_path)
    fac = unreal.DataAssetFactory(); fac.set_editor_property('data_asset_class', cls)
    a = tools.create_asset(name, folder, cls, fac)
    if not a: raise RuntimeError('could not create ' + name)
    return a

def key(name):
    k = unreal.Key(); k.import_text(name); return k

# --- Sounds ---
sounds = {}
for f in sorted(os.listdir(WAVS)):
    n = f[:-4]; fresh(f'{ROOT}/Audio/{n}')
    t = unreal.AssetImportTask(); t.filename = os.path.join(WAVS, f); t.destination_path = f'{ROOT}/Audio'; t.automated = True; t.replace_existing = True; t.save = True
    tools.import_asset_tasks([t]); sounds[n] = need(f'{ROOT}/Audio/{n}')
# In the world: the same distances as every other noise of the excursion.
for n in ('StrikeHit', 'CrateLocked', 'CrateUnlock'):
    sounds[n].set_editor_property('attenuation_settings', need('/Game/Audio/Effects/SA_World')); EAL.save_loaded_asset(sounds[n])
log('sounds %d' % len(sounds))

# --- The strike ---
fresh(f'{ROOT}/Input/IMC_Strike'); fresh(f'{ROOT}/Input/IA_Strike')
ia = tools.create_asset('IA_Strike', f'{ROOT}/Input', unreal.InputAction, unreal.InputAction_Factory())
EAL.save_loaded_asset(ia)
imc = tools.create_asset('IMC_Strike', f'{ROOT}/Input', unreal.InputMappingContext, unreal.InputMappingContext_Factory())
for k in ('F', 'Gamepad_RightTrigger'): imc.map_key(ia, key(k))
EAL.save_loaded_asset(imc)
nd = data_asset('ND_Strike', f'{ROOT}/Data', '/Script/Nevergone.NoiseDefinition')
tag = unreal.GameplayTag(); tag.import_text('(TagName="Noise.Strike")')
nd.set_editor_property('noise_tag', tag)
nd.set_editor_property('loudness', 1.0); nd.set_editor_property('default_sound', sounds['StrikeHit']); nd.set_editor_property('pitch_variation', 0.08)
EAL.save_loaded_asset(nd)
log('strike: %s, tag %s' % (imc.get_name(), nd.get_editor_property('noise_tag').export_text()))

# --- See-through: glass and water ---
MEL = unreal.MaterialEditingLibrary; MP = unreal.MaterialProperty
def clear(name, colour, opacity, roughness):
    fresh(f'{ROOT}/Materials/{name}')
    m = tools.create_asset(name, f'{ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property('constant', unreal.LinearColor(*colour))
    MEL.connect_material_property(c, '', MP.MP_BASE_COLOR)
    for v, p, y in ((opacity, MP.MP_OPACITY, 200), (roughness, MP.MP_ROUGHNESS, 300)):
        k = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y); k.set_editor_property('r', v); MEL.connect_material_property(k, '', p)
    MEL.recompile_material(m); EAL.save_loaded_asset(m); return m
glass = clear('M_CycleGlass', (0.55, 0.75, 0.72), 0.28, 0.08)
water = clear('M_CycleWater', (0.03, 0.05, 0.05), 0.75, 0.05)

# --- Props, in the shelter of build_map.py ---
PROPS = '/Game/Night/Props'
SHELTER = ['TaskBoard'] + ['TaskBoard_Tag%d' % i for i in range(1, 7)] + ['ResearchBench', 'Research_Glassware', 'Research_Vial']
CAMP = ['Workbench', 'BarrelStove', 'BarrelStove_Embers', 'RainBarrel', 'RainBarrel_Water', 'Cot', 'Lantern', 'Lantern_Glass']
meshes = {n: need(f'{PROPS}/Shelter/SM_{n}') for n in SHELTER}
meshes.update({n: need(f'{PROPS}/Camp/SM_{n}') for n in CAMP})
meshes.update({n: need(f'{PROPS}/Yard/SM_{n}') for n in ('Yard_Crate', 'Yard_Crate_Lid')})
# Translucent and Nanite do not go together: these two are copies of our own.
for n, m in (('Research_Glassware', glass), ('RainBarrel_Water', water)):
    fresh(f'{ROOT}/Meshes/SM_{n}')
    a = EAL.duplicate_asset(meshes[n].get_path_name().split('.')[0], f'{ROOT}/Meshes/SM_{n}')
    s = a.get_editor_property('nanite_settings'); s.enabled = False; a.set_editor_property('nanite_settings', s)
    for slot in range(len(a.static_materials)): a.set_material(slot, m)
    EAL.save_loaded_asset(a); meshes[n] = a

# The straps and the padlock of a locked crate: a box, stretched by AContainerActor::Lock.
fresh(f'{ROOT}/Meshes/SM_LockBar')
meshes['LockBar'] = EAL.duplicate_asset('/Engine/BasicShapes/Cube', f'{ROOT}/Meshes/SM_LockBar')
# Galvanized: light, to tell a strap from the dark wood by a torch.
fresh(f'{ROOT}/Materials/M_CycleZinc')
zinc = tools.create_asset('M_CycleZinc', f'{ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
c = MEL.create_material_expression(zinc, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property('constant', unreal.LinearColor(0.42, 0.44, 0.45))
MEL.connect_material_property(c, '', MP.MP_BASE_COLOR)
for v, p, y in ((0.35, MP.MP_METALLIC, 200), (0.5, MP.MP_ROUGHNESS, 300)):
    k = MEL.create_material_expression(zinc, unreal.MaterialExpressionConstant, -400, y); k.set_editor_property('r', v); MEL.connect_material_property(k, '', p)
MEL.recompile_material(zinc); EAL.save_loaded_asset(zinc)
meshes['LockBar'].set_material(0, zinc); EAL.save_loaded_asset(meshes['LockBar'])

# mesh, where, yaw, solid. Fronts look along +X. The shelter is X -700..700,
# Y -1000..1000: clear of the posts, of the depot in the middle, of the two
# steel doors and the wall their leaves slide on, and of the annex's way in.
PLACES = [
    ('TaskBoard', (-655, -330, 2), 0, True),
    ('ResearchBench', (380, -953, 2), 90, True),
    ('Workbench', (-320, -950, 2), 90, True),
    ('BarrelStove', (-250, 500, 2), 0, True),
    ('Cot', (-560, -935, 2), 0, True),
    ('Cot', (-350, -560, 2), 180, True),
    ('Lantern', (-334, -940, 91.4), 0, False),
    ('Lantern', (-440, -670, 2), 0, False),
    ('RainBarrel', (-800, 925, 0), 0, True),
]
def prop(mesh, at, yaw, solid):
    p = unreal.CycleProp(); p.set_editor_properties(dict(mesh=mesh, where=unreal.Transform(unreal.Vector(*at), unreal.Rotator(0, 0, yaw), unreal.Vector(1, 1, 1)), solid=solid)); return p
# In the morning. The player's is the first: facing the board.
PEOPLE = [((-470, -330), 180), ((380, -850), -90), ((-170, 590), -135), ((-320, -845), -90), ((250, 640), 90), ((540, 230), 180)]

# --- Items ---
def item(name, shown, category, stack, weight):
    a = data_asset('ID_' + name, f'{ROOT}/Items', '/Script/Nevergone.ItemDefinition')
    a.set_editor_properties(dict(display_name=unreal.Text(shown), description=unreal.Text(''), category=category, max_stack_size=stack, weight_per_unit=weight))
    EAL.save_loaded_asset(a); return a
K = unreal.ItemCategory
items = {
    'Material': item('Material', 'Material', K.MATERIAL, 20, 0.2),
    'Shells': item('Shells', 'Shells', K.MATERIAL, 50, 0.02),
    'Medicine': item('Medicine', 'Medicine', K.CONSUMABLE, 5, 0.1),
    'Food': item('Food', 'Food', K.CONSUMABLE, 10, 0.1),
}
# Made by Scripts/building/build_actors.py, with our own meshes.
KIT = f'{ROOT}/BuildingKit'
items['Safeguard'] = need(f'{KIT}/Items/ID_Hammer')
# On whoever died with one, out in the city.
items['Shotgun'] = need(f'{KIT}/Items/ID_Shotgun')
if 'Item.Safeguard' not in items['Safeguard'].get_editor_property('item_tags').export_text(): raise RuntimeError('ID_Hammer is no safeguard')
bait, bottle, brick = (need(f'{KIT}/Items/ID_{n}') for n in ('Bait', 'Bottle', 'Brick'))

# --- What a container may hold besides its share of the place: chance, from, to ---
loot = data_asset('LT_Cycle', f'{ROOT}/Data', '/Script/Nevergone.LootTable')
rows = []
for a, chance, lo, hi in ((items['Safeguard'], .10, 1, 1), (bottle, .25, 1, 1), (brick, .12, 1, 1), (bait, .20, 1, 1), (items['Material'], .18, 1, 2), (items['Food'], .10, 1, 1)):
    r = unreal.LootEntry(); r.import_text(f'(ItemDef="{a.get_path_name()}",DropChance={chance},MinQuantity={lo},MaxQuantity={hi})'); rows.append(r)
    if r.get_editor_property('item_def') != a: raise RuntimeError('LT_Cycle did not take ' + a.get_name())
loot.set_editor_property('entries', rows); EAL.save_loaded_asset(loot)

crate = data_asset('CD_Cycle', f'{ROOT}/Data', '/Script/Nevergone.ContainerDefinition')
crate.set_editor_property('display_name', unreal.Text('Crate')); EAL.save_loaded_asset(crate)

# --- DA_Cycle ---
da = data_asset('DA_Cycle', ROOT, '/Script/Nevergone.CycleConfig')
da.set_editor_properties(dict(items=items, loot=loot, container=crate, meshes=meshes, sounds=sounds, props=[prop(*p) for p in PLACES],
    places=[unreal.Transform(unreal.Vector(x, y, 2), unreal.Rotator(0, 0, yaw), unreal.Vector(1, 1, 1)) for (x, y), yaw in PEOPLE],
    shelter_level=unreal.SoftObjectPath('/Game/Night/Maps/L_Night.L_Night'), excursion_level=unreal.SoftObjectPath(BUILDING), building=need(f'{KIT}/Data/DA_Building')))
EAL.save_loaded_asset(da)
for k in ('items', 'meshes', 'props', 'places'):
    if not len(da.get_editor_property(k)): raise RuntimeError('DA_Cycle did not take ' + k)
log('cycle: %d props, %d items, %d rows of loot' % (len(PLACES), len(items), len(rows)))

log('DONE')

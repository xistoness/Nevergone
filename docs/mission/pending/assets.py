from ed import sub
sub('Scripts/night/asset_list.py',[("               'Pendant_Bulb': ((1.0, .39, .08), 0.8)}),    # the ceiling: build_map.py\n","""               'Pendant_Bulb': ((1.0, .39, .08), 0.8)}),    # the ceiling: build_map.py
    # The cycle's shelter. Placed by Scripts/cycle/build_assets.py, which also
    # makes the glass and the water see-through.
    dict(folder='Environment/Props/Shelter', textures='Shelter',
         meshes=['TaskBoard'] + ['TaskBoard_Tag%d' % i for i in range(1, 7)] + ['ResearchBench', 'Research_Glassware', 'Research_Vial'],
         solid={'TaskBoard': 'BOX', 'ResearchBench': 'BOX'}),
    dict(folder='Environment/Props/Camp', textures='Camp',
         meshes=['Workbench', 'BarrelStove', 'BarrelStove_Embers', 'RainBarrel', 'RainBarrel_Water', 'Cot', 'Lantern', 'Lantern_Glass'],
         glow={'BarrelStove_Embers': ((1.0, .30, .05), 2.0),
               'Lantern_Glass': ((1.0, .55, .20), 1.2)},
         solid={'Workbench': 'BOX', 'BarrelStove': 'BOX', 'RainBarrel': 'CAPSULE', 'Cot': 'BOX'}),
""")])
s=open('Scripts/cycle/build_assets.py',encoding='utf-8').read()
s=s.replace("# Everything the cycle needs that is not in the project: sounds, the strike's\n# input and noise.","# Everything the cycle needs that is not in the project: sounds, the strike's\n# input and noise, the new items, what containers hold and DA_Cycle. The props\n# come from Scripts/night/import_assets.py: run it before when one changes.")
s=s.replace("\nlog('DONE')\n",r'''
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
# Translucent and Nanite do not go together: these two are copies of our own.
for n, m in (('Research_Glassware', glass), ('RainBarrel_Water', water)):
    fresh(f'{ROOT}/Meshes/SM_{n}')
    a = EAL.duplicate_asset(meshes[n].get_path_name().split('.')[0], f'{ROOT}/Meshes/SM_{n}')
    s = a.get_editor_property('nanite_settings'); s.enabled = False; a.set_editor_property('nanite_settings', s)
    for slot in range(len(a.static_materials)): a.set_material(slot, m)
    EAL.save_loaded_asset(a); meshes[n] = a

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
def item(name, shown, about, category, stack, weight):
    a = data_asset('ID_' + name, f'{ROOT}/Items', '/Script/Nevergone.ItemDefinition')
    a.set_editor_properties(dict(display_name=unreal.Text(shown), description=unreal.Text(about), category=category, max_stack_size=stack, weight_per_unit=weight))
    EAL.save_loaded_asset(a); return a
K = unreal.ItemCategory
items = {
    'Material': item('Material', 'Material', 'Boards, nails and wire. Repairs barricades and mounts defences.', K.MATERIAL, 20, 0.2),
    'Shells': item('Shells', 'Shotgun shells', 'For the shotguns of the shelter.', K.MATERIAL, 50, 0.02),
    'Medicine': item('Medicine', 'Medicine', 'Holds an infection back for a day.', K.CONSUMABLE, 5, 0.1),
    'Food': item('Food', 'Food', 'One person, one day.', K.CONSUMABLE, 10, 0.1),
}
guard = [p for p in EAL.list_assets('/Game/Data/ItemDefinition/Equipment/Safeguards', True)]
guards = [a for a in (unreal.load_asset(p) for p in guard) if a and 'Item.Safeguard' in a.get_editor_property('item_tags').export_text()]
if not guards: raise RuntimeError('no safeguard in the project')
items['Safeguard'] = guards[0]
log('safeguard %s' % guards[0].get_name())
bait = need('/Game/Data/ItemDefinition/Throwable/ID_ScentBait'); canteen = need('/Game/Data/ItemDefinition/Throwable/ID_Throwable_Canteen')

# --- What a container holds: chance, from, to ---
loot = data_asset('LT_Cycle', f'{ROOT}/Data', '/Script/Nevergone.LootTable')
rows = []
for a, chance, lo, hi in ((items['Food'], .6, 1, 2), (items['Material'], .55, 1, 3), (items['Shells'], .45, 3, 7), (items['Medicine'], .12, 1, 1),
                          (items['Safeguard'], .10, 1, 1), (canteen, .15, 1, 1), (bait, .08, 1, 1)):
    r = unreal.LootEntry(); r.set_editor_properties(dict(item_def=a, drop_chance=chance, min_quantity=lo, max_quantity=hi)); rows.append(r)
loot.set_editor_property('entries', rows); EAL.save_loaded_asset(loot)

# --- DA_Cycle ---
da = data_asset('DA_Cycle', ROOT, '/Script/Nevergone.CycleConfig')
da.set_editor_properties(dict(items=items, loot=loot, meshes=meshes, sounds=sounds, props=[prop(*p) for p in PLACES],
    places=[unreal.Transform(unreal.Vector(x, y, 2), unreal.Rotator(0, 0, yaw), unreal.Vector(1, 1, 1)) for (x, y), yaw in PEOPLE],
    shelter_level=unreal.SoftObjectPath('/Game/Night/Maps/L_Night.L_Night'), excursion_level=unreal.SoftObjectPath(LEVEL_01)))
EAL.save_loaded_asset(da)
for k in ('items', 'meshes', 'props', 'places'):
    if not len(da.get_editor_property(k)): raise RuntimeError('DA_Cycle did not take ' + k)
log('cycle: %d props, %d items, %d rows of loot' % (len(PLACES), len(items), len(rows)))

log('DONE')
''')
s=s.replace("ROOT = '/Game/Cycle'\n","ROOT = '/Game/Cycle'\nLEVEL_01 = '/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01.Level_01'\n")
open('Scripts/cycle/build_assets.py','w',encoding='utf-8',newline='\n').write(s)

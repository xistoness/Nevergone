# The kit's things that do something: doors, ways out, devices, what falls over
# and what is thrown, each a Blueprint with our meshes and nothing else. The
# project's Blueprints they stand for are not touched.
# Run make_sounds.py (normal Python) and import_kit.py first, then:
# bash Scripts/building/run-py.sh build_actors.py
import os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'building'))
from building_data import KNOCKS, KNOCK_LOUDNESS, BAIT_RADIUS
from kit_list import ROOT
def log(m): unreal.log('[night] ' + str(m))
EAL, V, R = unreal.EditorAssetLibrary, unreal.Vector, unreal.Rotator
tools = unreal.AssetToolsHelpers.get_asset_tools()
HERE, ITEMS, AUDIO, DATA = ROOT + '/Actors', ROOT + '/Items', ROOT + '/Audio', ROOT + '/Data'
WAVS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Saved', 'Automation', 'BuildingSounds')
ND = '/Game/Data/NoiseDefinition/ND_'

def need(path):
    a = unreal.load_asset(path)
    if not a: raise RuntimeError('missing ' + path)
    return a
def prop(folder, name): return need('%s/Props/%s/SM_%s' % (ROOT, folder, name))
def fresh(path):
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
def native(name): return unreal.load_class(None, '/Script/Nevergone.' + name)
def defaults(bp): return unreal.get_default_object(unreal.load_object(None, '%s.%s_C' % (bp.get_path_name().split('.')[0], bp.get_name())))
def blueprint(folder, name, parent):
    fresh('%s/%s' % (folder, name))
    f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', native(parent))
    bp = tools.create_asset(name, folder, unreal.Blueprint, f)
    if not bp: raise RuntimeError('no Blueprint ' + name)
    return bp
def copy(source, folder, name):
    fresh('%s/%s' % (folder, name)); bp = EAL.duplicate_asset(source, '%s/%s' % (folder, name))
    if not bp: raise RuntimeError('no copy of ' + source)
    return bp
def keep(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp); EAL.save_loaded_asset(bp)
def data(name, folder, cls):
    fresh('%s/%s' % (folder, name)); c = native(cls); f = unreal.DataAssetFactory(); f.set_editor_property('data_asset_class', c)
    return tools.create_asset(name, folder, c, f)
def tag(name): g = unreal.GameplayTag(); g.import_text('(TagName="%s")' % name); return g

# --- Sounds and noises of the devices ---
sounds = {}
# What is only heard from nearby.
def near(name, inner, outer):
    at = '%s/%s' % (AUDIO, name); a = unreal.load_asset(at) if EAL.does_asset_exist(at) else tools.create_asset(name, AUDIO, unreal.SoundAttenuation, unreal.SoundAttenuationFactory()); s = a.get_editor_property('attenuation')
    s.set_editor_properties(dict(attenuation_shape_extents=V(inner, 0, 0), falloff_distance=outer, enable_occlusion=False)); a.set_editor_property('attenuation', s); EAL.save_loaded_asset(a); return a
NEAR = dict(Drip=near('SA_Drip', 80, 900), Breath=near('SA_Breath', 60, 620))
for f in sorted(os.listdir(WAVS)):
    n = f[:-4]; fresh('%s/%s' % (AUDIO, n))
    t = unreal.AssetImportTask(); t.filename = os.path.join(WAVS, f); t.destination_path = AUDIO; t.automated = True; t.replace_existing = True; t.save = True
    tools.import_asset_tasks([t]); s = sounds[n] = need('%s/%s' % (AUDIO, n))
    s.set_editor_property('attenuation_settings', NEAR.get(n[:-4], need('/Game/Audio/Effects/SA_NoiseDevices'))); s.set_editor_property('sound_class_object', need('/Game/Audio/SoundClasses/SC_SFX')); s.set_editor_property('looping', n.endswith('Loop')); EAL.save_loaded_asset(s)
def noise(name, kind, loudness, sound, variation=.05):
    a = data('ND_' + name, DATA, 'NoiseDefinition')
    a.set_editor_properties(dict(noise_tag=tag(kind), loudness=loudness, default_sound=sound, pitch_variation=variation)); EAL.save_loaded_asset(a); return a
clock = need(ND + 'GrandfatherClock_Strikes')
as_clock = lambda name, sound: noise(name, 'Noise.Device', clock.get_editor_property('loudness'), sound)
noises = dict(Generator=as_clock('Generator', sounds['GeneratorStart']), Radio=as_clock('Radio', sounds['RadioStart']))
log('sounds %d, a device is heard as the clock is: %.2f' % (len(sounds), clock.get_editor_property('loudness')))

# --- Doors: the leaf hangs from the edge of the opening, 120 wide ---
old = defaults(need('/Game/Blueprints/Actors/Doors/BP_Door'))
NOISES = ('locked_attempt_noise', 'unlock_noise', 'open_noise', 'close_noise', 'jolt_noise', 'latch_noise')
for kind, broken in (('Wood', 'WoodBroken'), ('Metal', None), ('Shop', None)):
    bp = blueprint(HERE, 'BP_Door_' + kind, 'Door'); d = defaults(bp); leaf = d.get_editor_property('door_mesh')
    leaf.set_editor_property('static_mesh', prop('RoomDoors', 'RoomDoor_' + kind)); leaf.set_editor_property('relative_location', V(0, -60, 0))
    d.set_editor_properties(dict({n: old.get_editor_property(n) for n in NOISES}, start_locked=False))
    if broken: d.set_editor_property('broken_leaf', prop('RoomDoors', 'RoomDoor_' + broken))
    keep(bp)

# --- The way out: the same leaves, that do not open, with the day behind them ---
for kind in ('Wood', 'Metal', 'Shop'):
    bp = blueprint(HERE, 'BP_Exit_' + kind, 'ExcursionExit'); m = defaults(bp).get_editor_property('exit_mesh')
    m.set_editor_property('static_mesh', prop('RoomDoors', 'RoomDoor_' + kind)); m.set_editor_property('relative_location', V(0, -60, 0)); d = defaults(bp)
    d.get_editor_property('day_mesh').set_editor_property('static_mesh', prop('RoomDoors', 'ExitDay')); l = d.get_editor_property('day_light')
    l.set_editor_properties(dict(intensity=1.2, light_color=unreal.Color(r=255, g=240, b=214, a=255), attenuation_radius=320.0, source_radius=4.0, relative_location=V(-26, 0, 9)))
    # Nobody hangs these at home.
    if kind != 'Wood':
        for part, mesh in (('sign_mesh', 'ExitSign'), ('bar_mesh', 'ExitBar')): d.get_editor_property(part).set_editor_property('static_mesh', prop('RoomDoors', mesh))
    keep(bp)

# --- Devices ---
def part(folder, mesh, socket, **more):
    p = unreal.ExcursionDevicePart(); p.set_editor_properties(dict(mesh=prop(folder, mesh), socket=socket, **more)); return p
dark = lambda folder: need('%s/Materials/MI_%s' % (ROOT, folder))
DEVICES = {
    'Generator': [part('Generator', 'Generator_Fan', 'Fan', spin=R(0, 1100, 0)), part('Generator', 'Generator_Switch', 'Switch', tip=R(0, 12, 0)), part('Generator', 'Generator_Lamp', 'Lamp', off=dark('Generator'))],
    'Radio': [part('Radio', 'Radio_Knob', 'Knob'), part('Radio', 'Radio_Needle', 'Needle'), part('Radio', 'Radio_Dial', 'Dial', off=dark('Radio')), part('Radio', 'Radio_Antenna', 'Antenna')]}
for kind, parts in DEVICES.items():
    bp = blueprint(HERE, 'BP_' + kind, 'ExcursionDevice'); d = defaults(bp)
    d.get_editor_property('device_mesh').set_editor_property('static_mesh', prop(kind, kind))
    d.set_editor_properties(dict(turn_on_noise=noises[kind], loop_sound=sounds[kind + 'Loop'], parts=parts)); keep(bp)

# --- What falls over: copies, for their bodies and their cover, with our meshes ---
KNOCK = '/Game/Blueprints/Actors/KnockableObject/BP_KnockableProp'
falls = {n: noise(n, 'Noise.PropFall', KNOCK_LOUDNESS, sounds[n], .08) for n in sorted({k[2] for k in KNOCKS.values()})}
for name, (folder, mesh, sound, slowest) in KNOCKS.items():
    bp = copy(KNOCK + ('Cover' if name == 'Bin' else ''), HERE, 'BP_Knock_' + name); d = defaults(bp); s = prop(folder, mesh); box = s.get_bounding_box()
    d.set_editor_properties(dict(impact_noise=falls[sound], knock_speed_threshold=slowest))
    d.get_editor_property('prop_mesh').set_editor_property('static_mesh', s); b = d.get_editor_property('bump_trigger')
    # A body in its way reaches it before it stops at the mesh.
    b.set_editor_property('box_extent', V((box.max.x - box.min.x) / 2 + 22, (box.max.y - box.min.y) / 2 + 22, (box.max.z - box.min.z) / 2 + 10))
    b.set_editor_property('relative_location', V((box.max.x + box.min.x) / 2, (box.max.y + box.min.y) / 2, (box.max.z + box.min.z) / 2)); keep(bp)

# --- What is carried: the item and the thing on the floor ---
def carried(name, shown, about, source, mesh):
    # The numbers and the noise of the project's own item; the looks are ours.
    item = copy(source, ITEMS, 'ID_' + name); bp = blueprint(ITEMS, 'BP_WI_' + name, 'WorldItemActor'); d = defaults(bp)
    d.set_editor_property('item_definition', item); m = d.get_editor_property('pickup_mesh'); s = prop('HandItems', mesh)
    m.set_editor_property('static_mesh', s); m.set_editor_property('relative_location', V(0, 0, 0)); keep(bp)
    icon = '/Game/Interface/Textures/T_Item_ID_' + name
    item.set_editor_properties(dict(display_name=unreal.Text(shown), description=unreal.Text(about), icon=unreal.load_asset(icon) if EAL.does_asset_exist(icon) else None, world_actor_class=unreal.load_object(None, '%s/BP_WI_%s.BP_WI_%s_C' % (ITEMS, name, name))))
    EAL.save_loaded_asset(item); return item
I = '/Game/Data/ItemDefinition/'
carried('Bottle', 'Bottle', 'Breaks where it lands. They come to see.', I + 'Throwable/ID_Throwable_Vase', 'Throw_Bottle')
carried('Brick', 'Brick', 'Thrown far, it knocks. They come to see.', I + 'Throwable/ID_Throwable_Canteen', 'Throw_Brick')
bait = carried('Bait', 'Bait', 'An open can of meat. They smell it and stop to eat.', I + 'Throwable/ID_ScentBait', 'Throw_Bait')
bait.set_editor_property('scent_radius', BAIT_RADIUS); EAL.save_loaded_asset(bait)
carried('Hammer', 'Hammer', need(I + 'Equipment/Safeguards/ID_Hammer').get_editor_property('description'), I + 'Equipment/Safeguards/ID_Hammer', 'Melee_Hammer')

# The shotgun of whoever died with it: only to be taken home, where it is counted with the others.
gun = data('ID_Shotgun', ITEMS, 'ItemDefinition'); bp = blueprint(ITEMS, 'BP_WI_Shotgun', 'WorldItemActor'); d = defaults(bp)
d.set_editor_property('item_definition', gun); d.get_editor_property('pickup_mesh').set_editor_property('static_mesh', need('/Game/Night/Props/Shotgun/SM_Shotgun')); keep(bp)
gun.set_editor_properties(dict(display_name=unreal.Text('Shotgun'), description=unreal.Text('It goes back to the shelter.'), category=unreal.ItemCategory.MATERIAL, max_stack_size=1, weight_per_unit=3.0, world_actor_class=unreal.load_object(None, ITEMS + '/BP_WI_Shotgun.BP_WI_Shotgun_C')))
EAL.save_loaded_asset(gun)

# The key of a room somebody locked from inside: it is spent in the lock.
key = data('ID_RoomKey', ITEMS, 'ItemDefinition'); bp = blueprint(ITEMS, 'BP_WI_RoomKey', 'WorldItemActor'); d = defaults(bp)
d.set_editor_property('item_definition', key); d.get_editor_property('pickup_mesh').set_editor_property('static_mesh', prop('HandItems', 'RoomKey')); keep(bp)
key.set_editor_properties(dict(display_name=unreal.Text('Room key'), description=unreal.Text('Somebody shut a room in this building, and left this.'), category=unreal.ItemCategory.KEY_ITEM, is_key_item=True, max_stack_size=1, weight_per_unit=0.0, world_actor_class=unreal.load_object(None, ITEMS + '/BP_WI_RoomKey.BP_WI_RoomKey_C')))
EAL.save_loaded_asset(key)

# --- Nothing of somebody else's may be left in them ---
reg = unreal.AssetRegistryHelpers.get_asset_registry(); opt = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
OURS = ('/Game/Cycle/', '/Game/Night/', '/Game/Interface/', '/Game/Data/NoiseDefinition/')
for folder in (HERE, ITEMS):
    for p in EAL.list_assets(folder):
        path = p.split('.')[0]; reg.scan_paths_synchronous([folder], True)
        bad = [str(d) for d in reg.get_dependencies(path, opt) or [] if str(d).startswith('/Game/') and not str(d).startswith(OURS)]
        log('%s%s' % (path.split('/')[-1], '  <-- still uses %s' % bad if bad else ''))
log('DONE')

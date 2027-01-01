# The CM4 body with the M6 bust, on a copy of SK_Mannequin of its own, and the
# map where it plays the project's animations beside Quinn (jogar-animacoes.bat):
# everything in /Game/Cycle/AnimationTest. Nothing of the game uses it.
# Run: rm -rf Content/Cycle/AnimationTest; bash Scripts/cycle/run-py.sh import_zombie.py
import os, sys, unreal
sys.dont_write_bytecode = True
ROOT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
for d in ('night', 'building', 'cycle'): sys.path.insert(0, os.path.join(ROOT_DIR, 'Scripts', d))
import fbx_mend
from importer import EAL, MEL, SOURCE, bring, log, make_instance, need_file, texture_set, tools
MP, ST, V = unreal.MaterialProperty, unreal.MaterialSamplerType, unreal.Vector
ROOT = '/Game/Cycle/AnimationTest'
RIG = 'Characters/Zombies/Rigs/CM4_M6'
MANNEQUIN = '/Game/Characters/Mannequins'
PACK = '/Game/FreeZombieVol1'

def load(path):
    a = unreal.load_asset(path)
    if not a: raise RuntimeError('missing ' + path)
    return a

# What is brought in is a mended copy (see fbx_mend.py); the original stays.
MENDED = os.path.join(ROOT_DIR, 'Saved', 'Automation', 'ZombieRig'); os.makedirs(MENDED, exist_ok=True)
def mend(source):
    copy = os.path.join(MENDED, os.path.basename(source)); log('%s: %d things mended' % (os.path.basename(source), fbx_mend.mend(source, copy)))
    return copy

# The importer opens again what the same session deleted, and falls: it starts from nothing.
if EAL.does_directory_exist(ROOT): raise RuntimeError('delete Content/Cycle/AnimationTest first')

# --- Skeleton: a copy, which takes the animations of the original and the pack's ---
skeleton = EAL.duplicate_asset(MANNEQUIN + '/Meshes/SK_Mannequin', ROOT + '/SK_Zombie')
skeleton.set_editor_property('compatible_skeletons', [load(MANNEQUIN + '/Meshes/SK_Mannequin'), load(PACK + '/Demo/Characters/Mannequins/Meshes/SK_Mannequin')])
EAL.save_loaded_asset(skeleton)

# --- Materials ---
body = texture_set('Characters/Zombies/Corpos/CM4_Camiseta_Jeans', ROOT + '/Textures', 'Body_CM4')
bust = texture_set('Characters/Zombies/Bustos/M6_Garconete', ROOT + '/Textures', 'Bust_M6')
hair = texture_set('Characters/Zombies/Bustos/M6_Garconete', ROOT + '/Textures', 'Bust_M6_Hair')

def master(name, first, cutout):
    m = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('used_with_skeletal_mesh', True)
    def sample(param, kind, y):
        s = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, y)
        s.set_editor_property('parameter_name', param); s.set_editor_property('texture', first[param]); s.set_editor_property('sampler_type', kind); return s
    colour = sample('BaseColor', ST.SAMPLERTYPE_COLOR, -300)
    MEL.connect_material_property(colour, 'RGB', MP.MP_BASE_COLOR)
    MEL.connect_material_property(sample('Normal', ST.SAMPLERTYPE_NORMAL, 0), 'RGB', MP.MP_NORMAL)
    orm = sample('ORM', ST.SAMPLERTYPE_MASKS, 300)
    for ch, p in (('R', MP.MP_AMBIENT_OCCLUSION), ('G', MP.MP_ROUGHNESS), ('B', MP.MP_METALLIC)): MEL.connect_material_property(orm, ch, p)
    if cutout:
        m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED); m.set_editor_property('two_sided', True)
        MEL.connect_material_property(colour, 'A', MP.MP_OPACITY_MASK)
    MEL.recompile_material(m); EAL.save_loaded_asset(m); return m

plain, cut = master('M_ZombieTest', body, False), master('M_ZombieTestHair', hair, True)
looks = {'Body': make_instance(ROOT, 'MI_Body_CM4', plain, body), 'Hair': make_instance(ROOT, 'MI_Bust_M6_Hair', cut, hair), 'Skin': make_instance(ROOT, 'MI_Bust_M6', plain, bust)}

# --- Mesh ---
def ui(kind):
    o = unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type', False)
    o.set_editor_property('mesh_type_to_import', kind); o.set_editor_property('original_import_type', kind); o.set_editor_property('skeleton', skeleton)
    o.set_editor_property('import_materials', False); o.set_editor_property('import_textures', False); o.set_editor_property('create_physics_asset', False)
    return o
o = ui(unreal.FBXImportType.FBXIT_SKELETAL_MESH)
o.set_editor_property('import_mesh', True); o.set_editor_property('import_as_skeletal', True); o.set_editor_property('import_animations', False)
d = o.get_editor_property('skeletal_mesh_import_data')
for k, v in dict(import_uniform_scale=1.0, convert_scene=True, convert_scene_unit=False, force_front_x_axis=False, update_skeleton_reference_pose=False, use_t0_as_ref_pose=False, import_morph_targets=False,
                 normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items(): d.set_editor_property(k, v)
mesh, = bring([(mend(need_file(RIG, 'SKM_Zombie_CM4_M6_Teste.fbx')), ROOT, 'SKM_Zombie_CM4_M6')], o)
if mesh.get_editor_property('skeleton') != skeleton: raise RuntimeError('the mesh is not on its skeleton')
slots = []
for s in mesh.get_editor_property('materials'):
    name = str(s.get_editor_property('material_slot_name')); kind = 'Hair' if 'Hair' in name else 'Body' if 'Body' in name else 'Skin'
    slots.append('%s: %s' % (name, kind)); s.set_editor_property('material_interface', looks[kind]); looks[kind + 'Used'] = True
# A struct read is a copy: written back whole.
made = []
for s in mesh.get_editor_property('materials'):
    name = str(s.get_editor_property('material_slot_name')); s.set_editor_property('material_interface', looks['Hair' if 'Hair' in name else 'Body' if 'Body' in name else 'Skin']); made.append(s)
mesh.set_editor_property('materials', made)
if not all(k + 'Used' in looks for k in ('Body', 'Hair', 'Skin')): raise RuntimeError('slots: ' + ', '.join(slots))
EAL.save_loaded_asset(mesh); EAL.save_loaded_asset(skeleton)
c = unreal.SkeletalMeshComponent(); c.set_skeletal_mesh_asset(mesh)
b = mesh.get_bounds(); log('%d bones' % c.get_num_bones()); log('mesh: slots %s; Z %.1f to %.1f' % (slots, b.origin.z - b.box_extent.z, b.origin.z + b.box_extent.z))

# --- Its own animations. The root stays on the asset; the map moves the bodies by it ---
def animation(name):
    path = os.path.join(SOURCE, RIG, 'Animacoes', name + '.fbx')
    if not os.path.isfile(path): log('NOT THERE YET: %s.fbx' % name); return None
    o = ui(unreal.FBXImportType.FBXIT_ANIMATION); o.set_editor_property('import_mesh', False); o.set_editor_property('import_as_skeletal', True); o.set_editor_property('import_animations', True)
    a, = bring([(mend(path), ROOT + '/Animations', name)], o)
    a.set_editor_property('enable_root_motion', True); a.set_editor_property('force_root_lock', True); EAL.save_loaded_asset(a)
    return a

LIB = unreal.AnimationLibrary
def travel(a):
    """How far the root and the hips go from the first frame to the last, in cm."""
    out = []
    for bone in ('root', 'pelvis'):
        p = [LIB.get_bone_pose_for_time(a, bone, t, False).translation for t in (0.0, a.get_play_length())]; d = p[1] - p[0]
        out.append('%s %.0f' % (bone, d.length()))
    return ', '.join(out)

entries = []
def entry(title, a, other=None, travels=False, holds=False, facing=0.0):
    if not a: return
    e = unreal.AnimationTestEntry()
    for k, v in dict(title=title, animation=a, other=other, travels=travels, holds=holds, facing=facing).items(): e.set_editor_property(k, v)
    entries.append(e); log('%-50s %.2f s; %s' % (title, a.get_play_length(), travel(a)))

ANIMS = MANNEQUIN + '/Anims/'
walk, idle = load(ANIMS + 'Unarmed/Walk/MF_Unarmed_Walk_Fwd'), load(ANIMS + 'Unarmed/MM_Idle')
for path in ('Unarmed/Walk/MF_Unarmed_Walk_Fwd', 'Unarmed/MM_Idle', 'Unarmed/Attack/MM_Attack_01', 'Death/MM_Death_Front_01'):
    a = load(ANIMS + path); entry('Controle: ' + a.get_name(), a, holds='Death' in path)
entry('EX_Andar_Mannequin (Quinn: original)', animation('EX_Andar_Mannequin'), walk)
for name in ('A_Zombie_Andar_Arrastando', 'A_Zombie_Correr_Mancando'):
    a = animation(name); entry(name + ', andando', a, travels=True); entry(name + ', no lugar', a)
entry('A_Zombie_Morder', animation('A_Zombie_Morder'), idle, facing=76.0)
entry('A_Zombie_Morrer', animation('A_Zombie_Morrer'), holds=True)
for path in sorted(EAL.list_assets(PACK + '/Animations', True, False)):
    a = unreal.load_asset(path)
    if isinstance(a, unreal.AnimSequence): entry('Pacote: ' + a.get_name(), a)

f = unreal.DataAssetFactory(); f.set_editor_property('data_asset_class', unreal.AnimationTestList)
data = tools.create_asset('DA_AnimationTest', ROOT, unreal.AnimationTestList, f)
data.set_editor_property('body', mesh); data.set_editor_property('other_body', load(MANNEQUIN + '/Meshes/SKM_Quinn_Simple')); data.set_editor_property('entries', entries)
EAL.save_loaded_asset(data)

# --- One of the project's animations, out to the folder where they are made ---
out = os.path.join(SOURCE, RIG, 'Animacoes', 'da_Unreal'); os.makedirs(out, exist_ok=True)
task = unreal.AssetExportTask(); task.object = walk; task.filename = os.path.join(out, walk.get_name() + '.fbx')
task.automated = True; task.prompt = False; task.replace_identical = True; task.exporter = unreal.AnimSequenceExporterFBX()
option = unreal.FbxExportOption(); option.set_editor_property('export_preview_mesh', False)  # It needs a renderer.
option.set_editor_property('ascii', False); task.options = option
ok = unreal.Exporter.run_asset_export_task(task)
log('exported %s: %s, %d bytes' % (task.filename, ok, os.path.getsize(task.filename) if os.path.isfile(task.filename) else 0))

# --- The map: a chequered floor, half a metre a square ---
m = tools.create_asset('M_Chequered', ROOT, unreal.Material, unreal.MaterialFactoryNew())
E = lambda c, **p: (lambda x: ([x.set_editor_property(k, v) for k, v in p.items()], x)[1])(MEL.create_material_expression(m, c))
at = E(unreal.MaterialExpressionWorldPosition); code = E(unreal.MaterialExpressionCustom, code='return fmod(abs(floor(P.x / 50) + floor(P.y / 50)), 2) < .5 ? .06 : .3;', output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
i = unreal.CustomInput(); i.set_editor_property('input_name', 'P'); code.set_editor_property('inputs', [i])
if not MEL.connect_material_expressions(at, '', code, 'P'): raise RuntimeError('the floor has no position')
MEL.connect_material_property(code, '', MP.MP_BASE_COLOR); MEL.connect_material_property(E(unreal.MaterialExpressionConstant, r=.9), '', MP.MP_ROUGHNESS)
MEL.recompile_material(m); EAL.save_loaded_asset(m)

from build_map import daylight, les, rot, spawn, mesh as place
MAP = ROOT + '/L_Animations'
if not les.new_level(MAP): raise RuntimeError('no new level')
place('/Engine/BasicShapes/Cube', (0, 0, -50), None, 'Ground', {0: load(ROOT + '/M_Chequered')}, scale=(200, 200, 1))
daylight(); spawn(unreal.PlayerStart, (0, 0, 100), None, 'Start')
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings().set_editor_property('default_game_mode', unreal.load_class(None, '/Script/Nevergone.AnimationTestGameMode'))
if not les.save_current_level(): raise RuntimeError('map not saved')

# --- What the chase is today ---
reg = unreal.AssetRegistryHelpers.get_asset_registry()
for d in reg.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Nevergone', 'ExplorationEnemyDefinition'), True):
    a = d.get_asset(); log('%s: patrol %.0f, chase %.0f' % (d.package_name, a.get_editor_property('patrol_speed'), a.get_editor_property('chase_speed')))
log('DONE')

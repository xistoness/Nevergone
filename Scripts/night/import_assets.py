# Brings the project's own assets (asset_list.py) into /Game/Night/Props:
# textures, one material instance per set over M_Prop (and one more for each
# mesh that shines), and Nanite meshes.
# Every mesh is measured against the MANUAL.md next to it.
# The originals are only read. Run: run-py.sh import_assets.py
import os, re, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'night'))
from asset_list import ASSETS, ROOT, mesh_path
def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
ST = unreal.MaterialSamplerType
tools = unreal.AssetToolsHelpers.get_asset_tools()
SOURCE = os.path.normpath(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), '..', 'Asset Production', '3D Assets'))

def need_file(*parts):
    p = os.path.join(SOURCE, *parts)
    if not os.path.isfile(p): raise RuntimeError('missing file ' + p)
    return p
def text(*parts):
    with open(need_file(*parts), encoding='utf-8') as f: return f.read()

# The older importers: Interchange shows what it brought in the content browser, and a commandlet has none.
for kind in ('FBX', 'PNG'): unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.%s 0' % kind)

def bring(files, options=None):
    # files: (source, folder, name)
    tasks = []
    for source, folder, name in files:
        t = unreal.AssetImportTask(); t.filename = source; t.destination_path = folder; t.destination_name = name
        t.automated = True; t.replace_existing = True; t.replace_existing_settings = True; t.save = False
        if options: t.options = options
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    out = []
    for source, folder, name in files:
        a = unreal.load_asset(folder + '/' + name)
        if not a: raise RuntimeError('did not import ' + source)
        out.append(a)
    return out

# --- Textures ---
sets = {}
for e in ASSETS:
    n = e['textures']; folder = '%s/%s' % (ROOT, n)
    bc, nm, orm = bring([(need_file(e['folder'], 'T_%s_%s.png' % (n, s)), folder, 'T_%s_%s' % (n, s)) for s in ('BC', 'N', 'ORM')])
    bc.set_editor_property('srgb', True)
    for t, kind, group in ((nm, unreal.TextureCompressionSettings.TC_NORMALMAP, unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP), (orm, unreal.TextureCompressionSettings.TC_MASKS, unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)):
        t.set_editor_property('compression_settings', kind); t.set_editor_property('srgb', False); t.set_editor_property('lod_group', group)
    nm.set_editor_property('flip_green_channel', False)
    for t in (bc, nm, orm): EAL.save_loaded_asset(t)
    sets[n] = {'BaseColor': bc, 'Normal': nm, 'ORM': orm}
log('texture sets %d' % len(sets))

# --- The master, and an instance per set ---
MASTER = '/Game/Night/Materials/M_Prop'
if EAL.does_asset_exist(MASTER): EAL.delete_asset(MASTER)
m = tools.create_asset('M_Prop', '/Game/Night/Materials', unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('used_with_nanite', True)
first = next(iter(sets.values()))
def sample(name, kind, y):
    s = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, y)
    s.set_editor_property('parameter_name', name); s.set_editor_property('texture', first[name]); s.set_editor_property('sampler_type', kind); return s
# Tint darkens what would otherwise wash out under its own light (the charge's lenses).
tint = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, -500); tint.set_editor_property('parameter_name', 'Tint'); tint.set_editor_property('default_value', unreal.LinearColor(1.0, 1.0, 1.0))
tinted = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, -350)
MEL.connect_material_expressions(sample('BaseColor', ST.SAMPLERTYPE_COLOR, -300), 'RGB', tinted, 'A'); MEL.connect_material_expressions(tint, '', tinted, 'B')
MEL.connect_material_property(tinted, '', MP.MP_BASE_COLOR)
MEL.connect_material_property(sample('Normal', ST.SAMPLERTYPE_NORMAL, 0), 'RGB', MP.MP_NORMAL)
orm = sample('ORM', ST.SAMPLERTYPE_MASKS, 300)
for ch, p in (('R', MP.MP_AMBIENT_OCCLUSION), ('G', MP.MP_ROUGHNESS), ('B', MP.MP_METALLIC)): MEL.connect_material_property(orm, ch, p)
# What shines: nothing unless an instance or the code raises Glow. The colour
# it starts with is hot metal's (the fixed gun's barrel).
glow = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 600); glow.set_editor_property('parameter_name', 'Glow'); glow.set_editor_property('default_value', 0.0)
hue = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -700, 700); hue.set_editor_property('parameter_name', 'GlowColour'); hue.set_editor_property('default_value', unreal.LinearColor(1.0, 0.13, 0.015))
mul = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 640)
MEL.connect_material_expressions(glow, '', mul, 'A'); MEL.connect_material_expressions(hue, '', mul, 'B'); MEL.connect_material_property(mul, '', MP.MP_EMISSIVE_COLOR)
# The wall's modules are instances.
m.set_editor_property('used_with_instanced_static_meshes', True)
MEL.recompile_material(m); EAL.save_loaded_asset(m)

def instance(n, name, textures):
    path = '%s/%s/%s' % (ROOT, n, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    i = tools.create_asset(name, '%s/%s' % (ROOT, n), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(i, m)
    for k, t in textures.items(): MEL.set_material_instance_texture_parameter_value(i, k, t)
    for k, t in textures.items():
        if MEL.get_material_instance_texture_parameter_value(i, k) != t: raise RuntimeError('%s did not take %s' % (path, k))
    MEL.update_material_instance(i); EAL.save_loaded_asset(i); return i

instances = {n: instance(n, 'MI_' + n, textures) for n, textures in sets.items()}
shining = {}
for e in ASSETS:
    for mesh, (colour, strength) in e.get('glow', {}).items():
        i = instance(e['textures'], 'MI_' + mesh, sets[e['textures']])
        MEL.set_material_instance_vector_parameter_value(i, 'GlowColour', unreal.LinearColor(*colour))
        MEL.set_material_instance_scalar_parameter_value(i, 'Glow', strength)
        if abs(MEL.get_material_instance_scalar_parameter_value(i, 'Glow') - strength) > 0.001: raise RuntimeError('%s did not take its glow' % mesh)
        MEL.update_material_instance(i); EAL.save_loaded_asset(i); shining[mesh] = i
log('material instances %d, shining %d' % (len(instances), len(shining)))

# --- Meshes ---
def options():
    o = unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type', False)
    o.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH); o.set_editor_property('import_mesh', True); o.set_editor_property('import_as_skeletal', False)
    o.set_editor_property('import_materials', False); o.set_editor_property('import_textures', False); o.set_editor_property('import_animations', False)
    d = o.get_editor_property('static_mesh_import_data')
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, build_nanite=True, generate_lightmap_u_vs=False, import_uniform_scale=1.0, convert_scene=True, convert_scene_unit=False, force_front_x_axis=False,
                     normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items(): d.set_editor_property(k, v)
    return o

broken = text('MANUAL.md').split('## Em correção')[1].split('\n## ')[0]
SIZE = re.compile(r'\*\*Tamanho:\*\* ([\d.]+) x ([\d.]+) x ([\d.]+) .*?X (-?[\d.]+) a (-?[\d.]+), Y (-?[\d.]+) a (-?[\d.]+), Z (-?[\d.]+) a (-?[\d.]+)')
SOCKET = re.compile(r'`(\w+)` \((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)')
def wrap(mesh, shape):
    # The editor's own collision tools need a window; the shape is written by hand.
    box = mesh.get_bounding_box(); lo, hi = box.min, box.max
    middle = unreal.Vector((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2); x, y, z = hi.x - lo.x, hi.y - lo.y, hi.z - lo.z
    body = next(o for o in (unreal.find_object(mesh, 'BodySetup_%d' % i) for i in range(4)) if o); g = unreal.KAggregateGeom()
    if shape == 'BOX':
        s = unreal.KBoxElem(); s.set_editor_properties(dict(center=middle, x=x, y=y, z=z)); g.set_editor_property('box_elems', [s])
    else:
        s = unreal.KSphylElem(); r = max(x, y) / 2; s.set_editor_properties(dict(center=middle, radius=r, length=max(0.0, z - 2 * r))); g.set_editor_property('sphyl_elems', [s])
    body.set_editor_property('agg_geom', g)
    if len(body.get_editor_property('agg_geom').get_editor_property('box_elems')) + len(body.get_editor_property('agg_geom').get_editor_property('sphyl_elems')) != 1: raise RuntimeError('%s did not take its collision' % mesh.get_name())
wrong = 0; count = 0
for e in ASSETS:
    manual = text(e['folder'], 'MANUAL.md'); folder = '%s/%s' % (ROOT, e['textures'])
    for n in e['meshes']:
        if '`SM_%s`' % n in broken: raise RuntimeError('SM_%s is being corrected (MANUAL.md): take it off the list' % n)
    made = bring([(need_file(e['folder'], 'SM_%s.fbx' % n), folder, 'SM_' + n) for n in e['meshes']], options())
    for n, s in zip(e['meshes'], made):
        for slot in range(len(s.static_materials)): s.set_material(slot, shining.get(n, instances[e['textures']]))
        nanite = s.get_editor_property('nanite_settings')
        if not nanite.enabled: nanite.enabled = True; s.set_editor_property('nanite_settings', nanite)
        # A plain shape where the list asks for one: the files bring none.
        if n in e.get('solid', {}):
            wrap(s, e['solid'][n])
        page = manual.split('## SM_%s\n' % n)[1].split('\n## ')[0]
        box = s.get_bounding_box(); has = [box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z]
        says = [float(v) for v in SIZE.search(page).groups()[3:]]
        off = max(abs(a - b) for a, b in zip(has, says))
        line = '%s X %.1f..%.1f Y %.1f..%.1f Z %.1f..%.1f slots %d' % ((n,) + tuple(has) + (len(s.static_materials),))
        if off > 1.0: wrong += 1; line += '  <-- %.1f cm off the manual' % off
        # The sockets keep the file's metres and its Y up, as a scale of 100 and a roll of -90: neither is meant.
        for k in s.get_sockets_by_tag(''):
            r = k.get_editor_property('relative_rotation'); k.set_editor_property('relative_rotation', unreal.Rotator(0, r.pitch, r.yaw)); k.set_editor_property('relative_scale', unreal.Vector(1, 1, 1))
        for name, x, y, z in SOCKET.findall(page):
            k = s.find_socket(name)
            if not k: wrong += 1; line += '  <-- no socket ' + name; continue
            at = k.get_editor_property('relative_location'); r = k.get_editor_property('relative_rotation')
            line += '  %s(%.1f %.1f %.1f yaw %.0f pitch %.0f roll %.0f)' % (name, at.x, at.y, at.z, r.yaw, r.pitch, r.roll)
            if max(abs(at.x - float(x)), abs(at.y - float(y)), abs(at.z - float(z))) > 1.0: wrong += 1; line += ' <-- the manual says otherwise'
        log(line); EAL.save_loaded_asset(s); count += 1
        if unreal.load_asset(mesh_path(e, n)) != s: raise RuntimeError('wrong path for ' + n)
log('meshes %d, %d disagreements with the manuals' % (count, wrong))
if wrong: raise RuntimeError('the assets are not what their manuals say')
log('DONE')

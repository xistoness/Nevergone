# What every importer of our own assets shares: the files of Asset Production,
# read and never changed, the textures' settings, the mesh options and the
# measuring against the MANUAL.md of each folder. Used by import_assets.py and
# by Scripts/building/import_kit.py.
import os, re, unreal
def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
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

def texture_set(source, folder, name):
    # source: the folder under Asset Production. Colour, normal and ORM, by the parameter each one fills.
    bc, nm, orm = bring([(need_file(source, 'T_%s_%s.png' % (name, s)), folder, 'T_%s_%s' % (name, s)) for s in ('BC', 'N', 'ORM')])
    bc.set_editor_property('srgb', True)
    for t, kind, group in ((nm, unreal.TextureCompressionSettings.TC_NORMALMAP, unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP), (orm, unreal.TextureCompressionSettings.TC_MASKS, unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)):
        t.set_editor_property('compression_settings', kind); t.set_editor_property('srgb', False); t.set_editor_property('lod_group', group)
    nm.set_editor_property('flip_green_channel', False)
    for t in (bc, nm, orm): EAL.save_loaded_asset(t)
    return {'BaseColor': bc, 'Normal': nm, 'ORM': orm}

def make_instance(folder, name, parent, textures):
    path = '%s/%s' % (folder, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    i = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(i, parent)
    for k, t in textures.items(): MEL.set_material_instance_texture_parameter_value(i, k, t)
    for k, t in textures.items():
        if MEL.get_material_instance_texture_parameter_value(i, k) != t: raise RuntimeError('%s did not take %s' % (path, k))
    MEL.update_material_instance(i); EAL.save_loaded_asset(i); return i

def options(nanite=True):
    o = unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type', False)
    o.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH); o.set_editor_property('import_mesh', True); o.set_editor_property('import_as_skeletal', False)
    o.set_editor_property('import_materials', False); o.set_editor_property('import_textures', False); o.set_editor_property('import_animations', False)
    d = o.get_editor_property('static_mesh_import_data')
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, build_nanite=nanite, generate_lightmap_u_vs=False, import_uniform_scale=1.0, convert_scene=True, convert_scene_unit=False, force_front_x_axis=False,
                     normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items(): d.set_editor_property(k, v)
    return o

def being_corrected(): return text('MANUAL.md').split('## Em correção')[1].split('\n## ')[0]
SIZE = re.compile(r'\*\*Tamanho:\*\* ([\d.]+) x ([\d.]+) x ([\d.]+) .*?X (-?[\d.]+) a (-?[\d.]+), Y (-?[\d.]+) a (-?[\d.]+), Z (-?[\d.]+) a (-?[\d.]+)')
TURNED = re.compile(r'`(\w+)` \([^)]*\), roll 180')
SOCKET = re.compile(r'`(\w+)` \((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)')
def wrap(mesh, shape):
    # shape: BOX, CAPSULE or a list of boxes (x0, x1, y0, y1, z0, z1).
    # The editor's own collision tools need a window; the shape is written by hand.
    box = mesh.get_bounding_box(); lo, hi = box.min, box.max
    middle = unreal.Vector((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2); x, y, z = hi.x - lo.x, hi.y - lo.y, hi.z - lo.z
    body = next(o for o in (unreal.find_object(mesh, 'BodySetup_%d' % i) for i in range(4)) if o); g = unreal.KAggregateGeom()
    if shape == 'BOX': shape = [(lo.x, hi.x, lo.y, hi.y, lo.z, hi.z)]
    if shape != 'CAPSULE':
        boxes = []
        for x0, x1, y0, y1, z0, z1 in shape:
            s = unreal.KBoxElem(); s.set_editor_properties(dict(center=unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), x=x1 - x0, y=y1 - y0, z=z1 - z0)); boxes.append(s)
        g.set_editor_property('box_elems', boxes)
    else:
        s = unreal.KSphylElem(); r = max(x, y) / 2; s.set_editor_properties(dict(center=middle, radius=r, length=max(0.0, z - 2 * r))); g.set_editor_property('sphyl_elems', [s])
    body.set_editor_property('agg_geom', g)
    if len(body.get_editor_property('agg_geom').get_editor_property('box_elems')) + len(body.get_editor_property('agg_geom').get_editor_property('sphyl_elems')) != (1 if shape == 'CAPSULE' else len(shape)): raise RuntimeError('%s did not take its collision' % mesh.get_name())

def page_of(folder, mesh): return text(folder, 'MANUAL.md').split('## SM_%s\n' % mesh)[1].split('\n## ')[0]

def measure(s, n, page):
    # Size, pivot and sockets, against the manual's page. Returns the line to log and how many things disagree.
    wrong = 0
    box = s.get_bounding_box(); has = [box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z]
    says = [float(v) for v in SIZE.search(page).groups()[3:]]
    off = max(abs(a - b) for a, b in zip(has, says))
    line = '%s X %.1f..%.1f Y %.1f..%.1f Z %.1f..%.1f slots %d' % ((n,) + tuple(has) + (len(s.static_materials),))
    if off > 1.0: wrong += 1; line += '  <-- %.1f cm off the manual' % off
    # The sockets keep the file's metres and its Y up, as a scale of 100 and a roll of -90: neither is meant.
    # A roll of 90 is one the file turns over: 180.
    for k in s.get_sockets_by_tag(''):
        r = k.get_editor_property('relative_rotation'); k.set_editor_property('relative_rotation', unreal.Rotator(180 if r.roll > 45 or r.roll < -135 else 0, r.pitch, r.yaw)); k.set_editor_property('relative_scale', unreal.Vector(1, 1, 1))
    for name, x, y, z in SOCKET.findall(page):
        k = s.find_socket(name)
        if not k: wrong += 1; line += '  <-- no socket ' + name; continue
        at = k.get_editor_property('relative_location'); r = k.get_editor_property('relative_rotation')
        line += '  %s(%.1f %.1f %.1f yaw %.0f pitch %.0f roll %.0f)' % (name, at.x, at.y, at.z, r.yaw, r.pitch, r.roll)
        if (abs(r.roll) > 90) != (name in TURNED.findall(page)): wrong += 1; line += ' <-- turned over, or not, against the manual'
        if max(abs(at.x - float(x)), abs(at.y - float(y)), abs(at.z - float(z))) > 1.0: wrong += 1; line += ' <-- the manual says otherwise'
    return line, wrong

# Brings the project's own assets (asset_list.py) into /Game/Night/Props:
# textures, one material instance per set over M_Prop (and one more for each
# mesh that shines), and Nanite meshes.
# Every mesh is measured against the MANUAL.md next to it.
# The originals are only read. Run: run-py.sh import_assets.py
import os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'night'))
from asset_list import ASSETS, ROOT, mesh_path
from importer import EAL, MEL, being_corrected, bring, log, make_instance, measure, need_file, options, page_of, texture_set, tools, wrap
MP = unreal.MaterialProperty
ST = unreal.MaterialSamplerType

# --- Textures ---
sets = {e['textures']: texture_set(e.get('surface', e['folder']), '%s/%s' % (ROOT, e['textures']), e['textures']) for e in ASSETS}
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

def instance(n, name, textures): return make_instance('%s/%s' % (ROOT, n), name, m, textures)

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
broken = being_corrected()
wrong = 0; count = 0
for e in ASSETS:
    folder = '%s/%s' % (ROOT, e['textures'])
    for n in e['meshes']:
        if '`SM_%s`' % n in broken: raise RuntimeError('SM_%s is being corrected (MANUAL.md): take it off the list' % n)
    made = bring([(need_file(e['folder'], 'SM_%s.fbx' % n), folder, 'SM_' + n) for n in e['meshes']], options())
    for n, s in zip(e['meshes'], made):
        for slot in range(len(s.static_materials)): s.set_material(slot, shining.get(n, instances[e['textures']]))
        nanite = s.get_editor_property('nanite_settings'); wanted = n not in e.get('plain', ())
        if nanite.enabled != wanted: nanite.enabled = wanted; s.set_editor_property('nanite_settings', nanite)
        # A plain shape where the list asks for one: the files bring none.
        if n in e.get('solid', {}):
            wrap(s, e['solid'][n])
        line, off = measure(s, n, page_of(e['folder'], n)); wrong += off
        log(line); EAL.save_loaded_asset(s); count += 1
        if unreal.load_asset(mesh_path(e, n)) != s: raise RuntimeError('wrong path for ' + n)
log('meshes %d, %d disagreements with the manuals' % (count, wrong))
if wrong: raise RuntimeError('the assets are not what their manuals say')
log('DONE')

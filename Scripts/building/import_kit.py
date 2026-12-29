# Brings the pilot of the building kit and its furniture into
# /Game/Cycle/BuildingKit (kit_list.py), with the importer of the night's
# assets: same settings, every piece measured against its MANUAL.md.
# The pieces of the building wear surfaces, up to three slots, and bring their
# collision in the file. The originals are only read, and nothing outside that
# folder is written, but for pieces.json: the measures the plan needs.
# Run: bash Scripts/building/run-py.sh import_kit.py
# What disagrees with a manual is listed and does not stop the rest.
import json, os, sys, unreal
sys.dont_write_bytecode = True
SCRIPTS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts')
sys.path[:0] = [os.path.join(SCRIPTS, 'building'), os.path.join(SCRIPTS, 'night')]
from importer import EAL, MEL, SOURCE, being_corrected, bring, log, make_instance, measure, need_file, options, page_of, texture_set, tools, wrap
from kit_list import DECALS, PILOT, PROPS, PROPS_ROOT, ROOT, SEE_THROUGH, SHINES, SOLID, SURFACES, WIRE
MP, ST = unreal.MaterialProperty, unreal.MaterialSamplerType
if ROOT != '/Game/Cycle/BuildingKit': raise RuntimeError('this only writes to its own folder')
MATERIALS = ROOT + '/Materials'
broken = being_corrected()

# --- Textures ---
sets = {n: texture_set('Environment/Surfaces', ROOT + '/Surfaces', n) for n in SURFACES}
sets['Openings'] = texture_set('Environment/Doors/Openings', ROOT + '/Openings', 'Openings')
for f in PROPS: sets[f.split('/')[-1]] = texture_set(f, '%s/%s' % (PROPS_ROOT, f.split('/')[-1]), f.split('/')[-1])
sets['SedanBurnt'] = texture_set('Vehicles/Sedan', PROPS_ROOT + '/Sedan', 'SedanBurnt')
sets['ChainLink'] = texture_set('Environment/Structures/Fences', PROPS_ROOT + '/Fences', 'ChainLink')
# A wire is thinner than a texel from afar: keep how much of it there is.
wire = sets['ChainLink']['BaseColor']
wire.set_editor_property('do_scale_mips_for_alpha_coverage', True); wire.set_editor_property('alpha_coverage_thresholds', unreal.Vector4(0, 0, 0, 0.5)); EAL.save_loaded_asset(wire)
marks = {}
for n in DECALS:
    c, m = bring([(need_file('Environment/Decals', 'T_Decal_%s_%s.png' % (n, s)), ROOT + '/Decals', 'T_Decal_%s_%s' % (n, s)) for s in ('BC', 'N')])
    for k, v in dict(compression_settings=unreal.TextureCompressionSettings.TC_NORMALMAP, srgb=False, lod_group=unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, flip_green_channel=False).items(): m.set_editor_property(k, v)
    for t in (c, m): EAL.save_loaded_asset(t)
    marks[n] = {'BaseColor': c, 'Normal': m}
log('texture sets %d, decals %d' % (len(sets), len(marks)))

# --- Masters ---
def master(name, like, **settings):
    path = '%s/%s' % (MATERIALS, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    m = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    for k, v in settings.items(): m.set_editor_property(k, v)
    def node(kind, x, y, **props):
        e = MEL.create_material_expression(m, getattr(unreal, 'MaterialExpression' + kind), x, y)
        for k, v in props.items(): e.set_editor_property(k, v)
        return e
    def sample(param, kind, y): return node('TextureSampleParameter2D', -500, y, parameter_name=param, texture=like[param], sampler_type=kind)
    return m, node, sample

def done(m): MEL.recompile_material(m); EAL.save_loaded_asset(m); return m

def solid(name, shifted, **settings):
    m, node, sample = master(name, sets['Brick'], used_with_nanite=True, used_with_instanced_static_meshes=True, **settings)
    maps = [sample('BaseColor', ST.SAMPLERTYPE_COLOR, -300), sample('Normal', ST.SAMPLERTYPE_NORMAL, 0), sample('ORM', ST.SAMPLERTYPE_MASKS, 300)]
    if shifted:
        # How far this one piece's texture is moved, in parts of 300 cm: numbers 0 and 1 of its custom data.
        at = node('Add', -750, 0); by = node('AppendVector', -900, 100)
        MEL.connect_material_expressions(node('TextureCoordinate', -1000, -50), '', at, 'A'); MEL.connect_material_expressions(by, '', at, 'B')
        for i, pin in enumerate('AB'):
            MEL.connect_material_expressions(node('ScalarParameter', -1200, 100 + 120 * i, parameter_name='Shift' + 'UV'[i], default_value=0.0, use_custom_primitive_data=True, primitive_data_index=i), '', by, pin)
        for s in maps: MEL.connect_material_expressions(at, '', s, 'UVs')
    MEL.connect_material_property(maps[0], 'RGB', MP.MP_BASE_COLOR); MEL.connect_material_property(maps[1], 'RGB', MP.MP_NORMAL)
    for ch, p in (('R', MP.MP_AMBIENT_OCCLUSION), ('G', MP.MP_ROUGHNESS), ('B', MP.MP_METALLIC)): MEL.connect_material_property(maps[2], ch, p)
    if settings.get('blend_mode') == unreal.BlendMode.BLEND_MASKED: MEL.connect_material_property(maps[0], 'A', MP.MP_OPACITY_MASK)
    else:
        glow = node('ScalarParameter', -700, 600, parameter_name='Glow', default_value=0.0); lit = node('Multiply', -300, 600)
        MEL.connect_material_expressions(glow, '', lit, 'A'); MEL.connect_material_expressions(maps[0], 'RGB', lit, 'B'); MEL.connect_material_property(lit, '', MP.MP_EMISSIVE_COLOR)
    return done(m)
surface = solid('M_KitSurface', True)
prop = solid('M_KitProp', False)
wiring = solid('M_KitWire', False, blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True)

m, node, _ = master('M_KitGlass', {}, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, two_sided=True)
MEL.connect_material_property(node('Constant3Vector', -400, 0, constant=unreal.LinearColor(0.30, 0.38, 0.36)), '', MP.MP_BASE_COLOR)
for v, p, y in ((0.22, MP.MP_OPACITY, 200), (0.12, MP.MP_ROUGHNESS, 300)): MEL.connect_material_property(node('Constant', -400, y, r=v), '', p)
glass = done(m)

m, node, sample = master('M_KitDecal', marks['Damp'], material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
c = sample('BaseColor', ST.SAMPLERTYPE_COLOR, -300)
MEL.connect_material_property(c, 'RGB', MP.MP_BASE_COLOR); MEL.connect_material_property(c, 'A', MP.MP_OPACITY)
MEL.connect_material_property(sample('Normal', ST.SAMPLERTYPE_NORMAL, 0), 'RGB', MP.MP_NORMAL); MEL.connect_material_property(node('Constant', -400, 300, r=0.85), '', MP.MP_ROUGHNESS)
decal = done(m)
# The cracks on the car's windscreen: a decal's texture on a mesh of its own.
m, node, sample = master('M_KitCrack', marks['Shatter'], blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
c = sample('BaseColor', ST.SAMPLERTYPE_COLOR, -300); MEL.connect_material_property(c, 'RGB', MP.MP_BASE_COLOR); MEL.connect_material_property(c, 'A', MP.MP_OPACITY)
crack = done(m)

# --- Instances ---
worn = {n: make_instance(MATERIALS, 'MI_Surface_' + n, surface, sets[n]) for n in SURFACES}
plain = {n: make_instance(MATERIALS, 'MI_' + n, prop, s) for n, s in sets.items() if n not in SURFACES and n != 'ChainLink'}
wires = make_instance(MATERIALS, 'MI_ChainLink', wiring, sets['ChainLink'])
for n in DECALS: make_instance(MATERIALS, 'MI_Decal_' + n, decal, marks[n])

def shining(set_name, mesh, strength):
    i = make_instance(MATERIALS, 'MI_Lit_' + mesh, prop, sets[set_name])
    MEL.set_material_instance_scalar_parameter_value(i, 'Glow', strength); MEL.update_material_instance(i); EAL.save_loaded_asset(i); return i
# Before any mesh is loaded: a material in use cannot be made again.
lit = {n: shining(f.split('/')[-1], n, SHINES[n]) for f in PROPS for n in SHINES if os.path.isfile(os.path.join(SOURCE, f, 'SM_%s.fbx' % n))}
if len(lit) != len(SHINES): raise RuntimeError('SHINES names what does not exist')

def materials_for(set_name, mesh, slots):
    # The materials, and whether it can be Nanite: what is see-through cannot.
    if mesh.endswith(SEE_THROUGH): return [glass] * slots, False
    if mesh.endswith(WIRE): return [wires] * slots, False
    if mesh.endswith('_Crack'): return [crack] * slots, False
    if mesh in SHINES: return [lit[mesh]] * slots, True
    return [plain[set_name]] * slots, True

# --- Meshes ---
def shapes(s):
    body = next(o for o in (unreal.find_object(s, 'BodySetup_%d' % i) for i in range(4)) if o); g = body.get_editor_property('agg_geom')
    return sum(len(g.get_editor_property(k)) for k in ('box_elems', 'convex_elems', 'sphyl_elems', 'sphere_elems'))

wrong, facts = [], {}
def finish(s, n, folder, materials, nanite, collide):
    for slot, mat in enumerate(materials): s.set_material(slot, mat)
    ns = s.get_editor_property('nanite_settings')
    if ns.enabled != nanite: ns.enabled = nanite; s.set_editor_property('nanite_settings', ns)
    if collide: wrap(s, collide)
    line, off = measure(s, n, page_of(folder, n))
    has = shapes(s) if collide or folder == 'Environment/Building' else 0
    line += ' shapes %d triangles %d' % (has, s.get_num_triangles(0))
    if folder == 'Environment/Building' and not has: off += 1; line += '  <-- no collision in the file'
    if off: wrong.append(line)
    b = s.get_bounding_box(); sockets = {}
    for k in s.get_sockets_by_tag(''):
        at, r = k.get_editor_property('relative_location'), k.get_editor_property('relative_rotation')
        sockets[str(k.get_editor_property('socket_name'))] = [round(v, 1) + 0.0 for v in (at.x, at.y, at.z, r.yaw, r.pitch, r.roll)]
    facts[n] = dict(box=[round(v, 1) + 0.0 for v in (b.min.x, b.max.x, b.min.y, b.max.y, b.min.z, b.max.z)], path=s.get_path_name().split('.')[0], sockets=sockets)
    log(line); EAL.save_loaded_asset(s)

for folder, pieces in PILOT.items():
    if any('`SM_%s`' % n in broken for n in pieces): raise RuntimeError('something in %s is being corrected' % folder)
    made = bring([(need_file(folder, 'SM_%s.fbx' % n), ROOT + ('/Openings' if 'Openings' in folder else '/Building'), 'SM_' + n) for n in pieces], options())
    for (n, wear), s in zip(pieces.items(), made):
        slots = len(s.static_materials)
        if wear and slots != len(wear): wrong.append('%s has %d slots, %d expected' % (n, slots, len(wear)))
        mats, nanite = ([worn[w] for w in wear][:slots], True) if wear else materials_for('Openings', n, slots)
        finish(s, n, folder, mats, nanite, SOLID.get(n))
for folder in PROPS:
    name = folder.split('/')[-1]
    pieces = sorted(f[3:-4] for f in os.listdir(os.path.join(SOURCE, folder)) if f.startswith('SM_') and f.endswith('.fbx'))
    if any('`SM_%s`' % n in broken for n in pieces): raise RuntimeError('something in %s is being corrected' % folder)
    made = bring([(need_file(folder, 'SM_%s.fbx' % n), '%s/%s' % (PROPS_ROOT, name), 'SM_' + n) for n in pieces], options())
    for n, s in zip(pieces, made):
        mats, nanite = materials_for(name, n, len(s.static_materials)); finish(s, n, folder, mats, nanite, SOLID.get(n))

missing = set(SOLID) - set(facts)
if missing: raise RuntimeError('SOLID names what does not exist: %s' % sorted(missing))
with open(os.path.join(SCRIPTS, 'building', 'pieces.json'), 'w', encoding='utf-8', newline='\n') as f:
    f.write('{\n' + ',\n'.join('%s: %s' % (json.dumps(n), json.dumps(facts[n])) for n in sorted(facts)) + '\n}\n')
for w in wrong: log('WRONG ' + w)
log('meshes %d, %d disagreements with the manuals' % (len(facts), len(wrong)))
log('DONE')

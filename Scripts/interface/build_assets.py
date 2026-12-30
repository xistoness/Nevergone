# Everything in Content/Interface: the two fonts, the backgrounds, the chalk and
# DA_Interface, which every screen reads. Run make_textures.py (normal Python)
# first, then: bash Scripts/interface/run-py.sh build_assets.py
import os, unreal

# The older importer: Interchange shows what it brought in the content browser, and a commandlet has none.
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.PNG 0')

def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary; MEL = unreal.MaterialEditingLibrary; MP = unreal.MaterialProperty
tools = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/Interface'
project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE = os.path.normpath(os.path.join(project, '..', 'Asset Production', 'Interface', 'Interface'))
MADE = os.path.join(project, 'Saved', 'Automation', 'InterfaceTextures')

def fresh(path):
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
def need(path):
    a = unreal.load_asset(path)
    if not a: raise RuntimeError('missing ' + path)
    return a
def bring(file, folder, name):
    if not os.path.exists(file): raise RuntimeError('missing ' + file)
    fresh(f'{ROOT}/{folder}/{name}')
    t = unreal.AssetImportTask(); t.filename = file; t.destination_path = f'{ROOT}/{folder}'; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True
    tools.import_asset_tasks([t]); return need(f'{ROOT}/{folder}/{name}')

# The engine's own font import needs Slate, which a commandlet does not have.
def bring_font(file, name):
    if not os.path.exists(file): raise RuntimeError('missing ' + file)
    if not unreal.InterfaceImportLibrary.import_font_face(file, f'{ROOT}/Fonts/{name}'): raise RuntimeError('font ' + name)
    return need(f'{ROOT}/Fonts/{name}')
fonts = {n: bring_font(os.path.join(SOURCE, 'fontes', f), 'FF_' + n) for n, f in (('Hand', 'ReenieBeanie-Regular.ttf'), ('Print', 'BarlowCondensed-Medium.ttf'))}
log('fonts %s' % [f.get_class().get_name() for f in fonts.values()])

pictures = {}
for name, folder, file in (('Menu', 'fundos', 'menu_principal'), ('Board', 'fundos', 'quadro_manha'), ('Dawn', None, 'Dawn'), 
                           ('Cardboard', 'texturas', 'papelao'), ('Grain', 'texturas', 'giz_grao'), ('Map', None, 'Map'), ('Tape', None, 'Tape'), ('Head', None, 'Head'), ('Backpack', None, 'Backpack'),
                           ('Item_Crowbar', None, 'Item_Crowbar'), ('Item_Bottle', None, 'Item_Bottle'), ('Item_ID_ScentBait', None, 'Item_Bait'),
                           ('Item_ID_Hammer', None, 'Item_Hammer'), ('Item_ID_Throwable_Canteen', None, 'Item_Canteen'),
                           ('Item_ID_Bait', None, 'Item_Bait'), ('Item_ID_Bottle', None, 'Item_Bottle'), ('Item_ID_Brick', None, 'Item_Brick')):
    t = bring(os.path.join(SOURCE, folder, file + '.png') if folder else os.path.join(MADE, file + '.png'), 'Textures', 'T_' + name)
    t.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    t.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    t.set_editor_property('never_stream', True)
    EAL.save_loaded_asset(t); pictures[name] = t

# --- Chalk: whatever is drawn with it is broken up by the same grain ---
# Slate gives a font's material its colour linear, and everything else as it is seen.
def chalk(name, code, inputs, linear):
    fresh(f'{ROOT}/Materials/{name}')
    m = tools.create_asset(name, f'{ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('material_domain', unreal.MaterialDomain.MD_UI); m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    def add(cls, x, y, **p):
        e = MEL.create_material_expression(m, cls, x, y)
        for k, v in p.items(): e.set_editor_property(k, v)
        return e
    ink = add(unreal.MaterialExpressionVertexColor, -900, 0)
    where = add(unreal.MaterialExpressionCustom, -900, 300, code='return Parameters.SvPosition.xy / 900.0f;', output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    grain = add(unreal.MaterialExpressionTextureSample, -650, 300, texture=pictures['Grain']); MEL.connect_material_expressions(where, '', grain, 'UVs')
    out = add(unreal.MaterialExpressionCustom, -300, 200, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for n in ['Grain', 'A'] + inputs:
        p = unreal.CustomInput(); p.set_editor_property('input_name', n); pins.append(p)
    out.set_editor_property('inputs', pins)
    MEL.connect_material_expressions(grain, 'R', out, 'Grain'); MEL.connect_material_expressions(ink, 'A', out, 'A')
    if 'UV' in inputs: MEL.connect_material_expressions(add(unreal.MaterialExpressionTextureCoordinate, -650, 600), '', out, 'UV')
    colour = ink
    if linear:
        colour = add(unreal.MaterialExpressionCustom, -600, 0, code='return pow(max(C, 0.0f), 1.0f / 2.2f);', output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        p = unreal.CustomInput(); p.set_editor_property('input_name', 'C'); colour.set_editor_property('inputs', [p]); MEL.connect_material_expressions(ink, '', colour, 'C')
    MEL.connect_material_property(colour, '', MP.MP_EMISSIVE_COLOR); MEL.connect_material_property(out, '', MP.MP_OPACITY)
    MEL.recompile_material(m); EAL.save_loaded_asset(m); return m
text = chalk('M_Chalk', 'return A * smoothstep(0.12f, 0.55f, Grain);', [], True)
stroke = chalk('M_ChalkStroke', 'float edge = min(UV.y, 1.0f - UV.y) * 2.0f; return A * smoothstep(0.15f, 0.6f, Grain) * smoothstep(0.05f, 0.45f, edge + (Grain - 0.5f) * 0.5f);', ['UV'], False)

fresh(f'{ROOT}/DA_Interface')
cls = unreal.load_class(None, '/Script/Nevergone.InterfaceStyle')
factory = unreal.DataAssetFactory(); factory.set_editor_property('data_asset_class', cls)
da = tools.create_asset('DA_Interface', ROOT, cls, factory)
da.set_editor_properties(dict(hand=fonts['Hand'], print=fonts['Print']))
da.set_editor_properties(dict(chalk_text=text, chalk_stroke=stroke, pictures={k: v for k, v in pictures.items() if k != 'Grain'}))
EAL.save_loaded_asset(da)
log('interface: %d pictures, chalk %s' % (len(pictures), da.get_editor_property('chalk_text').get_name()))

log('DONE')

# Everything the cycle needs that is not in the project: sounds, the strike's
# input and noise. Run make_sounds.py (normal Python) first, then:
# bash Scripts/cycle/run-py.sh build_assets.py
# The code finds them through UCycleAssetSettings, in Config/DefaultGame.ini.
import os, unreal

def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/Cycle'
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
sounds['StrikeHit'].set_editor_property('attenuation_settings', need('/Game/Audio/Effects/SA_World')); EAL.save_loaded_asset(sounds['StrikeHit'])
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

log('DONE')

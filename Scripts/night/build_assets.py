# Everything the night needs that is not in the project: materials, sounds,
# the survivors' AnimBP and the data asset that ties them to the code.
# Run make_sounds.py (normal Python) and run-py.sh import_assets.py first, then:
# run-py.sh build_assets.py
import os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'night'))
from asset_list import ASSETS, mesh_path
from weapons import FIXED, SIDEARM, PALM, WEAPONS
def log(m): unreal.log('[night] ' + str(m))
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/Night'

def fresh(path):
    if EAL.does_asset_exist(path): EAL.delete_asset(path)

def need(path):
    a = unreal.load_asset(path)
    if not a: raise RuntimeError('missing ' + path)
    return a

# --- Materials ---
def material(name, build, **props):
    path = f'{ROOT}/Materials/{name}'; fresh(path)
    m = tools.create_asset(name, f'{ROOT}/Materials', unreal.Material, unreal.MaterialFactoryNew())
    for k, v in props.items(): m.set_editor_property(k, v)
    build(m); MEL.recompile_material(m); EAL.save_loaded_asset(m); return m

P = unreal.MaterialProperty
def expr(m, cls, x=0, y=0, **props):
    e = MEL.create_material_expression(m, cls, x, y)
    for k, v in props.items(): e.set_editor_property(k, v)
    return e
def const(m, v): return expr(m, unreal.MaterialExpressionConstant, r=v)
def colour(m, c): return expr(m, unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*c))

def grime(dark, light, scale, rough, metal=0.0, stretch=None, spec=0.3):
    # Two tones mixed by world noise: hides that everything is a plain shape.
    def build(m):
        pos = expr(m, unreal.MaterialExpressionWorldPosition)
        src, out = pos, ''
        if stretch:
            mul = expr(m, unreal.MaterialExpressionMultiply)
            MEL.connect_material_expressions(pos, '', mul, 'A'); MEL.connect_material_expressions(colour(m, stretch), '', mul, 'B'); src = mul
        n = expr(m, unreal.MaterialExpressionNoise, scale=scale, levels=5, output_min=-.25, output_max=1.25, quality=1, turbulence=False)
        MEL.connect_material_expressions(src, out, n, 'Position')
        l = expr(m, unreal.MaterialExpressionLinearInterpolate)
        MEL.connect_material_expressions(colour(m, dark), '', l, 'A'); MEL.connect_material_expressions(colour(m, light), '', l, 'B'); MEL.connect_material_expressions(n, '', l, 'Alpha')
        MEL.connect_material_property(l, '', P.MP_BASE_COLOR)
        MEL.connect_material_property(const(m, rough), '', P.MP_ROUGHNESS); MEL.connect_material_property(const(m, metal), '', P.MP_METALLIC); MEL.connect_material_property(const(m, spec), '', P.MP_SPECULAR)
    return build

def flat(c, rough=0.5, glow=None):
    def build(m):
        MEL.connect_material_property(colour(m, c), '', P.MP_BASE_COLOR); MEL.connect_material_property(const(m, rough), '', P.MP_ROUGHNESS)
        if glow: MEL.connect_material_property(colour(m, glow), '', P.MP_EMISSIVE_COLOR)
    return build

def skin(c, amount):
    def build(m):
        MEL.connect_material_property(colour(m, c), '', P.MP_EMISSIVE_COLOR); MEL.connect_material_property(const(m, amount), '', P.MP_OPACITY)
    return build

mats = {
    'Ground': material('M_Ground', grime((.028, .025, .02), (.062, .055, .043), .015, .95)),
    'Concrete': material('M_Concrete', grime((.135, .13, .12), (.215, .21, .195), .02, .85)),
    'Floor': material('M_Floor', grime((.09, .085, .078), (.135, .127, .115), .02, .75)),
    'Wood': material('M_Wood', grime((.12, .072, .04), (.24, .155, .085), .06, .8, stretch=(.6, .6, 3.0))),
    'Metal': material('M_Metal', grime((.09, .075, .062), (.16, .13, .105), .03, .6, .6)),
    'Dust': material('M_Dust', flat((.25, .23, .2), .9)),
    'Blood': material('M_BloodBit', flat((.13, .004, .003), .25)),
    'Fire': material('M_Fire', flat((1, .5, .1), .5, (28, 11, 2.2)), shading_model=unreal.MaterialShadingModel.MSM_UNLIT),
    'BruteSkin': material('M_BruteSkin', skin((.035, .004, .002), .55), blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, used_with_skeletal_mesh=True),
    'LeaperSkin': material('M_LeaperSkin', skin((.11, .12, .10), .5), blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, used_with_skeletal_mesh=True),
}
def scorch(m):
    MEL.connect_material_property(colour(m, (.008, .007, .006)), '', P.MP_BASE_COLOR); MEL.connect_material_property(const(m, .95), '', P.MP_ROUGHNESS)
    uv = expr(m, unreal.MaterialExpressionTextureCoordinate)
    s = expr(m, unreal.MaterialExpressionSphereMask, attenuation_radius=.5, hardness_percent=15.0)
    MEL.connect_material_expressions(uv, '', s, 'A'); half = expr(m, unreal.MaterialExpressionConstant2Vector, r=.5, g=.5); MEL.connect_material_expressions(half, '', s, 'B')
    MEL.connect_material_property(s, '', P.MP_OPACITY)
mats['Scorch'] = material('M_Scorch', scorch, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
mats['BloodStain'] = need('/Game/BloodPack_SplattersAndFlowingsAdditionalMaterials/4096x4096/Splatters/MI_Splatter_Decal_1')
log('materials %d' % len(mats))

# --- Sounds ---
SND = os.path.join(unreal.Paths.project_saved_dir(), 'Automation', 'Sounds')
tasks = []
for f in sorted(os.listdir(SND)):
    t = unreal.AssetImportTask(); t.filename = os.path.join(SND, f); t.destination_path = f'{ROOT}/Audio'; t.destination_name = 'SFX_' + f[:-4]
    t.automated = True; t.replace_existing = True; t.save = True; tasks.append(t)
tools.import_asset_tasks(tasks)
sounds = {t.destination_name[4:]: need(f'{ROOT}/Audio/{t.destination_name}') for t in tasks}
Z = '/Game/Audio/SFX/Units/Zombies/'; E = '/Game/Audio/SFX/Exploration/'; U = '/Game/Audio/SFX/UI/'
for name, path in {
    'BarrierBreak': E + 'Doors/DoorBreak', 'ZombieDeath': Z + 'SFX_Zombie_GiveUp', 'LeaperScream': Z + 'SFX_ZombieScream', 'ZombieAngry': Z + 'SFX_ZombieInvestigating',
    'ZombieVoice': Z + 'SFX_ZombieSupsicious', 'BruteVoice': Z + 'SFX_ZombieInvestigating', 'WaveHowl': Z + 'SFX_ZombieScream', 'GrabSnarl': Z + 'SFX_Zombie_Capture',
    'VictimDeath': '/Game/Audio/SFX/Combat/DefaultDeath', 'SafeguardBreak': E + 'KnockableProps/KP_Bottle_Concrete', 'Switch': U + 'TabSwitch', 'OrderGiven': U + 'ButtonConfirm'}.items(): sounds[name] = need(path)
# The sounds a fight in the yard has to be heard by from the other side.
far = f'{ROOT}/Audio/SA_NightFar'; fresh(far)
a = tools.create_asset('SA_NightFar', f'{ROOT}/Audio', unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
s = a.get_editor_property('attenuation'); s.set_editor_property('falloff_distance', 5500.0); s.set_editor_property('attenuation_shape_extents', unreal.Vector(500, 0, 0)); a.set_editor_property('attenuation', s); EAL.save_loaded_asset(a)
for n in ('PistolFire', 'ShotgunFire', 'RifleFire', 'SMGFire', 'TurretFire', 'Explosion', 'BruteStep', 'BruteHit', 'BarrierHit', 'BarrierCreak'):
    sounds[n].set_editor_property('attenuation_settings', a); EAL.save_loaded_asset(sounds[n])
# Somebody grabbed: from further than the guns, and never the voice that gives way to them.
cry = f'{ROOT}/Audio/SA_NightCry'; fresh(cry)
a = tools.create_asset('SA_NightCry', f'{ROOT}/Audio', unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
s = a.get_editor_property('attenuation'); s.set_editor_property('falloff_distance', 8000.0); s.set_editor_property('attenuation_shape_extents', unreal.Vector(700, 0, 0)); a.set_editor_property('attenuation', s); EAL.save_loaded_asset(a)
sounds['VictimScream'].set_editor_property('attenuation_settings', a); sounds['VictimScream'].set_editor_property('priority', 100.0); EAL.save_loaded_asset(sounds['VictimScream'])
amb = f'{ROOT}/Audio/Music_Night'; fresh(amb)
m = EAL.duplicate_asset('/Game/DarkAmbientSoundtracks/Soundtracks/Wav/V_G__-_Claustrophobia_wav', amb); m.set_editor_property('looping', True); m.set_editor_property('volume', 0.45)
src = unreal.load_asset('/Game/Audio/Music/Nevergone_ExplorationMusic')
if src: m.set_editor_property('sound_class_object', src.get_editor_property('sound_class_object'))
EAL.save_loaded_asset(m); sounds['Ambience'] = m
log('sounds %d' % len(sounds))

# --- Survivors' AnimBP: the exploration's graph over the night's instance ---
abp = f'{ROOT}/Anim/ABP_NightSurvivor'; fresh(abp)
bp = EAL.duplicate_asset('/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed', abp)
unreal.BlueprintEditorLibrary.reparent_blueprint(bp, unreal.load_class(None, '/Script/Nevergone.NightSurvivorAnimInstance'))
unreal.BlueprintEditorLibrary.compile_blueprint(bp); EAL.save_loaded_asset(bp)
log('anim class %s' % EAL.load_blueprint_class(abp))

ZM = '/Game/Fab/Zombie_Number_3_-_Animated/zom_3/SkeletalMeshes/zom_3'
MQ = '/Game/Characters/Mannequins/Anims/'
anims = {'ZombieRun': need(ZM + 'Run'), 'ZombieRunningCrawl': need(ZM + 'Running_Crawl'), 'ZombieAttack': need(ZM + 'Attack'), 'ZombieNeckBite': need(ZM + 'Neck_Bite'), 'ZombieIdle': need(ZM + 'Idle'),
    'ZombieDeath': need(ZM + 'Death'), 'ZombieDying': need(ZM + 'Dying'),
    'Death': need('/Game/AnimStarterPack/Death_1'), 'Struggle': need('/Game/GameAnimsPack/Animations/Anim_Death_Reaction'), 'Hammering': need('/Game/GameAnimsPack/Animations/Anim_CrossJab_Action')}
MP_, MR = MQ + 'Pistol/', MQ + 'Rifle/'
held = {'HoldPistol': MP_ + 'Jog/MF_Pistol_Jog_Bwd', 'AimPistol': MP_ + 'MF_Pistol_Idle_ADS', 'FirePistol': MP_ + 'MM_Pistol_DryFire', 'ReloadPistol': MP_ + 'MM_Pistol_Reload',
    'HoldShotgun': '/Game/SampleAnimationPack/Animations/Rifle/AS_F_Rifle_Idle_01', 'AimShotgun': MR + 'MF_Rifle_Idle_ADS', 'FireShotgun': MR + 'MM_Rifle_DryFire', 'ReloadShotgun': MR + 'MM_Rifle_Reload'}
meshes = {'Cube': need('/Engine/BasicShapes/Cube'), 'Sphere': need('/Engine/BasicShapes/Sphere'), 'Cylinder': need('/Engine/BasicShapes/Cylinder')}
# Everything on the list, by its name without SM_.
for e in ASSETS:
    for n in e['meshes']: meshes[n] = need(mesh_path(e, n))

# --- The weapons ---
def hand(wrist, fingers, palm):
    # Where the fingers point and where the palm looks: the bone has them on +X and -Y.
    return unreal.Transform(unreal.Vector(*wrist), unreal.MathLibrary.make_rot_from_xy(unreal.Vector(*fingers), unreal.Vector(*[-a for a in palm])), unreal.Vector(1, 1, 1))
def weapon(w):
    path = f'{ROOT}/Weapons/WD_{w["id"]}'; fresh(path)
    f = unreal.DataAssetFactory(); c = unreal.load_class(None, '/Script/Nevergone.WeaponDefinition'); f.set_editor_property('data_asset_class', c)
    d = tools.create_asset('WD_' + w['id'], f'{ROOT}/Weapons', c, f)
    def part(mesh, motion, way, socket='None', roll=0.0):
        p = unreal.WeaponPart(); p.set_editor_properties(dict(mesh=meshes[mesh], motion=getattr(unreal.WeaponMotion, motion), way=unreal.Vector(*way), socket=socket, roll=roll)); return p
    def tactics(t): r = unreal.WeaponTactics(); r.set_editor_properties(t); return r
    spec = unreal.WeaponSpec(); spec.set_editor_properties(w['spec'])
    v = dict(id=w['id'], name=unreal.Text(w['name']), spec=spec, by_day='day' in w['use'], by_night='night' in w['use'], at_post='post' in w['use'],
        parts=[part(*p) for p in w.get('parts', ())], case=meshes[w['case']], eject_with=getattr(unreal.WeaponMotion, w.get('eject', 'SLIDE')), big_flash=w.get('big_flash', False),
        hold_rate=w.get('hold_rate', 1.0), fire_rate=w.get('fire_rate', 1.3), ally_pace=w.get('pace', 0.8), ally=tactics(w.get('ally', {})), robot=tactics(w.get('robot', {})))
    if 'ammo' in w: v.update(ammo=w['ammo'][0], ammo_name=unreal.Text(w['ammo'][1]), start_ammo=w['ammo'][2], ally_reserve=w['ammo'][3], ammo_per_box=w['ammo'][4])
    if 'body' in w: v['body'] = meshes[w['body']]
    if 'grip' in w: pitch, yaw, roll = w['grip']; v['grip'] = unreal.Transform(unreal.Vector(*PALM), unreal.Rotator(roll, pitch, yaw), unreal.Vector(1, 1, 1))
    if 'left' in w: v.update(left_hand_hold=hand(*w['left'][0]), left_hand_part=w['left'][1])
    v['left_hand_held'] = 'left' in w
    if 'anims' in w: v.update({k: need(held[n]) for k, n in zip(('hold', 'aim', 'fire', 'reload'), w['anims'])})
    v.update({k: sounds[n] for k, n in zip(('fire_sound', 'reload_sound'), w['sounds'])})
    d.set_editor_properties(v); EAL.save_loaded_asset(d); return d
weapons = {w['id']: weapon(w) for w in WEAPONS}
log('weapons %s' % ', '.join(weapons))

# --- The data asset ---
path = f'{ROOT}/Data/DA_Night'; fresh(path)
fac = unreal.DataAssetFactory(); cls = unreal.load_class(None, '/Script/Nevergone.NightConfig'); fac.set_editor_property('data_asset_class', cls)
da = tools.create_asset('DA_Night', f'{ROOT}/Data', cls, fac)
da.set_editor_property('survivor_class', EAL.load_blueprint_class('/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'))
da.set_editor_property('survivor_anim', EAL.load_blueprint_class(abp)); da.set_editor_property('zombie_mesh', need(ZM))
da.set_editor_property('anims', anims); da.set_editor_property('sounds', sounds); da.set_editor_property('materials', mats); da.set_editor_property('meshes', meshes)
for prop, mesh in (('strength', '/Game/Man/Mesh/Full/SK_Man_Full_04'), ('dexterity', '/Game/Urban_Nomad/Mesh/SKM_Urban_Nomad'), ('skill', '/Game/Man/Mesh/Full/SK_Man_Full_03')):
    v = da.get_editor_property(prop); v.set_editor_property('mesh', need(mesh)); da.set_editor_property(prop, v)
da.set_editor_properties(dict(weapons=list(weapons.values()), sidearm=weapons[SIDEARM], fixed_gun=weapons[FIXED]))
EAL.save_loaded_asset(da)
g = da.get_editor_property('growth'); log('DA zombies by night %s, then %d more each night' % (list(g.get_editor_property('zombies')), g.get_editor_property('zombies_a_night')))
log('DONE')

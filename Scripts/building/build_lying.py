# The zombie that lies among the dead: how it breathes there, and how it gets up.
# Both made from the zombie's own fall (zom_3Dying), which is not touched.
# Run before build_data.py: bash Scripts/building/run-py.sh build_lying.py
import math, os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'building'))
from kit_list import ROOT
def log(m): unreal.log('[night] ' + str(m))
EAL, LIB = unreal.EditorAssetLibrary, unreal.AnimationLibrary
FALL, HERE, FPS = '/Game/Fab/Zombie_Number_3_-_Animated/zom_3/SkeletalMeshes/zom_3Dying', ROOT + '/Animations', 30
# One breath, in seconds, and how far the back rises with it, in degrees.
BREATH, RISE = 3.6, 2.6
BACK = ('mixamorig_spine', 'mixamorig_spine1', 'mixamorig_spine2')

fall = unreal.load_asset(FALL)
if not fall: raise RuntimeError('missing ' + FALL)
bones, length = LIB.get_animation_track_names(fall), fall.get_play_length()

def make(name, times, change=None):
    """The fall seen at those moments, one for each frame."""
    path = '%s/%s' % (HERE, name)
    if EAL.does_asset_exist(path): EAL.delete_asset(path)
    new = EAL.duplicate_asset(FALL, path); keys = {b: ([], [], []) for b in bones}
    for i, t in enumerate(times):
        for b, p in zip(bones, LIB.get_bone_poses_for_time(fall, bones, t, False)):
            r = p.rotation
            if change: r = change(str(b).lower(), i, r)
            keys[b][0].append(p.translation); keys[b][1].append(r); keys[b][2].append(p.scale3d)
    c = new.get_editor_property('controller') if not hasattr(new, 'get_controller') else new.get_controller()
    c.open_bracket('Lying')
    c.set_number_of_frames(unreal.FrameNumber(len(times) - 1)); c.set_frame_rate(unreal.FrameRate(FPS, 1))
    for b in bones:
        if not c.set_bone_track_keys(b, *keys[b]): raise RuntimeError('no track ' + str(b))
    c.close_bracket(); EAL.save_loaded_asset(new)
    log('%s: %.2f s, %d bones' % (name, new.get_play_length(), len(bones)))

frames = int(BREATH * FPS)
def breathe(bone, frame, r):
    if bone not in BACK: return r
    # In faster than out, and a rest before the next.
    s = frame / frames; k = math.sin(math.pi * s / .4) if s < .2 else (math.cos(math.pi * (s - .2) / .55) + 1) / 2 if s < .75 else 0
    up = unreal.Rotator(pitch=0, yaw=0, roll=-RISE * k).quaternion()
    return r.multiply(up) if hasattr(r, 'multiply') else r * up
make('A_ZombieRest', [length] * (frames + 1), breathe)
n = int(length * FPS)
make('A_ZombieRise', [length * (1 - i / n) for i in range(n + 1)])
log('DONE')

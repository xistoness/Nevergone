# The levels a slice changes (SLICE=n): their game mode and the actors that leave. Refuses to save if anything else moved.
import os, sys, unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lists
S = int(os.environ['SLICE'])
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def state(): return {a.get_path_name(): (a.get_class().get_name(), a.get_actor_transform().export_text()) for a in eas.get_all_level_actors()}
good = True
for path, mode, leaving in lists.MAPS.get(S, []):
    if not les.load_level(path): raise RuntimeError('no level ' + path)
    before = state(); gone = [a for a in eas.get_all_level_actors() if a.get_class().get_name() in leaving]
    out = {a.get_path_name() for a in gone}
    for a in gone: unreal.log('[night] leaves %s: %s at %s' % (path, a.get_actor_label(), a.get_actor_location())); eas.destroy_actor(a)
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); ws = w.get_world_settings()
    if mode:
        cls = unreal.load_class(None, mode)
        if not cls: raise RuntimeError('no class ' + mode)
        unreal.log('[night] %s: %s -> %s' % (path, ws.get_editor_property('default_game_mode'), cls.get_name())); ws.set_editor_property('default_game_mode', cls)
    want = {k: v for k, v in before.items() if k not in out}; now = state(); same = now == want
    for k in sorted(set(want) | set(now)):
        if want.get(k) != now.get(k): unreal.log('[night] CHANGED %s: %s -> %s' % (k, want.get(k), now.get(k)))
    ok = same and les.save_current_level(); good = good and ok
    unreal.log('[night] %s %s: %d actors, %d before' % ('saved' if ok else 'NOT SAVED', path, len(state()), len(before)))
if good: unreal.log('[night] DONE')

# Saves again the Level_01 actors of the given classes (SLICE=n), each in its own file, so that the components
# their classes lost leave them too. Refuses if any actor changed on the way.
import os, sys, unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lists
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def state(): return {a.get_path_name(): (a.get_class().get_name(), a.get_actor_transform().export_text()) for a in eas.get_all_level_actors()}
path, classes = lists.ACTORS[int(os.environ['SLICE'])]
if not les.load_level(path): raise RuntimeError('no level ' + path)
before = state()
mine = [a for a in eas.get_all_level_actors() if a.get_class().get_name() in classes]
packs = [a.get_package() for a in mine]
for a, p in zip(mine, packs):
    if '__ExternalActors__' not in p.get_name(): raise RuntimeError('not in a file of its own: ' + a.get_path_name())
    a.modify()
ok = state() == before and unreal.EditorLoadingAndSavingUtils.save_packages(packs, False)
unreal.log('[night] %s: %d of %d actors' % ('saved' if ok else 'NOT SAVED', len(packs), len(before)))
for a, p in zip(mine, packs): unreal.log('[night]   %s in %s' % (a.get_actor_label(), p.get_name()))
if ok: unreal.log('[night] DONE')

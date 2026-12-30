# Which actors of the old game a level still has. Reads only.
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for m in ('/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01', '/Game/Cycle/BuildingKit/Maps/L_BuildingTest', '/Game/Cycle/BuildingKit/Maps/L_BuildingTest_Night', '/Game/Cycle/BuildingKit/Maps/L_BuildingShell'):
    les.load_level(m); n = {}
    for a in eas.get_all_level_actors(): n.setdefault(a.get_class().get_name(), []).append(a)
    unreal.log('[night] %s: %s' % (m.split('/')[-1], ', '.join('%s x%d' % (k, len(v)) for k, v in sorted(n.items()) if k != 'StaticMeshActor')))
    for a in n.get('PlayerStart', []): unreal.log('[night] start %s %s' % (a.get_actor_location(), a.get_actor_rotation()))
unreal.log('[night] DONE')

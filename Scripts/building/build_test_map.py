# The yard the level tests use for what a building does not have: a locked door
# and an item placed in it, always under the same names, two covers side by side
# and somebody to follow. /Game/Cycle/BuildingKit/Maps/L_KitTest.
# Run build_actors.py and build_data.py first, then:
# bash Scripts/building/run-py.sh build_test_map.py
import os, sys, unreal
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'Scripts', 'building'))
from kit_list import ROOT
from build_map import daylight, load, mesh, new_level, piece_path, rot, save, spawn
V, cls = unreal.Vector, unreal.EditorAssetLibrary.load_blueprint_class

path = new_level('L_KitTest')
mesh('/Engine/BasicShapes/Cube', (0, 0, -50), None, 'Ground', {0: load(ROOT + '/Materials/MI_Surface_Asphalt')}, scale=(50, 50, 1))
daylight()

# A wall with its door shut, and the item in front of it.
for piece, y in (('Wall_300', -450), ('Wall_Door', -150), ('Wall_300', 150)): mesh(piece_path(piece), (1200, y, 0), None, 'Wall')
door = spawn(cls(ROOT + '/Actors/BP_Door_Wood'), (1200, 0, 0), None, 'Door'); door.set_editor_property('start_locked', True)
spawn(cls(ROOT + '/Items/BP_WI_Brick'), (1000, 300, 5), None, 'Brick')

# What hides somebody, facing the start, where they are looked for from: one side
# long enough for two.
for x, y, yaw in ((450, -197, 0), (450, 0, 0), (450, 197, 0), (0, 450, 90), (0, -450, -90)):
    mesh('%s/Props/Street/SM_Dumpster' % ROOT, (x, y, 0), rot(yaw), 'Covers')

spawn(cls('/Game/Blueprints/Characters/NPC/BP_SurvivorNPC'), (-150, -150, 100), None, 'Follower')

nav = spawn(unreal.load_class(None, '/Script/Nevergone.NightShelter'), (0, 0, 0), None, 'Navmesh'); nav.set_editor_property('nav_extent', V(2300, 2300, 400))
spawn(unreal.PlayerStart, (0, 0, 100), None, 'Start')
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings().set_editor_property('default_game_mode', cls('/Game/Blueprints/GameMode/BP_ExcursionGameMode'))
save(path)
unreal.log('[night] DONE')

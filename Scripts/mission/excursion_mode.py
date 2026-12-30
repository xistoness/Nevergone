# BP_ExcursionGameMode: the assets BP_TowerFloorGameMode held, on the native game mode that replaces it.
import unreal
FOLDER, NAME = '/Game/Blueprints/GameMode', 'BP_ExcursionGameMode'
if unreal.EditorAssetLibrary.does_asset_exist(FOLDER + '/' + NAME): raise RuntimeError('already there')
f = unreal.BlueprintFactory(); f.set_editor_property('parent_class', unreal.load_class(None, '/Script/Nevergone.ExcursionGameMode'))
bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Blueprint, f)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
d = unreal.get_default_object(bp.generated_class())
def cls(p): return unreal.EditorAssetLibrary.load_blueprint_class(p)
values = {'default_pawn_class': cls('/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter'),
          'player_controller_class': cls('/Game/Blueprints/PlayerControllers/BP_ExplorationPlayerController'),
          'music': unreal.load_asset('/Game/DarkAmbientSoundtracks/Soundtracks/Wav/V_G__-_Wind_wav')}
for k, v in values.items():
    if not v: raise RuntimeError('missing ' + k)
    d.set_editor_property(k, v); unreal.log('[night] %s = %s' % (k, d.get_editor_property(k)))
if unreal.EditorAssetLibrary.save_loaded_asset(bp, False): unreal.log('[night] DONE')

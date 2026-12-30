# Loads and compiles every Blueprint of the game's own folders, to see that none lost what it uses. Saves nothing.
import unreal
AR = unreal.AssetRegistryHelpers.get_asset_registry(); AR.search_all_assets(True); n = 0
for d in AR.get_assets_by_path('/Game', True, True):
    if str(d.asset_class_path.asset_name) in ('Blueprint', 'WidgetBlueprint', 'AnimBlueprint') and str(d.package_name).startswith(('/Game/Blueprints/', '/Game/ThirdPerson/', '/Game/Cycle/', '/Game/Night/')):
        unreal.BlueprintEditorLibrary.compile_blueprint(d.get_asset()); n += 1
unreal.log('[night] %d compiled' % n); unreal.log('[night] DONE')

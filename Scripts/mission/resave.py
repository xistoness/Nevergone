# Loads, compiles and saves what the slice changes (SLICE=n), after the code has changed.
import os, sys, unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lists
S = int(os.environ['SLICE'])
AR = unreal.AssetRegistryHelpers.get_asset_registry(); AR.search_all_assets(True)
names = sorted({str(d.package_name) for d in AR.get_assets_by_path('/Game', True, True)})
bad = 0
for p in lists.pick(names, lists.RESAVE.get(S, [])):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.Blueprint): unreal.BlueprintEditorLibrary.compile_blueprint(a)
    ok = bool(a) and unreal.EditorAssetLibrary.save_loaded_asset(a, False)
    bad += not ok
    unreal.log('[night] %s %s' % ('saved' if ok else 'NOT SAVED', p))
if not bad: unreal.log('[night] DONE')

# Takes the keys of the Input Actions a slice (SLICE=n) deletes out of the mapping contexts that stay.
import os, sys, unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lists
S = int(os.environ['SLICE']); bad = 0
AR = unreal.AssetRegistryHelpers.get_asset_registry(); AR.search_all_assets(True)
for d in AR.get_assets_by_path('/Game/Input', True, True):
    if str(d.asset_class_path.asset_name) != 'InputMappingContext': continue
    c = d.get_asset(); path = str(d.package_name)
    def read(): return [(m.action.get_path_name().split('.')[0] if m.action else 'None', str(m.key.export_text())) for m in c.get_editor_property('default_key_mappings').mappings]
    before = read(); gone = {a for a, k in before if lists.pick([a], lists.DELETE[S])}
    unreal.log('[night] == %s: %d keys, %d leave' % (path, len(before), sum(a in gone for a, k in before)))
    if not gone: continue
    # The engine's own unmap changes the order of what stays.
    data = c.get_editor_property('default_key_mappings')
    data.set_editor_property('mappings', [m for m in data.mappings if not (m.action and m.action.get_path_name().split('.')[0] in gone)])
    c.modify(); c.set_editor_property('default_key_mappings', data)
    after = read(); same = after == [m for m in before if m[0] not in gone]
    for a, k in before:
        if a in gone: unreal.log('[night]   left: %s %s' % (a, k))
    if not same or not unreal.EditorAssetLibrary.save_loaded_asset(c, False): bad += 1
unreal.log('[night] DONE' if not bad else '[night] NOT SAVED')

# Every package under /Game: class, parent and what it depends on, to Saved/Automation/assets.json.
import json, unreal
AR = unreal.AssetRegistryHelpers.get_asset_registry()
AR.search_all_assets(True)
opt = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True, include_searchable_names=False, include_soft_management_references=False, include_hard_management_references=False)
out = {}
for d in AR.get_assets_by_path('/Game', True, True):
    p = str(d.package_name)
    e = out.setdefault(p, {'class': str(d.asset_class_path.asset_name), 'deps': [str(x) for x in (AR.get_dependencies(p, opt) or [])]})
    for t in ('ParentClass', 'NativeParentClass'):
        v = d.get_tag_value(t)
        if v: e[t] = str(v)
json.dump(out, open(unreal.Paths.project_saved_dir() + 'Automation/assets.json', 'w'))
unreal.log('[night] %d packages' % len(out)); unreal.log('[night] DONE')

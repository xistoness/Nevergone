# Deletes the assets of a slice (SLICE=n) from the list, and nothing else. Refuses, touching nothing, if
# anything that stays still uses one of them.
import os, sys, unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lists
S = int(os.environ['SLICE'])
AR = unreal.AssetRegistryHelpers.get_asset_registry(); AR.search_all_assets(True)
names = sorted({str(d.package_name) for d in AR.get_assets_by_path('/Game', True, True)})
gone = set(lists.pick(names, lists.DELETE[S]))
later = {p for s, e in lists.DELETE.items() if s > S for p in lists.pick(names, e)}
opt = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
used = [(p, str(r)) for p in sorted(gone) for r in (AR.get_referencers(p, opt) or []) if str(r) not in gone and str(r) not in later]
for p, r in used: unreal.log('[night] REFUSED: %s is used by %s' % (p, r))
if not used:
    root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    total = 0
    for p in sorted(gone):
        for x in ('.uasset', '.umap', '.uexp', '.ubulk'):
            f = root + p[len('/Game/'):] + x
            if os.path.isfile(f):
                total += os.path.getsize(f); os.remove(f)
        unreal.log('[night] deleted %s' % p)
        d = os.path.dirname(root + p[len('/Game/'):])
        while len(d) > len(root) and os.path.isdir(d) and not os.listdir(d):
            os.rmdir(d); d = os.path.dirname(d)
    unreal.log('[night] %d assets, %.1f MB' % (len(gone), total / 1e6)); unreal.log('[night] DONE')

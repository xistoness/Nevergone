# What of somebody else's the game still opens, and through what. Reads only.
# Run: bash Scripts/building/run-py.sh third_party.py
# The roots are what the game starts from: the maps of the campaign, the data
# assets of our folders, and every /Game path written in Source/ (but for the
# tests) and Config/. Written to Saved/Automation/ThirdParty.txt.
import os, re, unreal
def log(m): unreal.log('[night] ' + str(m))
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REG = unreal.AssetRegistryHelpers.get_asset_registry(); REG.scan_paths_synchronous(['/Game'], True)
OPT = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True, include_searchable_names=False, include_soft_management_references=False, include_hard_management_references=False)
# Folders of the project's own. Audio and characters stay, by decision.
OURS = ('Night', 'Cycle', 'Interface', 'Blueprints', 'Data', 'Input', 'UI', 'Images', 'Audio', 'Core', 'Fonts')
PEOPLE = ('Man', 'Urban_Nomad', 'Characters', 'ThirdPerson', 'AnimStarterPack', 'GameAnimsPack', 'SampleAnimationPack', 'FreeAnimationLibrary', 'RamsterZ_FreeAnims_Volume1', 'Free_Interaction_Animation', 'MC_Sample', 'DeadBodies_Poses_nikoff')
SOUND = ('DarkAmbientSoundtracks', 'Essential_Foosteps_SK', 'Footsteps_Volume_02')

roots = set()
for folder in ('/Game/Night/Maps', '/Game/Night/Data', '/Game/Cycle', '/Game/Interface', '/Game/Blueprints/Level/MainMenu'):
    for a in REG.get_assets_by_path(folder, True):
        n = str(a.package_name)
        # Of our own folders, what the game loads by itself: maps and data.
        if str(a.asset_class_path.asset_name) in ('World', 'NightConfig', 'BuildingConfig', 'CycleConfig', 'LootTable') or 'DataAsset' in str(a.asset_class_path.asset_name) or folder == '/Game/Interface': roots.add(n)
for top in ('Source/Nevergone', 'Config'):
    for base, _, files in os.walk(os.path.join(PROJECT, top)):
        if os.sep + 'Tests' in base: continue
        for f in files:
            if f.endswith(('.h', '.cpp', 'DefaultEngine.ini', 'DefaultGame.ini')):
                for p in re.findall(r'/Game/[\w\-/]+', open(os.path.join(base, f), encoding='utf-8', errors='replace').read()): roots.add(p)
roots = sorted(r for r in roots if REG.get_assets_by_package_name(r))

came = {r: None for r in roots}; todo = list(roots)
while todo:
    at = todo.pop()
    for d in REG.get_dependencies(at, OPT) or []:
        d = str(d)
        if d.startswith('/Game/') and d not in came: came[d] = at; todo.append(d)
def size(p):
    base = os.path.join(PROJECT, 'Content', p[6:].replace('/', os.sep))
    return sum(os.path.getsize(base + e) for e in ('.uasset', '.umap', '.uexp', '.ubulk') if os.path.exists(base + e)) / 1048576.0
packs = {}
for p in came:
    pack = p.split('/')[2]
    if pack not in OURS: packs.setdefault(pack, []).append(p)
out = ['%d roots, %d packages in use' % (len(roots), len(came))]
for pack in sorted(packs, key=lambda k: (k in PEOPLE, k in SOUND, k)):
    kind = 'people' if pack in PEOPLE else 'sound' if pack in SOUND else 'THINGS'
    out.append('\n%s %s: %d packages, %.1f MB' % (kind, pack, len(packs[pack]), sum(size(p) for p in packs[pack])))
    # Where it comes in: what of the pack something outside it asks for.
    for p in sorted(packs[pack]):
        if came[p] is None or came[p].split('/')[2] != pack:
            way, at = [], came[p]
            while at and len(way) < 6: way.append(at.split('/')[-1]); at = came[at]
            out.append('  %s (%.1f MB) <- %s' % (p, size(p), ' <- '.join(way) or 'root'))
# How big what is left is, for whoever models the one that replaces it.
for p in sorted(p for pack, all in packs.items() if pack not in PEOPLE + SOUND for p in all):
    a = unreal.load_asset(p) if '/SM_' in p or '/MI_' in p else None
    if isinstance(a, unreal.StaticMesh):
        b = a.get_bounding_box(); out.append('\n%s: %.0f x %.0f x %.0f cm, %d triangles' % (p, b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z, a.get_num_triangles(0)))
path = os.path.join(PROJECT, 'Saved', 'Automation', 'ThirdParty.txt')
open(path, 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')
log('written ' + path); log('DONE')

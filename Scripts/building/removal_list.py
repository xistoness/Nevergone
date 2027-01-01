# What mission 5 may delete at its end (phase 2), by pack, with its size. Reads only.
# Run: bash Scripts/building/run-py.sh removal_list.py
# A package is on the list when it is in one of the places below and nothing that
# stays uses it: no asset out of the list, soft references too, and no /Game path
# written in Source/ (the tests too), Config/ or Scripts/. Written to
# Saved/Automation/Removal.txt, and every package to RemovalPackages.txt.
import os, re, unreal
def log(m): unreal.log('[night] ' + str(m))
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REG = unreal.AssetRegistryHelpers.get_asset_registry(); REG.scan_paths_synchronous(['/Game'], True)
OPT = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True, include_searchable_names=False, include_soft_management_references=False, include_hard_management_references=False)

# Packs of somebody else's that are neither people, with their animations, nor sound.
PACKS = ('SD_Art', 'UnrealBucket', 'BloodPack_SplashesAndWashedAdditionalMaterials', 'BloodPack_SplattersAndFlowingsAdditionalMaterials', 'FreeFurniturePack', 'IndustrialPropsPack',
         'LevelPrototyping', 'SkeletalMeshes', 'StaticMeshes', 'Tools', 'Materials', 'PostProcessing', 'Fab/Megascans')
# Of our own folders, what 19.436 and this mission left behind.
LEFTOVERS = ('Blueprints/Level/LevelPrototype', '__ExternalActors__/Blueprints/Level/LevelPrototype', '__ExternalObjects__/Blueprints/Level/LevelPrototype', 'Images/Icons/Abilities', 'Images/Icons/Status',
             'Fonts', 'Input/Touch', 'Cycle/BuildingKit/Openings')
NAMES = ('BP_Survivor', 'F_Cinzel', 'F_Crimson_Text', 'IA_Look', 'IMC_MouseLook')

def place(p):
    at = p[6:]
    for each in PACKS + LEFTOVERS:
        if at.startswith(each + '/'): return each
    return 'loose leftovers' if p.split('/')[-1] in NAMES else None

every = sorted({str(a.package_name) for a in REG.get_assets_by_path('/Game', True)})
listed = {p: place(p) for p in every if place(p)}

came = {p: None for p in every if p not in listed}
for top in ('Source', 'Config', 'Scripts'):
    for base, _, files in os.walk(os.path.join(PROJECT, top)):
        for f in files:
            if f.endswith(('.h', '.cpp', '.ini', '.py', '.sh', '.json')) and f not in ('removal_list.py', 'third_party.py'):
                for p in re.findall(r'/Game/[\w\-/]+', open(os.path.join(base, f), encoding='utf-8', errors='replace').read()):
                    if p in listed: came.setdefault(p, top + '/' + f)
todo = list(came)
while todo:
    at = todo.pop()
    for d in REG.get_dependencies(at, OPT) or []:
        d = str(d)
        if d in listed and d not in came: came[d] = at; todo.append(d)

def size(p):
    base = os.path.join(PROJECT, 'Content', p[6:].replace('/', os.sep))
    return sum(os.path.getsize(base + e) for e in ('.uasset', '.umap', '.uexp', '.ubulk') if os.path.exists(base + e)) / 1048576.0
gone = [p for p in listed if p not in came]
out = ['%d packages, %.0f MB, may go' % (len(gone), sum(size(p) for p in gone))]
for each in PACKS + LEFTOVERS + ('loose leftovers',):
    go = [p for p in gone if listed[p] == each]; stay = [p for p in listed if listed[p] == each and p in came]
    out.append('\n%s: %d packages, %.1f MB go; %d packages, %.1f MB stay' % (each, len(go), sum(size(p) for p in go), len(stay), sum(size(p) for p in stay)))
    for p in stay:
        # Where it is held from: what out of this place asks for it.
        if came[p] is None or listed.get(came[p]) != each: out.append('  stays %s (%.1f MB) <- %s' % (p, size(p), came[p]))
    if each == 'loose leftovers' or len(go) <= 12: out += ['  goes %s (%.1f MB)' % (p, size(p)) for p in go]
folder = os.path.join(PROJECT, 'Saved', 'Automation')
open(os.path.join(folder, 'Removal.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(out) + '\n')
open(os.path.join(folder, 'RemovalPackages.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(gone) + '\n')
log('written'); log('DONE')

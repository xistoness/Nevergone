# Kept Blueprints as text, to read what their graphs use. To Saved/Automation/graphs/.
import json, os, sys, unreal
g = json.load(open(unreal.Paths.project_saved_dir() + 'Automation/assets.json'))
out = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir() + 'Automation/graphs/')
os.makedirs(out, exist_ok=True)
n = 0
for p, v in g.items():
    if v['class'] not in ('Blueprint', 'WidgetBlueprint', 'AnimBlueprint') or not p.startswith(('/Game/Blueprints/', '/Game/ThirdPerson/')): continue
    a = unreal.load_asset(p)
    if not a: continue
    t = unreal.AssetExportTask(); t.object = a; t.filename = out + p.split('/')[-1] + '.txt'; t.automated = True; t.prompt = False; t.replace_identical = True
    t.exporter = unreal.ObjectExporterT3D()
    n += unreal.Exporter.run_asset_export_task(t)
unreal.log('[night] %d exported' % n); unreal.log('[night] DONE')

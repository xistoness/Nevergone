# Takes out of the widget Blueprints what a slice (SLICE=n) took out of the code. DRY=1 only shows the trees.
import os, sys, unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lists
M = unreal.MissionGraphLibrary; bad = 0
for path, events, widgets in lists.WIDGETS[int(os.environ['SLICE'])]:
    b = unreal.load_asset(path); unreal.log('[night] == ' + path)
    if not os.environ.get('DRY'):
        for l in list(M.remove_events(b, events)) + list(M.remove_widgets(b, widgets)):
            unreal.log('[night]   left: ' + l); bad += 'ERROR' in l
        for l in M.compile(b): unreal.log('[night]   ' + l); bad += 'COMPILE' in l
        if not bad and not unreal.EditorAssetLibrary.save_loaded_asset(b, False): bad += 1
    for l in M.dump_tree(b): unreal.log('[night]   ' + l)
unreal.log('[night] DONE' if not bad else '[night] NOT SAVED, %d problems' % bad)

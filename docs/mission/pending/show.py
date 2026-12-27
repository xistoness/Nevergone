import json,sys,glob,os
for p in sorted(glob.glob(os.path.join(sys.argv[1],sys.argv[2]+'*.json'))):
    d={k.lower():v for k,v in json.load(open(p,encoding='utf-8-sig')).items()}
    print(os.path.basename(p),d.get('outcome'),round(d['seconds']/60,1),'waves',d.get('wavescleared'),'grabs',d['grabs'],{k:v for k,v in d.items() if 'ally' in k})

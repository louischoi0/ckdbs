import json,statistics as S
rows=[json.loads(l) for l in open('ab.jsonl')]
cells=[]
for r in rows:
    if r['cell'] not in cells: cells.append(r['cell'])
for c in cells:
    out=[]
    for L in 'AB':
        rs=[r for r in rows if r['cell']==c and r['label']==L]
        cpu=[r['cpu_us_per_stmt'] for r in rs]; tp=[r['stmt_per_s'] for r in rs]
        p50=[r['lat_us']['50'] if '50' in r['lat_us'] else r['lat_us'][50] for r in rs]
        out.append((S.median(tp),min(tp),max(tp),S.median(cpu),min(cpu),max(cpu),S.median(p50),sum(r['bad'] for r in rs),[round(x,2) for x in cpu],[round(x) for x in tp]))
    a,b=out
    print(c); 
    for n,o in zip('AB',out): print(' ',n,'tps med %.0f [%.0f-%.0f] cpu med %.2f [%.2f-%.2f] p50 %.1f bad %d'%o[:8],o[8],o[9])
    print('  delta tps %+.1f%% cpu %+.1f%%  loadavg'%((b[0]/a[0]-1)*100,(b[3]/a[3]-1)*100),[r['loadavg'] for r in rows if r['cell']==c][:10])
    print('  lat A',[ {k:round(v,1) for k,v in r['lat_us'].items()} for r in rows if r['cell']==c and r['label']=='A'][2])
    print('  lat B',[ {k:round(v,1) for k,v in r['lat_us'].items()} for r in rows if r['cell']==c and r['label']=='B'][2])

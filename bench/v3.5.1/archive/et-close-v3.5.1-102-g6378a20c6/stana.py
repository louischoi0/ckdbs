import json,sys,re
for v in ('old','new'):
    d=f'/home/ukjin/bench-runs/et/s2/runs/T-strace-{v}'
    r=json.load(open(d+'/run.json')); pts=[(s.split()[-1],m) for s,m in r['snaps'] if m.get('wal_syncs') is not None and s]
    ts=[];
    for l in open(d+'/strace.txt'):
        m=re.match(r'\d+\s+([\d.]+)\s+(fdatasync|fsync)\(',l)
        if m: ts.append((float(m.group(1)),m.group(2)))
    for i,(n,a) in enumerate(pts[:-1]):
        b=pts[i+1][1]
        if n not in('payment','new-order','delivery'): continue
        c=[k for t,k in ts if a['t']<=t<b['t']]
        sy=b['wal_syncs']-a['wal_syncs']
        print(v,n,'fdatasync',c.count('fdatasync'),'fsync',c.count('fsync'),'syncs(meta)',sy,'fdatasync/sync %.2f'%(c.count('fdatasync')/max(1,sy)),'live',a['live'],b['live'])

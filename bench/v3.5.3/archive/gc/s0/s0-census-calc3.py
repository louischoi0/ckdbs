#!/usr/bin/env python3
# GC-S0 census arithmetic, part 3: per second, the mean commit wait over that second's sync period (read-only).
import json,glob,os,sys,statistics as st
root=sys.argv[1]
print('| cell | seconds | per-second (mean wait / sync period): min | p25 | median | p75 | max | cell-level (mean wait / mean period) | per-second sync period us: min | median | max | commits ended a sync, per second: min | median | max |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|---|')
for f in sorted(glob.glob(root+'/s[23]*/*-kds/samples.jsonl')):
    d=os.path.dirname(f); tag=d[len(root)+1:]
    S=[json.loads(l) for l in open(f)]
    o=json.load(open(d+'/out.json'))
    m=[p for p in o['phases'] if p['name']=='mix'][0]
    alone=sum(p['wall_s'] for p in o['phases'] if p['name']!='mix')
    t_mix=o['started_unix']+o['meta']['load_seconds']+alone+0.5
    w=[s for s in S if t_mix+3<=s['t']<=t_mix+m['wall_s']-3]
    R=[];P=[];G=[]
    for x,y in zip(w,w[1:]):
        sy=y['wal_syncs']-x['wal_syncs']; n=y['cwf_n']-x['cwf_n']; us=y['cwf_us']-x['cwf_us']; dt=y['t']-x['t']
        if sy<=0 or n<=0: continue
        period=1e6*dt/sy; R.append((us/n)/period); P.append(period); G.append(n/sy)
    a,b=w[0],w[-1]
    cell=((b['cwf_us']-a['cwf_us'])/(b['cwf_n']-a['cwf_n']))/(1e6*(b['t']-a['t'])/(b['wal_syncs']-a['wal_syncs']))
    q=lambda L,p:sorted(L)[min(len(L)-1,int(p*len(L)))]
    print(f"| {tag} | {len(R)} | {min(R):.1f} | {q(R,.25):.1f} | {st.median(R):.1f} | {q(R,.75):.1f} | {max(R):.1f} | {cell:.1f} | {min(P):.0f} | {st.median(P):.0f} | {max(P):.0f} | {min(G):.1f} | {st.median(G):.1f} | {max(G):.1f} |")

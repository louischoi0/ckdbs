#!/usr/bin/env python3
# GC-S0 census arithmetic, part 2: per-second regimes in samples.jsonl, and the S3a wait histograms (read-only).
import json,glob,os,sys,statistics as st
root=sys.argv[1]
print('R1 per-second regimes inside the mix window (mix less 3 s each end); a "slow" second is one with under 1,000 device syncs')
print('| cell | seconds | syncs/s min | median | max | slow seconds | their share of commit waits ended | their share of summed wait | mean wait in slow s, us | mean wait in the other s, us | fastest second: syncs, mean wait us | rolls in slow s / in others |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|')
for f in sorted(glob.glob(root+'/s[23]*/*-kds/samples.jsonl')):
    d=os.path.dirname(f); tag=d[len(root)+1:]
    S=[json.loads(l) for l in open(f)]
    o=json.load(open(d+'/out.json'))
    m=[p for p in o['phases'] if p['name']=='mix'][0]
    alone=sum(p['wall_s'] for p in o['phases'] if p['name']!='mix')
    t_mix=o['started_unix']+o['meta']['load_seconds']+alone+0.5
    w=[s for s in S if t_mix+3<=s['t']<=t_mix+m['wall_s']-3]
    per=[(y['wal_syncs']-x['wal_syncs'], y['cwf_n']-x['cwf_n'], y['cwf_us']-x['cwf_us'], y['wal_rolls']-x['wal_rolls']) for x,y in zip(w,w[1:])]
    slow=[p for p in per if p[0]<1000]; fast=[p for p in per if p[0]>=1000]
    N=sum(p[1] for p in per); U=sum(p[2] for p in per)
    sn=sum(p[1] for p in slow); su=sum(p[2] for p in slow); fn=sum(p[1] for p in fast); fu=sum(p[2] for p in fast)
    best=max(per,key=lambda p:p[0])
    sy=[p[0] for p in per]
    print(f"| {tag} | {len(per)} | {min(sy)} | {st.median(sy):.0f} | {max(sy)} | {len(slow)} | {100*sn/N:.0f} % | {100*su/U:.0f} % | {(su/sn if sn else 0):.0f} | {(fu/fn if fn else 0):.0f} | {best[0]}, {(best[2]/best[1] if best[1] else 0):.0f} | {sum(p[3] for p in slow)} / {sum(p[3] for p in fast)} |")
print()
print('R2 commit.wal_flush wait histogram, FN-S3a cells (sys.wait_histogram delta over the 28 s window, cores summed); time share estimated with each bucket at 1.44 x its lower bound (geometric mid), scaled to the wait_stats total')
for d in sorted(glob.glob(root+'/s3a/*-kds')):
    w=json.load(open(d+'/window.json')); k=w['kds']
    tot=[r for r in k['wait_stats'] if r[0] is None and r[1]=='commit.wal_flush'][0]
    H={}
    for core,ev,b,lo,cnt in k['wait_histogram']:
        if ev=='commit.wal_flush': H[(b,lo)]=H.get((b,lo),0)+cnt
    n=sum(H.values()); est={kk:v*max(1,kk[1])*1.44 for kk,v in H.items()}; E=sum(est.values())
    def grp(lo,hi):
        c=sum(v for (b,l),v in H.items() if lo<=l<hi); e=sum(v for (b,l),v in est.items() if lo<=l<hi)
        return f"{100*c/n:.1f} % of waits, {100*e/E:.0f} % of time"
    # median bucket
    cum=0; med=None
    for (b,l),v in sorted(H.items()):
        cum+=v
        if med is None and cum>=n/2: med=l
    print(f"{d[len(root)+1:]}: waits {n} (wait_stats count {tot[3]}), mean {tot[4]/tot[3]:.0f} us, median bucket [{med}, {2*med}) us; est/actual total {E/tot[4]:.2f}")
    print(f"   under 512 us: {grp(0,512)}; 512 us-8.2 ms: {grp(512,8192)}; 8.2-16.4 ms: {grp(8192,16384)}; 16.4-262 ms: {grp(16384,262144)}; 262 ms and over: {grp(262144,1<<40)}")
    for ev in ('sysio.wal_roll','sysio.wal_write','sysio.checkpoint'):
        r=[x for x in k['wait_stats'] if x[0] is None and x[1]==ev]
        if r: print(f"   {ev}: {r[0][3]} waits, {r[0][4]} us total, mean {r[0][4]/max(1,r[0][3]):.0f} us; a second {r[0][3]/w['window_s']:.1f}")

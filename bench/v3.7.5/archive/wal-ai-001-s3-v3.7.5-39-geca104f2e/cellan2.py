# usage: cellan2.py <label>... ; device and log-file figures over 135..735 s of each cell (no numpy)
import os,re,sys,json,glob,statistics as st
R=os.path.expanduser('~/bench-runs/g1798075849017')
def pct(v,p): v=sorted(v); return v[min(len(v)-1,int(p/100*len(v)))]
for lab in sys.argv[1:]:
    sec={}; t0=None
    for l in open(f'{R}/dev/{lab}.txt'):
        r=l.split()
        if len(r)!=10: continue
        r=list(map(float,r)); t0=t0 or r[0]; sec.setdefault(int((r[0]-t0)/1e9),r)
    ks=[k for k in range(135,736) if k in sec and k+1 in sec]
    X=[[b-a for a,b in zip(sec[k],sec[k+1])] for k in ks]
    ms=[x[9]/max(x[8],1) for x in X]; stall=sum(m>=4 for m in ms)
    T=[];cur=None
    for l in open(f'{R}/watch/{lab}.txt'):
        p=l.split()
        if p[0]=='T': cur=[float(p[1]),[]]; T.append(cur)
        elif cur and len(p)==3: cur[1].append(p)
    late=[fs for tt,fs in T if tt-T[0][0]>300]
    w=[sum(f[2].startswith('wal-') for f in fs) for fs in late]; pl=[sum(f[2].startswith('pool') for f in fs) for fs in late]
    ino={f[0] for fs in late for f in fs if f[2].startswith(('wal-','pool'))}
    print(f"{lab}: stalled s {stall}/{len(ks)}; dev MB/s {sum(x[6] for x in X)*512/1e6/len(X):.0f}; flushes/s {sum(x[8] for x in X)/len(X):.0f}; ms/flush {sum(x[9] for x in X)/sum(x[8] for x in X):.2f}; log files p50 {pct(w,50)} p90 {pct(w,90)}, pool p50 {pct(pl,50)}, distinct files {len(ino)}")

import json,re,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line):
    return dict(m.split('=',1) for m in line.split() if '=' in m)
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(base+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']
    cks=[];rolls=[];lo=-1e18;hi=1e18
    for line in open(sp+rep+'.cklines',errors='replace'):
        u=int(line.split()[0])
        if 'checkpoint] run:' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            cks.append((s,e,int(k['pages']),int(k['core']),int(k['log_park_us']),int(k['data_park_us'])))
            lo=max(lo,u-e-1); hi=min(hi,u-e)
        elif 'wal] roll' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            rolls.append((s,e,int(k['hold_us'])))
            lo=max(lo,u-e-1); hi=min(hi,u-e)
    off=(lo+hi)/2
    print(rep,'offset bounds',hi-lo, 'n ck',len(cks),'n rolls',len(rolls))
    n=len(tps)
    ckf=[0.0]*n; rollc=[0]*n; midc=[0]*n
    for (s,e,p,c,lp,dp) in cks:
        if p==0: continue
        s+=off-w0; e+=off-w0
        for i in range(max(0,int(s)),min(n,int(e)+1)):
            ckf[i]+=max(0,min(e,i+1)-max(s,i))
    rt=[ (s+off-w0) for (s,e,h) in rolls]
    for t in rt:
        if 0<=t<n: rollc[int(t)]+=1
    for a,b in zip(rt,rt[1:]):
        m=(a+b)/2
        if 0<=m<n: midc[int(m)]+=1
    win=[(s+off-w0,e+off-w0,p) for (s,e,p,c,lp,dp) in cks if p>0 and 0<=s+off-w0<n]
    print('  ck runs in window',len(win),'mean dur',st.mean(e-s for s,e,p in win),'duty',sum(e-s for s,e,p in win)/n,'pages',sum(p for s,e,p in win))
    print('  rolls in window',sum(rollc),'mean tps',st.mean(tps),'sd',st.pstdev(tps),'min',min(tps),'p5',sorted(tps)[30],'max',max(tps))
    # buckets by ck fraction
    def grp(name,pred):
        xs=[tps[i] for i in range(n) if pred(i)]
        if xs: print('   ',name,'n=',len(xs),'mean tps',round(st.mean(xs),1),'median',st.median(xs))
    grp('ck=0',lambda i: ckf[i]==0)
    grp('0<ck<0.5',lambda i: 0<ckf[i]<0.5)
    grp('ck>=0.5',lambda i: ckf[i]>=0.5)
    grp('ck>=0.9',lambda i: ckf[i]>=0.9)
    grp('ck=0,no mid',lambda i: ckf[i]==0 and midc[i]==0)
    grp('ck=0,mid',lambda i: ckf[i]==0 and midc[i]>0)
    grp('ck>=.5,no mid',lambda i: ckf[i]>=.5 and midc[i]==0)
    grp('ck>=.5,mid',lambda i: ckf[i]>=.5 and midc[i]>0)
    # linear regression tps ~ a + b*ckf + c*midc
    import math
    X=[(1,ckf[i],midc[i]) for i in range(n)]; y=tps
    # normal equations 3x3
    A=[[sum(x[j]*x[k] for x in X) for k in range(3)] for j in range(3)]
    B=[sum(x[j]*yy for x,yy in zip(X,y)) for j in range(3)]
    # solve
    for i in range(3):
        p=A[i][i]
        for k in range(i,3): A[i][k]/=p
        B[i]/=p
        for j in range(3):
            if j!=i:
                f=A[j][i]
                for k in range(i,3): A[j][k]-=f*A[i][k]
                B[j]-=f*B[i]
    print('   regression tps = %.0f + %.0f*ckfrac + %.0f*bodymid'%tuple(B))
    # trend: first 100s vs last 100s
    print('   first100',st.mean(tps[:100]),'mid',st.mean(tps[250:350]),'last100',st.mean(tps[-100:]))

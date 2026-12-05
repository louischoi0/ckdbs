import sys,statistics as st
from ev1 import load
tot={}
dips=[]
for rep in ['rep1','rep2','rep3']:
    d,w0,tps,rolls,cks,off,b=load(rep)
    n=len(tps)
    rt=[kv['start_ns']/1e9+off-w0 for t,kv in rolls]
    cum=[0]
    for x in tps: cum.append(cum[-1]+x)
    def C(t):
        if t<=0: return 0
        if t>=n: return cum[n]
        i=int(t); return cum[i]+(t-i)*tps[i]
    def inv(target,lo,hi):
        for _ in range(40):
            m=(lo+hi)/2
            if C(m)<target: lo=m
            else: hi=m
        return (lo+hi)/2
    body=[]
    for a,b_ in zip(rt,rt[1:]):
        if a<1 or b_>n-2: continue
        body.append((inv((C(a)+C(b_))/2,a,b_), b_-a))
    ckf=[0.0]*n
    for t,kv in cks:
        a=kv['start_ns']/1e9+off-w0; e=kv['end_ns']/1e9+off-w0
        for s in range(max(0,int(a)),min(n,int(e)+1)):
            ckf[s]+=max(0,min(e,s+1)-max(a,s))
    hasb=[0]*n
    for t,iv in body: hasb[int(t)]+=1
    for s in range(2,n-2):
        st_='ck' if ckf[s]>0.3 else ('nock' if ckf[s]==0 and ckf[s-1]<0.3 else 'edge')
        # state by neighbours (exclude self): mean of s-2,s+2
        nb=(tps[s-2]+tps[s+2])/2
        cls='fast' if nb>=4000 else ('slow' if nb<2500 else 'mid')
        tot.setdefault((cls,st_,min(hasb[s],1)),[]).append(tps[s])
    # isolated body builds: roll interval >=3 s, body second not in ck and neighbours not in ck
    for t,iv in body:
        s=int(t)
        if iv>=2.5 and 2<=s<n-2 and max(ckf[s-1],ckf[s],ckf[s+1])==0:
            dips.append((tps[s-1],tps[s],tps[s+1],t-s))
for k in sorted(tot): print(k,'n',len(tot[k]),'mean tps',round(st.mean(tot[k])))
print('isolated body builds outside checkpoints (roll interval>=2.5s): n',len(dips),'tps s-1 %.0f s %.0f s+1 %.0f'%(st.mean(x[0] for x in dips),st.mean(x[1] for x in dips),st.mean(x[2] for x in dips)))
early=[x for x in dips if x[3]<0.5]; late=[x for x in dips if x[3]>=0.5]
for lab,g in(('body start in first half of second',early),('second half',late)):
    if g: print('  ',lab,'n',len(g),'tps s-1 %.0f s %.0f s+1 %.0f'%(st.mean(x[0] for x in g),st.mean(x[1] for x in g),st.mean(x[2] for x in g)))

import json,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line): return dict(m.split('=',1) for m in line.split() if '=' in m)
for rep in ['rep1','rep2','rep3']:
    d=json.load(open(base+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']; n=len(tps)
    cks=[];rolls=[];lo=-1e18;hi=1e18
    for line in open(sp+rep+'.cklines',errors='replace'):
        u=int(line.split()[0])
        if 'checkpoint] run:' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            cks.append([s,e,int(k['pages'])]); lo=max(lo,u-e-1); hi=min(hi,u-e)
        elif 'wal] roll' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            rolls.append(s); lo=max(lo,u-e-1); hi=min(hi,u-e)
    off=(lo+hi)/2
    ckf=[0.0]*n; endsec=[0]*n; dur=[0.0]*n
    for s,e,p in cks:
        if p==0: continue
        s+=off-w0; e+=off-w0
        for i in range(max(0,int(s)),min(n,int(e)+1)):
            ckf[i]+=max(0,min(e,i+1)-max(s,i))
        if 0<=e<n: endsec[int(e)]=1; dur[int(e)]=e-s
    low=[i for i in range(n) if tps[i]<1500]
    print(rep,'seconds <1500 tps:',len(low),' of them overlapping a checkpoint: %d (%.0f%%), containing a checkpoint end: %d ; expected share by chance (any overlap) %.0f%%'%(sum(ckf[i]>0 for i in low),100*sum(ckf[i]>0 for i in low)/len(low),sum(endsec[i] for i in low),100*sum(c>0 for c in ckf)/n))
    med=st.median(tps)
    lost=sum(med-tps[i] for i in low)
    print('   commits short of the median in those seconds: %d = %.1f%% of the window total'%(lost,100*lost/sum(tps)))
    # by checkpoint-end second with long (>0.8s) vs short checkpoints
    L=[tps[i] for i in range(n) if endsec[i] and dur[i]>0.8]; S=[tps[i] for i in range(n) if endsec[i] and dur[i]<=0.8]
    print('   second holding the end of a long (>0.8 s) run: n=%d mean tps %.0f ; of a short run: n=%d mean %.0f ; all seconds %.0f'%(len(L),st.mean(L),len(S),st.mean(S),st.mean(tps)))
    # seconds after end of long checkpoint
    for lag in (1,2,3):
        A=[tps[i+lag] for i in range(n-lag) if endsec[i] and dur[i]>0.8]
        print('     +%d s after a long run end: %.0f'%(lag,st.mean(A)))
    # driver latency tail
    for t in ('new_order','payment'):
        x=d['tx'][t]
        print('   ',t,{k:round(v,2) for k,v in x.items() if k.endswith('_ms')})

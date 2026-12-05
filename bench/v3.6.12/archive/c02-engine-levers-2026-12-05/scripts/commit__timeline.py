import re,sys,json,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/'
def run(rep,verbose=False):
    d=json.load(open(B+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']
    rolls=[];cks=[]
    for line in open(S+rep+'.cklines'):
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        t=int(line.split()[0])
        if '[wal] roll' in line: rolls.append((t,kv))
        elif 'checkpoint] run:' in line: cks.append((t,kv))
    # steady->wall offset: estimate from rolls: wall_sec (log stamp at end) ~ end_ns
    offs=[t - kv['end_ns']/1e9 for t,kv in rolls]
    off=st.median(offs)+0.5   # log stamp is floor(second)
    # body build start: when segment half full. approximate as time midpoint between consecutive rolls
    rt=[kv['start_ns']/1e9+off-w0 for t,kv in rolls]
    body=[(rt[i]+rt[i+1])/2 for i in range(len(rt)-1)]
    ck=[(kv['start_ns']/1e9+off-w0, kv['end_ns']/1e9+off-w0, kv['pages'], kv['core']) for t,kv in cks]
    n=len(tps)
    has_body=[0]*n; ckfrac=[0.0]*n; has_roll=[0]*n
    for b in body:
        if 0<=b<n: has_body[int(b)]+=1
    for r in rt:
        if 0<=r<n: has_roll[int(r)]+=1
    for a,b,p,c in ck:
        for s in range(max(0,int(a)),min(n,int(b)+1)):
            ckfrac[s]+=max(0,min(b,s+1)-max(a,s))
    print('==',rep,'mean tps',st.mean(tps),'p10',sorted(tps)[n//10],'p50',sorted(tps)[n//2],'p90',sorted(tps)[9*n//10],'min',min(tps),'max',max(tps))
    cat={}
    for s in range(n):
        key=('ck' if ckfrac[s]>0.05 else '--')
        cat.setdefault(key,[]).append(tps[s])
    for k,v in sorted(cat.items()): print('  ',k,'n',len(v),'mean tps',round(st.mean(v)))
    ckw=[b-a for a,b,p,c in ck if 0<=a<n]
    print('  checkpoints in window',len(ckw),'wall mean',round(st.mean(ckw),3),'sum',round(sum(ckw),1),'pages',sum(p for a,b,p,c in ck if 0<=a<n))
    print('  rolls in window',sum(has_roll),'interval mean',round(st.mean([rt[i+1]-rt[i] for i in range(len(rt)-1) if 0<=rt[i]<n]),3))
    # regression tps ~ a + b*ckfrac
    import math
    xs=ckfrac; ys=tps
    mx=st.mean(xs); my=st.mean(ys)
    bcoef=sum((x-mx)*(y-my) for x,y in zip(xs,ys))/sum((x-mx)**2 for x in xs)
    print('  regress tps = %.0f + %.0f * ck_fraction_of_second'%(my-bcoef*mx,bcoef))
    if verbose:
        for s in range(100,160):
            print(s,tps[s],'ck%.2f'%ckfrac[s],'roll'*has_roll[s],'body'*has_body[s])
    return tps,ckfrac,rt,ck,off,w0
if __name__=='__main__':
    for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
        run(rep, rep=='rep1')

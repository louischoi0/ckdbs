import json,re,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line):
    return dict(m.split('=',1) for m in line.split() if '=' in m)
def corr(x,y):
    mx=st.mean(x);my=st.mean(y)
    return sum((a-mx)*(b-my) for a,b in zip(x,y))/((sum((a-mx)**2 for a in x)*sum((b-my)**2 for b in y))**.5)
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(base+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']; n=len(tps)
    cks=[];rolls=[];lo=-1e18;hi=1e18
    for line in open(sp+rep+'.cklines',errors='replace'):
        u=int(line.split()[0])
        if 'checkpoint] run:' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            cks.append([s,e,int(k['pages']),k])
            lo=max(lo,u-e-1); hi=min(hi,u-e)
        elif 'wal] roll' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            rolls.append([s,e,k])
            lo=max(lo,u-e-1); hi=min(hi,u-e)
    off=(lo+hi)/2
    q=sorted(tps)
    print(rep,'tps quantiles p5 %d p10 %d p25 %d p50 %d p75 %d p90 %d p95 %d max %d'%(q[30],q[60],q[150],q[300],q[450],q[540],q[570],q[-1]))
    print('  share of seconds: <1500: %.2f  1500-3000: %.2f  3000-4000: %.2f  >=4000: %.2f ; commits share from >=4000 s: %.2f'%(sum(t<1500 for t in tps)/n,sum(1500<=t<3000 for t in tps)/n,sum(3000<=t<4000 for t in tps)/n,sum(t>=4000 for t in tps)/n,sum(t for t in tps if t>=4000)/sum(tps)))
    win=[c for c in cks if c[2]>0 and 0<=c[0]+off-w0 and c[1]+off-w0<n-5]
    durs=[];cyc=[];rate=[]
    for c in win:
        s=c[0]+off-w0; e=c[1]+off-w0
        i=int(s)
        cyc.append(sum(tps[i:i+5])/5); durs.append(e-s); rate.append(c[2]*8192/1e6/(e-s))
    print('  per 5s cycle: corr(ck duration, cycle tps) = %.2f ; corr(ck MB/s, cycle tps) = %.2f'%(corr(durs,cyc),corr(rate,cyc)))
    z=sorted(zip(durs,cyc,rate))
    k=len(z)//3
    for name,part in (('fastest third',z[:k]),('middle',z[k:2*k]),('slowest third',z[2*k:])):
        print('   %s: ck dur %.2f s, ck write rate %.0f MB/s, cycle tps %.0f'%(name,st.mean(p[0] for p in part),st.mean(p[2] for p in part),st.mean(p[1] for p in part)))
    # roll intervals -> log rate
    rt=[r[0]+off-w0 for r in rolls if 0<=r[0]+off-w0<n]
    iv=sorted(b-a for a,b in zip(rt,rt[1:]))
    print('  roll intervals s: min %.2f p10 %.2f p50 %.2f p90 %.2f max %.2f'%(iv[0],iv[len(iv)//10],iv[len(iv)//2],iv[9*len(iv)//10],iv[-1]))
    hold=[int(r[2]['hold_us']) for r in rolls if 0<=r[0]+off-w0<n]
    print('  roll hold ms: mean %.2f max %.1f  sum s %.2f; over 10 ms: %d'%(st.mean(hold)/1e3,max(hold)/1e3,sum(hold)/1e6,sum(h>10000 for h in hold)))
    # autocorr of tps at lag 1..10
    print('  autocorr lags 1-10:',[round(corr(tps[:-l],tps[l:]),2) for l in range(1,11)])

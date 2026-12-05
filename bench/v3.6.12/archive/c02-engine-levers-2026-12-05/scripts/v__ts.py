import json,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line): return dict(m.split('=',1) for m in line.split() if '=' in m)
def corr(a,b):
    ma,mb=st.mean(a),st.mean(b)
    num=sum((x-ma)*(y-mb) for x,y in zip(a,b)); da=sum((x-ma)**2 for x in a)**.5; db=sum((y-mb)**2 for y in b)**.5
    return num/(da*db)
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(base+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']; n=len(tps)
    dl=d['series']['delivery_1s']
    cks=[];rolls=[];lo=-1e18;hi=1e18
    for line in open(sp+rep+'.cklines',errors='replace'):
        u=int(line.split()[0])
        if 'checkpoint] run:' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            cks.append([s,e,int(k['pages']),int(k['log_park_us']),int(k['data_park_us']),int(k['gate_parks'])]); lo=max(lo,u-e-1); hi=min(hi,u-e)
        elif 'wal] roll' in line:
            k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
            rolls.append(s); lo=max(lo,u-e-1); hi=min(hi,u-e)
    off=(lo+hi)/2
    print('=====',rep,'offset window',hi-lo,'mean tps',st.mean(tps),'median',st.median(tps))
    # autocorrelation
    ac=[(lag,corr(tps[:-lag],tps[lag:])) for lag in range(1,61)]
    print(' autocorr top lags:',sorted(ac,key=lambda x:-x[1])[:8])
    print(' autocorr lags 5,10,15,16,17,20,32:',[(l,round(c,2)) for l,c in ac if l in (5,10,15,16,17,20,32,40)])
    inw=[c for c in cks if 0<=c[0]+off-w0<n-5 and c[2]>0]
    print(' runs in window',len(inw),'pages sum',sum(c[2] for c in inw))
    durs=[c[1]-c[0] for c in inw]
    cyc=[]
    for c in inw:
        s=c[0]+off-w0; i0=int(s)
        # tps over the 5 s cycle starting at run start, by offset second
        cyc.append([tps[i0+j] if i0+j<n else None for j in range(5)])
    fast=[i for i,x in enumerate(durs) if x<=0.8]; slow=[i for i,x in enumerate(durs) if x>0.8]
    print(' fast runs',len(fast),'slow',len(slow), 'dur median fast %.2f slow %.2f'%(st.median([durs[i] for i in fast]),st.median([durs[i] for i in slow])))
    for name,idx in (('fast',fast),('slow',slow)):
        prof=[st.mean([cyc[i][j] for i in idx if cyc[i][j] is not None]) for j in range(5)]
        print('  ',name,'tps by second offset within cycle',[round(p) for p in prof],'mean',round(st.mean(prof)), 'pages/run',round(st.mean([inw[i][2] for i in idx])),'log_park ms',round(st.mean([inw[i][3] for i in idx])/1e3),'data_park ms',round(st.mean([inw[i][4] for i in idx])/1e3))
    cm=[st.mean([x for x in c if x is not None]) for c in cyc]
    print('  corr(dur, cycle tps)',round(corr(durs,cm),2),' corr(dur, tps of offsets 3-4 only)',round(corr(durs,[st.mean(c[3:5]) for c in cyc if None not in c][:len(durs)]),2) if all(None not in c for c in cyc) else '')
    # sequence of fast/slow
    print('  seq:',''.join('F' if x<=0.8 else 'S' for x in durs))
    # thirds
    scm=sorted(cm); k=len(scm)//3
    print('  thirds of cycle tps:',round(st.mean(scm[-k:])),round(st.mean(scm[k:-k])),round(st.mean(scm[:k])))
    # delivery rate in fast vs slow seconds
    hi_s=[i for i in range(n) if tps[i]>=4000]; lo_s=[i for i in range(n) if tps[i]<2000]
    print('  delivery/s in seconds tps>=4000: %.1f (n=%d, tps %.0f); tps<2000: %.1f (n=%d, tps %.0f)'%(st.mean([dl[i] for i in hi_s]),len(hi_s),st.mean([tps[i] for i in hi_s]),st.mean([dl[i] for i in lo_s]),len(lo_s),st.mean([tps[i] for i in lo_s])))
    print('  seconds >=4000:',len(hi_s),' <1500:',sum(1 for t in tps if t<1500), 'pcts', [round(sorted(tps)[int(n*q)]) for q in (0.05,0.1,0.25,0.5,0.75,0.9,0.95)])

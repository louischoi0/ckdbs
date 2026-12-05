import json,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def phases(tps,thr=3800):
    # smooth: 3-s median
    n=len(tps); sm=[sorted(tps[max(0,i-1):i+2])[len(tps[max(0,i-1):i+2])//2] for i in range(n)]
    runs=[];cur=None
    for i,v in enumerate(sm):
        f=v>=thr
        if cur is None or cur[0]!=f:
            cur=[f,i,i]; runs.append(cur)
        cur[2]=i
    return [(f,a,b) for f,a,b in runs]
def rep(name,tps,kb):
    ph=phases(tps)[1:-1]
    fd=[b-a+1 for f,a,b in ph if f]; sd=[b-a+1 for f,a,b in ph if not f]
    ftx=[sum(tps[a:b+1]) for f,a,b in ph if f]; stx=[sum(tps[a:b+1]) for f,a,b in ph if not f]
    q=lambda v,p: sorted(v)[min(len(v)-1,int(p*len(v)))]
    print('%-10s fast phases n %3d dur s mean %.1f p25 %d p50 %d p75 %d | MB mean %.0f p25 %.0f p50 %.0f p75 %.0f cv %.2f (dur cv %.2f)'%(name,len(fd),st.mean(fd),q(fd,.25),q(fd,.5),q(fd,.75),st.mean(ftx)*kb/1e3,q(ftx,.25)*kb/1e3,q(ftx,.5)*kb/1e3,q(ftx,.75)*kb/1e3,st.pstdev(ftx)/st.mean(ftx),st.pstdev(fd)/st.mean(fd)))
    print('%-10s slow phases n %3d dur s mean %.1f p25 %d p50 %d p75 %d | MB mean %.0f p50 %.0f ; fast MB/s %.0f slow MB/s %.0f ; cycle mean %.1f s'%('',len(sd),st.mean(sd),q(sd,.25),q(sd,.5),q(sd,.75),st.mean(stx)*kb/1e3,q(stx,.5)*kb/1e3,sum(ftx)*kb/1e3/sum(fd),sum(stx)*kb/1e3/sum(sd),(sum(fd)+sum(sd))/len(fd)))
if __name__=="__main__":
  pass
for r in [] if __name__!="__main__" else ["rep1","rep2","rep3","rep3.set-aside-oracle-io"]:
    d=json.load(open(B+r+'/driver.json')); c=json.load(open(B+r+'/collect.json'))
    dev=(c['os_end']['disk']['write_sectors']-c['os_start']['disk']['write_sectors'])*512
    tps=d['series']['tps_1s']; rep('KDS '+r[:9],tps,dev/sum(tps)/1e3)
pg=json.load(open('/home/ukjin/workspaces/db-perf-archive/cases/DBC-C02-ICR-PGS-0004/r1/case.json'))
for r in pg['reps']:
    tps=r['series']['tps_1s']; kb=r['os']['device']['w_mbs']*1e3*600/sum(tps)
    rep('PG rep%d'%r['n'],tps,kb)
import os
for cs in ['DBC-C02-ICR-KDS-0013','DBC-C02-ICR-KDS-0012','DBC-C02-ICR-KDS-0011','DBC-C02-ICR-PGS-0001']:
    p='/home/ukjin/workspaces/db-perf-archive/cases/'+cs
    rs=sorted(os.listdir(p))[-1]
    k=json.load(open(p+'/'+rs+'/case.json'))
    for r in k['reps'][:2]:
        tps=r['series']['tps_1s']; kb=r['os']['device']['w_mbs']*1e3*600/sum(tps)
        print(cs,rs,'nopm',r['throughput']['nopm'],'dev MB/s %.1f await %.2f'%(r['os']['device']['w_mbs'],r['os']['device']['w_await_ms']))
        rep(cs[-8:]+' r%d'%r['n'],tps,kb)

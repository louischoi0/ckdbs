import json
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rows={}
for rep in ('rep1','rep2','rep3','rep3.set-aside-oracle-io'):
    d=json.load(open(base+rep+'/collect.json'))
    s=d['engine_start'];e=d['engine_end']
    a={(r[0],r[1]):r[2:] for r in s['commit_wait_spans']}
    b={(r[0],r[1]):r[2:] for r in e['commit_wait_spans']}
    def tot(n,per_core=True):
        ks=[k for k in b if k[1]==n and ((k[0] is not None) if per_core else (k[0] is None))]
        return sum(b[k][0]-a.get(k,[0,0,0])[0] for k in ks), sum(b[k][1]-a.get(k,[0,0,0])[1] for k in ks)
    c,_=tot('commits')
    sp={n:tot(n)[1] for n in ('w1_drain','w2_flush','w3_sync_wait','w4_sync','w5_resume')}
    ds=tot('device_sync',False); dbd=tot('device_sync_beside_data',False); dat=tot('data_sync',False); dw=tot('device_write',False)
    sw={n:tot(n)[0] for n in ('syncs_waited_1','syncs_waited_2','syncs_waited_3','syncs_waited_4')}
    od={k:d['os_end']['disk'][k]-d['os_start']['disk'][k] for k in d['os_end']['disk']}
    dr=json.load(open(base+rep+'/driver.json'))
    txs={t:dr['tx'][t]['commits'] for t in dr['tx']}; tx=sum(txs.values()); term=tx-txs['delivery']
    ws={(r[0],r[1]):r for r in s['wait_stats']}; we={(r[0],r[1]):r for r in e['wait_stats']}
    def wd(ev):
        return sum(we[k][3]-ws[k][3] for k in we if k[1]==ev and k[0] is not None), sum(we[k][4]-ws[k][4] for k in we if k[1]==ev and k[0] is not None)
    cw=wd('commit.wal_flush'); lw=wd('app.lock_wait'); rq=wd('sched.run_queue')
    W=sum(sp.values())/c
    rho=ds[1]/600e6
    bytes_=od['write_sectors']*512
    pred=bytes_/160e6+od['flush_ms']*60e-6
    print('==',rep)
    print('  NOPM %.0f tx %d terminal tx %d cycle %.3f ms'%(dr['throughput']['nopm'],tx,term,9600e3/term))
    print('  commits %d W=%.0f us [w1 %.0f w2 %.0f w3 %.0f w4 %.0f w5 %.0f]  per terminal tx %.3f ms'%(c,W,*[sp[n]/c for n in sp], sum(sp.values())/term/1e3))
    print('  commit.wal_flush waits %d total %.0f s (%.0f us each; %.3f ms per terminal tx)'%(cw[0],cw[1]/1e6,cw[1]/cw[0],cw[1]/term/1e3))
    print('  lock_wait %d total %.0f s | run_queue %.0f s'%(lw[0],lw[1]/1e6,rq[1]/1e6))
    print('  device_sync n %d total %.1f s mean %.0f us rho %.3f | W*(1-rho)=%.0f us | commits/sync %.3f | beside data n %d %.1f s mean %.0f | others mean %.0f us | data_sync n %d %.1f s mean %.0f us'%(ds[0],ds[1]/1e6,ds[1]/ds[0],rho,W*(1-rho),c/ds[0],dbd[0],dbd[1]/1e6,dbd[1]/dbd[0],(ds[1]-dbd[1])/(ds[0]-dbd[0]),dat[0],dat[1]/1e6,dat[1]/dat[0]))
    print('  syncs_waited',sw, {k:round(v/sum(sw.values()),3) for k,v in sw.items()})
    print('  device: %.1f GB written, %.1f MB/s, flush cmds %d (%.0f/s), write time %.2f ms/write, busy %.0f%%, read GB %.1f'%(bytes_/1e9,bytes_/600e6,od['flush_ms'],od['flush_ms']/600,od['write_ms']/od['writes'],od['io_ms']/6000,od['read_sectors']*512/1e9))
    print('  model bytes/160MB/s + 60us*flushes = %.0f s vs device_sync %.0f s (+data_sync %.0f s)'%(pred,ds[1]/1e6,dat[1]/1e6))
    rows[rep]=dict(W=W,rho=rho,cycle=9600e3/term,nopm=dr['throughput']['nopm'],ds=ds[1]/ds[0],wms=od['write_ms']/od['writes'],Wt=sum(sp.values())/term/1e3)
import math
k=[rows[r] for r in ('rep1','rep2','rep3')]
m={f:sum(x[f] for x in k)/3 for f in k[0]}
o=rows['rep3.set-aside-oracle-io']
print('kept mean',{f:round(v,3) for f,v in m.items()})
print('set-aside',{f:round(v,3) for f,v in o.items()})
for f in ('W','ds','wms','cycle','nopm','Wt'):
    print('  ratio set-aside/kept',f,round(o[f]/m[f],3))
el=lambda y,x: math.log(o[y]/m[y])/math.log(o[x]/m[x])
print('elasticity W to device sync mean %.2f; W to device write time %.2f; NOPM to W %.2f; NOPM to device sync mean %.2f; NOPM to write time %.2f'%(el('W','ds'),el('W','wms'),el('nopm','W'),el('nopm','ds'),el('nopm','wms')))
print('pass-through d cycle / d (commit wait per terminal tx) = %.2f'%((o['cycle']-m['cycle'])/(o['Wt']-m['Wt'])))

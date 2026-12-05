import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
rows=[]
for rep in reps:
    dr=json.load(open(B+rep+'/driver.json'))
    d=json.load(open(B+rep+'/collect.json'))
    term=sum(dr['tx'][k]['commits'] for k in ('new_order','payment','order_status','stock_level'))+dr['intended_rollback']
    cyc=16*600e3/term
    e=d['engine_end']; s=d['engine_start']
    def ws(ev):
        E=[r for r in e['wait_stats'] if r[0] is None and r[1]==ev][0]; S=[r for r in s['wait_stats'] if r[0] is None and r[1]==ev][0]
        return E[3]-S[3],(E[4]-S[4])/1e6
    cn,cs=ws('commit.wal_flush'); ln,ls=ws('app.lock_wait'); rn,rs=ws('sched.run_queue'); kn,ks=ws('sysio.checkpoint'); wn,wsx=ws('sysio.wal_write')
    def sp(n):
        E=[r for r in e['commit_wait_spans'] if r[0] is None and r[1]==n][0]; S=[r for r in s['commit_wait_spans'] if r[0] is None and r[1]==n][0]
        return E[2]-S[2],(E[3]-S[3])/1e6
    dn,dsec=sp('device_sync'); bn,bsec=sp('device_sync_beside_data'); an,asec=sp('data_sync')
    w3=sp('w3_sync_wait'); w4=sp('w4_sync'); w5=sp('w5_resume')
    o0,o1=d['os_start']['disk'],d['os_end']['disk']
    wr=o1['writes']-o0['writes']; wms=o1['write_ms']-o0['write_ms']; gb=(o1['write_sectors']-o0['write_sectors'])*512/1e9
    cpu=(d['os_end']['cpu']['usage_usec']-d['os_start']['cpu']['usage_usec'])/1e6
    allc=term+dr['tx']['delivery']['commits']
    r=dict(rep=rep[:10],nopm=dr['throughput']['nopm'],term=term,cycle_ms=cyc,commit_waits=cn,commit_wait_ms=cs*1e3/cn,commit_wait_per_term_ms=cs*1e3/term,
      lock_s=ls,lock_per_term_ms=ls*1e3/term,runq_s=rs,syncs=dn,sync_us=dsec*1e6/dn,sync_busy_s=dsec,beside_n=bn,beside_us=bsec*1e6/bn,beside_s=bsec,
      nonbeside_us=(dsec-bsec)*1e6/(dn-bn),data_syncs=an,data_sync_ms=asec*1e3/an,data_sync_s=asec,
      w3_us=w3[1]*1e6/w3[0],w4_us=w4[1]*1e6/w4[0],w5_us=w5[1]*1e6/w5[0],w34_over_sync=(w3[1]+w4[1])/w3[0]/(dsec/dn),commits_per_sync=w3[0]/dn,
      dev_ms_per_write=wms/wr,dev_GB=gb,dev_writes=wr,KB_per_commit=gb*1e6/allc,cpu_s=cpu,cpu_us_per_term=cpu*1e6/term,
      deliv_p90=dr['tx']['delivery']['p90_ms']/1e3,no_p50=dr['tx']['new_order']['p50_ms'],no_p90=dr['tx']['new_order']['p90_ms'],no_mean=dr['tx']['new_order']['mean_ms'],pay_p50=dr['tx']['payment']['p50_ms'],pay_mean=dr['tx']['payment']['mean_ms'],
      ser=dr['aborts']['serialization'],ckpt_wait_s=ks,walwrite_wait_s=wsx)
    rows.append(r)
for k in rows[0]:
    print('%-26s'%k,*[('%14s'%v if isinstance(v,str) else '%14.3f'%v if isinstance(v,float) else '%14d'%v) for v in [r[k] for r in rows]])
a=rows[0]; b=rows[3]
import statistics as st
kept=rows[:3]
m=lambda k: st.mean(r[k] for r in kept)
print()
print('kept mean -> set-aside:')
for k in ('dev_ms_per_write','sync_us','commit_wait_ms','commit_wait_per_term_ms','lock_per_term_ms','cycle_ms','nopm','w3_us','w4_us','cpu_us_per_term'):
    print('  %-26s %10.3f -> %10.3f  (%+.1f %%)'%(k,m(k),b[k],100*(b[k]/m(k)-1)))
dc=b['cycle_ms']-m('cycle_ms'); dw=b['commit_wait_per_term_ms']-m('commit_wait_per_term_ms'); dl=b['lock_per_term_ms']-m('lock_per_term_ms')
print('  d cycle %.3f ms ; d commit wait/term %.3f ms ; d lock wait/term %.3f ms ; residual %.3f'%(dc,dw,dl,dc-dw-dl))

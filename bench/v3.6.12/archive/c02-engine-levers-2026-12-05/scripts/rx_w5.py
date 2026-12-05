import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    c=json.load(open(base+rep+'/collect.json'))
    def sp(e): return {(r[0],r[1]):r for r in e['commit_wait_spans']}
    a,b=sp(c['engine_start']),sp(c['engine_end'])
    def ws(e): return {(r[0],r[1]):r for r in e['wait_stats']}
    wa,wb=ws(c['engine_start']),ws(c['engine_end'])
    print(rep)
    evs=sorted(set(k[1] for k in wb))
    if rep=='rep1': print('  events:',evs)
    tot={}
    for core in range(8):
        d={}
        for (cr,span),r in b.items():
            if cr!=core: continue
            p=a.get((cr,span),[0,0,0,0,0])
            d[span]=(r[2]-p[2], r[3]-p[3])
        n=d['commits'][0]
        def w(ev):
            r=wb.get((core,ev)); p=wa.get((core,ev))
            if not r: return (0,0)
            return (r[3]-(p[3] if p else 0), r[4]-(p[4] if p else 0))
        oc=w('cpu.on_cpu'); rq=w('sched.run_queue'); lw=w('app.lock_wait'); cw=w('commit.wal_flush')
        print(f"  c{core} commits={n:7d} w1={d['w1_drain'][1]/n:6.1f} w2={d['w2_flush'][1]/n:5.1f} w3={d['w3_sync_wait'][1]/n:7.1f} w4={d['w4_sync'][1]/n:6.1f} w5={d['w5_resume'][1]/n:6.1f} rel_syncs={d['releasing_syncs'][0]:7d} | on_cpu_s={oc[1]/1e6:6.1f} rq n={rq[0]:8d} us={rq[1]/max(rq[0],1):5.1f} lockwait n={lw[0]:7d} us={lw[1]/max(lw[0],1):6.1f} commitwait n={cw[0]:7d} us={cw[1]/max(cw[0],1):7.1f}")
        for k,v in d.items():
            t=tot.setdefault(k,[0,0]); t[0]+=v[0]; t[1]+=v[1]
    n=tot['commits'][0]
    print('  ALL commits',n, {k:(v[0], round(v[1]/n,1)) for k,v in tot.items()})

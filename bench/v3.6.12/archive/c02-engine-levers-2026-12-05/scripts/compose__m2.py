import json,statistics as S
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
def num(x):
    try: return float(x)
    except: return None
for r in reps:
    d=json.load(open(R+r+'/driver.json')); c=json.load(open(R+r+'/collect.json'))
    s,e=c['engine_start'],c['engine_end']
    tx=d['tx']
    term=sum(tx[t]['commits'] for t in ('new_order','payment','order_status','stock_level'))
    allc=term+tx['delivery']['commits']
    T=16*600e3/term
    P=tx['payment']['commits']; NO=tx['new_order']['commits']
    rel0={x[1]:x for x in s['relation_stats']}
    rel={x[1]:(x[4]-rel0[x[1]][4],x[5]-rel0[x[1]][5]) for x in e['relation_stats'] if x[1] in rel0}
    ww=rel['oc_warehouse'][1]/P/1e3; wd=rel['oc_district'][1]/term/1e3
    XP=P/600
    ms={(a,b):v for a,b,v in s['meta']}; me={(a,b):v for a,b,v in e['meta']}
    def md(f):
        return sum(num(v)-num(ms[k]) for k,v in me.items() if k[1]==f and num(v) is not None and num(ms.get(k)) is not None)
    syncs=md('contention_syncs_writer')
    w0={ev:(cnt,us) for core,ev,cl,cnt,us,ex in s['wait_stats'] if core is None}
    w1={ev:(cnt,us) for core,ev,cl,cnt,us,ex in e['wait_stats'] if core is None}
    cw=(w1['commit.wal_flush'][0]-w0['commit.wal_flush'][0], w1['commit.wal_flush'][1]-w0['commit.wal_flush'][1])
    print('==',r)
    print(' T %.3f ms  X_term %.1f/s  X_P %.1f/s  grant interval %.1f us'%(T,term/600,XP,1e6/XP))
    print(' W_w %.3f ms/Payment  k=W_w/X_P %.4f ms*ms  Qw=%.2f ;  W_d %.4f ms/termtx; lock/termtx %.3f'%(ww,ww/(XP/1e3),rel['oc_warehouse'][1]/600e6,wd,(rel['oc_warehouse'][1]+rel['oc_district'][1])/term/1e3))
    print(' parks/Payment %.2f  us/park %.1f'%(rel['oc_warehouse'][0]/P, rel['oc_warehouse'][1]/rel['oc_warehouse'][0]))
    print(' syncs %d  interval %.1f us  commit wait/wait %.1f us  kappa %.2f  waits/sync %.3f commits/sync %.3f'%(syncs,600e6/syncs,cw[1]/cw[0],cw[1]/cw[0]/(600e6/syncs),cw[0]/syncs,allc/syncs))
    print(' commit wait total %.1f s -> per term tx (all) %.3f ms'%(cw[1]/1e6,cw[1]/term/1e3))
    # spans
    sp0={}
    for row in s['commit_wait_spans']: sp0[(row[0],row[1])]=row
    agg={}
    for row in e['commit_wait_spans']:
        a=sp0.get((row[0],row[1]),[0,0,0,0,0])
        agg.setdefault(row[1],[0,0])
        agg[row[1]][0]+=row[2]-a[2]; agg[row[1]][1]+=row[3]-a[3]
    print(' spans', {k:(v[0],round(v[1]/max(1,v[0]),1)) for k,v in agg.items()})
    ser=d['series']['tps_1s']; srt=sorted(ser)
    def q(p): return srt[int(p*(len(srt)-1))]
    print(' tps_1s mean %.0f p5 %d p25 %d p50 %d p75 %d p90 %d p95 %d p99 %d max %d'%(S.mean(ser),q(.05),q(.25),q(.5),q(.75),q(.9),q(.95),q(.99),srt[-1]))
    for win in (5,10,30,60):
        mx=max(sum(ser[i:i+win])/win for i in range(0,len(ser)-win+1))
        print('   best %ds window %.0f tps -> X_P %.0f/s -> hold bound %.0f us'%(win,mx,mx*term/allc*P/term, 1e6/(mx*P/allc)))
    print(' sample commit_wait_spans row', e['commit_wait_spans'][:8])

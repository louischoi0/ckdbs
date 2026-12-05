import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
def load(r):
    return json.load(open(R+r+'/driver.json')), json.load(open(R+r+'/collect.json'))
def meta(e):
    return {(s,f):v for s,f,v in e['meta']}
def num(x):
    try: return float(x)
    except: return None
out={}
for r in reps:
    d,c=load(r)
    s,e=c['engine_start'],c['engine_end']
    ms,me=meta(s),meta(e)
    def md(field):
        tot=0;n=0
        for (sec,f),v in me.items():
            if f==field:
                a=num(v);b=num(ms.get((sec,f),0))
                if a is not None and b is not None: tot+=a-b;n+=1
        return tot if n else None
    tx=d['tx']
    term=sum(tx[t]['commits'] for t in ('new_order','payment','order_status','stock_level'))
    allc=term+tx['delivery']['commits']
    # wait stats rollup
    def ws(snap):
        return {ev:(cnt,us) for core,ev,cl,cnt,us,ex in snap['wait_stats'] if core is None}
    w0,w1=ws(s),ws(e)
    wd={ev:(w1[ev][0]-w0.get(ev,(0,0))[0], w1[ev][1]-w0.get(ev,(0,0))[1]) for ev in w1}
    rel0={x[1]:x for x in s['relation_stats']}
    rel={}
    for x in e['relation_stats']:
        a=rel0.get(x[1])
        if a: rel[x[1]]=(x[4]-a[4], x[5]-a[5])
    st0={x[0]:x for x in s['statement_stats']}
    st={}
    for x in e['statement_stats']:
        a=st0.get(x[0],[x[0],0,0,0,0,0,0,0,0])
        st[x[0]]=dict(calls=x[1]-a[1],refused=x[2]-a[2],total_us=x[3]-a[3],cpu_us=(x[8] or 0)-(a[8] or 0),rows=(x[5] or 0)-(a[5] or 0),pages=(x[6] or 0)-(a[6] or 0))
    o0,o1=c['os_start'],c['os_end']
    disk={k:o1['disk'][k]-o0['disk'][k] for k in o1['disk']}
    cpu={k:(o1['cpu'][k]-o0['cpu'][k]) for k in ('system_usec','user_usec','usage_usec')}
    out[r]=dict(d=d,term=term,allc=allc,wd=wd,rel=rel,st=st,disk=disk,cpu=cpu,md=md,me=me,ms=ms,c=c)
    print('=====',r)
    print('nopm',d['throughput']['nopm'],'term',term,'all',allc,'cycle_ms',16*600e3/term, 'tps',allc/600)
    for t in tx: print('  ',t,tx[t]['commits'],'mean',round(tx[t]['mean_ms'],3),'p50',tx[t]['p50_ms'],'p90',tx[t]['p90_ms'],tx[t].get('rt90_ok'))
    print('  aborts',d['aborts'],'queued',d['inputs']['deliveries_queued'],'run',d['inputs']['deliveries_run'], 'fallback',d['templates']['counts']['explicit_fallback'])
    for ev in sorted(wd,key=lambda k:-wd[k][1]):
        if wd[ev][1]>1e6: print('   wait',ev,wd[ev][0],round(wd[ev][1]/1e6,1),'s', 'per', round(wd[ev][1]/max(1,wd[ev][0]),1),'us')
    for n in ('oc_warehouse','oc_district','oc_new_order','oc_stock','oc_customer','oc_order_line','oc_orders'):
        if n in rel: print('   rel',n,rel[n][0],round(rel[n][1]/1e6,1))
    print('  disk',disk, 'GB', disk['write_sectors']*512/1e9)
    print('  cpu',cpu)
    for f in ('contention_syncs_writer','wal_append_lsn','wal_rolls','contention_frame_table_waits','contention_frame_table_wait_us','contention_window_waits','contention_window_wait_us','contention_fence_walks','contention_claim_first_reruns','pool_hits','contention_checkpoint_pages_written','pool_fetch_image_bytes'):
        print('   meta',f,md(f))
    for k in sorted(st,key=lambda k:-st[k]['total_us'])[:14]:
        v=st[k]
        if v['calls']>0: print('   st',k[:70],v['calls'],'mean',round(v['total_us']/v['calls'],1),'cpu',round(v['cpu_us']/v['calls'],1),'refused',v['refused'])

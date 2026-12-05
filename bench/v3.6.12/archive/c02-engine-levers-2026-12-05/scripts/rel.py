import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ('rep1','rep2','rep3','rep3.set-aside-oracle-io'):
    c=json.load(open(R+rep+'/collect.json')); d=json.load(open(R+rep+'/driver.json'))
    s,e=c['engine_start'],c['engine_end']
    rs={r[0]:r for r in s['relation_stats']}
    o={}
    for r in e['relation_stats']:
        b=rs.get(r[0])
        if b and r[1] in('oc_warehouse','oc_district','oc_new_order'): o[r[1]]=(r[4]-b[4],(r[5]-b[5])/1e6)
    ws={(r[0],r[1]):r for r in s['wait_stats']}
    cw=[r for r in e['wait_stats'] if r[0] is None and r[1]=='commit.wal_flush'][0]; b=ws[(None,'commit.wal_flush')]
    commit_ms=(cw[4]-b[4])/(cw[3]-b[3])/1000
    pay=d['tx']['payment']['commits']; no=d['tx']['new_order']['commits']; n=sum(v['commits'] for k,v in d['tx'].items() if k!='delivery')
    ss={r[0]:r for r in s['statement_stats']}
    exd=[r for r in e['statement_stats'] if r[0].startswith('UPDATE oc_district SET d_next_o_id')][0]; bb=ss[exd[0]] if exd[0] in ss else [0]*9
    # shapes may differ in literal; match by prefix
    bb=[r for r in s['statement_stats'] if r[0].startswith('UPDATE oc_district SET d_next_o_id')]
    bb=bb[0] if bb else [0]*9
    calls=exd[1]-bb[1]; exwait=((exd[3]-bb[3])-(exd[8]-bb[8]))/calls
    m={(r[0],r[1]):r[2] for r in e['meta']}; m0={(r[0],r[1]):r[2] for r in s['meta']}
    cf=int(m[('contention','contention_claim_first_reruns')])-int(m0[('contention','contention_claim_first_reruns')])
    fw=int(m[('contention','contention_fence_walks')])-int(m0[('contention','contention_fence_walks')])
    print(rep,'cycle_ms %.3f'%(16*600e3/n),'commit_ms %.2f'%commit_ms,'pay',pay,'W waits/pay %.2f W ms/pay %.3f'%(o['oc_warehouse'][0]/pay,o['oc_warehouse'][1]/pay*1e3),
          'D waits %d D s %.1f'%o['oc_district'],'explicit-NO district wait us %.0f (n=%d)'%(exwait,calls),'=> D wait/pay us %.0f'%((o['oc_district'][1]*1e6-no*exwait)/pay),
          'aborts',d['aborts'],'claim_first',cf,'fence_walks',fw,'pay mean ms %.2f no mean %.2f'%(d['tx']['payment']['mean_ms'],d['tx']['new_order']['mean_ms']))

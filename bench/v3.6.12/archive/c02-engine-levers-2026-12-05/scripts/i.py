import json
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def fit(xs,ys):
    n=len(xs); mx=sum(xs)/n; my=sum(ys)/n
    sxx=sum((x-mx)**2 for x in xs); sxy=sum((x-mx)*(y-my) for x,y in zip(xs,ys)); syy=sum((y-my)**2 for y in ys)
    b=sxy/sxx; a=my-b*mx; return b,a,sxy*sxy/(sxx*syy)
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(R+rep+'/driver.json')); s=d['series']
    c=json.load(open(R+rep+'/collect.json'))
    rs={r[1]:r for r in c['engine_start']['relation_stats']}; re={r[1]:r for r in c['engine_end']['relation_stats']}
    del0=rs['oc_new_order'][2]; del1=re['oc_new_order'][2]
    dl=s['delivery_1s']; ou=s['oldest_us_1s']; oc=s['oldest_calls_1s']
    tot=sum(dl); cum=0; xs=[]; ys=[]
    for i in range(0,600,10):
        D=sum(dl[i:i+10]); mid=cum+D/2; cum+=D
        # emptied leaves per district at bin midpoint: deletes so far /10 /167.7 ; scale delivered->deletes
        deletes=del0+(del1-del0)*mid/tot
        xs.append(deletes/10/167.7); ys.append(sum(ou[i:i+10])/sum(oc[i:i+10]))
    b,a,r2=fit(xs,ys)
    print(rep,'w_us = %.3f us/leaf * leaves + %.1f us  r2 %.3f ; leaves %.0f..%.0f; leaves(rel) start %d end %d; pages/call?'%(b,a,r2,xs[0],xs[-1],rs['oc_new_order'][8],re['oc_new_order'][8]))
    ss={r[0]:r for r in c['engine_start']['statement_stats']}
    for r in c['engine_end']['statement_stats']:
        if r[0].startswith('SELECT no_key'):
            b0=ss[r[0]]; calls=r[1]-b0[1]
            print('   walk calls %d mean %.1f us oncpu %.1f pages/call %.1f rows/call %.2f ; us/page %.3f oncpu/page %.3f'%(calls,(r[3]-b0[3])/calls,(r[8]-b0[8])/calls,(r[6]-b0[6])/calls,(r[5]-b0[5])/calls,(r[3]-b0[3])/(r[6]-b0[6]),(r[8]-b0[8])/(r[6]-b0[6])))
    ms={(r[0],r[1]):r[2] for r in c['engine_start']['meta']}; me={(r[0],r[1]):r[2] for r in c['engine_end']['meta']}
    g=lambda k: float(me[('contention',k)])-float(ms[('contention',k)])
    ph=float(me[('pool','pool_hits')])-float(ms[('pool','pool_hits')])
    print('   pool_hits %.1fM ft_waits %.1fM ft_wait %.0f s win_lookups %.1fM win_waits %.2fM win_wait %.0f s'%(ph/1e6,g('contention_frame_table_waits')/1e6,g('contention_frame_table_wait_us')/1e6,g('contention_visibility_window_lookups')/1e6,g('contention_window_waits')/1e6,g('contention_window_wait_us')/1e6))
    o=c['os_start'],c['os_end']
    if rep=='rep1': print('   os keys', list(c['os_end'].keys())[:30])

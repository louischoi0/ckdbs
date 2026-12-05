import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/driver.json')); c=json.load(open(B+rep+'/collect.json'))
    s=d['series']
    q=s['delivery_queue_1s']
    idle=sum(1 for v in q if v==0)
    es,ee=c['engine_start'],c['engine_end']
    a={r[0]:r for r in es['statement_stats']}; b={r[0]:r for r in ee['statement_stats']}
    def delta(prefix):
        for k in b:
            if k.startswith(prefix):
                r=b[k]; s0=a.get(k,[0]*9)
                return [ (r[i] or 0)-(s0[i] or 0) for i in (1,3,6,8)]
        return [0,0,0,0]
    walk=delta('SELECT no_key FROM oc_new_order'); dele=delta('DELETE FROM oc_new_order'); com=delta('COMMIT')
    oc=delta('SELECT o_c_key FROM oc_orders'); uo=delta('UPDATE oc_orders SET o_carrier'); uol=delta('UPDATE oc_order_line'); uc=delta('UPDATE oc_customer SET c_balance = c_balance +')
    rs0={r[1]:r for r in es['relation_stats']}; rs1={r[1]:r for r in ee['relation_stats']}
    lw=(rs1['oc_new_order'][5]-rs0['oc_new_order'][5])/1e6; lwn=rs1['oc_new_order'][4]-rs0['oc_new_order'][4]
    n=d['tx']['delivery']['commits']
    print(rep,'deliveries',n,'per-delivery ms: total %.2f'%(2400e3/n),'| walk %.2f (cpu %.2f, calls %.2f, pages/call %.1f, cpu/page %.2f us)'%(walk[1]/n/1e3,walk[3]/n/1e3,walk[0]/n,walk[2]/walk[0],walk[3]/walk[2]),
          '| delete %.2f'%(dele[1]/n/1e3),'| lockwait %.2f (%d waits, %.2f ms each, %.2f/deliv)'%(lw*1e3/n,lwn,lw*1e3/lwn,lwn/n),
          '| o_cust+o_carrier+ol_deliver+c_deliver %.2f (+ol_sum~0.27)'%((oc[1]+uo[1]+uol[1]+uc[1])/n/1e3),
          '| COMMIT mean %.2f ms x %d'%(com[1]/com[0]/1e3,com[0]),'| secs queue==0:',idle,
          '| client w %.3f ms'%(sum(s['oldest_us_1s'])/sum(s['oldest_calls_1s'])/1e3),'engine w %.3f'%(walk[1]/walk[0]/1e3),
          '| leaves %d->%d'%(rs0['oc_new_order'][8],rs1['oc_new_order'][8]),'deletes %d purged %d'%(rs1['oc_new_order'][2]-rs0['oc_new_order'][2],rs1['oc_new_order'][3]-rs0['oc_new_order'][3]),'delivered districts %d'%uo[0])
    ph={(r[0],r[1]):r[2] for r in ee['meta']}; ps={(r[0],r[1]):r[2] for r in es['meta']}
    g=lambda sec,f:int(ph[(sec,f)])-int(ps[(sec,f)])
    hits=g('pool','pool_hits')
    print('    pool_hits %.1fM, walk pages %.1fM = %.1f%%; window lookups %.1fM; frame_table waits %.0fM %.0f s; window waits %.2fM %.0f s; new_orders %d -> rows/new leaf %.1f'%(hits/1e6,walk[2]/1e6,100*walk[2]/hits,g('contention','contention_visibility_window_lookups')/1e6,g('contention','contention_frame_table_waits')/1e6,g('contention','contention_frame_table_wait_us')/1e6,g('contention','contention_window_waits')/1e6,g('contention','contention_window_wait_us')/1e6,d['inputs']['new_orders'],d['inputs']['new_orders']/(rs1['oc_new_order'][8]-rs0['oc_new_order'][8])))
    oe,os_=c['os_end'],c['os_start']
    if rep=='rep1': print('    os keys',list(oe.keys())[:40])

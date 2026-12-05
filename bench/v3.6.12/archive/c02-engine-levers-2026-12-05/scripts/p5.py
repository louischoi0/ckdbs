import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def mva(N,Z,S):
    q=0.0
    for n in range(1,N+1):
        R=S*(1+q); X=n/(Z+R); q=X*R
    return X,R,q
for rep in ('rep1','rep2','rep3','rep3.set-aside-oracle-io'):
    d=json.load(open(base+rep+'/collect.json'))
    dr=json.load(open(base+rep+'/driver.json'))
    s={(r[0],r[1]):r[2] for r in d['engine_start']['meta']}
    e={(r[0],r[1]):r[2] for r in d['engine_end']['meta']}
    def D(sec,f): return float(e[(sec,f)])-float(s[(sec,f)])
    tx=dr['tx']; term=sum(tx[k]['commits'] for k in ('new_order','payment','order_status','stock_level'))
    rs={r[1]:r for r in d['engine_start']['relation_stats']}; re_={r[1]:r for r in d['engine_end']['relation_stats']}
    def R(n,i): return re_[n][i]-rs[n][i]
    ws={(r[0],r[1]):r for r in d['engine_start']['wait_stats']}; we={(r[0],r[1]):r for r in d['engine_end']['wait_stats']}
    cw=[(k,we[k][3]-ws.get(k,[0]*5)[3], we[k][4]-ws.get(k,[0]*5)[4]) for k in we if k[0] is None]
    print('==',rep,'nopm',dr['throughput']['nopm'],'term',term,'pay',tx['payment']['commits'],'del',tx['delivery']['commits'],'queued',dr['inputs']['deliveries_queued'],'del p90',tx['delivery']['p90_ms'])
    print('  ft waits %.1fM  %.1fs  %.2fus ; per term %.1f / %.1f us'%(D('contention','contention_frame_table_waits')/1e6,D('contention','contention_frame_table_wait_us')/1e6,D('contention','contention_frame_table_wait_us')/D('contention','contention_frame_table_waits'),D('contention','contention_frame_table_waits')/term,D('contention','contention_frame_table_wait_us')/term))
    print('  win waits %.2fM %.1fs %.1fus ; lookups %.1fM (%.1f/term); per term wait %.1f us'%(D('contention','contention_window_waits')/1e6,D('contention','contention_window_wait_us')/1e6,D('contention','contention_window_wait_us')/D('contention','contention_window_waits'),D('contention','contention_visibility_window_lookups')/1e6,D('contention','contention_visibility_window_lookups')/term,D('contention','contention_window_wait_us')/term))
    print('  pool_hits %.1fM (%.1f/term) page_latch waits %.2fM turns %.0fM (%.0f/wait) fence walks %.2fM lockpart waits %.2fM %.2fs'%(D('pool','pool_hits')/1e6,D('pool','pool_hits')/term,D('contention','contention_page_latch_waits')/1e6,D('contention','contention_page_latch_spin_turns')/1e6,D('contention','contention_page_latch_spin_turns')/D('contention','contention_page_latch_waits'),D('contention','contention_fence_walks')/1e6,D('contention','contention_lock_partition_waits')/1e6,D('contention','contention_lock_partition_wait_us')/1e6))
    print('  undo recycled (one core) %d ; txn windows %d burns %d burned ids %d commits %d'%(D('undo','undo_pages_recycled'),D('txn','txn_windows'),D('txn','txn_window_burns'),D('txn','txn_window_burned_ids'),D('txn','commits')))
    for n in ('oc_warehouse','oc_district','oc_new_order','oc_stock','oc_customer','oc_order_line','oc_orders'):
        if n in re_: print('  %-14s lock_waits %9d  wait %.1f s  mean %.2f ms'%(n,R(n,4),R(n,5)/1e6,(R(n,5)/max(1,R(n,4)))/1e3))
    o0=d['os_start']['procs']; o1=d['os_end']['procs']; pid=list(o1.keys())[0]
    print('  vol cs %.1fM invol %d oncpu %.1fs'%((o1[pid]['vol']-o0[pid]['vol'])/1e6,o1[pid]['invol']-o0[pid]['invol'],(o1[pid]['oncpu_ns']-o0[pid]['oncpu_ns'])/1e9), 'cpu user/system', (d['os_end']['cpu']['user_usec']-d['os_start']['cpu']['user_usec'])/1e6,(d['os_end']['cpu']['system_usec']-d['os_start']['cpu']['system_usec'])/1e6)
    print('  idle blocks one core %d, idle_us %d'%(D('sched','sched_idle_blocks'),D('sched','sched_idle_block_us')))
    for k,c,t in sorted(cw,key=lambda x:-x[2])[:12]:
        print('   wait',k[1],c,'%.1fs'%(t/1e6),'%.1f us/ea'%(t/max(1,c)))

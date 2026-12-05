import json
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ('rep1','rep2','rep3','rep3.set-aside-oracle-io'):
    d=json.load(open(base+rep+'/collect.json')); dr=json.load(open(base+rep+'/driver.json'))
    s={(r[0],r[1]):r[2] for r in d['engine_start']['meta']}; e={(r[0],r[1]):r[2] for r in d['engine_end']['meta']}
    D=lambda f,sec='contention': float(e[(sec,f)])-float(s[(sec,f)])
    tx=dr['tx']; term=sum(tx[k]['commits'] for k in ('new_order','payment','order_status','stock_level'))
    ws={(r[0],r[1]):r for r in d['engine_start']['wait_stats']}; we={(r[0],r[1]):r for r in d['engine_end']['wait_stats']}
    lw=we[(None,'app.lock_wait')][3]-ws[(None,'app.lock_wait')][3]
    oncpu=(we[(None,'cpu.on_cpu')][4]-ws[(None,'cpu.on_cpu')][4])/1e6
    pl=D('contention_page_latch_waits'); turns=D('contention_page_latch_spin_turns')
    print(rep, 'ft_waits',int(D('contention_frame_table_waits')),'per term %.1f'%(D('contention_frame_table_waits')/term),'per hit %.3f'%(D('contention_frame_table_waits')/D('pool_hits','pool')),
      '| pl/lockwaits %.3f'%(pl/lw),'pl/term %.3f lw/term %.3f winw/term %.3f'%(pl/term,lw/term,D('contention_window_waits')/term),'yields %.0fM'%((turns-64*pl)/1e6),
      '| on_cpu %.0fs'%oncpu, 'queued/s %.1f done/s %.1f'%(dr['inputs']['deliveries_queued']/600,tx['delivery']['commits']/600), 'rt90', {k:v['rt90_ok'] for k,v in tx.items() if not v['rt90_ok']})

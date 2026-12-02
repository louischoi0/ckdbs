import json,glob,os,statistics as S
R=os.path.expanduser('~/bench-runs/fz/ab/cells')
rows={}
for c in sorted(os.listdir(R)):
    d=json.load(open(f'{R}/{c}/out.json')); m=[p for p in d['phases'] if p['name']=='mix'][0]
    ev={e['name']:e for e in m['events']}
    rows[c]=dict(ops=m['latency']['ops'],tps=m['throughput_ops'],cpu=m['server_cpu_us_per_op'],
      p=[m['latency'][k]/1000 for k in('p0_us','p25_us','p50_us','p95_us','p99_us')],
      lat=m['latency']['mean_us'],failed=sum(m['errors'].values()) if m['errors'] else 0,
      ev={k:(ev[k]['total_us']/m['latency']['ops'] if k in ev else None) for k in('commit.wal_flush','sched.run_queue','app.lock_wait','cpu.on_cpu')},
      checks=all(x['ok'] for x in d['checks']), tx_failed=d['meta']['mix']['transactions_failed'])
    r=rows[c]; print(c,f"ops={r['ops']} tps={r['tps']:.0f} cpu={r['cpu']:.1f} p={['%.2f'%x for x in r['p']]} fail={r['failed']}/{r['tx_failed']} chk={r['checks']} ev={ {k:(round(v,1) if v is not None else None) for k,v in r['ev'].items()} }")
for n in('c4','c1'):
  for kind in('cpu','tps'):
    a=[rows[f'{n}-a{i}'][kind] for i in(1,2,3)]; b=[rows[f'{n}-b{i}'][kind] for i in(1,2,3)]
    a2=a[:2]; b2=b[:2]
    f=lambda x:f"mean {S.mean(x):.1f} sd {S.stdev(x):.1f} range {min(x):.1f}-{max(x):.1f}"
    print(n,kind,'A:',f(a),'| B:',f(b),f'| delta {100*(S.mean(b)/S.mean(a)-1):+.2f}%','| pairs',[f'{100*(b[i]/a[i]-1):+.1f}%' for i in range(3)], '| noASH A',f(a2),'B',f(b2),f'delta {100*(S.mean(b2)/S.mean(a2)-1):+.2f}%')

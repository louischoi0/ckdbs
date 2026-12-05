import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
for rep in reps:
    dr=json.load(open(B+rep+'/driver.json'))
    d=json.load(open(B+rep+'/collect.json'))
    e={r[1]:r for r in d['engine_end']['relation_stats']}; s={r[1]:r for r in d['engine_start']['relation_stats']}
    pay=dr['tx']['payment']['commits']; no=dr['tx']['new_order']['commits']; dl=dr['tx']['delivery']['commits']
    print('==',rep,'payments',pay,'neworders',no,'deliveries',dl)
    for n in e:
        w=e[n][4]-s[n][4]; us=e[n][5]-s[n][5]
        if w>1000: print('   %-16s waits %9d  wait_s %8.1f  us/wait %7.1f  per payment: waits %.2f ms %.3f ; per neworder ms %.3f; per delivery ms %.2f'%(n,w,us/1e6,us/w,w/pay,us/1e3/pay,us/1e3/no,us/1e3/dl))
    # statement stats: CALL
    es={r[0]:r for r in d['engine_end']['statement_stats']}; ss={r[0]:r for r in d['engine_start']['statement_stats']}
    for k in es:
        c=es[k][1]-ss.get(k,[0]*9)[1]
        if c>50000:
            tot=es[k][3]-ss.get(k,[0]*9)[3]; cpu=(es[k][8] or 0)-(ss.get(k,[0]*9)[8] or 0)
            print('     stmt %-70s calls %8d mean_us %8.1f cpu_us %6.1f'%(k[:70],c,tot/c,cpu/c))

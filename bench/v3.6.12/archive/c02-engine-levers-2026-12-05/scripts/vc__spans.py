import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/collect.json'))
    e=d['engine_end']; s=d['engine_start']
    print('==',rep, 'keys',list(e.keys()))
    S={(r[0],r[1]):r for r in s['commit_wait_spans']}
    print(' header sample', e['commit_wait_spans'][0])
    for r in e['commit_wait_spans']:
        if r[0] is None:
            s0=S.get((r[0],r[1]))
            dn=r[2]-s0[2]; du=r[3]-s0[3]
            print('  %-34s n=%10d us=%14d mean=%9.1f rest=%s'%(r[1],dn,du,du/dn if dn else 0, r[4:]))

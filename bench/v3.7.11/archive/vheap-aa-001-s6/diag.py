# a diagnosis, not the gate: server-C with the key off, server-C, server-D, each load after a rest
import argparse, json, os, sys, time
sys.path.insert(0, '/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-vheap-aa-001/tools')
import vheap_aa_001_close as v, key_ab_001_close as ka
S = os.path.expanduser('~/bench-runs/vheap-aa-001/s6')
names = dict(zip(ka.ARMS, sys.argv[2:5]))
ka.binary = lambda args, arm: f'{S}/{names[arm]}'
inner = ka.server
def rested(*a, **k):
    time.sleep(10)
    return inner(*a, **k)
ka.server = rested
a = argparse.Namespace(a='', b='', oltpc=f'{S}/oltpc', workdir=f'{S}/work', out=f'{S}/{sys.argv[1]}.json', rounds=int(sys.argv[5]), measure=10, scenarios=sys.argv[6])
out = []
v.oltpc(a, out)
print(names)
for c in a.scenarios.split(','):
    for r in sorted((r for r in out if r['part'] == 'oltpc' and r['config'] == c), key=lambda r: (ka.ARMS.index(r['arm']), r['round'])):
        print(c, names[r['arm']], r['round'], round(r['tps']), 'cpu', round(r['cpu_us_op'], 1), *(f"{t} {r['lat'][t]['p50']:.0f}/{r['lat'][t]['p99']:.0f}" for t in ('new_order', 'payment', 'order_status')))

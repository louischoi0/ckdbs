#!/usr/bin/env python3
"""usage: show.py <rep dir>... - one line a cell: throughput, percentiles, CPU, commit wait and the frame table latch's waits."""
import json, sys
sys.path.insert(0, '/home/ukjin/bench-runs/g1796875733972')
import cells
def one(p):
    o = cells.cell(p)
    d = json.load(open(p + '/collect.json'))
    s, e = d['engine_start'], d['engine_end']
    m1 = {r[1]: r[2] for r in e['meta']}; m0 = {r[1]: r[2] for r in s['meta']}
    def dm(k):
        try: return int(m1[k]) - int(m0.get(k, 0))
        except Exception: return None
    win = o['window_s']; n = o['tps'] * win
    ft = {k: dm('contention_frame_table_' + k) for k in ('waits', 'wait_us', 'parks')}
    walk = {k: dm(k) for k in ('frame_table_walks', 'frame_table_walk_us')}
    other = {k[len('contention_'):]: dm(k) for k in m1 if k.startswith('contention_') and k.endswith('_wait_us') and 'frame_table' not in k and (dm(k) or 0) > 1e6}
    return {'cell': o['cell'], 'tps': o['tps'], 'nopm': o['nopm'], 'aborts': o['aborts'], 'failed': o['failed'], 'cpu_s': o['cpu_s'],
            'cpu_us_tx': round(o['cpu_s'] * 1e6 / n), 'ft_wait_s': round((ft['wait_us'] or 0) / 1e6, 1), 'ft_waits_M': round((ft['waits'] or 0) / 1e6, 1),
            'ft_parks': ft['parks'], 'ft_wait_us_tx': round((ft['wait_us'] or 0) / n), 'walk': walk, 'other_latch_wait_s': {k: round(v / 1e6, 1) for k, v in other.items()},
            'sync_wait_us_commit': o.get('spans', {}).get('w3_sync_wait', {}).get('us_per_commit'), 'log_kb_commit': o.get('log_kb_commit'),
            'dev_write_ms': o['dev_write_ms'], 'checks': o.get('checks'), 'tx': o['tx'], 'waits_us_per_tx': o.get('waits_us_per_tx')}
for p in sys.argv[1:]:
    try: print(json.dumps(one(p), ensure_ascii=False))
    except Exception as ex: print('ERR', p, repr(ex))

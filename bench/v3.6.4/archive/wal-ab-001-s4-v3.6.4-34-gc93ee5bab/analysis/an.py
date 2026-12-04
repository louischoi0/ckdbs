import json, os, sys
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
CORES = {"c1": 1, "c2": 2, "c4": 4, "c8": 8, "c4s": 4, "c4r": 4}


def load(tag):
    d = R + tag + '/'
    w = json.load(open(d + 'window.json'))
    o = json.load(open(d + 'out.json'))
    m = next(p for p in o['phases'] if p['name'] == 'mix')
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    return w, o, m, S


def g(meta, k):
    v = meta.get(k)
    return None if v is None else int(v)


out = {}
for tag in CELLS:
    w, o, m, S = load(tag)
    a, b = S[0], S[-1]
    ops = m['latency']['ops']
    dt = b['t'] - a['t']
    r = {'tag': tag, 'ops': ops, 'tps': m['throughput_ops'], 'cpu_op': m['server_cpu_us_per_op'], 'dt': dt, 'n': len(S)}
    fields = {}
    for k in sorted(set(a['meta']) | set(b['meta'])):
        if k.startswith(('wal_roll', 'wal_pool', 'contention_', 'wal_first', 'wal_segments', 'wal_rolls', 'wal_sync', 'wal_group', 'wal_ring')):
            fields[k] = (g(a['meta'], k), g(b['meta'], k))
    r['fields'] = fields
    # wait-outs by core
    wo = {}
    for c in range(CORES[tag.split('-')[0]]):
        for suf in ('wal_flush_wait_outs', 'wal_flush_wait_out_us', 'busy_ppm', 'wal_roll_blocked_waits', 'wal_roll_blocked_wait_us', 'wal_drain_latch_wait_us', 'waited_wal_stream_us', 'waited_wal_sync_gate_us', 'heads', 'inside'):
            k = 'load_c%d_%s' % (c, suf)
            wo[k] = (g(a['meta'], k), g(b['meta'], k))
    r['load'] = wo
    # threads
    th = {}
    for tid, v in b['threads'].items():
        v0 = a['threads'].get(tid, [v[0], v[1], 0, 0, 0])
        th[tid] = {'name': v[0], 'cpu_last': v[1], 'on_ns': v[2] - v0[2], 'wait_ns': v[3] - v0[3], 'slices': v[4] - v0[4], 'new': tid not in a['threads'], 'total_on_ns': v[2]}
    r['threads'] = th
    out[tag] = r
json.dump(out, open('/home/ukjin/bench-runs/wal-ab-001/s4/an/derived.json', 'w'))


def show(tag):
    r = out[tag]
    ops = r['ops']
    th = sorted(r['threads'].items(), key=lambda kv: -kv[1]['on_ns'])
    tot = sum(v['on_ns'] for _, v in th)
    print('==', tag, 'ops', ops, 'dt %.1f' % r['dt'], 'tps %.0f' % r['tps'], 'cpu/op %.0f us' % r['cpu_op'],
          'thread sum %.2f s = %.0f us/op' % (tot / 1e9, tot / 1e3 / ops))
    for tid, v in th[:14]:
        if v['on_ns'] < 5e6:
            continue
        print('   %s %-15s cpu%2d on %.2f s (%.0f us/op)  runq %.2f s  slices %d%s' % (tid, v['name'], v['cpu_last'], v['on_ns'] / 1e9, v['on_ns'] / 1e3 / ops, v['wait_ns'] / 1e9, v['slices'], ' NEW' if v['new'] else ''))


for t in CELLS:
    show(t)

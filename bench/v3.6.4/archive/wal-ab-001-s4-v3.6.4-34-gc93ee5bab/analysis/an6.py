import json, sys
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
tag = sys.argv[1]
d = R + tag + '/'
w = json.load(open(d + 'window.json'))
t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
sp = lambda s: {(r[0], r[1]): r[2:] for r in s['spans']}


def agg(s, name):
    n = us = 0
    for (c, nm), v in sp(s).items():
        if c is not None and nm == name:
            n += v[0]
            us += v[1]
    return n, us


def mv(s, k):
    v = s['meta'].get(k)
    return int(v) if v is not None else 0


print('sec  writes  write_us/write   waitouts  waitout_us/each  rolls  commits  cpu_s(reactors)')
prev = S[0]
for s in S[1:]:
    n, us = agg(s, 'flush_write'); n0, us0 = agg(prev, 'flush_write')
    c, _ = agg(s, 'commits'); c0, _ = agg(prev, 'commits')
    wo = mv(s, 'contention_wal_flush_wait_outs') - mv(prev, 'contention_wal_flush_wait_outs')
    wou = mv(s, 'contention_wal_flush_wait_out_us') - mv(prev, 'contention_wal_flush_wait_out_us')
    rl = mv(s, 'wal_rolls') - mv(prev, 'wal_rolls')
    cpu = sum(v[2] - prev['threads'].get(t, v)[2] for t, v in s['threads'].items()) / 1e9
    print('%3.0f %6d %8.1f %8d %8.1f %3d %6d %5.2f' % (s['t'] - S[0]['t'], n - n0, (us - us0) / max(n - n0, 1), wo, wou / max(wo, 1), rl, c - c0, cpu))
    prev = s

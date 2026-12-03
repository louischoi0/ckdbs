import json
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
THR = 10.0  # us a log write, mean over a second
out = {}
for tag in CELLS:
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
                n += v[0]; us += v[1]
        return n, us

    def mv(s, k):
        v = s['meta'].get(k)
        return int(v) if v is not None else 0

    rows = []
    prev = S[0]
    for s in S[1:]:
        n, us = agg(s, 'flush_write'); n0, us0 = agg(prev, 'flush_write')
        c, _ = agg(s, 'commits'); c0, _ = agg(prev, 'commits')
        wou = mv(s, 'contention_wal_flush_wait_out_us') - mv(prev, 'contention_wal_flush_wait_out_us')
        cpu = sum(v[2] - prev['threads'].get(t, v)[2] for t, v in s['threads'].items()) / 1e9
        rows.append((n - n0, (us - us0) / max(n - n0, 1), c - c0, wou, cpu))
        prev = s
    if rows and rows[0][0] == 0 and all(r[0] == 0 for r in rows):
        print(tag, 'no flush_write rows')
        continue
    slow = [r for r in rows if r[0] > 0 and r[1] > THR]
    fast = [r for r in rows if r[0] > 0 and r[1] <= THR]
    f = lambda L, i: sum(r[i] for r in L)
    print('%-7s secs %2d slow %2d fast %2d | commits/s slow %6.0f fast %6.0f | write mean slow %6.1f fast %5.2f us | reactor CPU s/s slow %5.2f fast %5.2f | max 1-s write mean %.0f us' % (
        tag, len(rows), len(slow), len(fast),
        f(slow, 2) / max(len(slow), 1), f(fast, 2) / max(len(fast), 1),
        (sum(r[0] * r[1] for r in slow) / max(f(slow, 0), 1)), (sum(r[0] * r[1] for r in fast) / max(f(fast, 0), 1)),
        f(slow, 4) / max(len(slow), 1), f(fast, 4) / max(len(fast), 1), max(r[1] for r in rows)))

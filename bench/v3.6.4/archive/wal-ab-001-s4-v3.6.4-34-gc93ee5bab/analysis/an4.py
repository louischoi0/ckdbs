import json
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
D = json.load(open('/home/ukjin/bench-runs/wal-ab-001/s4/an/derived.json'))


def load(tag):
    d = R + tag + '/'
    w = json.load(open(d + 'window.json'))
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    return w, [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]


print('cell | flush_write (all cores) n, mean us | flush hist buckets? | w2_flush mean | commits | wo/each | flush_write max(last)')
for t in CELLS:
    w, S = load(t)
    a, b = S[0], S[-1]
    sp = lambda s: {(r[0], r[1]): r[2:] for r in s['spans']}
    sa, sb = sp(a), sp(b)
    n = us = 0
    mx = 0
    for (core, name), v in sb.items():
        if core is None or name != 'flush_write':
            continue
        u = sa.get((core, name), [0, 0, 0])
        n += v[0] - u[0]
        us += v[1] - u[1]
        mx = max(mx, v[2])
    n2 = us2 = 0
    for (core, name), v in sb.items():
        if core is None or name != 'w2_flush':
            continue
        u = sa.get((core, name), [0, 0, 0])
        n2 += v[0] - u[0]
        us2 += v[1] - u[1]
    # device_write rows (instance)
    dw = sb.get((None, 'device_write'), [0, 0, 0]); dwa = sa.get((None, 'device_write'), [0, 0, 0])
    print(t, '| flush_write n=%d mean=%.1f us max(cum)=%d | w2_flush n=%d mean=%.1f us | device_write n=%d mean=%.1f us' % (
        n, us / max(n, 1), mx, n2, us2 / max(n2, 1), dw[0] - dwa[0], (dw[1] - dwa[1]) / max(dw[0] - dwa[0], 1)))

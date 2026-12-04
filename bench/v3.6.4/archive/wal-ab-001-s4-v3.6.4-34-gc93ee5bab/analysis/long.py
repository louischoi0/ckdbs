import json
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
for t in CELLS:
    d = R + t + '/'
    w = json.load(open(d + 'window.json'))
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    hi = lambda s: {(r[0], r[1], r[2]): r[3] for r in s['hist']}
    ha, hb = hi(S[0]), hi(S[-1])
    tot = 0; big = 0; mid = 0
    for (core, n, k), v in hb.items():
        if core is None and n == 'device_sync':
            dv = v - ha.get((core, n, k), 0)
            tot += dv
            if k >= 18:
                big += dv
            if k >= 13:
                mid += dv
    print(t, 'log syncs', tot, ' >=262ms:', big, ' >=8.2ms:', mid)

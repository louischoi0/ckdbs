import json
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
OUT = '/home/ukjin/bench-runs/wal-ab-001/s4/an/tables/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
BESIDE = {'c1-a1': 1, 'c1-b': 2, 'c1-a2': 1, 'c2-a1': 0, 'c2-b': 0, 'c2-a2': 1, 'c4-a1': 1, 'c4-b': 3, 'c4-a2': 2, 'c8-a1': 1, 'c8-b': 4, 'c8-a2': 3, 'c4s-a': 0, 'c4s-b': 1, 'c4r-a': 11, 'c4r-b': 5}
REG = (("under 512 µs", 0, 8), ("512 µs to 8.2 ms", 9, 12), ("8.2 to 16.4 ms", 13, 13), ("16.4 to 262 ms", 14, 17), ("262 ms and over", 18, 31))
fi = lambda x: format(int(round(x)), ',')
lines = ["| cell | log syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | of those, begun beside a data-file sync | a log sync, mean (device time) |", "|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    d = R + t + '/'
    w = json.load(open(d + 'window.json'))
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    hi = lambda s: {(r[0], r[1], r[2]): r[3] for r in s['hist']}
    ha, hb = hi(S[0]), hi(S[-1])
    cnt = [0] * 5
    for (core, n, k), v in hb.items():
        if core is None and n == 'device_sync':
            dv = v - ha.get((core, n, k), 0)
            for i, (_, lo, up) in enumerate(REG):
                if lo <= k <= up:
                    cnt[i] += dv
    sp = lambda s: {(r[0], r[1]): r[2:] for r in s['spans']}
    sa, sb = sp(S[0]), sp(S[-1])
    x, y = sb[(None, 'device_sync')], sa[(None, 'device_sync')]
    mean = (x[1] - y[1]) / (x[0] - y[0])
    lines.append("| %s | %s syncs | %s | %s | %s | %s | %s | %d of %d | %s µs |" % (t, fi(sum(cnt)), *[fi(c) for c in cnt], BESIDE[t], cnt[4], fi(mean)))
open(OUT + 'syncs.md', 'w').write('\n'.join(lines) + '\n')
print('\n'.join(lines))

import json
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
rows = []
for t in CELLS:
    d = R + t + '/'
    w = json.load(open(d + 'window.json'))
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    a, b = S[0], S[-1]
    dt = b['t'] - a['t']
    g = lambda s, k: int(s['meta'][k])
    logb = g(b, 'wal_append_lsn') - g(a, 'wal_append_lsn')
    rolls = g(b, 'wal_rolls') - g(a, 'wal_rolls')
    D = [json.loads(l) for l in open(R + t + '.dev.jsonl')]
    D = [x for x in D if t0 <= x['t'] <= t1]
    da, db = D[0], D[-1]
    dtd = db['t'] - da['t']
    devb = (db['w_sectors'] - da['w_sectors']) * 512
    mib = 1048576.0
    # scale log bytes to the device's span
    other = devb - logb * (dtd / dt)
    print('%-7s dt %.1f dev %.1f s | log %.0f MiB (%.1f MiB/s) | device %.0f MiB (%.1f MiB/s) | other %.0f MiB (%.1f MiB/s) | rolls %d | other per roll %.0f MiB' % (
        t, dt, dtd, logb / mib, logb / mib / dt, devb / mib, devb / mib / dtd, other / mib, other / mib / dtd, rolls, other / mib / max(rolls, 1)))

import json, os
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
# Corrected in review: written beside this script (the archive's tables/).
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables') + '/'
D = json.load(open('/home/ukjin/bench-runs/wal-ab-001/s4/an/derived.json'))
# Corrected in review: every window delta (`fields`, `threads`) is over the
# window's first and last sample (`dt`, 27 s), while `ops` and `cpu_op` are
# the whole mix's (`wall_s`, 30 s). A window delta is put over the window's
# operations, estimated as the mix's count times dt / wall_s; the ratio of
# excess CPU to wait-out is taken from window deltas alone, a commit (thread
# CPU, the wait-out tally and the span's commit count, the same two samples).
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
fi = lambda x: format(int(round(x)), ',')
grp = lambda t: t.split('-')[0]
dl = lambda f, k: f[k][1] - f[k][0]


def win(tag):
    d = R + tag + '/'
    w = json.load(open(d + 'window.json'))
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    return [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]


def flushwrite(tag):
    S = win(tag)
    sp = lambda s: {(r[0], r[1]): r[2:] for r in s['spans']}
    sa, sb = sp(S[0]), sp(S[-1])
    n = us = 0
    for (c, nm), v in sb.items():
        if c is not None and nm == 'flush_write':
            u = sa.get((c, nm), [0, 0, 0])
            n += v[0] - u[0]; us += v[1] - u[1]
    return n, us


def commits(tag):
    S = win(tag)
    sp = lambda s: {(r[0], r[1]): r[2:] for r in s['spans']}
    sa, sb = sp(S[0]), sp(S[-1])
    return sum(v[0] - sa.get(k, [0])[0] for k, v in sb.items() if k[0] is not None and k[1] == 'commits')


def wall(tag):
    o = json.load(open(R + tag + '/out.json'))
    return next(p for p in o['phases'] if p['name'] == 'mix')['wall_s']


wops = {t: D[t]['ops'] * D[t]['dt'] / wall(t) for t in CELLS}   # the window's operations, estimated
thr = {t: sum(v['on_ns'] for v in D[t]['threads'].values()) / 1e3 for t in CELLS}   # µs, the window
cms = {t: commits(t) for t in CELLS}
acpc = {}   # the group's A mean of thread CPU a commit, the window
for g in ('c1', 'c2', 'c4', 'c8', 'c4s'):
    v = [thr[t] / cms[t] for t in CELLS if grp(t) == g and not t.endswith('-b')]
    acpc[g] = sum(v) / len(v)

ex = {}
# A mean CPU an op per group
amean = {}
for g in ('c1', 'c2', 'c4', 'c8', 'c4s', 'c4r'):
    v = [D[t]['cpu_op'] for t in CELLS if grp(t) == g and not t.endswith('-b')]
    amean[g] = sum(v) / len(v)
lines = ["| cell | server CPU an operation | the group's A mean | excess over it | flush wait-outs an operation | time in the wait-out an operation | time in one wait-out | excess thread CPU a µs of wait-out (the window, a commit) | log writes (`flush_write`), mean |", "|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    r = D[t]; f = r['fields']; ops = wops[t]
    n = dl(f, 'contention_wal_flush_wait_outs'); us = dl(f, 'contention_wal_flush_wait_out_us')
    fw_n, fw_us = flushwrite(t)
    exc = r['cpu_op'] - amean[grp(t)]
    per = (us / n) if n else 0
    ratio = ('%.2f µs a µs' % ((thr[t] / cms[t] - acpc[grp(t)]) / (us / cms[t]))) if us / ops >= 10 else 'under 10 µs an operation, no ratio'
    lines.append("| %s | %s µs | %s µs | %+.0f µs | %.2f times an operation | %s µs | %s µs | %s | %s |" % (
        t, fi(r['cpu_op']), fi(amean[grp(t)]), exc, n / ops, fi(us / ops), fi(per), ratio,
        ('%.1f µs (%s writes)' % (fw_us / fw_n, fi(fw_n))) if fw_n else 'not noted (`relaxed`)'))
    ex[t] = dict(exc=exc, wo=us / ops)
open(OUT + 'cpu.md', 'w').write('\n'.join(lines) + '\n')

# thread table
lines = ["| cell | operations in the window (estimated: the mix's x window / mix) | reactors (the busiest `cores` threads), CPU in the window | reactors, an operation | `kds-wal-writer`, an operation | every other thread, an operation | sum of threads, an operation | harness's server CPU an operation |", "|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    r = D[t]; ops = wops[t]
    cores = {'c1': 1, 'c2': 2, 'c4': 4, 'c8': 8, 'c4s': 4, 'c4r': 4}[grp(t)]
    th = sorted(r['threads'].values(), key=lambda v: -v['on_ns'])
    wr = [v for v in th if v['name'] == 'kds-wal-writer']
    rest = [v for v in th if v['name'] != 'kds-wal-writer']
    re = rest[:cores]
    oth = rest[cores:]
    sr = sum(v['on_ns'] for v in re); sw = sum(v['on_ns'] for v in wr); so = sum(v['on_ns'] for v in oth)
    lines.append("| %s | %s | %.2f s over %d threads | %s µs | %s µs | %s µs | %s µs | %s µs |" % (t, fi(ops), sr / 1e9, len(re), fi(sr / 1e3 / ops), fi(sw / 1e3 / ops), fi(so / 1e3 / ops), fi((sr + sw + so) / 1e3 / ops), fi(r['cpu_op'])))
open(OUT + 'threads.md', 'w').write('\n'.join(lines) + '\n')
print(open(OUT + 'cpu.md').read())
print(open(OUT + 'threads.md').read())

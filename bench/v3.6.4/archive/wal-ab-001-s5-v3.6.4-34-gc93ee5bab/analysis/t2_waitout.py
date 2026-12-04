"""Q6's quantity, the CPU, the spans, ASH. Every ratio's numerator and denominator are deltas over the same two window samples
(per commit, from the spans' own counts), or operations estimated as the mix's x dt / wall (said where used).
Writes tables/{waitout,cpu,threads,spans,ash,ashev,syncs,pool}.md"""
import sys, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

C = {t: Cell(t) for t in CELLS}
info = {}


def thr(c):
    a, b = c.S[0]['threads'], c.S[-1]['threads']
    out = []
    for tid, v in b.items():
        v0 = a.get(tid, [v[0], v[1], 0, 0, 0])
        out.append((v[0], v[2] - v0[2]))
    return out


for t in CELLS:
    c = C[t]
    commits = c.span_delta('commits')[0]
    wo_n = c.meta_delta('contention_wal_flush_wait_outs')
    wo_us = c.meta_delta('contention_wal_flush_wait_out_us')
    cwf = c.wait_delta('commit.wal_flush')
    # the total row against the per-core sum, as a check
    tot = [x for x in c.S[-1]['waits'] if x[0] is None and x[1] == 'commit.wal_flush']
    tot0 = [x for x in c.S[0]['waits'] if x[0] is None and x[1] == 'commit.wal_flush']
    totd = tot[0][3] - tot0[0][3] if tot and tot0 else None
    sa, sb = sp(c.S[0]), sp(c.S[-1])
    w3 = c.span_delta('w3_sync_wait')[1]
    w4 = c.span_delta('w4_sync')[1]
    oth = sum(c.span_delta(n)[1] for n in ('w1_drain', 'w2_flush', 'w5_resume'))
    fwn, fwus = c.span_delta('flush_write')
    th = thr(c)
    reactors = sorted([x for x in th if x[0] != 'kds-wal-writer'], key=lambda x: -x[1])[:c.cores]
    tcpu = sum(x[1] for x in th) / 1e3     # µs
    info[t] = dict(commits=commits, wo_n=wo_n, wo_us=wo_us, cwf=cwf, totd=totd, w3=w3, w4=w4, oth=oth, fwn=fwn, fwus=fwus, tcpu=tcpu,
                   rcpu=sum(x[1] for x in reactors) / 1e3)

# A mean thread CPU a commit per group (the group's two A cells)
acpc = {}
for g in GROUPS:
    v = [info[t]['tcpu'] / info[t]['commits'] for t in CELLS if grp(t) == g and arm_of(t) == 'A']
    acpc[g] = sum(v) / len(v)
L = ["| cell | arm | cores | commits in the window | flush wait-outs (instance) | time in the wait-outs | a wait-out, mean | wait-out a commit | `commit.wal_flush` time (per-core rows summed) | **wait-out share of `commit.wal_flush`** | wait-out share of the reactors' wall time (cores x window) |", "|---|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    c = C[t]; i = info[t]
    L.append("| %s | %s | %d cores | %s commits | %s wait-outs | %.2f s | %s µs | %s µs | %.1f s | **%.1f %%** | %.1f %% |" % (
        t, c.arm, c.cores, fi(i['commits']), fi(i['wo_n']), i['wo_us'] / 1e6, fi(i['wo_us'] / i['wo_n']) if i['wo_n'] else '-', fi(i['wo_us'] / i['commits']),
        i['cwf'] / 1e6, 100.0 * i['wo_us'] / i['cwf'], 100.0 * i['wo_us'] / (c.cores * c.dt * 1e6)))
open(OUT + 'waitout.md', 'w').write('\n'.join(L) + '\n')
print('check total row vs per-core sum (commit.wal_flush):', {t: (info[t]['cwf'], info[t]['totd']) for t in CELLS[:3]})

# cpu
amean = {g: sum(C[t].m['server_cpu_us_per_op'] for t in CELLS if grp(t) == g and arm_of(t) == 'A') / 2 for g in GROUPS}
L = ["| cell | arm | server CPU an operation (harness, whole mix) | the group's A mean | excess over it | log writes (`flush_write`, window) | a log write, mean | thread CPU a commit (window, every thread) | excess thread CPU a commit over the group's A mean | wait-out a commit (window) | excess CPU per µs of wait-out |", "|---|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    c = C[t]; i = info[t]
    cpc = i['tcpu'] / i['commits']
    exc = cpc - acpc[grp(t)]
    wpc = i['wo_us'] / i['commits']
    ratio = ('%.2f µs/µs' % (exc / wpc)) if wpc >= 10 else 'wait-out under 10 µs a commit: no ratio'
    L.append("| %s | %s | %s µs | %s µs | %+.0f µs | %s writes | %.1f µs | %s µs | %+.0f µs | %s µs | %s |" % (
        t, c.arm, fi(c.m['server_cpu_us_per_op']), fi(amean[grp(t)]), c.m['server_cpu_us_per_op'] - amean[grp(t)], fi(i['fwn']), i['fwus'] / i['fwn'] if i['fwn'] else 0,
        fi(cpc), exc, fi(wpc), ratio))
open(OUT + 'cpu.md', 'w').write('\n'.join(L) + '\n')

# spans a commit
L = ["| cell | arm | commits | `w3_sync_wait` + `w4_sync` a commit | `w1_drain` + `w2_flush` + `w5_resume` a commit | log writes a commit |", "|---|---|---|---|---|---|"]
for t in CELLS:
    i = info[t]
    L.append("| %s | %s | %s commits | %s µs (`w3` %s µs, `w4` %s µs) | %s µs | %.2f |" % (
        t, C[t].arm, fi(i['commits']), fi((i['w3'] + i['w4']) / i['commits']), fi(i['w3'] / i['commits']), fi(i['w4'] / i['commits']), fi(i['oth'] / i['commits']), i['fwn'] / i['commits']))
open(OUT + 'spans.md', 'w').write('\n'.join(L) + '\n')

# syncs by length
REG = (("under 512 µs", 0, 8), ("512 µs to 8.2 ms", 9, 12), ("8.2 to 16.4 ms", 13, 13), ("16.4 to 262 ms", 14, 17), ("262 ms and over", 18, 31))
L = ["| cell | arm | log syncs | under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 to 262 ms | **262 ms and over** | a log sync, mean (device time) | slowest transaction (max) |", "|---|---|---|---|---|---|---|---|---|---|"]
sync262 = {}
for t in CELLS:
    c = C[t]
    hi = lambda s: {(r[0], r[1], r[2]): r[3] for r in s['hist']}
    ha, hb = hi(c.S[0]), hi(c.S[-1])
    cnt = [0] * 5
    for (core, n, k), v in hb.items():
        if core is None and n == 'device_sync':
            dv = v - ha.get((core, n, k), 0)
            for i, (_, lo, up) in enumerate(REG):
                if lo <= k <= up:
                    cnt[i] += dv
    sa, sb = sp(c.S[0]), sp(c.S[-1])
    x, y = sb[(None, 'device_sync')], sa[(None, 'device_sync')]
    sync262[t] = cnt[4]
    L.append("| %s | %s | %s syncs | %s syncs | %s syncs | %s syncs | %s syncs | **%s syncs** | %s µs | %.0f ms |" % (t, c.arm, fi(sum(cnt)), *[fi(q) for q in cnt], fi((x[1] - y[1]) / (x[0] - y[0])), c.m['latency']['max_us'] / 1000))
open(OUT + 'syncs.md', 'w').write('\n'.join(L) + '\n')

# ASH
L = ["| cell | arm | ASH samples | by class | `commit.wal_flush` an operation (exact, whole mix) | `sched.run_queue` an operation | `app.lock_wait` an operation | top events |", "|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    c = C[t]; a = c.w['ash']
    cls = {}; ev = {}; tot = 0
    for g in a['groups']:
        cls[g[3]] = cls.get(g[3], 0) + g[4]; ev[g[2]] = ev.get(g[2], 0) + g[4]; tot += g[4]
    ws = {e['name']: e['total_us'] for e in c.m['events']}
    top = sorted(cls.items(), key=lambda kv: -kv[1])[:4]
    tev = sorted(ev.items(), key=lambda kv: -kv[1])[:4]
    L.append("| %s | %s | %s samples (dropped %s) | %s | %s µs | %s µs | %s µs | %s |" % (
        t, c.arm, fi(a['samples']), a['meta'].get('ash_dropped'), ', '.join('%s %.0f %%' % (k, 100.0 * v / tot) for k, v in top),
        fi(ws.get('commit.wal_flush', 0) / c.ops), fi(ws.get('sched.run_queue', 0) / c.ops), fi(ws.get('app.lock_wait', 0) / c.ops),
        ', '.join('%s %.1f %%' % (k, 100.0 * v / tot) for k, v in tev)))
open(OUT + 'ash.md', 'w').write('\n'.join(L) + '\n')

# pool counts, from the side lines that have them
L = ["| cell | arm | window's side lines (of) | lines with the pool counts | first / last such line (s into the window) | `built` first -> last | `taken` first -> last | `pooled` first -> last | `refused` | `overflow` first -> last | `held` max (first -> last) | built / (built + taken), the window | rolls (`wal_rolls`) in the window | first_segment first -> last |", "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
pooldata = {}
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    c = C[t]
    S = side_window(t, c)
    P = [(l['t'], l['pool']) for l in S if l['pool'] and 'wal_pool_taken' in l['pool']]
    g = lambda k, i: int(P[i][1][k])
    first, last = P[0], P[-1]
    d = lambda k: g(k, -1) - g(k, 0)
    held = max(int(p['wal_pool_held']) for _, p in P)
    bt = d('wal_pool_built') + d('wal_pool_taken')
    L.append("| %s | %s | %d | %d | %.0f / %.0f | %d -> %d | %d -> %d | %d -> %d | %d -> %d | %d -> %d | %d (%d -> %d) | %s | %s | %s -> %s |" % (
        t, c.arm, len(S), len(P), first[0] - c.T0, last[0] - c.T0, g('wal_pool_built', 0), g('wal_pool_built', -1), g('wal_pool_taken', 0), g('wal_pool_taken', -1),
        g('wal_pool_pooled', 0), g('wal_pool_pooled', -1), g('wal_pool_refused', 0), g('wal_pool_refused', -1), g('wal_pool_overflow', 0), g('wal_pool_overflow', -1),
        held, g('wal_pool_held', 0), g('wal_pool_held', -1),
        ('%.0f %% (%d of %d)' % (100.0 * d('wal_pool_built') / bt, d('wal_pool_built'), bt)) if bt else 'no body built or taken',
        c.meta_delta('wal_rolls'), P[0][1]['wal_first_segment'], P[-1][1]['wal_first_segment']))
    pooldata[t] = dict(P=[(x[0] - c.T0, {k: int(v) for k, v in x[1].items() if k.startswith(('wal_pool', 'wal_roll_body', 'wal_first', 'wal_seg'))}) for x in P])
open(OUT + 'pool.md', 'w').write('\n'.join(L) + '\n')
json.dump(pooldata, open(OUT + 'pool.json', 'w'))
json.dump({t: dict(sync262=sync262[t], **{k: v for k, v in info[t].items()}) for t in CELLS}, open(OUT + 'info.json', 'w'))
for n in ('waitout', 'cpu', 'spans', 'syncs', 'ash', 'pool'):
    print('##', n); print(open(OUT + n + '.md').read())

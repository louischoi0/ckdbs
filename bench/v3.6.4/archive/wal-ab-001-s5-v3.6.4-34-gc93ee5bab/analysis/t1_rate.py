"""Rate, latency, the groups' A intervals, the device, the rank. Writes tables/{latency,aa,dev,rank,probes,host}.md"""
import sys, json, re
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

C = {t: Cell(t) for t in CELLS}

# --- latency
L = ["| cell | arm | cores | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | operations (whole mix) | failed | checks |", "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    c = C[t]; m = c.m; q = m['latency']
    ok = sum(1 for k in c.o['checks'] if k['ok'])
    L.append("| %s | %s | %d cores | %s tps | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %s µs | %s operations | %d failed | %d of %d checks |" % (
        t, c.arm, c.cores, fi(m['throughput_ops']), q['p0_us'] / 1000, q['p25_us'] / 1000, q['p50_us'] / 1000, q['p95_us'] / 1000, q['p99_us'] / 1000, q['max_us'] / 1000,
        fi(m['server_cpu_us_per_op']), fi(q['ops']), c.o['meta']['mix']['transactions_failed'], ok, len(c.o['checks'])))
open(OUT + 'latency.md', 'w').write('\n'.join(L) + '\n')

# --- device
D = {}
for t in CELLS:
    c = C[t]
    X = [x for x in dev(t) if c.T0 <= x['t'] <= c.T1]
    a, b = X[0], X[-1]
    dtd = b['t'] - a['t']
    d = lambda k: b[k] - a[k]
    S = side_window(t, c)
    sa, sb = S[0], S[-1]
    dts = sb['t'] - sa['t']
    r = dict(dtd=dtd, w=d('w_ios') / dtd, mibs=d('w_sectors') * 512 / MIB / dtd,
             wmean=1000.0 * d('w_ms') / d('w_ios') if d('w_ios') else 0, f=d('f_ios') / dtd,
             fmean=1000.0 * d('f_ms') / d('f_ios') if d('f_ios') else 0,
             fpct=100.0 * d('f_ms') / (dtd * 1000), iopct=100.0 * d('io_ms') / (dtd * 1000),
             rd=(sb['disk'][0] - sa['disk'][0]), rdmib=(sb['disk'][1] - sa['disk'][1]) * 512 / MIB, rdms=sb['disk'][2] - sa['disk'][2], dts=dts)
    D[t] = r
json.dump(D, open(OUT + 'dev.json', 'w'))
L = ["| cell | arm | device writes | bytes the device wrote | a device write, mean | cache flushes | a cache flush, mean | the device flushing | the device with I/O in flight | device reads (side reader, same window) | bytes the device read | a device read, mean |", "|---|---|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    r = D[t]
    L.append("| %s | %s | %s writes/s | %.1f MiB/s | %s µs | %s flushes/s | %s µs | %.1f %% of the time | %.1f %% of the time | %s reads/s | %.1f MiB/s | %s µs |" % (
        t, C[t].arm, fi(r['w']), r['mibs'], fi(r['wmean']), fi(r['f']), fi(r['fmean']), r['fpct'], r['iopct'], fi(r['rd'] / r['dts']), r['rdmib'] / r['dts'],
        fi(1000.0 * r['rdms'] / r['rd']) if r['rd'] else '-'))
open(OUT + 'dev.md', 'w').write('\n'.join(L) + '\n')

# --- A intervals and W / B against them
rate = {t: C[t].m['throughput_ops'] for t in CELLS}
L = ["| group | cores | A (first) | A (last) | A/A interval | width, of the lower | B | B against the interval | W | W against the interval | W against B |", "|---|---|---|---|---|---|---|---|---|---|---|"]
for g in GROUPS:
    a = [t for t in CELLS if grp(t) == g and arm_of(t) == 'A']
    b = [t for t in CELLS if grp(t) == g and arm_of(t) == 'B'][0]
    w = [t for t in CELLS if grp(t) == g and arm_of(t) == 'W'][0]
    ra = [rate[t] for t in a]
    lo, hi = min(ra), max(ra)

    def pos(x):
        if lo <= x <= hi:
            return 'inside'
        return 'above by %s tps (%.0f %% over the high end)' % (fi(x - hi), 100 * (x - hi) / hi) if x > hi else 'below by %s tps (%.0f %% under the low end)' % (fi(lo - x), 100 * (lo - x) / lo)
    L.append("| %s | %d cores | %s tps | %s tps | %s to %s tps | %.0f %% | %s tps | %s | %s tps | %s | %+.0f %% |" % (
        g, cores_of(g), fi(ra[0]), fi(ra[1]), fi(lo), fi(hi), 100 * (hi - lo) / lo, fi(rate[b]), pos(rate[b]), fi(rate[w]), pos(rate[w]), 100 * (rate[w] - rate[b]) / rate[b]))
open(OUT + 'aa.md', 'w').write('\n'.join(L) + '\n')

# A by core count, all four A cells
L = ["| cores | A rates (in cell order) | lowest | highest | spread, of the lowest | B cells | W cells |", "|---|---|---|---|---|---|---|"]
for k in (4, 8):
    a = [t for t in CELLS if cores_of(t) == k and arm_of(t) == 'A']
    ra = [rate[t] for t in a]
    b = [t for t in CELLS if cores_of(t) == k and arm_of(t) == 'B']
    w = [t for t in CELLS if cores_of(t) == k and arm_of(t) == 'W']
    L.append("| %d cores | %s | %s tps | %s tps | %.0f %% | %s | %s |" % (k, ', '.join('%s %s' % (t, fi(rate[t])) for t in a), fi(min(ra)), fi(max(ra)), 100 * (max(ra) - min(ra)) / min(ra),
             ', '.join('%s %s tps' % (t, fi(rate[t])) for t in b), ', '.join('%s %s tps' % (t, fi(rate[t])) for t in w)))
open(OUT + 'aacores.md', 'w').write('\n'.join(L) + '\n')

# rank
def spearman(x, y):
    n = len(x)
    def rk(v):
        o = sorted(range(n), key=lambda i: v[i])
        r = [0] * n
        i = 0
        while i < n:
            j = i
            while j + 1 < n and v[o[j + 1]] == v[o[i]]:
                j += 1
            for q in range(i, j + 1):
                r[o[q]] = (i + j) / 2.0 + 1
            i = j + 1
        return r
    a, b = rk(x), rk(y)
    ma, mb = sum(a) / n, sum(b) / n
    num = sum((p - ma) * (q - mb) for p, q in zip(a, b))
    den = (sum((p - ma) ** 2 for p in a) * sum((q - mb) ** 2 for q in b)) ** 0.5
    return num / den

def logsp(rows, key):
    return spearman([r[1] for r in rows], [r[2] for r in rows])

order = sorted(CELLS, key=lambda t: -rate[t])
L = ["| rank by rate | cell | arm | cores | rate | the device's cache flush, mean | device writes a second | the device flushing | log sync, mean (device time) | probe before the group, syncs in 6 s |", "|---|---|---|---|---|---|---|---|---|---|"]
probes = [l for l in open(R + 'probe.txt')]
pr = {}
names = ['r1c4', 'r1c8', 'r2c4', 'r2c8-first', 'r2c8']
for nme, l in zip(names, probes):
    pr[nme] = int(re.match(r".*syncer: (\d+) syncs", l).group(1))
for i, t in enumerate(order, 1):
    c = C[t]
    n, us = c.span_delta('device_sync')
    sa, sb = sp(c.S[0]), sp(c.S[-1])
    x, y = sb[(None, 'device_sync')], sa[(None, 'device_sync')]
    ms = (x[1] - y[1]) / (x[0] - y[0])
    L.append("| %d | %s | %s | %d cores | %s tps | %s µs | %s writes/s | %.1f %% | %s µs | %s syncs |" % (i, t, c.arm, c.cores, fi(rate[t]), fi(D[t]['fmean']), fi(D[t]['w']), D[t]['fpct'], fi(ms), fi(pr[grp(t)])))
open(OUT + 'rank.md', 'w').write('\n'.join(L) + '\n')
x = [rate[t] for t in CELLS]; y = [D[t]['fmean'] for t in CELLS]
s16 = spearman(y, x)
s4 = spearman([D[t]['fmean'] for t in CELLS if cores_of(t) == 4], [rate[t] for t in CELLS if cores_of(t) == 4])
s8 = spearman([D[t]['fmean'] for t in CELLS if cores_of(t) == 8], [rate[t] for t in CELLS if cores_of(t) == 8])
sw = spearman([D[t]['wmean'] for t in CELLS], x)
sbytes = spearman([D[t]['mibs'] for t in CELLS], x)
sfl = spearman([D[t]['f'] for t in CELLS], x)
# the same over A cells only
At = [t for t in CELLS if arm_of(t) == 'A']
sA = spearman([D[t]['fmean'] for t in At], [rate[t] for t in At])
nonA = [t for t in CELLS if arm_of(t) != 'A']
sN = spearman([D[t]['fmean'] for t in nonA], [rate[t] for t in nonA])
open(OUT + 'spearman.txt', 'w').write(
    "Spearman rank correlation of rate with: cache-flush mean (16 cells) %.2f ; (4-core cells, 8) %.2f ; (8-core cells, 8) %.2f ; A cells only (8) %.2f ; B and W cells only (8) %.2f\n"
    "  device write mean %.2f ; device MiB/s written %.2f ; cache flushes/s %.2f\n" % (s16, s4, s8, sA, sN, sw, sbytes, sfl))
print(open(OUT + 'spearman.txt').read())

# probes
L = ["| before | at (UTC) | syncs in 6 s | of 8.2 ms and over | the device's cache flush, mean | the device's write, mean |", "|---|---|---|---|---|---|"]
for nme, l in zip(['r1c4', 'r1c8', 'r2c4', 'r2c8 (first)', 'r2c8 (after the 75 s wait)'], probes):
    m = re.match(r"(\S+) lone syncer: (\d+) syncs in 6.0 s, 8.2 ms and over (\d+); device: \d+ flushes, (\d+) us a flush, (\d+) us a write", l)
    L.append("| %s | %s | %s syncs | %s syncs | %s µs | %s µs |" % (nme, m.group(1), fi(int(m.group(2))), m.group(3), m.group(4), fi(int(m.group(5)))))
open(OUT + 'probes.md', 'w').write('\n'.join(L) + '\n')

# host
L = ["| cell | began (UTC) | load average at the start (1, 5, 15 min) | at the end | build or test process listed |", "|---|---|---|---|---|"]
for t in CELLS:
    X = open(R + t + '/host.txt').read().strip().split('\n')
    L.append("| %s | %s | %s | %s | %s |" % (t, X[0][11:19], ', '.join(X[1].split()[:3]), ', '.join(X[4].split()[:3]) if len(X) > 4 else '?', ' / '.join(X[2:3] + X[5:6])))
open(OUT + 'host.md', 'w').write('\n'.join(L) + '\n')

for n in ('latency', 'aa', 'aacores', 'dev', 'rank', 'probes', 'host'):
    print('##', n); print(open(OUT + n + '.md').read())

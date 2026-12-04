import json, re, os
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
A = '/home/ukjin/bench-runs/wal-ab-001/s4/an/'
# Corrected in review: written beside this script (the archive's tables/).
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables') + '/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
D = json.load(open(A + 'derived.json'))
fi = lambda x: format(int(round(x)), ',')
grp = lambda t: t.split('-')[0]
CORES = {'c1': 1, 'c2': 2, 'c4': 4, 'c8': 8, 'c4s': 4, 'c4r': 4}

# regimes
lines = ["| cell | seconds in the window | seconds with a log write averaging over 10 µs | commits a second, those seconds | commits a second, the other seconds | a log write, mean, those seconds | a log write, mean, the other seconds | server threads' CPU a second (every thread; `an7.py`), those seconds | server threads' CPU a second, the other seconds |", "|---|---|---|---|---|---|---|---|---|"]
for l in open(A + 'regimes.txt'):
    if 'no flush_write' in l:
        continue
    m = re.match(r"(\S+)\s+secs\s+(\d+) slow\s+(\d+) fast\s+(\d+) \| commits/s slow\s+(\d+) fast\s+(\d+) \| write mean slow\s+([\d.]+) fast\s+([\d.]+) us \| reactor CPU s/s slow\s+([\d.]+) fast\s+([\d.]+)", l)
    t, n, ns, nf, cs, cf, ws, wf, rs, rf = m.groups()
    if int(ns) == 0:
        lines.append("| %s | %s s | 0 s | - | %s commits/s | - | %s µs | - | %s CPU-s/s |" % (t, n, fi(float(cf)), wf, rf))
    else:
        lines.append("| %s | %s s | %s s | %s commits/s | %s commits/s | %s µs | %s µs | %s CPU-s/s | %s CPU-s/s |" % (t, n, ns, fi(float(cs)), fi(float(cf)), ws, wf, rs, rf))
open(OUT + 'regimes.md', 'w').write('\n'.join(lines) + '\n')

# device table
src = open(A + 'devsumm.md').read().strip().split('\n')[2:]
lines = ["| cell | device writes | bytes the device wrote | a device write, mean | cache flushes | a cache flush, mean | the device flushing | the device with I/O in flight |", "|---|---|---|---|---|---|---|---|"]
for l in src:
    c = [x.strip() for x in l.strip('|').split('|')]
    lines.append("| %s | %s | %s | %s | %s | %s | %s | %s |" % (c[0].replace(', its window', ''), c[2], c[3], c[4], c[5], c[6], c[7], c[8]))
open(OUT + 'dev.md', 'w').write('\n'.join(lines) + '\n')

# devbytes
lines = ["| cell | log bytes written (`wal_append_lsn`) | bytes the device wrote | bytes the device wrote that were not the log | rolls | not-log bytes a roll |", "|---|---|---|---|---|---|"]
for l in open(A + 'devbytes.txt'):
    m = re.match(r"(\S+)\s+dt [\d.]+ dev [\d.]+ s \| log (\d+) MiB \(([\d.]+) MiB/s\) \| device (\d+) MiB \(([\d.]+) MiB/s\) \| other (\d+) MiB \(([\d.]+) MiB/s\) \| rolls (\d+) \| other per roll (\d+) MiB", l)
    t, lg, lgs, dv, dvs, ot, ots, rl, pr = m.groups()
    lines.append("| %s | %s MiB (%s MiB/s) | %s MiB (%s MiB/s) | %s MiB (%s MiB/s) | %s rolls | %s MiB |" % (t, fi(float(lg)), lgs, fi(float(dv)), dvs, fi(float(ot)), ots, rl, pr))
open(OUT + 'devbytes.md', 'w').write('\n'.join(lines) + '\n')

# host
lines = ["| cell | began (UTC) | load average at the start (1, 5, 15 min) | at the end | process matching `cc1plus`, `cmake --build`, `ctest`, `kds_tests` |", "|---|---|---|---|---|"]
for t in CELLS:
    L = open(R + t + '/host.txt').read().strip().split('\n')
    a = L[1].split()[:3]; b = L[4].split()[:3]
    lines.append("| %s | %s | %s | %s | %s |" % (t, L[0][11:19], ', '.join(a), ', '.join(b), 'one: the launching shell, pid %s, at the start and the end' % L[2].split()[0]))
open(OUT + 'host.md', 'w').write('\n'.join(lines) + '\n')

# pool
lines = ["| cell | sampler's session on core | pool counts read | `wal_pool_pooled` | `_taken` | `_refused` | `_overflow` | `_held` | `_built` (window start to end) | `*.body` files, the most seen in the cell's `wal_dir` |", "|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    if not t.endswith('-b'):
        continue
    S = [json.loads(l) for l in open(R + t + '/gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s]
    cores = sorted(set(s['meta'].get('core') for s in S))
    pf = open(R + t + '.poolfiles').read().split()[0].split('=')[1]
    f = D[t]['fields']
    if 'wal_pool_pooled' in f:
        g = lambda k: '%s to %s' % (f[k][0], f[k][1])
        lines.append("| %s | %s | read | %s | %s | %s | %s | %s | %s | %s files |" % (t, '/'.join(cores), g('wal_pool_pooled'), g('wal_pool_taken'), g('wal_pool_refused'), g('wal_pool_overflow'), g('wal_pool_held'), g('wal_pool_built'), pf))
    else:
        lines.append("| %s | %s | **not read: the sampler's session was never on core 0, and the counts are printed on core 0 only** | - | - | - | - | - | - | %s files |" % (t, ', '.join(cores), pf))
open(OUT + 'pool.md', 'w').write('\n'.join(lines) + '\n')

# wait-out share
# Corrected in review: the denominator was eqbench's `commit.wal_flush` total
# over the whole mix (30 s) against a numerator over the window (27 s); it is
# now the same window's `sys.wait_stats` delta (the per-core rows, summed).
lines = ["| cell | time in the wait-out, whole window | of the reactors' wall time (`cores` x the window) | of the `commit.wal_flush` time (the window's `sys.wait_stats` delta) |", "|---|---|---|---|"]
for t in CELLS:
    if grp(t) in ('c1', 'c4r'):
        continue
    r = D[t]; f = r['fields']
    us = f['contention_wal_flush_wait_out_us'][1] - f['contention_wal_flush_wait_out_us'][0]
    w = json.load(open(R + t + '/window.json'))
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(R + t + '/gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    wa = {(x[0], x[1]): x[3] for x in S[0]['waits']}
    cw = sum(x[3] - wa.get((x[0], x[1]), 0) for x in S[-1]['waits'] if x[0] is not None and x[1] == 'commit.wal_flush')
    lines.append("| %s | %.2f s | %.1f %% | %.1f %% |" % (t, us / 1e6, 100.0 * us / (CORES[grp(t)] * r['dt'] * 1e6), 100.0 * us / cw))
open(OUT + 'waitshare.md', 'w').write('\n'.join(lines) + '\n')

# probes
lines = ["| before | at (UTC) | syncs in 6 s | of 8.2 ms and over | the device's cache flush, mean | the device's write, mean |", "|---|---|---|---|---|---|"]
names = ['c1', 'c2', 'c4 (first)', 'c4 (second)', 'c8', 'c4s', 'c4r']
for nme, l in zip(names, open(R + 'probe.txt')):
    m = re.match(r"(\S+) lone syncer: (\d+) syncs in 6.0 s, 8.2 ms and over (\d+); device: \d+ flushes, (\d+) us a flush, (\d+) us a write", l)
    lines.append("| %s | %s | %s syncs | %s syncs | %s µs | %s µs |" % (nme, m.group(1), fi(int(m.group(2))), m.group(3), m.group(4), fi(int(m.group(5)))))
open(OUT + 'probes.md', 'w').write('\n'.join(lines) + '\n')
for n in ('regimes', 'dev', 'devbytes', 'host', 'pool', 'waitshare', 'probes'):
    print(open(OUT + n + '.md').read())

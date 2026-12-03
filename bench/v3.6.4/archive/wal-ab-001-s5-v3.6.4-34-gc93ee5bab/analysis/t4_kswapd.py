"""kswapd and the host's memory over each window; the segment files' cache loss against it; the cache share by depth behind the tail.
Writes tables/{kswapd.md, depth.md}. Deltas are over the side lines inside the window (the same two ends as every other window table, to within a second)."""
import sys, re, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

C = {t: Cell(t) for t in CELLS}
PG = 4096.0
L = ["| cell | arm | side lines in the window | window (s) | pages kswapd took (`pgsteal_kswapd`) | = bytes | pages kswapd scanned | direct reclaim (pages stolen) | file pages refaulted | MemFree at the first line | at the last line | lowest MemFree in the window | segment files' cache dropped (bytes, files present in two successive lines) | that, as a share of what kswapd took |", "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
tab = {}
for t in CELLS:
    c = C[t]
    S = side_window(t, c)
    a, b = S[0], S[-1]
    dts = b['t'] - a['t']
    v = lambda k: b['vm'][k] - a['vm'][k]
    st = v('pgsteal_kswapd')
    drop = 0
    for p, q in zip(S, S[1:]):
        pm = {(f[0], f[1]): f[3] for f in p['files']}
        for f in q['files']:
            key = (f[0], f[1])
            if key in pm and f[3] < pm[key]:
                drop += pm[key] - f[3]
    mem = [l['vm']['MemFree'] for l in S]
    tab[t] = dict(st=st, drop=drop, dts=dts)
    L.append("| %s | %s | %d lines | %.0f s | %s pages | %.0f MiB | %s pages | %s pages | %s pages | %.2f GiB | %.2f GiB | %.2f GiB | %.0f MiB | %.0f %% |" % (
        t, c.arm, len(S), dts, fi(st), st * PG / MIB, fi(v('pgscan_kswapd')), fi(v('pgsteal_direct')), fi(v('workingset_refault_file')),
        a['vm']['MemFree'] / 1048576.0, b['vm']['MemFree'] / 1048576.0, min(mem) / 1048576.0, drop / MIB, 100.0 * drop / (st * PG) if st else 0))
open(OUT + 'kswapd.md', 'w').write('\n'.join(L) + '\n')

# totals by arm
for arm in 'ABW':
    ts = [t for t in CELLS if arm_of(t) == arm]
    st = sum(tab[t]['st'] for t in ts); dr = sum(tab[t]['drop'] for t in ts); d = sum(tab[t]['dts'] for t in ts)
    print('arm', arm, 'pages stolen %s = %.0f MiB over %.0f s = %.1f MiB/s; segment-file cache dropped %.0f MiB (%.0f %%)' % (fi(st), st * PG / MIB, d, st * PG / MIB / d, dr / MIB, 100.0 * dr / (st * PG)))

# depth behind the tail
acc = {arm: {} for arm in 'ABW'}
for t in CELLS:
    c = C[t]
    for l in side(t):
        if not (c.T0 <= l['t'] <= c.T1):
            continue
        ks = sorted((int(m.group(1)), f) for f in l['files'] for m in [re.fullmatch(r"wal-\d+-(\d+)\.log", f[0])] if m)
        if not ks:
            continue
        top = ks[-1][0]
        for k, f in ks:
            acc[c.arm].setdefault(top - k, []).append(f[3] / f[2])
L = ["| segments behind the tail (0 = the highest-numbered `wal-*.log`) | A: mean share in cache (segment-seconds) | B | W |", "|---|---|---|---|"]
for dpt in range(0, 8):
    cell = lambda arm: ('%.0f %% (%d)' % (100 * sum(acc[arm][dpt]) / len(acc[arm][dpt]), len(acc[arm][dpt]))) if dpt in acc[arm] else '-'
    L.append("| %d segments | %s | %s | %s |" % (dpt, cell('A'), cell('B'), cell('W')))
open(OUT + 'depth.md', 'w').write('\n'.join(L) + '\n')
# rolls over the same side-line window (a segment named wal-*-*.log first seen inside it), and the stolen bytes a roll
for arm in 'ABW':
    ts = [t for t in CELLS if arm_of(t) == arm]
    rolls = 0; secs = 0.0; st = 0
    for t in ts:
        c = C[t]
        Lc = side(t)
        S = side_window(t, c)
        before = set()
        for l in Lc:
            if l['t'] < S[0]['t']:
                before |= {f[0] for f in l['files']}
        seen = set(before)
        for l in S:
            for f in l['files']:
                if re.fullmatch(r"wal-\d+-\d+\.log", f[0]) and f[0] not in seen:
                    rolls += 1
                seen.add(f[0])
        secs += S[-1]['t'] - S[0]['t']; st += tab[t]['st']
    print('arm', arm, 'segments first seen as .log in the side window: %d over %.0f s = one every %.1f s; kswapd took %.0f MiB = %.0f MiB a roll' % (rolls, secs, secs / rolls, st * PG / MIB, st * PG / MIB / rolls))
for n in ('kswapd', 'depth'):
    print('##', n); print(open(OUT + n + '.md').read())

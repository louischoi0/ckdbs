"""Q6's quantity both ways, the wait-out against the commit's own spans, and the taken bodies' residency at their last sighting.
Writes tables/{q6.md, takenbodies.md}."""
import sys, re, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

info = json.load(open(OUT + 'info.json'))
C = {t: Cell(t) for t in CELLS}
L = ["| cell | arm | cores | wait-out time (window, instance) | `commit.wal_flush` time (window, per-core rows) | **share A: wait-out / `commit.wal_flush`** | the commit's spans a commit, `w1`..`w5` summed | wait-out a commit | **share B: wait-out a commit / the commit's spans a commit** | the commit's own `w1`+`w2`+`w5` over the wait-out (the most of the wait-out a commit's own path can hold) | wait-out share of the reactors' wall time | Q6 bar |", "|---|---|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    c = C[t]; i = info[t]
    spans = (i['w3'] + i['w4'] + i['oth']) / i['commits']
    wpc = i['wo_us'] / i['commits']
    L.append("| %s | %s | %d cores | %.2f s | %.1f s | **%.1f %%** | %s µs | %s µs | **%.1f %%** | %s | %.1f %% | %s |" % (
        t, c.arm, c.cores, i['wo_us'] / 1e6, i['cwf'] / 1e6, 100.0 * i['wo_us'] / i['cwf'], fi(spans), fi(wpc), 100.0 * wpc / spans,
        ('%.0f %%' % (100.0 * i['oth'] / i['wo_us'])) if i['wo_us'] > 1e6 else 'wait-out under 1 s',
        100.0 * i['wo_us'] / (c.cores * c.dt * 1e6), 'under a quarter'))
open(OUT + 'q6.md', 'w').write('\n'.join(L) + '\n')
print(open(OUT + 'q6.md').read())

# taken bodies: the last sighting's cache bytes by outcome
L = ["| cell | arm | body (inode) | last sighting: MiB of 64 in the cache | outcome | the first segment name it took |", "|---|---|---|---|---|---|"]
sums = {'B': {'taken': [], 'gone': []}, 'W': {'taken': [], 'gone': []}}
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    Lc = [l for l in side(t) if l['t'] <= C[t].T1]   # up to the window's end (the stop's checkpoint pools bodies after it)
    last = {}; took = {}
    for i, l in enumerate(Lc):
        for name, ino, size, rs in l['files']:
            if name.startswith('pool-'):
                last[ino] = (i, name, size, rs)
    for i, l in enumerate(Lc):
        for name, ino, size, rs in l['files']:
            if name.startswith('wal-') and ino in last and i > last[ino][0] and ino not in took:
                took[ino] = name
    for ino, v in sorted(last.items(), key=lambda kv: kv[1][0]):
        out = 'taken' if ino in took else 'gone'
        sums[C[t].arm][out].append(v[3] / MIB)
        L.append("| %s | %s | %s (%d) | %.0f MiB | %s | %s |" % (t, C[t].arm, v[1], ino, v[3] / MIB, out, took.get(ino, '-')))
open(OUT + 'takenbodies.md', 'w').write('\n'.join(L) + '\n')
for arm in 'BW':
    for o in ('taken', 'gone'):
        v = sums[arm][o]
        print(arm, o, 'n=%d' % len(v), 'MiB:', ' '.join('%.0f' % x for x in v), '| mean %.1f' % (sum(v) / max(len(v), 1)))

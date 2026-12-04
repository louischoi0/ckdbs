"""How far behind the tail a segment is when it first shows under a pool-*.body name, and how many seconds a body waited
from its first sighting to its take. Writes tables/depthatpool.md.
N of pool-0-N.body is the pool's serial (PoolFileName(core_id_, serial + tried++)), read here as the segment number: the two
are equal in every body of this pass only because every retirement from segment 0 on was pooled (checked in review against
each inode's earlier wal-0-N.log name); a pass with an overflow or a refusal before a pooling would need that lookup instead."""
import sys, re, json, statistics
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

L = ["| cell | arm | bodies first seen under a pool name | segments behind the tail at the first sighting | seconds from the first sighting to the first line showing it as a segment (taken) |", "|---|---|---|---|---|"]
alld = {'B': [], 'W': []}
allw = {'B': [], 'W': []}
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    Lc = [l for l in side(t) if l['t'] <= Cell(t).T1]   # up to the window's end
    first = {}
    for i, l in enumerate(Lc):
        segs = [int(m.group(1)) for f in l['files'] for m in [re.fullmatch(r"wal-\d+-(\d+)\.log", f[0])] if m]
        top = max(segs) if segs else None
        for f in l['files']:
            m = re.fullmatch(r"pool-\d+-(\d+)\.body", f[0])
            if m and f[1] not in first and top is not None:
                first[f[1]] = (i, int(m.group(1)), top - int(m.group(1)), l['t'])
    waits = []
    for ino, (i, n, dpt, t0) in first.items():
        for l in Lc[i + 1:]:
            if any(f[1] == ino and f[0].startswith('wal-') for f in l['files']):
                waits.append(l['t'] - t0)
                break
    ds = sorted(v[2] for v in first.values())
    alld[arm_of(t)] += ds
    allw[arm_of(t)] += waits
    L.append("| %s | %s | %d bodies | %s | %s |" % (t, arm_of(t), len(first), ', '.join(str(d) for d in ds), ', '.join('%.0f s' % w for w in sorted(waits)) or '-'))
open(OUT + 'depthatpool.md', 'w').write('\n'.join(L) + '\n')
print('\n'.join(L))
for arm in 'BW':
    d = alld[arm]; w = allw[arm]
    print(arm, 'depth at first sighting: n=%d min %d median %s max %d | wait to take: n=%d mean %.1f s' % (len(d), min(d), statistics.median(d), max(d), len(w), sum(w) / max(len(w), 1)))

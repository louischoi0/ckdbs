"""Rolls in each window by the files' own evidence (segment first seen inside the window; its inode seen earlier under a pool-*.body
name = a taken body, a lower bound since a take inside one sampling second is missed) beside the pool counters where the window has them,
and the log syncs of 262 ms and over beside it. Writes tables/{taken.md, h5.md}."""
import sys, re, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

C = {t: Cell(t) for t in CELLS}
info = json.load(open(OUT + 'info.json'))
pool = json.load(open(OUT + 'pool.json'))
L = ["| cell | arm | rolls in the window (`wal_rolls`) | segments first seen in the window (files) | of them taken (inode seen under a `pool-*.body` name) | not taken | share taken | window: every body taken? | log syncs of 262 ms and over | the group's A cells (262 ms and over) | slowest transaction | the group's A cells (max) |", "|---|---|---|---|---|---|---|---|---|---|---|---|"]
tk = {}
for t in CELLS:
    c = C[t]
    Lc = side(t)
    poolino = set(); first = {}
    for l in Lc:
        for f in l['files']:
            if f[0].startswith('pool-'):
                poolino.add(f[1])
        for f in l['files']:
            m = re.fullmatch(r"wal-\d+-(\d+)\.log(\.tmp)?", f[0])
            if m:
                k = int(m.group(1))
                if k not in first:
                    first[k] = (l['t'], f[1], f[1] in poolino)
    inw = [k for k, v in first.items() if c.T0 <= v[0] <= c.T1]
    # a segment first seen as .tmp before the window is the window's next roll: count by the .log's first sight instead
    firstlog = {}
    poolino = set()
    for l in Lc:
        for f in l['files']:
            if f[0].startswith('pool-'):
                poolino.add(f[1])
        for f in l['files']:
            m = re.fullmatch(r"wal-\d+-(\d+)\.log", f[0])
            if m:
                k = int(m.group(1))
                if k not in firstlog:
                    firstlog[k] = (l['t'], f[1], f[1] in poolino)
    rl = [k for k, v in firstlog.items() if c.T0 <= v[0] <= c.T1]
    nt = sum(1 for k in rl if firstlog[k][2])
    tk[t] = (len(rl), nt)
    a = [x for x in CELLS if grp(x) == grp(t) and arm_of(x) == 'A']
    m262 = info[t]['sync262']
    mx = lambda x: C[x].m['latency']['max_us'] / 1000
    L.append("| %s | %s | %d rolls | %d segments | %d bodies | %d bodies | %s | %s | %d syncs | %s | %.0f ms | %s |" % (
        t, c.arm, c.meta_delta('wal_rolls'), len(rl), nt, len(rl) - nt, ('%.0f %%' % (100.0 * nt / len(rl))) if rl else '-',
        ('yes' if rl and nt == len(rl) else 'no') if arm_of(t) != 'A' else '(no pool)', m262,
        ', '.join('%d syncs' % info[x]['sync262'] for x in a), mx(t), ', '.join('%.0f ms' % mx(x) for x in a)))
open(OUT + 'taken.md', 'w').write('\n'.join(L) + '\n')
print(open(OUT + 'taken.md').read())

# H5 table: the counters over the lines that have them, beside the files' reading, and the cell's last counter line
L = ["| cell | arm | window lines with the counters (of 27) | window `built` / `taken` (counters, those lines only) | built share (counters) | the cell's last line with counters (whole cell): `built`, `taken`, `pooled`, `refused`, `overflow`, `held` | files' reading: segments first seen in the window / taken | verdict by plan.md |", "|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    c = C[t]
    P = pool[t]['P']
    Pl = [l for l in side(t) if l['pool'] and 'wal_pool_taken' in l['pool']]
    last = Pl[-1]['pool']
    maxheld = max(int(l['pool']['wal_pool_held']) for l in Pl)
    maxover = max(int(l['pool']['wal_pool_overflow']) for l in Pl)
    maxref = max(int(l['pool']['wal_pool_refused']) for l in Pl)
    print(t, 'whole cell, lines with counters %d: max held %d, max overflow %d, max refused %d' % (len(Pl), maxheld, maxover, maxref))
    d = lambda k: P[-1][1][k] - P[0][1][k]
    bt = d('wal_pool_built') + d('wal_pool_taken')
    cov = len(P)
    if cov >= 24:
        verd = 'not held: built is %.0f %% of built + taken (%d of %d)' % (100.0 * d('wal_pool_built') / bt, d('wal_pool_built'), bt) if bt and d('wal_pool_built') * 10 >= bt else ('held' if bt else 'no roll')
    else:
        verd = 'coverage too thin: %d lines, %d body(ies) counted' % (cov, bt)
    L.append("| %s | %s | %d lines | %d built / %d taken | %s | built %s, taken %s, pooled %s, refused %s, overflow %s, held %s | %d segments / %d taken | %s |" % (
        t, c.arm, cov, d('wal_pool_built'), d('wal_pool_taken'), ('%.0f %%' % (100.0 * d('wal_pool_built') / bt)) if bt else '-',
        last['wal_pool_built'], last['wal_pool_taken'], last['wal_pool_pooled'], last['wal_pool_refused'], last['wal_pool_overflow'], last['wal_pool_held'],
        tk[t][0], tk[t][1], verd))
open(OUT + 'h5.md', 'w').write('\n'.join(L) + '\n')
print(open(OUT + 'h5.md').read())
# the coverage by core in each cell
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    from collections import Counter
    c = C[t]
    S = side_window(t, c)
    print(t, Counter(l['pool_core'] for l in S))

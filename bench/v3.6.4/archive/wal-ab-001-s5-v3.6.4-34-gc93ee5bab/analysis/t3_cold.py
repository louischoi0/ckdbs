"""The cold-body question, from per-second flush_write and the side reader's `files` and `disk`.
Writes tables/{persecond-<cell>.txt, slow.md, direct.md, bodies.md, bodylist.md, reads.md, age.md, taken.md}.

Definitions (fixed in the script, not moved after the data):
- a second is slow when its flush_write mean (all cores, between two gc samples) is over 10 us (plan.md);
- the tail is the highest-numbered `wal-*-*.log` (not `.tmp`) in the side line that falls inside the second
  (the last one when two do); the segment is 64 MiB; written-in-segment = wal_append_lsn (interpolated to the
  line's time) - K x 64 MiB, K the tail's number (checked: the segment number is floor(lsn / 64 MiB));
- a taken inode: the tail's inode was seen under a `pool-*.body` name in an earlier or this line of the cell
  (inode reuse by the file system makes any wider rule false: it names 1 to 2 segments of an A cell that has no pool);
  a take inside one sampling second is missed, so the count is a lower bound.
"""
import sys, re, json, statistics
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

SEG = 67108864
THR = 10.0
C = {t: Cell(t) for t in CELLS}
res = {}
slow_rows = []
poolbodies = {}
for t in CELLS:
    c = C[t]
    L = side(t)
    rows = c.seconds()
    lsn = [(s['t'], int(s['meta']['wal_append_lsn'])) for s in c.S]
    disk_r = [(l['t'], l['disk'][0]) for l in L]
    disk_s = [(l['t'], l['disk'][1]) for l in L]
    poolino = set()
    out = []
    for r in rows:
        for l in L:
            if l['t'] <= r['t1']:
                for f in l['files']:
                    if f[0].startswith('pool-'):
                        poolino.add(f[1])
        ls = [l for l in L if r['t0'] < l['t'] <= r['t1']]
        reads = interp(disk_r, r['t1']) - interp(disk_r, r['t0'])
        sect = interp(disk_s, r['t1']) - interp(disk_s, r['t0'])
        d = dict(t=r['t1'] - c.T0, n=r['n'], mean=r['mean'], commits=r['commits'], reads=reads, sect=sect, tail=None)
        if ls:
            l = ls[-1]
            segs = sorted([(int(m.group(1)), f) for f in l['files'] for m in [re.fullmatch(r"wal-\d+-(\d+)\.log", f[0])] if m])
            if segs:
                k, f = segs[-1]
                la = interp(lsn, l['t'])
                written = la - k * SEG
                d.update(tail=f[0], ino=f[1], res=f[3], size=f[2], k=k, written=written, ahead=f[3] - written, taken=f[1] in poolino,
                         floor_ok=(0 <= written <= SEG * 1.05))
        d['slow'] = d['n'] > 0 and d['mean'] > THR
        out.append(d)
    res[t] = out
    with open(OUT + 'persecond-%s.txt' % t, 'w') as fo:
        fo.write('# %s: sec = seconds into the window (end of the second); fw = log writes, mean us; tail = highest-numbered wal-*.log in the side line of that second;\n'
                 '# res/written/ahead in MiB (ahead = cached bytes less bytes written into the segment); T = tail inode seen under a pool-*.body name; reads = device reads completed, sect_MiB = MiB read\n' % t)
        fo.write('sec   fw_n  fw_mean_us  slow  commits  tail            res  written  ahead  T  reads  read_MiB\n')
        for d in out:
            if d['tail'] is None:
                fo.write('%4.0f %6d %10.1f  %-4s %7d  (no side line / tail)\n' % (d['t'], d['n'], d['mean'], 'SLOW' if d['slow'] else '', d['commits']))
            else:
                fo.write('%4.0f %6d %10.1f  %-4s %7d  %-14s %4d %8.1f %6.1f  %s %6d %8.2f\n' % (
                    d['t'], d['n'], d['mean'], 'SLOW' if d['slow'] else '', d['commits'], d['tail'], d['res'] / MIB, d['written'] / MIB, d['ahead'] / MIB,
                    'T' if d['taken'] else '-', d['reads'], d['sect'] * 512 / MIB))

# --- slow seconds per cell, by group
L = ["| cell | arm | seconds in the window | seconds with a log write | **slow seconds (mean over 10 µs)** | window `flush_write` mean | mean in the slow seconds | mean in the other seconds | device reads a second, slow seconds | device reads a second, other seconds | MiB read a second, slow seconds | MiB read a second, other seconds |", "|---|---|---|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    c = C[t]; o = res[t]
    wn = [d for d in o if d['n'] > 0]
    sl = [d for d in wn if d['slow']]
    ot = [d for d in wn if not d['slow']]
    fn, fus = c.span_delta('flush_write')
    mn = lambda X: (sum(d['n'] * d['mean'] for d in X) / max(sum(d['n'] for d in X), 1))
    avg = lambda X, k: (sum(d[k] for d in X) / len(X)) if X else None
    L.append("| %s | %s | %d s | %d s | **%d s** | %.1f µs | %s | %s | %s | %s | %s | %s |" % (
        t, c.arm, len(o), len(wn), len(sl), fus / fn if fn else 0,
        ('%.1f µs' % mn(sl)) if sl else '-', '%.2f µs' % mn(ot),
        ('%s reads/s' % fi(avg(sl, 'reads'))) if sl else '-', '%s reads/s' % fi(avg(ot, 'reads')),
        ('%.2f MiB/s' % (avg(sl, 'sect') * 512 / MIB)) if sl else '-', '%.2f MiB/s' % (avg(ot, 'sect') * 512 / MIB)))
open(OUT + 'slow.md', 'w').write('\n'.join(L) + '\n')

# --- slow by group, W against B
L = ["| group | cores | B slow seconds | W slow seconds | W under a quarter of B's | B window `flush_write` mean | W window `flush_write` mean (under 10 µs) | A cells' slow seconds (first, last) |", "|---|---|---|---|---|---|---|---|"]
sc = {}
for t in CELLS:
    sc[t] = sum(1 for d in res[t] if d['slow'])
wm = {}
for t in CELLS:
    n, us = C[t].span_delta('flush_write')
    wm[t] = us / n
for g in GROUPS:
    b = [t for t in CELLS if grp(t) == g and arm_of(t) == 'B'][0]
    w = [t for t in CELLS if grp(t) == g and arm_of(t) == 'W'][0]
    a = [t for t in CELLS if grp(t) == g and arm_of(t) == 'A']
    L.append("| %s | %d cores | %d s | %d s | %s | %.1f µs | %.1f µs | %d s, %d s |" % (g, cores_of(g), sc[b], sc[w], 'yes' if sc[w] < sc[b] / 4.0 else 'no', wm[b], wm[w], sc[a[0]], sc[a[1]]))
open(OUT + 'slowgroup.md', 'w').write('\n'.join(L) + '\n')

# --- direct evidence: slow x (tail taken?) x (tail short of its size?) and cached ahead of the head
L = ["| cell | arm | seconds with a tail line | slow, tail a taken inode | slow, tail not taken | other, tail a taken inode | other, tail not taken | slow seconds, tail short of 64 MiB in cache | other seconds, tail short of 64 MiB in cache | cached ahead of the write head, median (MiB): slow seconds | : other seconds, tail taken | : other seconds, tail not taken |", "|---|---|---|---|---|---|---|---|---|---|---|---|"]
tot = dict(st=0, sn=0, ot=0, on=0)
for t in CELLS:
    o = [d for d in res[t] if d['tail'] and d['n'] > 0]
    sl = [d for d in o if d['slow']]
    ot = [d for d in o if not d['slow']]
    cnt = lambda X, f: sum(1 for d in X if f(d))
    med = lambda X: ('%.0f MiB' % (statistics.median([d['ahead'] for d in X]) / MIB)) if X else '-'
    short = lambda X: '%d of %d s' % (cnt(X, lambda d: d['res'] < d['size']), len(X))
    st, sn = cnt(sl, lambda d: d['taken']), cnt(sl, lambda d: not d['taken'])
    ott, on = cnt(ot, lambda d: d['taken']), cnt(ot, lambda d: not d['taken'])
    L.append("| %s | %s | %d s | %d s | %d s | %d s | %d s | %s | %s | %s | %s | %s |" % (
        t, C[t].arm, len(o), st, sn, ott, on, short(sl), short(ot), med(sl), med([d for d in ot if d['taken']]), med([d for d in ot if not d['taken']])))
    if arm_of(t) != 'A':
        tot['st'] += st; tot['sn'] += sn; tot['ot'] += ott; tot['on'] += on
open(OUT + 'direct.md', 'w').write('\n'.join(L) + '\n')
open(OUT + 'direct_total.txt', 'w').write('B and W cells, 8 cells: slow & taken %(st)d, slow & not taken %(sn)d, other & taken %(ot)d, other & not taken %(on)d\n' % tot)

# --- the same for B alone and W alone
for arm in ('B', 'W', 'A'):
    z = dict(st=0, sn=0, ot=0, on=0)
    for t in CELLS:
        if C[t].arm != arm:
            continue
        for d in res[t]:
            if not d['tail'] or d['n'] == 0:
                continue
            k = ('s' if d['slow'] else 'o') + ('t' if d['taken'] else 'n')
            z[k] += 1
    print('arm', arm, z)

# --- reads in B's slow seconds against its other seconds (condition ii of the cold-body rule), over the B cells
for arm in ('B', 'W'):
    rs = []; ro = []
    for t in CELLS:
        if C[t].arm != arm:
            continue
        for d in res[t]:
            if d['n'] == 0:
                continue
            (rs if d['slow'] else ro).append(d['sect'])
    print('arm', arm, 'sectors read a second: slow seconds n=%d mean %.0f (%.2f MiB/s) | other seconds n=%d mean %.0f (%.2f MiB/s)' % (
        len(rs), sum(rs) / max(len(rs), 1), sum(rs) / max(len(rs), 1) * 512 / MIB, len(ro), sum(ro) / max(len(ro), 1), sum(ro) / max(len(ro), 1) * 512 / MIB))
for g in GROUPS:
    pass

# --- pool bodies: bytes in the cache at the last line that shows each, and what became of it
L = ["| cell | arm | pool bodies seen | cached at the last sighting: 64 MiB (full) | 1 to 63 MiB | 0 MiB | seen once only | last-sighting MiB, in order | taken after (inode seen again as a segment) | gone (not seen again) |", "|---|---|---|---|---|---|---|---|---|---|"]
allb = {'B': [], 'W': []}
for t in CELLS:
    if arm_of(t) == 'A':
        continue
    Lc = [l for l in side(t) if l['t'] <= C[t].T1]   # up to the window's end: the stop's own checkpoint pools bodies after it
    last = {}; nseen = {}; firsttake = {}
    for i, l in enumerate(Lc):
        for name, ino, size, rs_ in l['files']:
            if name.startswith('pool-'):
                last[ino] = (i, name, size, rs_)
                nseen[ino] = nseen.get(ino, 0) + 1
    for i, l in enumerate(Lc):
        for name, ino, size, rs_ in l['files']:
            if name.startswith('wal-') and ino in last and i > last[ino][0]:
                firsttake.setdefault(ino, name)
    ents = sorted(last.items(), key=lambda kv: kv[1][0])
    full = sum(1 for _, v in ents if v[3] >= v[2]); zero = sum(1 for _, v in ents if v[3] == 0)
    part = len(ents) - full - zero
    once = sum(1 for i_, _ in ents if nseen[i_] == 1)
    taken = sum(1 for i_, _ in ents if i_ in firsttake)
    for _, v in ents:
        allb[C[t].arm].append(v[3] / MIB)
    L.append("| %s | %s | %d bodies | %d bodies | %d bodies | %d bodies | %d bodies | %s | %d bodies | %d bodies |" % (t, C[t].arm, len(ents), full, part, zero, once, ' '.join('%.0f' % (v[3] / MIB) for _, v in ents) + ' MiB', taken, len(ents) - taken))
open(OUT + 'bodies.md', 'w').write('\n'.join(L) + '\n')
for arm in ('B', 'W'):
    v = allb[arm]
    print('pool bodies, arm', arm, 'n', len(v), 'full', sum(1 for x in v if x >= 63.99), 'partial', sum(1 for x in v if 0 < x < 63.99), 'zero', sum(1 for x in v if x == 0), 'mean MiB %.1f' % (sum(v) / max(len(v), 1)))

# --- cache of segments by age since they stopped being the tail (all arms), over each cell's lines inside the window
BINS = [(0, 3), (3, 6), (6, 9), (9, 12), (12, 18), (18, 40)]
acc = {arm: {b: [] for b in BINS} for arm in 'ABW'}
for t in CELLS:
    c = C[t]
    Lc = side(t)
    became = {}   # segment number -> time when a higher-numbered .log first appeared
    for l in Lc:
        ks = sorted(int(m.group(1)) for f in l['files'] for m in [re.fullmatch(r"wal-\d+-(\d+)\.log", f[0])] if m)
        if not ks:
            continue
        top = ks[-1]
        for k in ks[:-1]:
            became.setdefault(k, l['t'])
    for l in Lc:
        if not (c.T0 <= l['t'] <= c.T1):
            continue
        for f in l['files']:
            m = re.fullmatch(r"wal-\d+-(\d+)\.log", f[0])
            if not m:
                continue
            k = int(m.group(1))
            if k in became and l['t'] >= became[k]:
                age = l['t'] - became[k]
                for b in BINS:
                    if b[0] <= age < b[1]:
                        acc[c.arm][b].append(f[3] / f[2])
L = ["| age since the segment stopped being the highest-numbered `wal-*.log` | A: mean share of its 64 MiB in the page cache (segment-seconds) | B | W |", "|---|---|---|---|"]
for b in BINS:
    cell = lambda arm: ('%.0f %% (%d)' % (100 * sum(acc[arm][b]) / len(acc[arm][b]), len(acc[arm][b]))) if acc[arm][b] else '-'
    L.append("| %d to %d s | %s | %s | %s |" % (b[0], b[1], cell('A'), cell('B'), cell('W')))
open(OUT + 'age.md', 'w').write('\n'.join(L) + '\n')
json.dump({t: [{k: v for k, v in d.items()} for d in res[t]] for t in CELLS}, open(OUT + 'persecond.json', 'w'))
for n in ('slow', 'slowgroup', 'direct', 'bodies', 'age'):
    print('##', n); print(open(OUT + n + '.md').read())
print(open(OUT + 'direct_total.txt').read())

#!/usr/bin/env python3
"""WAL-AG-001-S0: count an strace -f -tt -y trace's writes and syncs by file.

Usage: s0_count.py <trace.txt> <skip_seconds> [<end_trim_seconds>]
The first skip_seconds (mount) and the last end_trim_seconds (shutdown) are
left out, so the window is the quiet one. Prints, per file: write calls,
bytes written, fsync, fdatasync; and the per-minute totals.
"""
import re, sys, collections

path = sys.argv[1]
skip = float(sys.argv[2])
trim = float(sys.argv[3]) if len(sys.argv) > 3 else 5.0

line_re = re.compile(r'^(\d+)\s+(\d+):(\d+):(\d+\.\d+)\s+(\w+)\((\d+)<([^>]*)>(.*)= (-?\d+)')
rows = []
for line in open(path):
    m = line_re.match(line)
    if not m:
        continue
    pid, h, mi, s, call, fd, fname, rest, ret = m.groups()
    t = int(h) * 3600 + int(mi) * 60 + float(s)
    rows.append((t, call, fname, int(ret)))
if not rows:
    print("no rows"); sys.exit(0)
t0, t1 = rows[0][0], rows[-1][0]
lo, hi = t0 + skip, t1 - trim
win = [r for r in rows if lo <= r[0] <= hi]
span = hi - lo
def kind(name):
    base = name.rsplit('/', 1)[-1]
    if '.db.wal' in name or base.startswith('wal-'): return 'log'
    if base == 'kds.db': return 'data'
    if base == 'kdb.log': return 'enginelog'
    return name
agg = collections.defaultdict(lambda: collections.Counter())
for t, call, fname, ret in win:
    k = kind(fname)
    if call in ('fsync', 'fdatasync', 'sync_file_range'):
        agg[k][call] += 1
    elif ret > 0:
        agg[k]['writes'] += 1
        agg[k]['bytes'] += ret
print(f"window {span:.1f} s (trace {t1 - t0:.1f} s, skip {skip}, trim {trim})")
for k, c in sorted(agg.items()):
    print(f"  {k:12s} writes={c['writes']:6d} bytes={c['bytes']:10d} fsync={c['fsync']:4d} "
          f"fdatasync={c['fdatasync']:4d} per_min: writes={c['writes'] * 60 / span:.1f} "
          f"bytes={c['bytes'] * 60 / span:.0f} syncs={(c['fsync'] + c['fdatasync']) * 60 / span:.1f}")

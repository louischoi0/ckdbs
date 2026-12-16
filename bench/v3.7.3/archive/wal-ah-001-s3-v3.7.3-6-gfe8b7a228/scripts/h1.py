#!/usr/bin/env python3
"""usage: h1.py [cells.txt] - per cell, the log between two consecutive runs' begin records (the anchors'
checkpoint_lsn deltas over the last 13 anchors of the engine log), in MiB: min / p50 / max, and the count."""
import re, sys, glob, os
R = '/home/ukjin/bench-runs/g1797033636885'
for l in open(sys.argv[1] if len(sys.argv) > 1 else R + '/cells.txt'):
    if not l.strip(): continue
    case, arm, d = l.split()
    p = sorted(q for q in glob.glob(d + '/' + case + '/rep*') if os.path.exists(q + '/driver.json'))[-1]
    log = (glob.glob(p + '/engine.log') + glob.glob(p + '/*/engine.log'))[0]
    lsn = [int(m.group(1)) for m in (re.search(r'anchor published: core=\d+ checkpoint_lsn=(\d+)', x) for x in open(log, errors='replace')) if m]
    lsn = lsn[-13:]
    dl = sorted((b - a) / 2**20 for a, b in zip(lsn, lsn[1:]))
    print(case[:5], arm, os.path.basename(d)[9:15], 'n', len(dl), 'MiB min/p50/max', round(dl[0], 1), round(dl[len(dl) // 2], 1), round(dl[-1], 1))

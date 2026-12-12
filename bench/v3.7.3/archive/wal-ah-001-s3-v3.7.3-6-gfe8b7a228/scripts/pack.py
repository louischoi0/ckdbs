#!/usr/bin/env python3
"""usage: pack.py <cells.txt> <dest raw dir> - copies each cell's small files, its engine's `[checkpoint] run:` lines
and the two ends of collect.json (the series between them left out) to <dest>/<case5>-<arm>-<stamp>/. case.json and
settings.json stay outside the tree (they carry the config's Korean text); kds.conf is copied in their place."""
import json, os, shutil, sys, glob
cells, dest = sys.argv[1], sys.argv[2]
for line in open(cells):
    if not line.strip(): continue
    case, arm, d = line.split()
    reps = [p for p in sorted(glob.glob(d + '/' + case + '/rep*')) if os.path.exists(p + '/driver.json')]
    if not reps: print('no rep', line.strip()); continue
    p = reps[-1]
    out = os.path.join(dest, f"{case[:5]}-{arm}-{os.path.basename(d)}")
    os.makedirs(out, exist_ok=True)
    for f in ('checks.json', 'driver.json', 'host_load.json', 'version.txt'):
        if os.path.exists(p + '/' + f): shutil.copy(p + '/' + f, out)
    for kc in glob.glob(p + '/kds.conf') + glob.glob(p + '/*/kds.conf'): shutil.copy(kc, out)
    with open(out + '/checkpoint-runs.log', 'w') as w:
        for l in open(p + '/engine.log', errors='replace'):
            if '[checkpoint] run:' in l: w.write(l)
    c = json.load(open(p + '/collect.json'))
    json.dump({k: c[k] for k in ('engine_start', 'engine_end') if k in c}, open(out + '/collect-ends.json', 'w'))
    print('packed', out, os.path.basename(p))

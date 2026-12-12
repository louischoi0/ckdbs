#!/usr/bin/env python3
"""usage: runlist.py [cells.txt] [last N] - every checkpoint run line of each cell's engine log, timed against the window."""
import json, re, sys, glob, os, statistics as st
R = '/home/ukjin/bench-runs/g1797039999921'
lines = [l.split() for l in open(sys.argv[1] if len(sys.argv) > 1 else R + '/cells.txt') if l.strip()]
if len(sys.argv) > 2: lines = lines[-int(sys.argv[2]):]
for case, arm, rundir in lines:
    p = sorted(q for q in glob.glob(rundir + '/' + case + '/rep*') if os.path.exists(q + '/driver.json'))[-1]
    w = json.load(open(p + '/driver.json'))['window']; ws, we = w['start_unix_ns'] / 1e9, w['end_unix_ns'] / 1e9
    log = (glob.glob(p + '/engine.log') + glob.glob(p + '/*/engine.log'))[0]
    runs = []
    for line in open(log, errors='replace'):
        if '[checkpoint] run:' not in line: continue
        d = {k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)}; d['log_s'] = int(line.split()[0]); runs.append(d)
    off = st.median(r['log_s'] - r['end_ns'] / 1e9 for r in runs) + 0.5
    print(case[:5], arm, os.path.basename(rundir), 'window', round(we - ws, 1), 's')
    for r in sorted(runs, key=lambda r: r['start_ns']):
        s, e = r['start_ns'] / 1e9 + off - ws, r['end_ns'] / 1e9 + off - ws
        print(f"  core={r['core']} start={s:8.2f} end={e:8.2f} wall_ms={r['wall_us']//1000:6d} vol={r.get('by_volume','-')} pages={r['pages']:6d} dirty={r['dirty_at_start']:6d} "
              f"log_park_ms={r['log_park_us']//1000:6d} pace_ms={r['pace_park_us']//1000:6d} data_ms={r['data_park_us']//1000:5d} newest_mib={r.get('log_since_newest_mark',0)/2**20:7.1f} oldest_mib={r.get('log_since_oldest_mark',0)/2**20:7.1f} commits={r['commits']}")

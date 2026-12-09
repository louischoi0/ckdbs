#!/usr/bin/env python3
"""Run in the rig directory (~/bench-runs/tmpl-ab-001-close) with the archive directory as the argument.
Reads each runs/<cell>-<arm>-r<n>/collect.json (about 8 MB) and writes the parts the analysis reads to
<archive>/<cell>-<arm>-r<n>/collect-waits.json: window_ns, and for engine_start and engine_end the
statement_stats and wait_stats rows whole and the meta rows of section 'ash'. Nothing else of collect.json is kept."""
import json, os, sys, glob
out = sys.argv[1]
for d in sorted(glob.glob("runs/C0*-*-r*") + glob.glob("runs/E1-*-r*") + glob.glob("runs/E2-*-r*") + glob.glob("runs/E3-*-r*")):
    tag = os.path.basename(d)
    c = json.load(open(f"{d}/collect.json"))
    o = {"window_ns": c["window_ns"]}
    for ph in ("engine_start", "engine_end"):
        e = c[ph]
        o[ph] = {"statement_stats": e["statement_stats"], "wait_stats": e["wait_stats"], "meta": [r for r in e["meta"] if r[0] == "ash"]}
    os.makedirs(f"{out}/{tag}", exist_ok=True)
    json.dump(o, open(f"{out}/{tag}/collect-waits.json", "w"), separators=(",", ":"))
    print(tag, os.path.getsize(f"{out}/{tag}/collect-waits.json"))

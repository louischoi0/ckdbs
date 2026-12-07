#!/usr/bin/env python3
"""h1run.py <cell-dir>...: H1 per run. Runs are serial and at least 2.2 s apart, so the 1 Hz
sample of `contention_checkpoint_pages_written` taken first at or after a run's logged second + 1
brackets that run's writes alone between it and the previous run's; the publish's pages are that
bracket less the run's step pages. Every cadence run with a previous run and a sample after it is read, warm-up included."""
import json, re, sys, os
def cell(d):
    S = [json.loads(l) for l in open(d + "/samples.jsonl")]
    S = [(s["t"], int(float(s["meta"]["contention_checkpoint_pages_written"]))) for s in S if "err" not in s and "contention_checkpoint_pages_written" in s.get("meta", {})]
    runs = []
    for l in open(d + "/serverlog.checkpoint"):
        if " run: " in l and "completed=1" in l:
            ts = int(l.split()[0]); kv = dict(re.findall(r"(\w+)=(\d+)", l))
            runs.append((ts, int(kv["pages"]), int(kv["publish_left"])))
    def after(ts):
        for t, v in S:
            if t >= ts + 1: return v
        return None
    tot = steps = left = 0; n = 0
    for (p, _, _), (ts, pg, lf) in zip(runs, runs[1:]):
        a, b = after(p), after(ts)
        if a is None or b is None or a == b and pg: continue
        tot += b - a; steps += pg; left += lf; n += 1
    pub = tot - steps
    return n, tot, pub, left
for d in sys.argv[1:]:
    n, tot, pub, left = cell(d.rstrip("/"))
    print("| %s | %d | %d | %d, %.1f %% | %d, %.1f %% |" % (os.path.basename(d.rstrip("/")), n, tot, pub, 100.0 * pub / max(tot, 1), left, 100.0 * left / max(pub + left, 1)))

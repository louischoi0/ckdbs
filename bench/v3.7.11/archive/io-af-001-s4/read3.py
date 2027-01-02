#!/usr/bin/env python3
"""twin: server-B16 (arm `o`) against server-W2 (arm `w16`), both at 16 pages, cold, interleaved. Ratios are W2 / B16 inside a round."""
import json, os, statistics as st
here = os.path.dirname(os.path.abspath(__file__))
rows = [json.loads(x) for x in open(os.path.join(here, "twin", "slices.jsonl"))]
run = json.load(open(os.path.join(here, "twin", "run.json")))
print(f"slices {len(rows)} errors {sum(r['errors'] for r in rows)} wrong {sum(r['wrong'] for r in rows)} unsent {sum(r['unsent'] for r in rows)} "
      f"device {[p['p50_us'] for p in run['probes']]} wall {run['wall_s']} load {run['host_before']['loadavg']} | {run['host_after']['loadavg']}")
at = {(r["shape"], r["arm"], r["round"]): r for r in rows}
rounds = sorted({r["round"] for r in rows})
F = {"p50": lambda r: r["stmt"]["p50_us"], "p99": lambda r: r["stmt"]["p99_us"], "beside p99": lambda r: r["beside"]["p99_us"],
     "parks": lambda r: r["parks"] / r["statements"], "asked": lambda r: r["asked"] / r["statements"]}
for s in sorted({r["shape"] for r in rows}):
    for k, f in F.items():
        o, w = ([f(at[s, a, n]) for n in rounds] for a in ("o", "w16"))
        if not any(o) and not any(w):
            continue
        q = [b / a for a, b in zip(o, w) if a]
        up = sum(x > 1 for x in q)
        print(f"  {s:<7}{k:<11} B16 {st.median(o):>8.2f}  W2 {st.median(w):>8.2f}  ratio {st.median(q):.3f} ({min(q):.2f} to {max(q):.2f}) {up}/{len(q)}{' WORSE' if up == len(q) else ''}")

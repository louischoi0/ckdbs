#!/usr/bin/env python3
import glob, json, os, re, statistics as st, sys
root = sys.argv[1]
R = {}
for f in glob.glob(os.path.join(root, "*-r*/timed/r*-*.json")):
    arm = f.split("/")[-3].split("-")[0]
    cell = re.sub(r"^r\d+-", "", os.path.basename(f)[:-5])
    d = json.load(open(f))
    if d.get("failed"):
        print("FAILED", f); continue
    assert all(c["ok"] for c in d["checks"]), f
    for p in d["phases"]:
        if p["latency"]["ops"] < 50: continue
        R.setdefault((cell, p["name"]), {}).setdefault(arm, []).append(p)
def sp(v):
    m = st.median(v); return 100 * (max(v) - min(v)) / m if m else 0
print("| cell | phase | arm | rounds | ops | p0 us | p25 us | p50 us | p95 us | p99 us | mean us | rate /s (derived) | srv CPU us/op | spread mean | spread CPU |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
S = []
for (cell, ph), a in sorted(R.items()):
    row = {}
    for arm in ("old", "new"):
        ps = a.get(arm)
        if not ps: continue
        g = lambda k: st.median(p["latency"][k] for p in ps)
        means = [p["latency"]["mean_us"] for p in ps]; cpu = [p["server_cpu_us_per_op"] for p in ps]
        print(f"| {cell} | {ph} | {arm.upper()} | {len(ps)} | {ps[0]['latency']['ops']} | {g('p0_us'):.1f} | {g('p25_us'):.1f} | {g('p50_us'):.1f} | {g('p95_us'):.1f} | {g('p99_us'):.1f} | {g('mean_us'):.1f} | {1e6/g('mean_us'):,.0f} | {st.median(cpu):.1f} | {sp(means):.0f}% | {sp(cpu):.0f}% |")
        row[arm] = (st.median(means), sp(means), st.median(cpu), sp(cpu))
    if len(row) == 2: S.append((cell, ph, row))
print()
print("| cell | phase | OLD mean | NEW mean | NEW/OLD mean | spread OLD / NEW | OLD CPU/op | NEW CPU/op | NEW/OLD CPU | verdict |")
print("|---|---|---|---|---|---|---|---|---|---|")
for cell, ph, r in S:
    o, n = r["old"], r["new"]; d = 100 * (n[0] / o[0] - 1); fl = max(o[1], n[1])
    v = "inside the spread" if abs(d) <= fl else ("NEW faster" if d < 0 else "NEW SLOWER")
    print(f"| {cell} | {ph} | {o[0]:.1f} us | {n[0]:.1f} us | {n[0]/o[0]:.3f} ({d:+.1f}%) | {o[1]:.0f}% / {n[1]:.0f}% | {o[2]:.1f} us | {n[2]:.1f} us | {n[2]/o[2]:.3f} | {v} |")

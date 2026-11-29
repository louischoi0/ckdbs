#!/usr/bin/env python3
"""Aggregate out/*.json: per cell and arm, median over rounds of each statistic."""
import glob, json, os, re, statistics as st, sys

out = sys.argv[1]
runs = {}
for f in glob.glob(os.path.join(out, "r*-*.json")):
    m = re.match(r"r(\d+)-(.*)-(old|new)\.json", os.path.basename(f))
    d = json.load(open(f))
    if d.get("failed"):
        print("FAILED", f, d)
        continue
    runs.setdefault((m.group(2), m.group(3)), []).append(d)

order = []
for (c, a) in runs:
    if c not in order:
        order.append(c)


def med(ds, key):
    return st.median(key(d) for d in ds)


def spread(vals):
    m = st.median(vals)
    return 100.0 * (max(vals) - min(vals)) / m if m else 0.0


def us(x):
    return f"{x / 1000:.1f}"


rows = []
print("| cell | arm | rounds | ops | p0 us | p25 us | p50 us | p95 us | p99 us | mean us | tps | srv CPU us/op | refused (of attempts) | verify | spread tps | spread srv CPU |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
summ = []
for c in order:
    s = {}
    for arm in ("old", "new"):
        ds = runs.get((c, arm), [])
        if not ds:
            continue
        L = lambda k: med(ds, lambda d: d["lat_ns"][k])
        tps = [d["tps"] for d in ds]
        cpu = [d["srv_cpu_us_per_op"] for d in ds]
        ref = sum(d["refused"] for d in ds)
        att = sum(d["attempts"] for d in ds)
        ok = all(d["verify_ok"] for d in ds)
        print(f"| {c} | {arm.upper()} | {len(ds)} | {ds[0]['lat_ns']['ops']} | {us(L('p0'))} | {us(L('p25'))} | {us(L('p50'))} | {us(L('p95'))} | {us(L('p99'))} | {us(L('mean'))} | {st.median(tps):,.0f} | {st.median(cpu):.2f} | {ref} of {att} | {'ok' if ok else 'FAIL'} | {spread(tps):.0f}% | {spread(cpu):.0f}% |")
        s[arm] = (st.median(tps), spread(tps), st.median(cpu), spread(cpu), L("p50"), L("p99"), [d["tps"] for d in ds])
    if len(s) == 2:
        summ.append((c, s))
print()
print("| cell | OLD tps | NEW tps | NEW/OLD tps | spread OLD / NEW | OLD CPU/op | NEW CPU/op | NEW/OLD CPU | CPU spread OLD / NEW | OLD p50 | NEW p50 | OLD p99 | NEW p99 | verdict (tps) |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for c, s in summ:
    o, n = s["old"], s["new"]
    r = n[0] / o[0]
    floor = max(o[1], n[1])
    d = 100 * (r - 1)
    v = "inside the spread" if abs(d) <= floor else ("NEW faster" if d > 0 else "NEW SLOWER")
    print(f"| {c} | {o[0]:,.0f} /s | {n[0]:,.0f} /s | {r:.3f} ({d:+.1f}%) | {o[1]:.0f}% / {n[1]:.0f}% | {o[2]:.2f} us | {n[2]:.2f} us | {n[2]/o[2]:.3f} | {o[3]:.0f}% / {n[3]:.0f}% | {us(o[4])} us | {us(n[4])} us | {us(o[5])} us | {us(n[5])} us | {v} |")

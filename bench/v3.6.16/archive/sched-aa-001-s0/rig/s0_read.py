#!/usr/bin/env python3
"""SCHED-AA-001-S0: the spike's figures over the window, from the sidecar's two reads of sys.meta
(side-<tag>/start_meta.txt, end_meta.txt). Every count is end minus start; a histogram's percentile is the upper
bound of the bucket it falls in ([2^k, 2^(k+1)) ns), its max is cumulative since the server started.
Also sys.run_queue_waits and sys.commit_wait_spans deltas. Usage: s0_read.py <side dir> [<rep dir>] ; prints JSON."""
import json, re, sys
from pathlib import Path

side = Path(sys.argv[1])


def rows(name):
    return [json.loads(l) for l in (side / name).read_text().splitlines() if l.startswith("[")]


def meta(name):
    return {r[1]: r[2] for r in rows(name) if str(r[1]).startswith("spk_")}


a, b = meta("start_meta.txt"), meta("end_meta.txt")
d = {}
for k, v in b.items():
    d[k[4:]] = int(v) if k.endswith("_max") else int(v) - int(a.get(k, 0))

hists, counts = {}, {}
for k, v in d.items():
    m = re.match(r"(.+)_(n|sum|max|b(\d+))$", k)
    if m and (m.group(1) + "_n") in d:
        h = hists.setdefault(m.group(1), {"n": 0, "sum": 0, "max": 0, "b": {}})
        if m.group(3) is not None:
            h["b"][int(m.group(3))] = v
        else:
            h[m.group(2)] = v
    else:
        counts[k] = v


def pct(h, p):
    need, acc = h["n"] * p, 0
    for k in sorted(h["b"]):
        acc += h["b"][k]
        if acc >= need:
            return 2 ** (k + 1)
    return None


out_h = {}
for name, h in sorted(hists.items()):
    if h["n"] <= 0:
        out_h[name] = {"n": h["n"]}
        continue
    out_h[name] = {"n": h["n"], "mean": round(h["sum"] / h["n"], 1), "p50_le": pct(h, 0.50), "p90_le": pct(h, 0.90),
                   "p99_le": pct(h, 0.99), "max_cum": h["max"], "sum": h["sum"],
                   "buckets": {str(k): v for k, v in sorted(h["b"].items()) if v}}
res = {"counts": dict(sorted(counts.items())), "hists": out_h}


def delta_view(name, key_cols, val_cols):
    s = {tuple(r[i] for i in key_cols): r for r in rows("start_" + name)}
    o = []
    for r in rows("end_" + name):
        k = tuple(r[i] for i in key_cols)
        base = s.get(k)
        o.append(list(k) + [(r[i] - base[i]) if base is not None and isinstance(r[i], (int, float)) else r[i] for i in val_cols])
    return o


try:
    res["commit_wait_spans"] = delta_view("commit_wait_spans.txt", (0, 1), (2, 3))
except Exception as e:  # noqa: BLE001
    res["commit_wait_spans"] = f"not read: {e}"
res["run_queue_waits_end_head"] = rows("end_run_queue_waits.txt")[:3]
if len(sys.argv) > 2:
    rep = Path(sys.argv[2])
    drv = json.load(open(rep / "driver.json"))
    res["driver"] = {"nopm": round(drv["throughput"]["nopm"]), "tpm": drv["throughput"]["tpm"], "aborts": drv["aborts"],
                     "failed": drv["failed"],
                     "tx": {k: {x: v[x] for x in ("commits", "p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms", "mean_ms", "rt90_ok")}
                            for k, v in drv["tx"].items()}}
print(json.dumps(res, indent=1))

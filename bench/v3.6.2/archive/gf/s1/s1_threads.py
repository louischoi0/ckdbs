#!/usr/bin/env python3
"""s1_threads.py <cell-dir> ...: every server thread's time on a CPU and its wait for one (the
kernel's schedstat, sampled at 1 Hz by gesample.py) over each cell's window, by thread name,
with the context switches (timeslices) beside them. Threads under 0.05 s of both are summed
as "others". Each cell with its unit.  (gesumm.py is found at ../../ge/ or under GE_ARCHIVE.)"""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
for p in (os.path.join(HERE, "..", "..", "ge"), os.environ.get("GE_ARCHIVE", "")):
    if p and os.path.exists(os.path.join(p, "gesumm.py")):
        sys.path.insert(0, p)
        break
from gesumm import samples  # noqa: E402

print("| cell | window | thread | on a CPU | of the window | waiting for a CPU | timeslices |")
print("|---|---|---|---|---|---|---|")
for d in sys.argv[1:]:
    d = d.rstrip("/")
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    a, b = S[0], S[-1]
    dt = b["t"] - a["t"]
    by = {}
    for tid, v in b["threads"].items():
        u = a["threads"].get(tid)
        if u is None:
            continue
        r = by.setdefault(v[0], [0, 0, 0, 0])
        r[0] += v[2] - u[2]; r[1] += v[3] - u[3]; r[2] += v[4] - u[4]; r[3] += 1
    other = [0, 0, 0, 0]
    tag = os.path.basename(d)
    for name, r in sorted(by.items(), key=lambda kv: -kv[1][0]):
        if r[0] < 5e7 and r[1] < 5e7:
            for i in range(4):
                other[i] += r[i]
            continue
        print("| %s | %.0f s | %s (%d threads) | %.2f s | %.1f %% | %.2f s | %s slices |" % (
            tag, dt, name, r[3], r[0] / 1e9, 100 * r[0] / 1e9 / dt, r[1] / 1e9, format(r[2], ",")))
    print("| %s | %.0f s | others (%d threads) | %.2f s | %.1f %% | %.2f s | %s slices |" % (
        tag, dt, other[3], other[0] / 1e9, 100 * other[0] / 1e9 / dt, other[1] / 1e9, format(other[2], ",")))

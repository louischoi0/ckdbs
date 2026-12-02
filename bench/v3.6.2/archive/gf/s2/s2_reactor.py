#!/usr/bin/env python3
"""s2_reactor.py <cell-dir> ...: the reactor's thread over each cell's window - its time on a
CPU, its wait for one, and what is left of the window, which is the time it was blocked (the
kernel's schedstat, sampled at 1 Hz by gesample.py; the same samples s1_threads.py sums by
name). The reactor's thread is the `kds_server`-named thread with the most time on a CPU over
the window; at one core no other thread of that name runs a statement. Blocked time says that
the thread was off its CPU and not runnable; it does not say where it slept.
(gesumm.py is found at ../../ge/ or under GE_ARCHIVE.)"""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
for p in (os.path.join(HERE, "..", "..", "ge"), os.environ.get("GE_ARCHIVE", "")):
    if p and os.path.exists(os.path.join(p, "gesumm.py")):
        sys.path.insert(0, p)
        break
from gesumm import samples  # noqa: E402

print("| cell | window | the reactor's thread on a CPU | waiting for a CPU | blocked | blocked, of the window | its timeslices | the next `kds_server` thread on a CPU |")
print("|---|---|---|---|---|---|---|---|")
for d in sys.argv[1:]:
    d = d.rstrip("/")
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    a, b = S[0], S[-1]
    dt = b["t"] - a["t"]
    rows = []
    for tid, v in b["threads"].items():
        u = a["threads"].get(tid)
        if u is None or v[0] != "kds_server":
            continue
        rows.append(((v[2] - u[2]) / 1e9, (v[3] - u[3]) / 1e9, v[4] - u[4]))
    rows.sort(reverse=True)
    run, delay, slices = rows[0]
    blocked = dt - run - delay
    print("| %s | %.0f s | %.2f s | %.2f s | %.2f s | %.1f %% | %s slices | %.2f s |" % (
        os.path.basename(d), dt, run, delay, blocked, 100 * blocked / dt, format(slices, ","),
        rows[1][0] if len(rows) > 1 else 0.0))

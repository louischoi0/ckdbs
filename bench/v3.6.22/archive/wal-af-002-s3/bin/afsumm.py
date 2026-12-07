#!/usr/bin/env python3
"""afsumm.py <cell-dir>...: one column a cell of a WAL-AF-001 spike.

Every span, sync and checkpoint figure is the delta between the first and the last 1 Hz sample
inside the cell's window (window.json: it opens 0.5 s after eqbench's "phase mix" note and closes
1.5 s short of the mix's end); the rate and the latencies are eqbench's own over its mix; the
device's are /proc/diskstats' over the same window. A row a binary does not serve reads "-".
"""
import json, os, sys


def load(d):
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in open(d + "/samples.jsonl")]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    D = [json.loads(l) for l in open(d + "/dev.jsonl")]
    D = [s for s in D if t0 <= s["t"] <= t1 and "w_ios" in s]
    out = json.load(open(d + "/out.json"))
    mix = [p for p in out["phases"] if p["name"] == "mix"][0]
    return S, D, mix


def span(S, name, col):
    """The NULL-core row `name`: column 2 count, 3 total_us."""
    def at(s):
        for r in s["spans"]:
            if r[0] is None and r[1] == name:
                return r[col]
        return None
    a, b = at(S[0]), at(S[-1])
    return None if a is None or b is None else b - a


def hist_bytes(S, name):
    def at(s):
        v = [r[4] for r in s["hist"] if r[0] is None and r[1] == name and r[4] is not None]
        return sum(v) if v else None
    a, b = at(S[0]), at(S[-1])
    return None if b is None else b - (a or 0)


def meta(S, key):
    a, b = S[0]["meta"].get(key), S[-1]["meta"].get(key)
    return None if a is None or b is None else int(float(b)) - int(float(a))


def runs(S):
    """The checkpoint runs that ended inside the window: rows of the last sample not in the first."""
    cols = S[-1]["ckpt_cols"]
    seen = {(r[0], r[1]) for r in S[0]["ckpt"]}
    return cols, [dict(zip(cols, r)) for r in S[-1]["ckpt"] if (r[0], r[1]) not in seen]


def f(v, fmt="%d"):
    return "-" if v is None else fmt % v


def cell(d):
    S, D, mix = load(d)
    secs = S[-1]["t"] - S[0]["t"]
    o = [("window read, s", "%.1f" % secs)]
    o.append(("mix ops/s", "%.0f" % mix["throughput_ops"]))
    lat = mix["latency"]
    o.append(("mix p50 / p95 / p99, ms", "%.2f / %.2f / %.2f" % (lat["p50_us"] / 1e3, lat["p95_us"] / 1e3, lat["p99_us"] / 1e3)))
    no = mix["kinds"].get("new-order")
    if no:
        o.append(("new-order p50 / p99, ms", "%.2f / %.2f" % (no["p50_us"] / 1e3, no["p99_us"] / 1e3)))
    o.append(("commit, us/op (eqbench)", "%.0f" % mix["breakdown"]["commit"]))
    commits = span(S, "commits", 2)
    w3, w4 = span(S, "w3_sync_wait", 3), span(S, "w4_sync", 3)
    o.append(("commits booked", f(commits)))
    o.append(("w3 + w4 a commit, us", "-" if not commits else "%.0f" % ((w3 + w4) / commits)))
    for name in ("w3_beside_data", "w4_beside_data"):
        n, t = span(S, name, 2), span(S, name, 3)
        o.append((name + ": commits, s, share of w3+w4", "-" if n is None else "%d, %.2f, %.1f %%" % (n, t / 1e6, 100.0 * t / max(w3 + w4, 1))))
    n, t = span(S, "device_sync", 2), span(S, "device_sync", 3)
    o.append(("log syncs: count, mean us", "%d, %.0f" % (n, t / max(n, 1))))
    bn, bt = span(S, "device_sync_beside_data", 2), span(S, "device_sync_beside_data", 3)
    o.append(("log syncs beside data: count, mean us, share of sync time", "%d, %.0f, %.1f %%" % (bn, bt / max(bn, 1), 100.0 * bt / max(t, 1))))
    o.append(("log syncs away from data: mean us", "%.0f" % ((t - bt) / max(n - bn, 1))))
    dn, dt = span(S, "data_sync", 2), span(S, "data_sync", 3)
    o.append(("data syncs: count, s, mean ms", "%d, %.2f, %.2f" % (dn, dt / 1e6, dt / 1e3 / max(dn, 1))))
    db = hist_bytes(S, "data_sync")
    o.append(("data sync bytes: MB, KiB a sync", "-" if db is None else "%.0f, %.0f" % (db / 1e6, db / 1024 / max(dn, 1))))
    o.append(("checkpoint pages written (meta)", f(meta(S, "contention_checkpoint_pages_written"))))
    cols, R = runs(S)
    o.append(("runs ended in window", "%d" % len(R)))
    if R:
        k = len(R)
        o.append(("run: mean wall ms, steps, pages", "%.0f, %.0f, %.0f" % (sum(r["duration_us"] for r in R) / 1e3 / k, sum(r["steps"] for r in R) / k, sum(r["pages_flushed"] for r in R) / k)))
        o.append(("run: mean log wait ms, data wait ms", "%.0f, %.0f" % (sum(r["log_wait_us"] for r in R) / 1e3 / k, sum(r["data_wait_us"] for r in R) / 1e3 / k)))
        if "commits" in cols:
            c = sum(r["commits"] for r in R)
            o.append(("inside runs: commits, w3+w4 a commit us", "%d, %.0f" % (c, sum(r["commit_sync_us"] for r in R) / max(c, 1))))
            o.append(("inside runs: log syncs beside data, s", "%d, %.2f" % (sum(r["log_syncs_beside_data"] for r in R), sum(r["log_sync_beside_data_us"] for r in R) / 1e6)))
            out_c = (commits or 0) - c
            out_t = (w3 + w4) - sum(r["commit_sync_us"] for r in R)
            o.append(("outside runs: commits, w3+w4 a commit us", "%d, %.0f" % (out_c, out_t / max(out_c, 1))))
            o.append(("share of the window inside a run", "%.1f %%" % (100.0 * sum(r["duration_us"] for r in R) / 1e6 / secs)))
    if len(D) >= 2:
        a, b = D[0], D[-1]
        ds = b["t"] - a["t"]
        w = b["w_ios"] - a["w_ios"]
        o.append(("device: GB written, write requests", "%.2f, %d" % ((b["w_sectors"] - a["w_sectors"]) * 512 / 1e9, w)))
        o.append(("device: ms a write request, flushes, us a flush", "%.2f, %d, %.0f" % ((b["w_ms"] - a["w_ms"]) / max(w, 1), b["f_ios"] - a["f_ios"], 1000.0 * (b["f_ms"] - a["f_ms"]) / max(b["f_ios"] - a["f_ios"], 1))))
        o.append(("device: mean write requests in flight", "%.1f" % ((b["w_ms"] - a["w_ms"]) / 1000.0 / ds)))
    return o


cells = [cell(d.rstrip("/")) for d in sys.argv[1:]]
names = [os.path.basename(d.rstrip("/")) for d in sys.argv[1:]]
keys = []
for c in cells:
    for k, _ in c:
        if k not in keys:
            keys.append(k)
print("| | " + " | ".join(names) + " |")
print("|---|" + "---|" * len(names))
for k in keys:
    print("| " + k + " | " + " | ".join(dict(c).get(k, "-") for c in cells) + " |")

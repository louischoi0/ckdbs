#!/usr/bin/env python3
"""gesumm.py <cell-dir> ...: GE's tables over cells cell.sh kept.

Every figure is the delta between the first and the last 1 Hz sample inside
the cell's window (as gcsumm.py), so it is over the same seconds for every
cell. Times are microseconds. Buckets are log2-microsecond: bucket k holds
[2^k, 2^(k+1)), so "8.2 ms and over" is bucket 13 up and "under 512 us" is
bucket 8 down.
"""
import gzip, json, os, sys

LONG, SHORT = 13, 8


def samples(d):
    p = d + "/gcsamples.jsonl"
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")


def load(d):
    w = json.load(open(d + "/window.json"))
    o = json.load(open(d + "/out.json"))
    m = next(p for p in o["phases"] if p["name"] == "mix")
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    a, b = S[0], S[-1]
    sp = lambda s: {(r[0], r[1]): r[2:] for r in s["spans"]}
    hi = lambda s: {(r[0], r[1], r[2]): r[3:] for r in s["hist"]}
    sa, sb, ha, hb = sp(a), sp(b), hi(a), hi(b)
    c = {"tag": os.path.basename(d.rstrip("/")), "tps": m["throughput_ops"], "lat": m["latency"],
         "cpu": m["server_cpu_us_per_op"], "secs": b["t"] - a["t"]}
    def row(name):
        x, y = sb.get((None, name), [0, 0, 0]), sa.get((None, name), [0, 0, 0])
        return x[0] - y[0], x[1] - y[1]
    for name in ("device_sync", "device_sync_beside_data", "data_sync", "device_write"):
        c[name] = row(name)
    def buckets(name, col=0):
        out = {}
        for (core, n, k), v in hb.items():
            if core is None and n == name and len(v) > col and v[col] is not None:
                out[k] = v[col] - (ha.get((core, n, k), [0, 0])[col] or 0)
        return out
    c["h_sync"], c["h_beside"], c["h_data"] = buckets("device_sync"), buckets("device_sync_beside_data"), buckets("data_sync")
    c["b_sync"], c["b_write"] = buckets("device_sync", 1), buckets("device_write", 1)
    commits = w3 = w4 = other = 0
    waited = [0] * 5
    for (core, name), v in sb.items():
        if core is None:
            continue
        u = sa.get((core, name), [0, 0, 0])
        if name == "commits":
            commits += v[0] - u[0]
        elif name == "w3_sync_wait":
            w3 += v[1] - u[1]
        elif name == "w4_sync":
            w4 += v[1] - u[1]
        elif name in ("w1_drain", "w2_flush", "w5_resume"):
            other += v[1] - u[1]
        elif name.startswith("syncs_waited_"):
            waited[min(int(name.split("_")[2]), 5) - 1] += v[0] - u[0]
    c.update(commits=commits, w3=w3 / max(commits, 1), w4=w4 / max(commits, 1), other=other / max(commits, 1),
             two=100.0 * waited[1] / max(sum(waited), 1))
    wt = {}
    for tid, v in b["threads"].items():
        if v[0] == "kds-wal-writer" and tid in a["threads"]:
            wt = {"cpu": v[1], "run_ns": v[2] - a["threads"][tid][2], "delay_ns": v[3] - a["threads"][tid][3]}
    c["writer"] = wt
    return c


def share(h, lo, hi):
    return sum(v for k, v in h.items() if lo <= k <= hi)


def tshare(h, lo, hi):
    """Time, estimated: each event at 1.5 times its bucket's lower edge."""
    return sum(v * 1.5 * 2.0 ** k for k, v in h.items() if lo <= k <= hi)


def main():
    C = [load(d) for d in sys.argv[1:]]
    print("### The cells\n")
    print("| cell | ops/s | p50 ms | p99 ms | max ms | server CPU us/op | commits | w3_sync_wait | w4_sync | W1+W2+W5 | through two syncs | device syncs/s | a sync, mean | data-file syncs | a data-file sync, mean |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in C:
        n, t = c["device_sync"]
        dn, dt = c["data_sync"]
        L = c["lat"]
        print("| %s | %.0f | %.1f | %.1f | %.0f | %.0f | %d | %.0f | %.0f | %.0f | %.0f %% | %.0f | %.0f | %d | %.0f |" % (
            c["tag"], c["tps"], L["p50_us"] / 1e3, L["p99_us"] / 1e3, L["max_us"] / 1e3, c["cpu"], c["commits"],
            c["w3"], c["w4"], c["other"], c["two"], n / c["secs"], t / max(n, 1), dn, dt / max(dn, 1)))
    print("\n### The long syncs, and H2\n")
    print("| cell | syncs 8.2 ms and over | their share of the syncs' time (est.) | of them begun beside a data-file sync | syncs under 512 us | of them begun beside a data-file sync | all syncs begun beside one | the window's time beside one (est.) |")
    print("|---|---|---|---|---|---|---|---|")
    for c in C:
        h, hb = c["h_sync"], c["h_beside"]
        nl, ns, n = share(h, LONG, 31), share(h, 0, SHORT), share(h, 0, 31)
        bl, bs, bn = share(hb, LONG, 31), share(hb, 0, SHORT), share(hb, 0, 31)
        dn, dt = c["data_sync"]
        # The share of the window in which a log sync would be classified
        # beside: each data-file sync's length plus the 16.384 ms after it.
        near = 100.0 * (dt + dn * 16384) / (c["secs"] * 1e6)
        pc = lambda x, y: ("%.1f %%" % (100.0 * x / y)) if y else "-"
        print("| %s | %d (%s) | %s | %d (%s) | %d (%s) | %d (%s) | %s | %.1f %% |" % (
            c["tag"], nl, pc(nl, n), pc(tshare(h, LONG, 31), tshare(h, 0, 31)), bl, pc(bl, nl), ns, pc(ns, n), bs, pc(bs, ns),
            pc(bn, n), near))
    print("\n### What a sync covered, by its length\n")
    print("| cell | bytes a sync under 512 us | 512 us to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over | bytes a device write | log bytes/s |")
    print("|---|---|---|---|---|---|---|")
    for c in C:
        h, b = c["h_sync"], c["b_sync"]
        per = lambda lo, hi: ("%.0f" % (share(b, lo, hi) / share(h, lo, hi))) if share(h, lo, hi) else "-"
        wn = c["device_write"][0]
        print("| %s | %s | %s | %s | %s | %.0f | %.0f |" % (c["tag"], per(0, 8), per(9, 12), per(13, 13), per(14, 31),
                                                  share(c["b_write"], 0, 31) / max(wn, 1), share(c["b_write"], 0, 31) / c["secs"]))
    print("\n### The writer's thread\n")
    print("| cell | its CPU at the last sample | run ms/s | run delay us a sync |")
    print("|---|---|---|---|")
    for c in C:
        w = c["writer"]
        if w:
            print("| %s | %s | %.1f | %.0f |" % (c["tag"], w["cpu"], w["run_ns"] / 1e6 / c["secs"],
                                           w["delay_ns"] / 1e3 / max(c["device_sync"][0], 1)))


main()

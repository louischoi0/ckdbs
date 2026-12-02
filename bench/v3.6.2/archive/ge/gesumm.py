#!/usr/bin/env python3
"""gesumm.py <cell-dir> ...: GE's tables over cells cell.sh kept, each cell with its unit.

Every span, sync and roll figure is the delta between the first and the last
1 Hz sample inside the cell's window (as gcsumm.py), so it is over the same
seconds for every cell; the rate, the latency and the three wait events are
eqbench's own over its mix. Buckets are log2-microsecond: bucket k holds
[2^k, 2^(k+1)), so "8.2 ms and over" is bucket 13 up, "under 512 us" bucket 8
down and "262 ms and over" bucket 18 up. A share of time by bucket is an
estimate - each event at 1.5 times its bucket's lower edge - and says so.
"""
import gzip, json, os, sys

LONG, SHORT = 13, 8
REGIMES = (("under 512 µs", 0, 8), ("512 µs to 8.2 ms", 9, 12), ("8.2 to 16.4 ms", 13, 13),
           ("16.4 to 262 ms", 14, 17), ("262 ms and over", 18, 31))
EVENTS = ("commit.wal_flush", "sched.run_queue", "app.lock_wait")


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
    ops = m["latency"]["ops"]
    c = {"tag": os.path.basename(d.rstrip("/")), "tps": m["throughput_ops"], "lat": m["latency"],
         "cpu": m["server_cpu_us_per_op"], "secs": b["t"] - a["t"], "samples": len(S),
         "failed": o["meta"]["mix"]["transactions_failed"],
         "checks": "%d of %d" % (sum(1 for k in o["checks"] if k["ok"]), len(o["checks"])),
         "rc": open(d + "/rc").read().strip() if os.path.exists(d + "/rc") else "no rc",
         "events": {e["name"]: e["total_us"] / ops for e in m["events"]}}
    def row(name):
        x, y = sb.get((None, name), [0, 0, 0]), sa.get((None, name), [0, 0, 0])
        return x[0] - y[0], x[1] - y[1]
    for name in ("device_sync", "device_sync_beside_data", "data_sync", "device_write"):
        c[name] = row(name)
    def buckets(name, col=0, cores=False):
        """A span's histogram over the window: the instance's rows (core NULL), or every core's summed."""
        out = {}
        for (core, n, k), v in hb.items():
            if (core is None) != cores and n == name and len(v) > col and v[col] is not None:
                out[k] = out.get(k, 0) + v[col] - (ha.get((core, n, k), [0, 0])[col] or 0)
        return out
    c["h_sync"], c["h_beside"], c["h_data"] = buckets("device_sync"), buckets("device_sync_beside_data"), buckets("data_sync")
    c["b_sync"], c["b_write"] = buckets("device_sync", 1), buckets("device_write", 1)
    c["h_w3"], c["h_w4"] = buckets("w3_sync_wait", 0, True), buckets("w4_sync", 0, True)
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
    n = max(commits, 1)
    c.update(commits=commits, w3=w3 / n, w4=w4 / n, other=other / n, waited=waited)
    mi = lambda s, k: int(s["meta"].get(k, 0) or 0)
    c["rolls"] = mi(b, "wal_rolls") - mi(a, "wal_rolls")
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


def pc(x, y, digits=1):
    return ("%.*f %%" % (digits, 100.0 * x / y)) if y else "-"


def us(v):
    return "%s µs" % format(int(round(v)), ",")


def main():
    C = [load(d) for d in sys.argv[1:]]
    print("### Latency and rate\n")
    print("| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | checks | samples in the window | return |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in C:
        L = c["lat"]
        ms = lambda k: "%.2f ms" % (L[k] / 1e3)
        print("| %s | %s tps | %s | %s | %s | %s | %s | %s | %s | %d failed | %s | %d samples | %s |" % (
            c["tag"], format(int(round(c["tps"])), ","), ms("p0_us"), ms("p25_us"), ms("p50_us"), ms("p95_us"),
            ms("p99_us"), ms("max_us"), us(c["cpu"]), c["failed"], c["checks"], c["samples"], c["rc"]))
    print("\n### The wait by span\n")
    print("| cell | parked commits | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | `w1_drain` + `w2_flush` + `w5_resume` | through one sync | through two | through three or more | `commit.wal_flush` an operation | `sched.run_queue` an operation | `app.lock_wait` an operation |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in C:
        tot = c["w3"] + c["w4"] + c["other"]
        wn = sum(c["waited"])
        print("| %s | %s/s | %s (%s) | %s (%s) | %s | %s (%s) | %s | %s | %s | %s | %s | %s |" % (
            c["tag"], format(int(round(c["commits"] / c["secs"])), ","), us(c["w3"]), pc(c["w3"], tot), us(c["w4"]),
            pc(c["w4"], tot), us(c["w3"] + c["w4"]), us(c["other"]), pc(c["other"], tot), pc(c["waited"][0], wn, 0),
            pc(c["waited"][1], wn, 0), pc(sum(c["waited"][2:]), wn, 0), *(us(c["events"].get(e, 0)) for e in EVENTS)))
    print("\n### The log's device and the data file's syncs\n")
    print("| cell | log syncs | a log sync, mean | log writes | bytes a log write | the log's bytes | rolls in the window | data-file syncs | a data-file sync, mean | the data file in a sync |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for c in C:
        (n, t), (dn, dt), wn = c["device_sync"], c["data_sync"], c["device_write"][0]
        wb = share(c["b_write"], 0, 31)
        print("| %s | %s/s | %s | %s/s | %s B | %.1f MiB/s | %d rolls | %d syncs | %s | %.1f %% of the window |" % (
            c["tag"], format(int(round(n / c["secs"])), ","), us(t / max(n, 1)), format(int(round(wn / c["secs"])), ","),
            format(int(round(wb / max(wn, 1))), ","), wb / c["secs"] / 1048576.0, c["rolls"], dn, us(dt / max(dn, 1)),
            100.0 * dt / (c["secs"] * 1e6)))
    print("\n### Each span's events and time by length (time estimated from buckets)\n")
    print("| cell | span | " + " | ".join(r[0] for r in REGIMES) + " |")
    print("|---|---|" + "---|" * len(REGIMES))
    for c in C:
        for name, h in (("log sync", c["h_sync"]), ("`w3_sync_wait`", c["h_w3"]), ("`w4_sync`", c["h_w4"])):
            n, t = share(h, 0, 31), tshare(h, 0, 31)
            print("| %s | %s | %s |" % (c["tag"], name, " | ".join(
                "%s of events, %s of time" % (pc(share(h, lo, hi), n), pc(tshare(h, lo, hi), t, 0)) for _, lo, hi in REGIMES)))
    print("\n### The long syncs, and H2\n")
    print("| cell | log syncs of 8.2 ms and over | their share of the syncs' time (estimated) | of them begun beside a data-file sync | log syncs under 512 µs | of them begun beside a data-file sync | all log syncs begun beside one | the window's time beside one (estimated, an upper bound) |")
    print("|---|---|---|---|---|---|---|---|")
    for c in C:
        h, hb = c["h_sync"], c["h_beside"]
        nl, ns, n = share(h, LONG, 31), share(h, 0, SHORT), share(h, 0, 31)
        bl, bs, bn = share(hb, LONG, 31), share(hb, 0, SHORT), share(hb, 0, 31)
        dn, dt = c["data_sync"]
        # The share of the window in which a log sync would be classified
        # beside: each data-file sync's length plus the 16.384 ms after it.
        near = 100.0 * (dt + dn * 16384) / (c["secs"] * 1e6)
        print("| %s | %d syncs (%s) | %s | %d syncs (%s) | %d syncs (%s) | %d syncs (%s) | %s | %.1f %% |" % (
            c["tag"], nl, pc(nl, n), pc(tshare(h, LONG, 31), tshare(h, 0, 31)), bl, pc(bl, nl), ns, pc(ns, n), bs, pc(bs, ns),
            pc(bn, n), near))
    print("\n### Log syncs begun beside a data-file sync, by length and by time\n")
    print("| cell | 8.2 to 16.4 ms | 16.4 to 262 ms | 262 ms and over | a sync begun beside one, mean | a sync begun away from one, mean | the syncs' time in those begun beside | the syncs' time if those were as long as the others |")
    print("|---|---|---|---|---|---|---|---|")
    for c in C:
        h, hb = c["h_sync"], c["h_beside"]
        (n, t), (bn, bt) = c["device_sync"], c["device_sync_beside_data"]
        grp = lambda lo, hi: "%d syncs, %d of them beside" % (share(h, lo, hi), share(hb, lo, hi))
        if not bn or n == bn:
            print("| %s | %s | %s | %s | - | %s | - | - |" % (c["tag"], grp(13, 13), grp(14, 17), grp(18, 31), us(t / max(n, 1))))
            continue
        away = (t - bt) / (n - bn)
        print("| %s | %s | %s | %s | %s | %s | %.1f %% | %.1f %% of what it was |" % (
            c["tag"], grp(13, 13), grp(14, 17), grp(18, 31), us(bt / bn), us(away), 100.0 * bt / t,
            100.0 * (t - bt + bn * away) / t))
    print("\n### What a sync covered, by its length\n")
    print("| cell | a sync under 512 µs | 512 µs to 8.2 ms | 8.2 to 16.4 ms | 16.4 ms and over |")
    print("|---|---|---|---|---|")
    for c in C:
        h, b = c["h_sync"], c["b_sync"]
        per = lambda lo, hi: ("%s B" % format(int(round(share(b, lo, hi) / share(h, lo, hi))), ",")) if share(h, lo, hi) else "-"
        print("| %s | %s | %s | %s | %s |" % (c["tag"], per(0, 8), per(9, 12), per(13, 13), per(14, 31)))
    print("\n### The writer's thread\n")
    print("| cell | its CPU at the last sample | on a CPU | run-queue wait a log sync |")
    print("|---|---|---|---|")
    for c in C:
        w = c["writer"]
        if w:
            print("| %s | CPU %s | %.1f ms/s | %s |" % (c["tag"], w["cpu"], w["run_ns"] / 1e6 / c["secs"],
                                                   us(w["delay_ns"] / 1e3 / max(c["device_sync"][0], 1))))


if __name__ == "__main__":
    main()

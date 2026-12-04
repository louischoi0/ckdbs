#!/usr/bin/env python3
"""s1_summ.py <run-dir>: WAL-AB-003-S1's per-cell table for H3, H4, H5, H6 and H7, one row a cell
of cells.txt (`tag arm cores durability level cmode`), over each cell's timed window.

- H3: seconds of the window (consecutive 1 Hz samples of gcsamples.jsonl) whose log write
  (`sys.meta`'s `cwf_flush_write_us` / `cwf_flush_write_n`, the second's delta) averages over
  10 µs. WAL-AB-002's refutation reads "one such second in B' beyond A's own count".
- H4: bytes written to the device (devsample.py, first and last sample in the window) - the log
  and the data file both, the device holds both - over an estimate of the window's
  transactions (eqbench's mix rate times the sampled seconds).
- H5: server CPU an operation (eqbench's `server_cpu_us_per_op`).
- H6: `w3_sync_wait` + `w4_sync` a commit (span sums over cores) in the seconds where the log
  rolled (`wal_rolls` moved) against the other seconds.
- H7: the pool's counts in the window (s5side.py): taken / read / built, and when the first
  body was pooled from the window's start.
"""
import gzip, json, os, sys

run = sys.argv[1]


def lines(p):
    if not os.path.exists(p):
        p += ".gz"
    if not os.path.exists(p):
        return []
    return [json.loads(l) for l in (gzip.open(p, "rt") if p.endswith(".gz") else open(p)) if l.strip()]


def per_second(S):
    """Each consecutive pair: (flush_write n, us, rolls, commits, w3+w4 us)."""
    mi = lambda s, k: int(s["meta"].get(k, 0) or 0)
    def spans(s):
        c = w = 0
        for r in s["spans"]:
            if r[0] is None:
                continue
            if r[1] == "commits":
                c += r[2]
            elif r[1] in ("w3_sync_wait", "w4_sync"):
                w += r[3]
        return c, w
    out = []
    for a, b in zip(S, S[1:]):
        ca, wa = spans(a); cb, wb = spans(b)
        out.append((mi(b, "cwf_flush_write_n") - mi(a, "cwf_flush_write_n"),
                    mi(b, "cwf_flush_write_us") - mi(a, "cwf_flush_write_us"),
                    mi(b, "wal_rolls") - mi(a, "wal_rolls"), cb - ca, wb - wa))
    return out


print("| cell | arm | level | rate (tps) | server CPU an op (µs) | device MiB written | device KiB a transaction (estimate) | seconds with a log write over 10 µs (of the window's) | rolls | `w3`+`w4` a commit, roll seconds | the other seconds | pool in the window: taken / read / built | first body pooled, from the window start (may precede it) | rc |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for line in open(os.path.join(run, "cells.txt")):
    tag, arm, cores, dur, level, cmode = line.split()
    d = os.path.join(run, tag)
    rc = open(d + "/rc").read().strip() if os.path.exists(d + "/rc") else "no rc"
    if rc.split()[1:2] != ["0"] or os.path.exists(d + "/FAIL"):
        rc += " FAIL"
    w = json.load(open(d + "/window.json"))
    m = next(p for p in json.load(open(d + "/out.json"))["phases"] if p["name"] == "mix")
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    D = [s for s in lines(os.path.join(run, tag + ".dev.jsonl")) if t0 <= s["t"] <= t1]
    G = [s for s in lines(d + "/gcsamples.jsonl") if "err" not in s and t0 <= s["t"] <= t1]
    if len(D) < 2 or len(G) < 2:
        print("| %s | %s | %s | under two samples in the window |" % (tag, arm, level))
        continue
    mib = (D[-1]["w_sectors"] - D[0]["w_sectors"]) * 512 / 2**20
    txn = m["throughput_ops"] * (D[-1]["t"] - D[0]["t"])
    P = per_second(G)
    slow = sum(1 for n, u, *_ in P if n and u / n > 10)
    rolls = sum(p[2] for p in P)
    rcs = [p for p in P if p[2] > 0]
    oc = [p for p in P if p[2] == 0]
    per = lambda X: "%.0f µs (%d s)" % (sum(p[4] for p in X) / max(sum(p[3] for p in X), 1), len(X)) if X else "-"
    Q = [(l["t"], l["pool"]) for l in lines(os.path.join(run, tag + ".side.jsonl")) if l.get("pool")]
    inw = [q for q in Q if t0 <= q[0] <= t1]
    g = lambda p, k: int(p.get("wal_pool_" + k, 0))
    pool = " / ".join(str(g(inw[-1][1], k) - g(inw[0][1], k)) for k in ("taken", "read", "built")) if len(inw) >= 2 else "-"
    held = next((t for t, p in Q if g(p, "pooled") > 0), None)
    held = "never" if held is None else "%+.1f s" % (held - t0)
    print("| %s | %s | %s | %s | %.0f | %.0f | %.2f | %d of %d | %d | %s | %s | %s | %s | %s |" % (
        tag, "B'" if arm == "BP" else arm, level, format(round(m["throughput_ops"]), ","),
        m["server_cpu_us_per_op"], mib, mib * 1024 / txn, slow, len(P), rolls, per(rcs), per(oc), pool, held, rc))

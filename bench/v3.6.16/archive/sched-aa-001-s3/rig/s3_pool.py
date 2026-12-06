#!/usr/bin/env python3
"""SCHED-AA-001-S3: the two reps' blocks read as one set, a quantity and a pair (A against X).

d_pooled = the mean over every block of both reps of the block's d (s3_derive.py: the block's two X windows' mean less
its two A windows' mean, each rep's linear trend taken out, in percent of that rep's all-window mean). The spread: the
same statistic under relabellings of each block's four windows that keep two A and two X, 200,000 drawn at random with
a fixed seed (6^12 cannot be listed); `outside` is d_pooled outside their central 95 %. Written before rep1's data was
read. Usage: s3_pool.py <rep1_derive.json> <rep2_derive.json> ; prints JSON."""
import itertools, json, random, sys

reps = [json.load(open(p)) for p in sys.argv[1:3]]
BL, DRAWS = 6, 200_000
PICKS = list(itertools.combinations(range(4), 2))
METRICS = ["tps_client", "tx_server_per_s", "nopm_server", "no_p50_us", "no_p99_us", "no_mean_us", "pay_p50_us", "pay_p99_us",
           "pay_mean_us", "commit_p50_us", "commit_p99_us", "hold_no_us", "hold_pay_us", "lock_wait_mean_us", "lock_wait_tasks",
           "w5_resume_us", "w1_to_w5_us", "writer_cycle_us", "cpu_us_per_tx", "cpu_cores", "ktp_durable_busy_us", "ktp_lock_busy_us",
           "lock_flip_cross_us", "run_queue_mean_us",
           # diagnostics added after both reps were read (the list above is the one written before rep1's data)
           "device_sync_us", "wal_flush_mean_us", "w3_sync_wait_us", "w4_sync_us", "lock_wait_per_s", "run_queue_per_s", "idle_share",
           "kick_wake_nothing_per_s", "parked_commits_per_s", "device_sync_per_s", "pause_gap_no_us", "on_cpu_cores"]


def tables(rep, name, X):
    win, arms = rep["per_window"], rep["arms"]
    used = rep["blocks"] * BL
    x = [w[name] for w in win[:used]]
    if any(v is None for v in x):
        return None
    n = len(x)
    mean = sum(x) / n
    im = (n - 1) / 2
    slope = sum((i - im) * (v - mean) for i, v in enumerate(x)) / sum((i - im) ** 2 for i in range(n))
    y = [v - slope * (i - im) for i, v in enumerate(x)]
    out = []
    for j in range(rep["blocks"]):
        idx = [i for i in range(BL * j, BL * j + BL) if arms[i] in ("A", X)]
        yy = [y[i] for i in idx]
        own = tuple(p for p, i in enumerate(idx) if arms[i] == X)
        t = [(sum(yy[p] for p in pick) / 2 - sum(yy[p] for p in range(4) if p not in pick) / 2) / mean * 100 for pick in PICKS]
        out.append((t, t[PICKS.index(own)]))
    return out


res = {}
for X in "BC":
    res[X] = {}
    for m in METRICS:
        tb = [t for rep in reps for t in (tables(rep, m, X) or [])]
        if len(tb) != sum(r["blocks"] for r in reps):
            res[X][m] = {"not_read": "a window has no value"}
            continue
        d_blocks = [own for _, own in tb]
        d = sum(d_blocks) / len(tb)
        rng = random.Random(20261206)
        null = sorted(sum(rng.choice(t) for t, _ in tb) / len(tb) for _ in range(DRAWS))
        lo, hi = null[int(0.025 * DRAWS)], null[int(0.975 * DRAWS) - 1]
        res[X][m] = {"d_pct": d, "blocks": len(tb), "d_blocks_positive": sum(1 for v in d_blocks if v > 0), "relabel_95_pct": [lo, hi],
                     "relabel_p_two_sided": sum(1 for v in null if abs(v) >= abs(d) - 1e-12) / DRAWS, "outside": bool(d < lo or d > hi),
                     "rep_d_pct": [reps[k]["pairs"][X][m].get("d_pct") for k in range(len(reps))]}
print(json.dumps(res, indent=1))

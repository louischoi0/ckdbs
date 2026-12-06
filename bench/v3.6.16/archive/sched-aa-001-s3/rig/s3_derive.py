#!/usr/bin/env python3
"""SCHED-AA-001-S3: the windows of one rep, by arm, from the sidecar's boundary reads (sidecar_s3.py) and the
driver's `tps_1s`.

A window's figure is the delta of two boundary reads over the time between them. Three arms (A today's, B a body's
pause for the WAL writer's kick, C for any kick) go ABCCBA BCAACB CABBAC ... in blocks of six windows, each block
mirrored, so no arm's block mean carries a linear drift.

The bar's statistic, a quantity and a pair (A against X, X one of B and C), is S2's (s2_derive.py) taken over the
pair's four windows of a block: d = the mean over blocks of (the block's two X windows' mean - its two A windows'
mean), in percent of the quantity's mean over every window of the rep. The spread it is read against ("A/A", R1): the
same statistic under every relabelling of those four windows that keeps two A and two X a block (6^blocks relabellings,
the run's own among them), after the run's linear trend over the window index is taken out. `outside` is d outside the
relabellings' central 95 %.

Usage: s3_derive.py <side dir> <rep dir> ; prints JSON."""
import itertools, json, sys
from pathlib import Path

side, rep = Path(sys.argv[1]), Path(sys.argv[2])
sc = json.load(open(side / "sidecar_s3.json"))
K, ARMS, W, TCK = sc["windows"], sc["arms"], sc["window_s"], sc["clk_tck"]
B = sc["boundaries"]
assert len(B) == K + 1, f"{len(B)} boundaries for {K} windows"
BL = 6  # windows a block


def rows(name):
    return [json.loads(l) for l in (side / name).read_text().splitlines() if l.startswith("[")]


def meta(i):
    return {r[1][4:]: int(r[2]) for r in rows(f"b{i:02d}_meta.txt") if str(r[1]).startswith("spk_")}


def spans(i):
    got = {}
    for core, span, count, total, _ in rows(f"b{i:02d}_commit_wait_spans.txt"):
        if core is None:
            continue
        c = got.setdefault(span, [0, 0])
        c[0] += count
        c[1] += total
    return got


def inst_spans(i):
    """The instance's rows (core NULL): the device's own spans are booked there alone."""
    return {r[1]: (r[2], r[3]) for r in rows(f"b{i:02d}_commit_wait_spans.txt") if r[0] is None}


def waits(i):
    return {r[1]: (r[3], r[4]) for r in rows(f"b{i:02d}_wait_stats.txt") if r[0] is None}


M = [meta(i) for i in range(K + 1)]
S = [spans(i) for i in range(K + 1)]
WS = [waits(i) for i in range(K + 1)]
IS = [inst_spans(i) for i in range(K + 1)]
drv = json.load(open(rep / "driver.json"))
tps = drv["series"]["tps_1s"]
drv_t0 = drv["window"]["start_unix_ns"] / 1e9


def lo_width(idx):
    if idx < 16:
        return idx, 1
    k = 4 + (idx - 16) // 16
    return (16 + (idx - 16) % 16) << (k - 4), 1 << (k - 4)


def pct(d, name, p):
    """A percentile of a 16-an-octave histogram's delta (S2's `lat_*`), interpolated inside its bucket; microseconds."""
    b = sorted((int(k[len(name) + 2:]), v) for k, v in d.items() if k.startswith(name + "_f") and v > 0)
    n = sum(v for _, v in b)
    if n == 0:
        return None
    need, acc = n * p, 0
    for idx, v in b:
        if acc + v >= need:
            lo, w = lo_width(idx)
            return lo + w * (need - acc) / v
        acc += v
    return None


def ratio(a, b):
    return a / b if b else None


def mean_us(d, key):
    v = ratio(d.get(key + "_sum", 0), d.get(key + "_n", 0))
    return v / 1000 if v is not None else None


CAUSE_ENDS = ("noblock", "timeout", "kick", "fd", "kick_fd")
AT = ("between", "generic", "no_body", "pay_body", "othercall_body", "no_tail", "pay_tail", "othercall_tail")
KINDS = ("no", "pay", "othercall")
deltas, win = [], []
for i in range(K):
    a, b = B[i], B[i + 1]
    dur = b["meta_wall"] - a["meta_wall"]
    d = {k: M[i + 1][k] - M[i].get(k, 0) for k in M[i + 1] if not k.endswith("_max")}
    deltas.append(d)
    r = {"i": i, "arm": ARMS[i], "block": i // BL, "dur_s": round(dur, 3), "mode_at_end": M[i + 1].get("p4_mode")}
    # the driver's seconds wholly inside the window
    s0 = int(a["wall_after"] - drv_t0) + 1
    s1 = int(b["wall_before"] - drv_t0)
    sec = [tps[s] for s in range(max(s0, 0), min(s1, len(tps)))]
    r["tps_client"] = ratio(sum(sec), len(sec))
    r["tps_client_seconds"] = len(sec)
    for kind in ("no", "pay", "commit"):
        n = d.get(f"p5_lat_{kind}_n", 0)
        r[f"{kind}_per_s"] = n / dur
        r[f"{kind}_mean_us"] = ratio(d.get(f"p5_lat_{kind}_sum", 0), n)
        r[f"{kind}_p50_us"] = pct(d, f"p5_lat_{kind}", 0.50)
        r[f"{kind}_p99_us"] = pct(d, f"p5_lat_{kind}", 0.99)
        r[f"{kind}_refused"] = d.get(f"p5_lat_{kind}_refused", 0)
    tx = sum(d.get(f"p5_lat_{k}_n", 0) for k in ("no", "pay", "commit"))
    r["tx_server_per_s"] = tx / dur
    r["nopm_server"] = r["no_per_s"] * 60
    sdur = b["views"]["commit_wait_spans"]["wall"] - a["views"]["commit_wait_spans"]["wall"]
    for span in ("w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume"):
        c1, t1 = S[i + 1].get(span, (0, 0))
        c0, t0 = S[i].get(span, (0, 0))
        r[f"{span}_us"] = ratio(t1 - t0, c1 - c0)
        if span == "w5_resume":
            r["parked_commits_per_s"] = (c1 - c0) / sdur
    c1, t1 = IS[i + 1].get("device_sync", (0, 0))
    c0, t0 = IS[i].get("device_sync", (0, 0))
    r["device_sync_per_s"] = (c1 - c0) / sdur
    r["device_sync_us"] = ratio(t1 - t0, c1 - c0)
    r["writer_cycle_us"] = ratio(sdur * 1e6, c1 - c0)
    r["w1_to_w5_us"] = sum(r[f"{s}_us"] or 0 for s in ("w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume"))
    r["kicks_durable_per_s"] = (d["kicks_durable_busy"] + d["kicks_durable_slept"]) / dur
    r["kicks_lock_per_s"] = (d["kicks_lock_busy"] + d["kicks_lock_slept"]) / dur
    r["kicks_durable_busy_share"] = ratio(d["kicks_durable_busy"], d["kicks_durable_busy"] + d["kicks_durable_slept"])
    r["kicks_lock_busy_share"] = ratio(d["kicks_lock_busy"], d["kicks_lock_busy"] + d["kicks_lock_slept"])
    r["kick_wake_nothing_per_s"] = d["kick_wake_nothing"] / dur
    r["idle_share"] = sum(d.get(f"block_ns_{e}_sum", 0) for e in CAUSE_ENDS[1:]) / 1e9 / dur / 8
    r["rounds_per_s"] = d["rounds"] / dur
    r["resumes_durable_per_s"] = sum(d.get(f"resumes_durable_{e}", 0) for e in CAUSE_ENDS) / dur
    r["resumes_lock_per_s"] = sum(d.get(f"resumes_lock_{e}", 0) for e in CAUSE_ENDS) / dur
    r["resumes_durable_after_timeout_block_per_s"] = d.get("resumes_durable_timeout", 0) / dur
    r["resumes_durable_noblock_share"] = ratio(d.get("resumes_durable_noblock", 0), sum(d.get(f"resumes_durable_{e}", 0) for e in CAUSE_ENDS))
    r["resumes_lock_noblock_share"] = ratio(d.get("resumes_lock_noblock", 0), sum(d.get(f"resumes_lock_{e}", 0) for e in CAUSE_ENDS))
    for name, key in (("ktp_durable_slept_us", "kick_to_poll_durable_slept"), ("ktp_durable_busy_us", "kick_to_poll_durable_busy"),
                      ("since_round_durable_us", "since_round_ns_durable"), ("since_round_lock_us", "since_round_ns_lock"),
                      ("ktp_lock_slept_us", "kick_to_poll_lock_slept"), ("ktp_lock_busy_us", "kick_to_poll_lock_busy"),
                      ("lock_flip_same_us", "lock_flip_same"), ("lock_flip_cross_us", "lock_flip_cross"),
                      ("before_fresh_durable_us", "before_fresh_ns_durable"), ("before_fresh_lock_us", "before_fresh_ns_lock"),
                      ("before_woken_durable_us", "before_woken_ns_durable"), ("before_woken_lock_us", "before_woken_ns_lock")):
        r[name] = mean_us(d, key)
    wdur = b["views"]["wait_stats"]["wall"] - a["views"]["wait_stats"]["wall"]
    for ev, key in (("cpu.on_cpu", "on_cpu_cores"), ("commit.wal_flush", "wal_flush"), ("app.lock_wait", "lock_wait"), ("sched.run_queue", "run_queue")):
        c1, t1 = WS[i + 1].get(ev, (0, 0))
        c0, t0 = WS[i].get(ev, (0, 0))
        if ev == "cpu.on_cpu":
            r[key] = (t1 - t0) / 1e6 / wdur
        else:
            r[key + "_mean_us"] = ratio(t1 - t0, c1 - c0)
            r[key + "_per_s"] = (c1 - c0) / wdur
            r[key + "_tasks"] = (t1 - t0) / 1e6 / wdur
    cdur = b["cpu_wall"] - a["cpu_wall"]
    r["cpu_cores"] = (b["cpu"]["total"] - a["cpu"]["total"]) / TCK / cdur
    r["cpu_us_per_tx"] = ratio((b["cpu"]["total"] - a["cpu"]["total"]) / TCK * 1e6, tx * cdur / dur)
    # ---- P4's own ----
    calls = {k: d.get(f"p4_hold_ns_{k}_n", 0) for k in KINDS}
    pauses = {k: d.get(f"p4_pauses_first_{k}", 0) + d.get(f"p4_pauses_later_{k}", 0) for k in KINDS}
    r["pauses_per_s"] = sum(pauses.values()) / dur
    r["pauses_first_share"] = ratio(sum(d.get(f"p4_pauses_first_{k}", 0) for k in KINDS), sum(pauses.values()))
    r["pauses_nothing_share"] = ratio(sum(d.get(f"p4_pauses_nothing_{k}", 0) for k in KINDS), sum(pauses.values()))
    r["pauses_by_durable_per_s"] = d.get("p4_pauses_by_durable", 0) / dur
    r["pauses_by_lock_per_s"] = d.get("p4_pauses_by_lock", 0) / dur
    for k in ("no", "pay"):
        r[f"pauses_a_call_{k}"] = ratio(pauses[k], calls[k])
        r[f"pause_gap_{k}_us"] = mean_us(d, f"p4_pause_gap_ns_{k}")
        r[f"paused_us_a_call_{k}"] = ratio(d.get(f"p4_pause_gap_ns_{k}_sum", 0) / 1000, calls[k])
        r[f"hold_{k}_us"] = mean_us(d, f"p4_hold_ns_{k}")
        r[f"body_{k}_us"] = mean_us(d, f"p4_body_ns_{k}")
        r[f"poll_{k}_us"] = mean_us(d, f"p4_poll_ns_{k}")
        r[f"polls_a_call_{k}"] = ratio(d.get(f"p4_poll_ns_{k}_n", 0), calls[k])
        r[f"dispatches_a_call_{k}"] = ratio(d.get(f"p4_dispatches_{k}_sum", 0), d.get(f"p4_dispatches_{k}_n", 0))
        r[f"statements_a_call_{k}"] = ratio(d.get(f"p4_boundaries_{k}", 0) - pauses[k], calls[k])
    for cause in ("durable", "lock"):
        n = sum(d.get(f"p4_to_end_{cause}_{k}_n", 0) for k in ("generic",) + KINDS)
        nb = sum(d.get(f"p4_to_end_{cause}_{k}_n", 0) for k in KINDS)
        r[f"inpoll_{cause}_per_s"] = n / dur
        r[f"inpoll_{cause}_call_per_s"] = nb / dur
        r[f"inpoll_{cause}_to_end_us"] = ratio(sum(d.get(f"p4_to_end_{cause}_{k}_sum", 0) for k in KINDS) / 1000, nb)
        r[f"inpoll_{cause}_to_boundary_us"] = ratio(sum(d.get(f"p4_to_boundary_{cause}_{k}_sum", 0) for k in KINDS) / 1000, nb)
        r[f"inpoll_{cause}_no_boundary_share"] = ratio(sum(d.get(f"p4_no_boundary_{cause}_{k}", 0) for k in KINDS), nb)
        busy = sum(d.get(f"p4_kick_at_{cause}_{at}", 0) for at in AT)
        r[f"kick_at_{cause}_body_share"] = ratio(sum(d.get(f"p4_kick_at_{cause}_{k}_body", 0) for k in KINDS), busy)
        r[f"kick_at_{cause}_tail_share"] = ratio(sum(d.get(f"p4_kick_at_{cause}_{k}_tail", 0) for k in KINDS), busy)
        r[f"kick_at_{cause}_between_share"] = ratio(d.get(f"p4_kick_at_{cause}_between", 0), busy)
    if "cpuidle" in a and "cpuidle" in b:
        ent, tim = {}, {}
        for c in b["cpuidle"]:
            for st, v in b["cpuidle"][c].items():
                v0 = a["cpuidle"][c][st]
                ent[st] = ent.get(st, 0) + v[0] - v0[0]
                tim[st] = tim.get(st, 0) + v[1] - v0[1]
        idur = b["wall_before"] - a["wall_before"]
        tot = sum(ent.values())
        for st in ent:
            r[f"idle_{st.lower()}_entry_share"] = ratio(ent[st], tot)
            r[f"idle_{st.lower()}_time_share"] = tim[st] / 1e6 / idur / len(b["cpuidle"])
        r["idle_entries_per_s"] = tot / idur
    win.append(r)

SKIP = {"i", "arm", "block", "dur_s", "mode_at_end", "tps_client_seconds"}
metrics = [k for k in win[0] if k not in SKIP]
blocks = K // BL
used = blocks * BL
PICKS = list(itertools.combinations(range(4), 2))


def stat(name, X):
    x = [w[name] for w in win[:used]]
    if any(v is None for v in x):
        return {"not_read": "a window has no value"}
    n = len(x)
    mean = sum(x) / n
    arm = {a: [v for v, w in zip(x, win) if w["arm"] == a] for a in "ABC"}
    arm_mean = {a: sum(v) / len(v) for a, v in arm.items()}
    if mean == 0:
        return {"mean": 0, "arm_mean": arm_mean}
    im = (n - 1) / 2
    slope = sum((i - im) * (v - mean) for i, v in enumerate(x)) / sum((i - im) ** 2 for i in range(n))
    y = [v - slope * (i - im) for i, v in enumerate(x)]  # trend taken out
    d_blocks, table = [], []
    for j in range(blocks):
        idx = [i for i in range(BL * j, BL * j + BL) if ARMS[i] in ("A", X)]
        yy, lab = [y[i] for i in idx], [ARMS[i] for i in idx]
        xs = [v for v, l in zip(yy, lab) if l == X]
        as_ = [v for v, l in zip(yy, lab) if l == "A"]
        d_blocks.append((sum(xs) / 2 - sum(as_) / 2) / mean * 100)
        table.append([(sum(yy[p] for p in pick) / 2 - sum(yy[p] for p in range(4) if p not in pick) / 2) / mean * 100 for pick in PICKS])
    d = sum(d_blocks) / blocks
    null = sorted(sum(c) / blocks for c in itertools.product(*table))
    lo, hi = null[int(0.025 * len(null))], null[int(0.975 * len(null)) - 1]
    p_two = sum(1 for v in null if abs(v) >= abs(d) - 1e-12) / len(null)
    return {"mean": mean, "arm_mean": arm_mean, "trend_pct_a_window": slope / mean * 100,
            "d_pct": d, "d_blocks_pct": d_blocks, "d_blocks_positive": sum(1 for v in d_blocks if v > 0),
            "relabel_95_pct": [lo, hi], "relabel_p_two_sided": p_two, "relabellings": len(null), "outside": bool(d < lo or d > hi)}


res = {"windows": K, "window_s": W, "arms": ARMS, "blocks": blocks,
       "pairs": {X: {m: stat(m, X) for m in metrics} for X in "BC"}, "per_window": win}

# every counter of the spike summed over each arm's windows (a ratio of sums is read from these, not a mean of means)
by_arm = {a: {} for a in "ABC"}
arm_s = {a: 0.0 for a in "ABC"}
for i in range(used):
    arm_s[ARMS[i]] += B[i + 1]["meta_wall"] - B[i]["meta_wall"]
    for k, v in deltas[i].items():
        if "_lat_" in k or k in ("p4_mode", "p5_on"):
            continue
        by_arm[ARMS[i]][k] = by_arm[ARMS[i]].get(k, 0) + v
res["arm_seconds"] = arm_s
res["counters_by_arm"] = by_arm
res["switch_check"] = {"switches": M[K].get("p4_switches", 0) - M[0].get("p4_switches", 0),
                       "expected": sum(1 for i in range(1, K) if ARMS[i] != ARMS[i - 1]) + (1 if ARMS[0] != "A" else 0),
                       "mode_at_each_boundary": [M[i].get("p4_mode") for i in range(K + 1)],
                       "arm_before_each_boundary": ["-"] + list(ARMS),
                       "pauses_by_mode_in_arm": {a: {m: by_arm[a].get(f"p4_pauses_mode_{m}", 0) for m in "abc"} for a in "ABC"},
                       "p5_rounds_b": M[K].get("p5_rounds_b", 0)}
res["boundary_read_s"] = {"max": max(b["wall_after"] - b["wall_before"] for b in B[1:-1]), "mean": sum(b["wall_after"] - b["wall_before"] for b in B[1:-1]) / (K - 1)}

# sys.wait_stats by arm: the sum of each arm's windows
wsa = {}
for i in range(used):
    for ev in WS[i + 1]:
        c1, t1 = WS[i + 1][ev]
        c0, t0 = WS[i].get(ev, (0, 0))
        e = wsa.setdefault(ev, {a: [0, 0] for a in "ABC"})[ARMS[i]]
        e[0] += c1 - c0
        e[1] += t1 - t0
ws_s = {a: sum(B[i + 1]["views"]["wait_stats"]["wall"] - B[i]["views"]["wait_stats"]["wall"] for i in range(used) if ARMS[i] == a) for a in "ABC"}
res["wait_stats_by_arm"] = {"arm_seconds": ws_s, "events": {ev: {a: {"count": v[a][0], "total_s": round(v[a][1] / 1e6, 3)} for a in "ABC"}
                                                             for ev, v in sorted(wsa.items(), key=lambda kv: -sum(x[1] for x in kv[1].values())) if sum(x[1] for x in v.values()) > 0}}

# sys.ash by arm: a sample falls in the window whose boundaries (the instance's monotonic clock) hold it
ash_f = side / f"b{K:02d}_ash.txt"
if ash_f.exists():
    edges = [b["mono_after"] * 1e6 for b in B]
    agg, late, outside_n, total = {a: {} for a in "ABC"}, {a: 0 for a in "ABC"}, 0, 0
    for l in ash_f.read_text().splitlines():
        if not l.startswith("["):
            continue
        ts, core, kind, state, event, klass, lt = json.loads(l)
        total += 1
        if ts < edges[0] or ts >= edges[K]:
            outside_n += 1
            continue
        i = max(j for j in range(K) if edges[j] <= ts)
        a = ARMS[i]
        k = f"{state}|{event}|{klass}|{kind}"
        agg[a][k] = agg[a].get(k, 0) + 1
        late[a] += lt
    res["ash_by_arm"] = {"rows": total, "outside_window": outside_n, "late": late, "samples": {a: sum(v.values()) for a, v in agg.items()},
                         "by_state_event_class_kind": {a: dict(sorted(v.items(), key=lambda kv: -kv[1])) for a, v in agg.items()}}
res["meta_end"] = {k: v for k, v in ((r[1], r[2]) for r in rows(f"b{K:02d}_meta.txt")) if k in ("ash_busy", "ash_dropped", "ash_interval_ms", "ash_samples")}
res["driver"] = {"nopm": round(drv["throughput"]["nopm"]), "tpm": drv["throughput"]["tpm"], "aborts": drv["aborts"], "failed": drv["failed"],
                 "tx": {k: {x: v[x] for x in ("commits", "p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms", "mean_ms", "rt90_ok")} for k, v in drv["tx"].items()},
                 "tps_by_minute": [round(sum(tps[m * 60:(m + 1) * 60]) / 60) for m in range(len(tps) // 60)]}
print(json.dumps(res, indent=1))

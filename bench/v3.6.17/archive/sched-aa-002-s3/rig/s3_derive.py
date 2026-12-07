#!/usr/bin/env python3
"""SCHED-AA-002-S3: S1's derive with the explicit types' histograms (sched_aa_s3.hpp: os, dl, sl, nox) and
the setting's turns a second (sys.meta contention_call_commit_yields) by window. SCHED-AA-002-S1 (from s2_derive.py): past 7 blocks the spread is drawn from 200,000 seeded relabellings,
not all 6^blocks. Adds the writer's self-ask by window, H6's no_round breakdown, and a switch
check of the flag the two arms differ in (sidecar_s1.py's arm_flags).

SCHED-AA-001-S2: the windows of one rep, by arm, from the sidecar's boundary reads (sidecar_s2.py) and the
driver's `tps_1s`.

A window's figure is the delta of two boundary reads over the time between them. The arms go ABBA BAAB ... in
blocks of four windows, so each block's B minus A carries no linear drift.

The bar's statistic, a quantity: d = the mean over blocks of (the block's two B windows' mean - its two A windows'
mean), in percent of the quantity's mean over every window. The spread it is read against ("A/A", R1): the same
statistic under every relabelling of the windows that keeps two A and two B a block (6^blocks relabellings, the run's
own among them), after the run's linear trend over the window index is taken out (the arms are balanced against it).
`outside` is d outside the relabellings' central 95 %. Beside it: the largest difference between two windows of one
arm inside a block (trend taken out), and each block's d.

Usage: s2_derive.py <side dir> <rep dir> ; prints JSON."""
import itertools, json, random, sys
from pathlib import Path

side, rep = Path(sys.argv[1]), Path(sys.argv[2])
sc = json.load(open(side / "sidecar_s2.json"))
K, ARMS, W, TCK = sc["windows"], sc["arms"], sc["window_s"], sc["clk_tck"]
B = sc["boundaries"]
assert len(B) == K + 1, f"{len(B)} boundaries for {K} windows"


def rows(name):
    return [json.loads(l) for l in (side / name).read_text().splitlines() if l.startswith("[")]


def meta(i):
    got = {}
    for r in rows(f"b{i:02d}_meta.txt"):
        if str(r[1]).startswith("spk_"):
            got[r[1][4:]] = int(r[2])
        elif r[1] == "contention_call_commit_yields":
            got["call_commit_yields"] = int(r[2])
    return got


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
IDLE_EXIT_US = {"POLL": 0, "C1_ACPI": 1, "C2_ACPI": 127, "C3_ACPI": 1048}  # the host's cpuidle `latency` files, 2026-12-06
drv = json.load(open(rep / "driver.json"))
tps = drv["series"]["tps_1s"]
drv_t0 = drv["window"]["start_unix_ns"] / 1e9


def lo_width(idx):
    if idx < 16:
        return idx, 1
    k = 4 + (idx - 16) // 16
    return (16 + (idx - 16) % 16) << (k - 4), 1 << (k - 4)


def pct(d, name, p):
    """A percentile of a 16-an-octave histogram's delta, interpolated inside its bucket; microseconds."""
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


CAUSE_ENDS = ("noblock", "timeout", "kick", "fd", "kick_fd")
win = []
for i in range(K):
    a, b = B[i], B[i + 1]
    dur = b["meta_wall"] - a["meta_wall"]
    d = {k: M[i + 1][k] - M[i].get(k, 0) for k in M[i + 1] if not k.endswith("_max")}
    r = {"i": i, "arm": ARMS[i], "block": i // 4, "dur_s": round(dur, 3), "on_at_end": M[i + 1].get("p5_on")}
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
    for kind in ("os", "dl", "sl", "nox", "untyped"):
        n = d.get(f"s3_lat_{kind}_n", 0)
        r[f"{kind}_per_s"] = n / dur
        r[f"{kind}_mean_us"] = ratio(d.get(f"s3_lat_{kind}_sum", 0), n)
        r[f"{kind}_p50_us"] = pct(d, f"s3_lat_{kind}", 0.50)
        r[f"{kind}_p99_us"] = pct(d, f"s3_lat_{kind}", 0.99)
        r[f"{kind}_refused"] = d.get(f"s3_lat_{kind}_refused", 0)
    r["call_commit_yields_per_s"] = d.get("call_commit_yields", 0) / dur
    r["yield_on_cores_at_end"] = M[i + 1].get("s3_yield_on_cores")
    tx = sum(d.get(f"p5_lat_{k}_n", 0) for k in ("no", "pay", "commit"))
    r["tx_server_per_s"] = tx / dur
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
    r["device_sync_duty"] = (t1 - t0) / 1e6 / sdur
    r["writer_gap_us"] = ratio(sdur * 1e6 - (t1 - t0), c1 - c0)
    r["commits_per_device_sync"] = ratio(r["parked_commits_per_s"], r["device_sync_per_s"])
    r["w1_to_w5_us"] = sum(r[f"{s}_us"] or 0 for s in ("w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume"))
    r["kicks_durable_per_s"] = (d["kicks_durable_busy"] + d["kicks_durable_slept"]) / dur
    r["kicks_durable_slept_per_s"] = d["kicks_durable_slept"] / dur
    r["kicks_lock_per_s"] = (d["kicks_lock_busy"] + d["kicks_lock_slept"]) / dur
    r["writer_rounds_per_s"] = d["writer_passes"] / dur
    r["kick_wake_nothing_per_s"] = d["kick_wake_nothing"] / dur
    r["futile_then_block_per_s"] = d["futile_then_block"] / dur
    r["blocks_kick_per_s"] = d.get("block_ns_kick_n", 0) / dur
    r["blocks_all_per_s"] = sum(d.get(f"block_ns_{e}_n", 0) for e in CAUSE_ENDS[1:]) / dur
    r["idle_share"] = sum(d.get(f"block_ns_{e}_sum", 0) for e in CAUSE_ENDS[1:]) / 1e9 / dur / 8
    r["rounds_per_s"] = d["rounds"] / dur
    r["resumes_durable_per_s"] = sum(d.get(f"resumes_durable_{e}", 0) for e in CAUSE_ENDS) / dur
    r["resumes_durable_after_timeout_block"] = d.get("resumes_durable_timeout", 0)
    r["resumes_durable_after_timeout_block_per_s"] = d.get("resumes_durable_timeout", 0) / dur
    r["resumes_lock_after_timeout_block"] = d.get("resumes_lock_timeout", 0)
    r["resumes_durable_noblock_share"] = ratio(d.get("resumes_durable_noblock", 0), sum(d.get(f"resumes_durable_{e}", 0) for e in CAUSE_ENDS))
    for name, key in (("ktp_durable_slept_us", "kick_to_poll_durable_slept"), ("ktp_durable_busy_us", "kick_to_poll_durable_busy"),
                      ("wake_lat_durable_us", "wake_lat_durable"), ("since_round_durable_us", "since_round_ns_durable"),
                      ("ktp_lock_slept_us", "kick_to_poll_lock_slept"), ("ktp_lock_busy_us", "kick_to_poll_lock_busy")):
        v = ratio(d.get(key + "_sum", 0), d.get(key + "_n", 0))
        r[name] = v / 1000 if v is not None else None
    r["unclaimed_durable_per_s"] = (d["unclaimed_durable_busy"] + d["unclaimed_durable_slept"]) / dur
    wdur = b["views"]["wait_stats"]["wall"] - a["views"]["wait_stats"]["wall"]
    for ev, key in (("cpu.on_cpu", "on_cpu_cores"), ("commit.wal_flush", "wal_flush"), ("app.lock_wait", "lock_wait"), ("sched.run_queue", "run_queue")):
        c1, t1 = WS[i + 1].get(ev, (0, 0))
        c0, t0 = WS[i].get(ev, (0, 0))
        if ev == "cpu.on_cpu":
            r[key] = (t1 - t0) / 1e6 / wdur
        else:
            r[key + "_mean_us"] = ratio(t1 - t0, c1 - c0)
            r[key + "_per_s"] = (c1 - c0) / wdur
    cdur = b["cpu_wall"] - a["cpu_wall"]
    r["cpu_cores"] = (b["cpu"]["total"] - a["cpu"]["total"]) / TCK / cdur
    wr = lambda x: sum(v[1] for v in x["cpu"]["threads"].values() if v[0] == "kds-wal-writer")
    r["writer_cpu_cores"] = (wr(b) - wr(a)) / TCK / cdur
    r["cpu_us_per_tx"] = ratio((b["cpu"]["total"] - a["cpu"]["total"]) / TCK * 1e6, tx * cdur / dur)
    if "cpuidle" in a and "cpuidle" in b:
        ent, tim, above, below = {}, {}, {}, {}
        for c in b["cpuidle"]:
            for st, v in b["cpuidle"][c].items():
                v0 = a["cpuidle"][c][st]
                ent[st] = ent.get(st, 0) + v[0] - v0[0]
                tim[st] = tim.get(st, 0) + v[1] - v0[1]
                above[st] = above.get(st, 0) + v[2] - v0[2]
                below[st] = below.get(st, 0) + v[3] - v0[3]
        idur = b["wall_before"] - a["wall_before"]
        tot = sum(ent.values())
        for st in ent:
            key = st.lower()
            r[f"idle_{key}_entries_per_s"] = ent[st] / idur
            r[f"idle_{key}_entry_share"] = ratio(ent[st], tot)
            r[f"idle_{key}_time_share"] = tim[st] / 1e6 / idur / len(b["cpuidle"])
            r[f"idle_{key}_above_per_s"] = above[st] / idur
            r[f"idle_{key}_below_per_s"] = below[st] / idur
        r["idle_entries_per_s"] = tot / idur
        r["idle_exit_latency_us_an_entry"] = ratio(sum(ent[st] * IDLE_EXIT_US.get(st, 0) for st in ent), tot)
        seen = b.get("writer_cpu_seen", {})
        n = sum(seen.values())
        r["writer_cpu_samples"] = n
        r["writer_cpu_distinct"] = len(seen)
        r["writer_cpu_modal_share"] = ratio(max(seen.values()) if seen else 0, n)
        for k, v in b.get("writer_switches", {}).items():
            r[f"writer_{k}_per_s"] = (v - a.get("writer_switches", {}).get(k, 0)) / idur
    for k in ("passes", "busy", "failed", "moved", "bytes", "none"):
        r[f"ask_{k}_per_s"] = d.get(f"p5_ask_{k}", 0) / dur
    r["ask_bytes_a_move"] = ratio(d.get("p5_ask_bytes", 0), d.get("p5_ask_moved", 0))
    for k in ("timeout_resumes", "no_round", "nr_late_round", "nr_writer", "nr_stream", "nr_neither", "lost", "covered_before", "covered_after"):
        r[f"p5_h6_{k}"] = d.get(f"p5_h6_{k}_a", 0) + d.get(f"p5_h6_{k}_b", 0)
    for arm in ("a", "b"):
        for k in ("rounds", "kicks", "owed", "owed_stream_only", "not_owed", "count_no_slot", "slot_no_count", "slot_no_count_owed", "rounds_failed"):
            r[f"p5_{k}_{arm}"] = d.get(f"p5_{k}_{arm}", 0)
    win.append(r)

SKIP = {"i", "arm", "block", "dur_s", "on_at_end", "tps_client_seconds", "writer_cpu_samples", "yield_on_cores_at_end",
        "untyped_p50_us", "untyped_p99_us", "untyped_mean_us"}
metrics = [k for k in win[0] if k not in SKIP and not k.startswith("p5_")]
blocks = K // 4
used = blocks * 4
PICKS = list(itertools.combinations(range(4), 2))


def stat(name):
    x = [w[name] for w in win[:used]]
    if any(v is None for v in x):
        return {"not_read": "a window has no value"}
    n = len(x)
    mean = sum(x) / n
    if mean == 0:
        return {"mean": 0, "arm_mean": {"A": 0, "B": 0}}
    im = (n - 1) / 2
    slope = sum((i - im) * (v - mean) for i, v in enumerate(x)) / sum((i - im) ** 2 for i in range(n))
    y = [v - slope * (i - im) for i, v in enumerate(x)]  # trend taken out
    arm = {a: [v for v, w in zip(x, win) if w["arm"] == a] for a in "AB"}
    d_blocks, same_arm, table = [], [], []
    for j in range(blocks):
        yy, lab = y[4 * j:4 * j + 4], ARMS[4 * j:4 * j + 4]
        bs = [v for v, l in zip(yy, lab) if l == "B"]
        as_ = [v for v, l in zip(yy, lab) if l == "A"]
        d_blocks.append((sum(bs) / 2 - sum(as_) / 2) / mean * 100)
        same_arm += [(as_[0] - as_[1]) / mean * 100, (bs[0] - bs[1]) / mean * 100]
        table.append([(sum(yy[p] for p in pick) / 2 - sum(yy[p] for p in range(4) if p not in pick) / 2) / mean * 100 for pick in PICKS])
    d = sum(d_blocks) / blocks
    if blocks <= 7:  # every relabelling (6^blocks)
        null = sorted(sum(c) / blocks for c in itertools.product(*table))
    else:  # SCHED-AA-002-S1: 6^blocks is too many past 7 blocks; 200,000 relabellings drawn, seeded
        rng = random.Random(20261206)
        null = sorted(sum(row[rng.randrange(6)] for row in table) / blocks for _ in range(200000))
    lo, hi = null[int(0.025 * len(null))], null[int(0.975 * len(null)) - 1]
    p_two = sum(1 for v in null if abs(v) >= abs(d) - 1e-12) / len(null)
    sd = (sum((v - d) ** 2 for v in d_blocks) / (blocks - 1)) ** 0.5
    return {"mean": mean, "arm_mean": {a: sum(v) / len(v) for a, v in arm.items()},
            "arm_min_max": {a: [min(v), max(v)] for a, v in arm.items()},
            "trend_pct_a_window": slope / mean * 100,
            "d_pct": d, "d_blocks_pct": d_blocks, "d_blocks_sd_pct": sd, "d_blocks_positive": sum(1 for v in d_blocks if v > 0),
            "relabel_95_pct": [lo, hi], "relabel_p_two_sided": p_two, "relabellings": len(null), "outside": bool(d < lo or d > hi),
            "same_arm_pair_abs_max_pct": max(abs(v) for v in same_arm),
            "same_arm_pair_sd_pct": (sum(v * v for v in same_arm) / len(same_arm)) ** 0.5}


res = {"windows": K, "window_s": W, "arms": ARMS, "blocks": blocks, "stats": {m: stat(m) for m in metrics}, "per_window": win}

# the arm's own counters over the run, and the switches
tot = {k[3:]: M[K][k] - M[0].get(k, 0) for k in M[K] if k.startswith("p5_") and "_lat_" not in k and k != "p5_on"}
tot.update({k: M[K][k] - M[0].get(k, 0) for k in M[K] if k.startswith("s3_") and "_lat_" not in k and k != "s3_yield_on_cores"})
res["yield_on_cores_by_boundary"] = [M[i].get("s3_yield_on_cores") for i in range(K + 1)]
res["p5_totals"] = tot
AF = sc.get("arm_flags", {"A": [], "B": ["p5"]})
diff = sorted(set(AF["A"]) ^ set(AF["B"]))
skey = {"p5": "switches", "ask": "ask_switches", "yield": "s3_yield_switches"}
res["arm_flags"] = AF
res["switch_check_s1"] = {f: {"switches": tot.get(skey[f]),
                              "expected": sum(1 for i in range(1, K) if ARMS[i] != ARMS[i - 1]) + (1 if ARMS[0] == "B" else 0)} for f in diff}
res["ask_passes_by_label"] = {a: sum(w["ask_passes_per_s"] * w["dur_s"] for w in win if w["arm"] == a) for a in "AB"}
res["h6_by_label"] = {a: {k[6:]: sum(w[k] for w in win if w["arm"] == a) for k in win[0] if k.startswith("p5_h6_")} for a in "AB"}
res["switch_check"] = {"switches": tot.get("switches"), # seen by the last read: the flag's removal after a last window of arm B follows that read
                       "expected": sum(1 for i in range(1, K) if ARMS[i] != ARMS[i - 1]) + (1 if ARMS[0] == "B" else 0),
                       "on_at_each_boundary": [M[i].get("p5_on") for i in range(K + 1)],
                       "rounds_in_other_arm": {"in_A_windows_b_rounds": sum(w["p5_rounds_b"] for w in win if w["arm"] == "A"),
                                               "in_B_windows_a_rounds": sum(w["p5_rounds_a"] for w in win if w["arm"] == "B")}}
if "writer_cpu_seen" in B[1]:
    wc = {"A": {}, "B": {}}
    for i in range(K):
        for c, n in B[i + 1].get("writer_cpu_seen", {}).items():
            wc[ARMS[i]][c] = wc[ARMS[i]].get(c, 0) + n
    res["writer_cpu_samples_by_arm"] = {a: dict(sorted(v.items(), key=lambda kv: -kv[1])) for a, v in wc.items()}
res["boundary_read_s"] = {"max": max(b["wall_after"] - b["wall_before"] for b in B[1:-1]), "mean": sum(b["wall_after"] - b["wall_before"] for b in B[1:-1]) / (K - 1)}

# sys.wait_stats by arm: the sum of each arm's windows
by_arm = {}
for i in range(K):
    for ev in WS[i + 1]:
        c1, t1 = WS[i + 1][ev]
        c0, t0 = WS[i].get(ev, (0, 0))
        e = by_arm.setdefault(ev, {"A": [0, 0], "B": [0, 0]})[ARMS[i]]
        e[0] += c1 - c0
        e[1] += t1 - t0
arm_s = {a: sum(B[i + 1]["views"]["wait_stats"]["wall"] - B[i]["views"]["wait_stats"]["wall"] for i in range(K) if ARMS[i] == a) for a in "AB"}
res["wait_stats_by_arm"] = {"arm_seconds": arm_s, "events": {ev: {a: {"count": v[a][0], "total_s": round(v[a][1] / 1e6, 3)} for a in "AB"}
                                                              for ev, v in sorted(by_arm.items(), key=lambda kv: -(kv[1]["A"][1] + kv[1]["B"][1])) if v["A"][1] + v["B"][1] > 0}}

# sys.ash by arm: a sample falls in the window whose boundaries (the instance's monotonic clock) hold it
ash_f = side / f"b{K:02d}_ash.txt"
if ash_f.exists():
    edges = [b["mono_after"] * 1e6 for b in B]
    agg, late, outside_n, total = {"A": {}, "B": {}}, {"A": 0, "B": 0}, 0, 0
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

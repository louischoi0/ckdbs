#!/usr/bin/env python3
"""SCHED-AA-001-S0: the figures the results file quotes, derived from s0_read.py's JSON and the sidecar's reads.
Every count is the window's delta (end minus start). Usage: s0_derive.py <s0_read json> <side dir> <window s> <cores>
Prints JSON. Times in the spike's histograms are ns; sys.wait_stats, sys.run_queue_waits and sys.commit_wait_spans
carry microseconds."""
import json, sys
from pathlib import Path

r = json.load(open(sys.argv[1]))
side = Path(sys.argv[2])
window = float(sys.argv[3])
cores = int(sys.argv[4])
c, h = r["counts"], r["hists"]
out = {}


def rows(name):
    return [json.loads(l) for l in (side / name).read_text().splitlines() if l.startswith("[")]


def pct(a, b):
    return round(100.0 * a / b, 2) if b else None


def us(ns):
    return round(ns / 1000.0, 2)


CAUSES = ("durable", "lock", "page_read", "ceiling", "other")

# kicks by cause
k = {}
for cause in CAUSES:
    b, s = c[f"kicks_{cause}_busy"], c[f"kicks_{cause}_slept"]
    k[cause] = {"busy": b, "slept": s, "all": b + s, "slept_pct": pct(s, b + s)}
k["all"] = sum(v["all"] for v in k.values())
k["all_a_s"] = round(k["all"] / window)
out["kicks"] = k

# H1: kick to poll, by cause and by slept
h1 = {}
for cause in CAUSES:
    for s in ("slept", "busy"):
        x = h[f"kick_to_poll_{cause}_{s}"]
        if x["n"] > 0:
            h1[f"{cause}_{s}"] = {"n": x["n"], "mean_us": us(x["mean"]), "p50_le_us": us(x["p50_le"]),
                                  "p90_le_us": us(x["p90_le"]), "p99_le_us": us(x["p99_le"]),
                                  "under_16384ns_pct": pct(sum(v for b, v in x["buckets"].items() if int(b) < 14), x["n"]),
                                  "under_32768ns_pct": pct(sum(v for b, v in x["buckets"].items() if int(b) < 15), x["n"])}
    for name in ("wake_lat", "wake_to_poll", "since_round_ns", "before_woken_ns", "before_fresh_ns", "place_polls",
                 "before_fresh_polls"):
        x = h[f"{name}_{cause}"]
        if x["n"] > 0:
            unit_ns = name not in ("place_polls", "before_fresh_polls")
            h1[f"{name}_{cause}"] = {"n": x["n"], "mean": us(x["mean"]) if unit_ns else x["mean"],
                                     "p50_le": us(x["p50_le"]) if unit_ns else x["p50_le"],
                                     "p90_le": us(x["p90_le"]) if unit_ns else x["p90_le"],
                                     "p99_le": us(x["p99_le"]) if unit_ns else x["p99_le"],
                                     "unit": "us" if unit_ns else "polls"}
            # Bucket 0 holds the values 0 and 1: for a time in ns that is "no time", for a poll count it is not
            # "none", so a count's share with none is bounded from its sum (each such resume had 1 or more).
            if unit_ns:
                h1[f"{name}_{cause}"]["zero_pct"] = pct(x["buckets"].get("0", 0), x["n"])
            else:
                h1[f"{name}_{cause}"]["sum"] = x["sum"]
                h1[f"{name}_{cause}"]["with_one_or_more_pct_at_most"] = pct(min(x["sum"], x["n"]), x["n"])
for s in ("same", "cross"):
    x = h[f"lock_flip_{s}"]
    h1[f"lock_flip_{s}"] = {"n": x["n"], "mean_us": us(x["mean"]), "p50_le_us": us(x["p50_le"]),
                            "p90_le_us": us(x["p90_le"]), "p99_le_us": us(x["p99_le"])}
out["h1"] = h1

# resumes by cause and by how the round's PollReady ended
res = {}
for cause in CAUSES:
    ends = {e: c[f"resumes_{cause}_{e}"] for e in ("kick", "kick_fd", "fd", "noblock", "timeout")}
    tot = sum(ends.values())
    res[cause] = {"all": tot, **ends, **{e + "_pct": pct(v, tot) for e, v in ends.items()},
                  "no_stamp": c[f"resumes_no_stamp_{cause}"], "no_stamp_pct": pct(c[f"resumes_no_stamp_{cause}"], tot)}
out["resumes"] = res

# a weighted kick-to-poll a durable resume, set beside w5_resume
ds, db = h["kick_to_poll_durable_slept"], h["kick_to_poll_durable_busy"]
out["durable_kick_to_poll_stamped_mean_us"] = us((ds["sum"] + db["sum"]) / (ds["n"] + db["n"]))
ls, lb = h["kick_to_poll_lock_slept"], h["kick_to_poll_lock_busy"]
out["lock_kick_to_poll_stamped_mean_us"] = us((ls["sum"] + lb["sum"]) / (ls["n"] + lb["n"]))

# H5: the writer's class of its kicks
w = {}
tot = 0
for klass in ("not_covered", "covered_new", "covered_before"):
    b, s = c[f"writer_kick_{klass}_busy"], c[f"writer_kick_{klass}_slept"]
    w[klass] = {"busy": b, "slept": s, "all": b + s}
    tot += b + s
for klass in ("not_covered", "covered_new", "covered_before"):
    w[klass]["pct"] = pct(w[klass]["all"], tot)
w["classed"] = tot
w["passes"] = c["writer_passes"]
w["passes_kicking"] = c["writer_passes_kicking"]
w["cores_kicked_a_kicking_pass"] = round(tot / c["writer_passes_kicking"], 2)
w["not_covered_a_kicking_pass"] = round(w["not_covered"]["all"] / c["writer_passes_kicking"], 2)
out["writer"] = w
kick_only = h["block_ns_kick"]["n"]
out["futile"] = {
    "kick_ended_blocks": kick_only, "kick_fd_ended_blocks": h["block_ns_kick_fd"]["n"],
    "kick_wake_nothing": c["kick_wake_nothing"], "kick_wake_nothing_pct_of_kick_ended": pct(c["kick_wake_nothing"], kick_only),
    "futile_then_block": c["futile_then_block"], "futile_then_block_pct": pct(c["futile_then_block"], c["kick_wake_nothing"]),
    "futile_mask": {m[len("futile_mask_"):]: v for m, v in c.items() if m.startswith("futile_mask_")},
    "kick_end_mask": {m[len("kick_end_mask_"):]: v for m, v in c.items() if m.startswith("kick_end_mask_")},
    "unclaimed": {cause: {"busy": c[f"unclaimed_{cause}_busy"], "slept": c[f"unclaimed_{cause}_slept"]} for cause in CAUSES},
    "a_s": round(c["kick_wake_nothing"] / window, 1),
}

# idle blocks by what ended them
bl, tot_n, tot_ns = {}, 0, 0
for e in ("fd", "kick", "kick_fd", "timeout"):
    x = h[f"block_ns_{e}"]
    bl[e] = {"n": x["n"], "mean_us": us(x["mean"]), "p50_le_us": us(x["p50_le"]), "p90_le_us": us(x["p90_le"]),
             "p99_le_us": us(x["p99_le"]), "total_s": round(x["sum"] / 1e9, 1)}
    tot_n += x["n"]
    tot_ns += x["sum"]
for e in bl:
    bl[e]["n_pct"] = pct(bl[e]["n"], tot_n)
    bl[e]["time_pct"] = pct(bl[e]["total_s"], tot_ns / 1e9)
bl["all"] = {"n": tot_n, "total_s": round(tot_ns / 1e9, 1), "mean_us": us(tot_ns / tot_n),
             "idle_pct_of_wall": pct(tot_ns / 1e9, window * cores)}
bl["asked"] = {a: c[f"block_asked_{a}"] for a in ("1ms", "2to9ms", "10ms")}
out["blocks"] = bl
out["rounds"] = {"all": c["rounds"], "with_resume": c["rounds_with_resume"], "budget_hit": c["rounds_budget_hit"]}

# sys.commit_wait_spans, the instance's row (core null), microseconds
spans = {row[1]: (row[2], row[3]) for row in r["commit_wait_spans"] if row[0] is None}
commits = spans["commits"][0]
out["commit_spans"] = {"parked_commits": commits,
                       **{s + "_mean_us": round(spans[s][1] / commits, 1)
                          for s in ("w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume")},
                       "device_sync": {"n": spans["device_sync"][0], "mean_us": round(spans["device_sync"][1] / spans["device_sync"][0], 1)},
                       "releasing_syncs": spans["releasing_syncs"][0]}


def delta(name, key, cols):
    s = {tuple(x[i] for i in key): x for x in rows("start_" + name)}
    o = {}
    for x in rows("end_" + name):
        kk = tuple(x[i] for i in key)
        o[kk] = [x[i] - s[kk][i] for i in cols] if kk in s else [x[i] for i in cols]
    return o


# sys.wait_stats: the NULL-core total row, count and microseconds
ws = delta("wait_stats.txt", (0, 1), (3, 4))
out["wait_stats"] = {ev: {"count": v[0], "s": round(v[1] / 1e6, 1), "s_a_window_s": round(v[1] / 1e6 / window, 2)}
                     for (core, ev), v in sorted(ws.items(), key=lambda kv: -kv[1][1]) if core is None and (v[0] or v[1])}

# sys.run_queue_waits: summed over cores
rq = {}
for (core, kind), v in delta("run_queue_waits.txt", (0, 1), (2, 3)).items():
    if core is None:
        continue
    a = rq.setdefault(kind, [0, 0])
    a[0] += v[0]
    a[1] += v[1]
out["run_queue_waits"] = {kind: {"count": v[0], "s": round(v[1] / 1e6, 2), "mean_us": round(v[1] / v[0], 2) if v[0] else None}
                          for kind, v in rq.items()}
out["sidecar"] = json.load(open(side / "sidecar_summary.json")).get("ash")
if "driver" in r:
    out["driver"] = r["driver"]
print(json.dumps(out, indent=1))

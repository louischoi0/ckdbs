#!/usr/bin/env python3
"""SCHED-AA-001-S2: the results file's tables, as markdown, from rep1_derive.json and rep2_derive.json (and the
sweeps for the rows the derivation does not carry). Usage: s2_tables.py <dir holding the four files>"""
import json, lzma, sys
from pathlib import Path

d = Path(sys.argv[1])
D = {r: json.load(open(d / f"{r}_derive.json")) for r in ("rep1", "rep2")}


def sweep(r):
    p = d / f"{r}_sweep.json"
    return json.load(open(p)) if p.exists() else json.loads(lzma.open(d / f"{r}_sweep.json.xz").read())


SW = {r: sweep(r) for r in D}


def num(v, unit=""):
    if v is None:
        return "-"
    a = abs(v)
    s = f"{v:,.0f}" if a >= 1000 else f"{v:,.1f}" if a >= 100 else f"{v:,.2f}" if a >= 1 else f"{v:,.4f}"
    return s + unit


def cells(r, key, scale=1.0, unit=""):
    s = D[r]["stats"].get(key)
    if not s or "d_pct" not in s:
        return ["-"] * 5
    lo, hi = s["relabel_95_pct"]
    return [num(s["arm_mean"]["A"] * scale, unit), num(s["arm_mean"]["B"] * scale, unit), f"{s['d_pct']:+.2f} %", (f"±{hi:.2f} %" if f"{-lo:.2f}" == f"{hi:.2f}" else f"{lo:+.2f} to {hi:+.2f} %"),
            ("**outside**" if s["outside"] else "inside") + f", {s['d_blocks_positive']} of {D[r]['blocks']} up"]


def table(title, rows):
    print(f"\n{title}\n")
    print("| quantity | rep1 A | rep1 B | rep1 d | rep1 spread (95 %) | rep1 | rep2 A | rep2 B | rep2 d | rep2 spread (95 %) | rep2 |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for label, key, scale, unit in rows:
        print("| " + " | ".join([label] + cells("rep1", key, scale, unit) + cells("rep2", key, scale, unit)) + " |")


ms = 1 / 1000
table("T1", [
    ("driver's throughput (`tps_1s`)", "tps_client", 1, " tps"),
    ("server: the three statement kinds ended", "tx_server_per_s", 1, " /s"),
    ("server: `CALL oc_no*` (NewOrder)", "no_per_s", 1, " /s"),
    ("server: `CALL oc_pay` (Payment)", "pay_per_s", 1, " /s"),
    ("NewOrder p50", "no_p50_us", ms, " ms"), ("NewOrder p99", "no_p99_us", ms, " ms"), ("NewOrder mean", "no_mean_us", ms, " ms"),
    ("Payment p50", "pay_p50_us", ms, " ms"), ("Payment p99", "pay_p99_us", ms, " ms"), ("Payment mean", "pay_mean_us", ms, " ms"),
    ("explicit `COMMIT` p50", "commit_p50_us", ms, " ms"), ("explicit `COMMIT` p99", "commit_p99_us", ms, " ms"),
])
table("T2", [
    ("`w5_resume` a parked commit", "w5_resume_us", 1, " µs"),
    ("the writer's kicks", "kicks_durable_per_s", 1, " /s"),
    ("of them to a sleeping reactor", "kicks_durable_slept_per_s", 1, " /s"),
    ("blocks a kick alone ended", "blocks_kick_per_s", 1, " /s"),
    ("of them, the round resumed and ran nothing (`kick_wake_nothing`)", "kick_wake_nothing_per_s", 1, " /s"),
    ("durable stamps no resumed task claimed", "unclaimed_durable_per_s", 1, " /s"),
    ("kick to resume, durable, sleeping destination", "ktp_durable_slept_us", 1, " µs"),
    ("kick to resume, durable, busy destination", "ktp_durable_busy_us", 1, " µs"),
    ("kick to `PollReady`'s return, durable (`wake_lat`)", "wake_lat_durable_us", 1, " µs"),
    ("kick to resume, lock, sleeping destination", "ktp_lock_slept_us", 1, " µs"),
    ("kick to resume, lock, busy destination", "ktp_lock_busy_us", 1, " µs"),
    ("durable resumes after a block the timeout ended", "resumes_durable_after_timeout_block_per_s", 1, " /s"),
    ("lock resumes after a block the timeout ended, a window", "resumes_lock_after_timeout_block", 1, ""),
])
table("T3", [
    ("parked commits", "parked_commits_per_s", 1, " /s"),
    ("`w1_drain`", "w1_drain_us", 1, " µs"), ("`w2_flush`", "w2_flush_us", 1, " µs"), ("`w3_sync_wait`", "w3_sync_wait_us", 1, " µs"),
    ("`w4_sync`", "w4_sync_us", 1, " µs"), ("the five spans together", "w1_to_w5_us", 1, " µs"),
    ("device syncs", "device_sync_per_s", 1, " /s"), ("a device sync, call to return", "device_sync_us", 1, " µs"),
    ("the share of time a device sync is in flight", "device_sync_duty", 100, " %"),
    ("between two device syncs (the gap)", "writer_gap_us", 1, " µs"),
    ("parked commits a device sync", "commits_per_device_sync", 1, ""),
    ("`app.lock_wait` a wait", "lock_wait_mean_us", 1, " µs"), ("`sched.run_queue` a wait", "run_queue_mean_us", 1, " µs"),
])
table("T4", [
    ("server CPU (`/proc`, every thread)", "cpu_cores", 1, " cores"), ("`cpu.on_cpu` (`sys.wait_stats`)", "on_cpu_cores", 1, " cores"),
    ("server CPU a statement ended", "cpu_us_per_tx", 1, " µs"), ("the WAL writer's thread", "writer_cpu_cores", 100, " % of a core"),
    ("the reactors' idle share (the spike's blocks)", "idle_share", 100, " %"),
    ("idle entries, CPUs 0-7", "idle_entries_per_s", 1, " /s"),
    ("share of idle entries: POLL", "idle_poll_entry_share", 100, " %"), ("share of idle entries: C1_ACPI", "idle_c1_acpi_entry_share", 100, " %"),
    ("share of idle entries: C2_ACPI", "idle_c2_acpi_entry_share", 100, " %"), ("share of idle entries: C3_ACPI", "idle_c3_acpi_entry_share", 100, " %"),
    ("time in C1_ACPI, a CPU", "idle_c1_acpi_time_share", 100, " %"), ("time in C2_ACPI, a CPU", "idle_c2_acpi_time_share", 100, " %"),
    ("time in C3_ACPI, a CPU", "idle_c3_acpi_time_share", 100, " %"),
    ("exit latency an idle entry (estimate)", "idle_exit_latency_us_an_entry", 1, " µs"),
    ("the writer thread's voluntary switches", "writer_voluntary_ctxt_switches_per_s", 1, " /s"),
])

print("\nT5 blocks\n")
for key in ("tps_client", "tx_server_per_s", "no_p50_us", "device_sync_us", "writer_gap_us", "w3_sync_wait_us"):
    print(f"| `{key}` | " + " | ".join(" ".join(f"{v:+.2f}" for v in D[r]["stats"][key]["d_blocks_pct"]) + f" | {D[r]['stats'][key]['relabel_p_two_sided']:.4f} | {D[r]['stats'][key]['same_arm_pair_abs_max_pct']:.2f} % | {D[r]['stats'][key]['trend_pct_a_window']:+.2f} %" for r in D) + " |")

print("\nT6 p5 counters\n")
print("| the writer's kick rounds | rep1 arm A | rep1 arm B | rep2 arm A | rep2 arm B |\n|---|---|---|---|---|")
for label, k in (("kick rounds", "rounds"), ("kicks sent", "kicks"), ("a core whose lowest wait the mark covers", "owed"),
                 ("of them, covered by the stream's mark alone", "owed_stream_only"), ("a core whose lowest wait the mark does not cover", "not_owed"),
                 ("a core counted and with no slot", "count_no_slot"), ("a core with a slot and count 0", "slot_no_count"),
                 ("of them, covered", "slot_no_count_owed"), ("rounds after a failed sync", "rounds_failed")):
    print(f"| {label} | " + " | ".join(f"{D[r]['p5_totals'][k + '_' + a]:,}" for r in D for a in "ab") + " |")
for r in D:
    print(r, "switches", D[r]["switch_check"], "boundary read", D[r]["boundary_read_s"])

print("\nT7 sweep rows\n")
for label, key in (("commits that waited one sync", "span:syncs_waited_1:count"), ("two syncs", "span:syncs_waited_2:count"), ("three syncs", "span:syncs_waited_3:count"),
                   ("drain passes with a commit pending", "meta:contention:contention_drain_passes_pending"),
                   ("drains that waited out another thread's write", "meta:contention:contention_wal_flush_wait_outs"),
                   ("eventfd writes (`sched_wakes_sent`)", "meta:sched:sched_wakes_sent"), ("flush writes", "span:flush_write:count"),
                   ("commits written before their drain", "span:written_before_drain:count")):
    out = [label]
    for r in D:
        s = SW[r].get(key)
        out += [num(s["per_s"]["A"], " /s"), num(s["per_s"]["B"], " /s"), f"{s['d_pct']:+.2f} %", (f"±{s['relabel_95_pct'][1]:.2f} %" if f"{-s['relabel_95_pct'][0]:.2f}" == f"{s['relabel_95_pct'][1]:.2f}" else f"{s['relabel_95_pct'][0]:+.2f} to {s['relabel_95_pct'][1]:+.2f} %"),
                ("**outside**" if s["outside"] else "inside") + f", {s['blocks_positive']} of {D[r]['blocks']} up"] if s else ["-"] * 5
    print("| " + " | ".join(out) + " |")
for r in D:
    print(r, "sweep fields", len(SW[r]), "outside", sum(1 for v in SW[r].values() if v["outside"]))

print("\nT8 driver, whole run\n")
for r in D:
    dr = D[r]["driver"]
    print(r, "NOPM", f"{dr['nopm']:,}", "tpm", f"{dr['tpm']:,.0f}", dr["aborts"], "failed", dr["failed"], "tps by minute", dr["tps_by_minute"])
    for t, v in dr["tx"].items():
        print(f"| {r} | {t} | {v['commits']:,} commits | {v['p50_ms']:,.2f} ms | {v['p90_ms']:,.2f} ms | {v['p95_ms']:,.2f} ms | {v['p99_ms']:,.2f} ms | {v['p999_ms']:,.2f} ms | {v['max_ms']:,.2f} ms | {v['mean_ms']:,.2f} ms | {'pass' if v['rt90_ok'] else 'FAIL'} |")

print("\nT9 waits by arm\n")
for r in D:
    w = D[r]["wait_stats_by_arm"]
    sa, sb = w["arm_seconds"]["A"], w["arm_seconds"]["B"]
    print(r, f"arm seconds A {sa:.1f} B {sb:.1f}")
    for ev, v in list(w["events"].items())[:9]:
        a, b = v["A"], v["B"]
        ma = f"{a['total_s'] / a['count'] * 1e6:,.1f} µs" if a["count"] else "-"
        mb = f"{b['total_s'] / b['count'] * 1e6:,.1f} µs" if b["count"] else "-"
        print(f"| {r} | {ev} | {a['count']:,} | {a['total_s']:,.1f} s | {a['total_s'] / sa:.2f} | {ma} | {b['count']:,} | {b['total_s']:,.1f} s | {b['total_s'] / sb:.2f} | {mb} |")
    ash = D[r]["ash_by_arm"]
    print(r, "ash rows", ash["rows"], "outside", ash["outside_window"], "late", ash["late"], "samples", ash["samples"], D[r]["meta_end"])
    keys = list(dict.fromkeys(list(ash["by_state_event_class_kind"]["A"]) + list(ash["by_state_event_class_kind"]["B"])))
    for k in keys:
        a = ash["by_state_event_class_kind"]["A"].get(k, 0)
        b = ash["by_state_event_class_kind"]["B"].get(k, 0)
        print(f"| {r} | {' | '.join(k.split('|'))} | {a:,} samples | {a / ash['samples']['A'] * 100:.2f} % | {b:,} samples | {b / ash['samples']['B'] * 100:.2f} % |")
if "writer_cpu_samples_by_arm" in D["rep2"]:
    print("writer cpu", D["rep2"]["writer_cpu_samples_by_arm"])

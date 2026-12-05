#!/usr/bin/env python3
"""KEY-AA-001-S6: the results file's tables from run/ab.summary.json, every cell with its unit. Usage: mk_tables.py <D>"""
import json, sys
D = sys.argv[1]
S = json.load(open(f"{D}/run/ab.summary.json"))
R = S["reps"]
ORDER = [k for k in ("A1", "B1", "A2", "B2", "B3", "A3", "B4", "A4") if k in R and not R[k].get("missing")]
ASH = {"A2", "B2", "B4", "A4"}
TYPES = (("new_order", "NewOrder"), ("payment", "Payment"), ("order_status", "OrderStatus"), ("stock_level", "StockLevel"), ("delivery", "Delivery"))


def n(x):
    return f"{x:,.0f}"


def row(cells):
    return "| " + " | ".join(str(c) for c in cells) + " |"


def cls(r, c):
    return r["wait_us_a_txn_by_class"].get(c, 0)


print("### T1\n")
print(row(["rep (run order)"] + ORDER)); print(row(["---"] * (len(ORDER) + 1)))
print(row(["server"] + ["A `863b0c2a5`" if k[0] == "A" else "B `5cd96b9d0`" for k in ORDER]))
print(row(["`ash_interval_ms`"] + ["100 ms" if k in ASH else "1,000 ms" for k in ORDER]))
print(row(["NOPM"] + [n(R[k]["nopm"]) + " NOPM" for k in ORDER]))
print(row(["commits, all types"] + [f"{R[k]['tps']:,.1f} tps" for k in ORDER]))
print(row(["Delivery completed / queued"] + [f"{R[k]['delivery']['completed']:,} / {R[k]['delivery']['queued']:,} deliveries = {R[k]['delivery']['ratio']:.3f}" for k in ORDER]))
print(row(["Delivery queue at the window's end"] + [f"{R[k]['delivery']['queue_end']:,} queued" for k in ORDER]))
print(row(["failed / serialization aborts"] + [f"{R[k]['failed']} failed / {R[k]['aborts']['serialization']} aborts" for k in ORDER]))
print(row(["device, a write"] + [f"{R[k]['device']['ms_a_write']:.3f} ms" for k in ORDER]))
print(row(["device, written"] + [f"{R[k]['device']['write_gib']:.2f} GiB" for k in ORDER]))
print(row(["server CPU a commit"] + [f"{R[k]['server_cpu_us_a_txn']:.1f} µs" for k in ORDER]))
print(row(["server CPU, cores busy"] + [f"{R[k]['server_cpu_cores']:.2f} cores" for k in ORDER]))
print(row(["guard: foreign CPU"] + [f"{R[k]['guard']['foreign_cpu_cores']:.3f} cores" + ("" if R[k]['guard']['clean'] else " (NOT clean)") for k in ORDER]))
print(row(["1-min load at the rep's start"] + [f"{R[k]['loadavg'][0]:.2f} tasks" for k in ORDER]))
print("\n### T2\n")
print(row(["type, percentile"] + ORDER)); print(row(["---"] * (len(ORDER) + 1)))
for t, name in TYPES:
    unit = (lambda v: f"{v / 1000:.2f} s") if t == "delivery" else (lambda v: f"{v:.2f} ms")
    print(row([f"{name} commits"] + [f"{R[k]['tx'][t]['commits']:,} commits" for k in ORDER]))
    for p, pn in (("p50_ms", "p50"), ("p90_ms", "p90"), ("p95_ms", "p95"), ("p99_ms", "p99"), ("p999_ms", "p99.9"), ("max_ms", "max")):
        print(row([f"{name} {pn}"] + [unit(R[k]['tx'][t][p]) for k in ORDER]))
print("\n### T3 spreads\n")
A = [k for k in ORDER if k[0] == "A"]; B = [k for k in ORDER if k[0] == "B"]


def span(keys, f, fmt):
    v = [f(R[k]) for k in keys]
    return f"{fmt(min(v))} to {fmt(max(v))}", min(v), max(v), sum(v) / len(v)


print(row(["figure", "A, lowest to highest", "B, lowest to highest", "B's mean against A's", "B's reps outside A's spread"])); print(row(["---"] * 5))
rows = [("NOPM", lambda r: r["nopm"], lambda v: n(v) + " NOPM", +1), ("commits, all types", lambda r: r["tps"], lambda v: f"{v:,.1f} tps", +1)]
for t, name in TYPES:
    for p, pn in (("p50_ms", "p50"), ("p99_ms", "p99")):
        if t == "delivery":
            rows.append((f"{name} {pn}", (lambda r, t=t, p=p: r["tx"][t][p] / 1000), lambda v: f"{v:.2f} s", -1))
        else:
            rows.append((f"{name} {pn}", (lambda r, t=t, p=p: r["tx"][t][p]), lambda v: f"{v:.2f} ms", -1))
rows.append(("Delivery completed / queued", lambda r: r["delivery"]["ratio"], lambda v: f"{v:.3f}", +1))
rows.append(("commit wait a commit", lambda r: cls(r, "Commit"), lambda v: f"{v:,.0f} µs", 0))
rows.append(("lock wait a commit", lambda r: cls(r, "Application"), lambda v: f"{v:,.0f} µs", 0))
rows.append(("server CPU a commit", lambda r: r["server_cpu_us_a_txn"], lambda v: f"{v:.1f} µs", 0))
rows.append(("device, a write", lambda r: r["device"]["ms_a_write"], lambda v: f"{v:.3f} ms", 0))
def spread_table(A, B):
    for name, f, fmt, better in rows:
        sa, lo, hi, ma = span(A, f, fmt); sb, _, _, mb = span(B, f, fmt)
        worse = [k for k in B if (better > 0 and f(R[k]) < lo) or (better < 0 and f(R[k]) > hi)]
        good = [k for k in B if (better > 0 and f(R[k]) > hi) or (better < 0 and f(R[k]) < lo)]
        out = "-" if better == 0 else ("worse: " + (", ".join(worse) or "none") + "; better: " + (", ".join(good) or "none"))
        print(row([name, sa, sb, f"{100 * (mb / ma - 1):+.1f} %", out]))


spread_table(A, B)
HDR = row(["figure", "A, lowest to highest", "B, lowest to highest", "B's mean against A's", "B's reps outside A's spread"]) + "\n" + row(["---"] * 5)
print("\n### T3a default\n"); print(HDR); spread_table([k for k in A if k not in ASH], [k for k in B if k not in ASH])
print("\n### T3b ash100\n"); print(HDR); spread_table([k for k in A if k in ASH], [k for k in B if k in ASH])
print("\n### T4 oc_new_order\n")
print(row(["figure"] + ORDER)); print(row(["---"] * (len(ORDER) + 1)))
o = lambda k: R[k]["oc_new_order"]
print(row(["deletes in the window"] + [f"{o(k)['deletes']:,} rows" for k in ORDER]))
print(row(["retired in the window (`purged`)"] + [f"{o(k)['purged']:,} rows" for k in ORDER]))
print(row(["`est_delete_marked` at start / end"] + [("NULL / NULL" if o(k)['est_delete_marked_start'] is None and o(k)['est_delete_marked_end'] is None else f"{o(k)['est_delete_marked_start']} / {o(k)['est_delete_marked_end']} rows") for k in ORDER]))
print(row(["delete-marked at start / end (deletes less purged since mount)"] + [f"{o(k)['delete_marked_start']:,} / {o(k)['delete_marked_end']:,} rows" for k in ORDER]))
print(row(["leaves at start / end"] + [f"{o(k)['leaves_start']:,} / {o(k)['leaves_end']:,} leaves" for k in ORDER]))
print(row(["lock waits, time"] + [f"{o(k)['lock_waits']:,} waits, {o(k)['lock_wait_s']:.1f} s" for k in ORDER]))
print(row(["oldest-order read, client mean, first / last 30 s"] + [f"{R[k]['oldest_read_mean_ms_per_30s'][0]:.3f} / {R[k]['oldest_read_mean_ms_per_30s'][-1]:.3f} ms" for k in ORDER]))
print(row(["Delivery completions a second, per 30 s"] + [", ".join(str(x) for x in R[k]['delivery']['per_30s']) + " /s" for k in ORDER]))
print(row(["retire notes taken / dropped / pending at the end (`sys.meta`)"] + [(f"{int(R[k]['retire_meta']['retire_notes']):,} / {R[k]['retire_meta']['retire_notes_dropped']} / {R[k]['retire_meta']['retire_notes_pending']} notes" if R[k]['retire_meta'] else "no such section") for k in ORDER]))
print("\n### T5 waits\n")
print(row(["wait a commit, by class (`sys.wait_stats`, end less start, cores summed)"] + ORDER)); print(row(["---"] * (len(ORDER) + 1)))
for c in ("Commit", "Application", "CPU", "Scheduler", "System I/O", "User I/O", "Idle"):
    print(row([c + {"Commit": " (`commit.wal_flush`)", "Application": " (`app.lock_wait`)", "CPU": " (`cpu.on_cpu`)", "Idle": " (`idle.background`, not a session's)"}.get(c, "")] + [f"{cls(R[k], c):,.1f} µs" for k in ORDER]))
print()
AK = [k for k in ORDER if "ash" in R[k]]
print(row(["`sys.ash`, the window's samples"] + AK)); print(row(["---"] * (len(AK) + 1)))
print(row(["samples in the driver's 210 s / read / late"] + [f"{R[k]['ash']['samples_in_window']:,} / {R[k]['ash']['samples_read']:,} / {R[k]['ash']['late']} samples" for k in AK]))
print(row(["last sample read, after the window's end"] + [f"{R[k]['ash']['last_sample_after_window_end_s']:.2f} s" for k in AK]))
for c in ("Commit", "Application", "CPU", "System I/O", "User I/O"):
    print(row([f"{c} share"] + [f"{R[k]['ash']['share_by_class'].get(c, 0):.1f} %" for k in AK]))
print(row(["per core, Commit share, lowest to highest"] + [f"{min(v.get('Commit', 0) for v in R[k]['ash']['by_core_top_class'].values()):.1f} to {max(v.get('Commit', 0) for v in R[k]['ash']['by_core_top_class'].values()):.1f} %" for k in AK]))
print(row(["per core, lock-wait share, lowest to highest"] + [f"{min(v.get('Application', 0) for v in R[k]['ash']['by_core_top_class'].values()):.1f} to {max(v.get('Application', 0) for v in R[k]['ash']['by_core_top_class'].values()):.1f} %" for k in AK]))
print(row(["session / background samples"] + [f"{R[k]['ash']['by_session_kind'].get('session', 0):,} / {R[k]['ash']['by_session_kind'].get('background', 0):,} samples" for k in AK]))
print(row(["`ash_busy` / `ash_dropped`"] + [" / ".join(x[2] for x in sorted(R[k]['ash'].get('ash_busy', []), key=lambda x: x[1]) if x[1] in ("ash_busy", "ash_dropped")) + " samples" for k in AK]))
print("\n### T6 long waits\n")
print(row(["share of the window's session samples"] + AK)); print(row(["---"] * (len(AK) + 1)))
for ev in ("commit.wal_flush", "app.lock_wait"):
    for ms in (10, 20):
        print(row([f"in `{ev}` for {ms} ms or more"] + [f"{R[k]['ash']['long_wait_share_of_session_samples_pct'][f'{ev}>={ms}ms']:.2f} %" for k in AK]))
print(row(["samples in `commit.wal_flush` for 10 ms or more, per core 0 to 7"] + [", ".join(str(x) for x in R[k]['ash']['commit_10ms_samples_by_core']) + " samples" for k in AK]))
for hname in ("h6", "h6b"):
    if hname not in S:
        continue
    print(f"\n### {hname}\n")
    hd = ["block", "arm", "txns", "tps", "p0", "p25", "p50", "p90", "p99", "p99.9", "max", "mean", "server CPU a txn", "commit wait a txn", "ASH samples: commit / CPU / other"]
    print(row(hd)); print(row(["---"] * len(hd)))
    for b in S[hname]["blocks"]:
        l = b["lat_us"]; cw = b["waits"].get("Commit/commit.wal_flush", {"total_us": 0})["total_us"] / b["txns"]
        ac = sum(v for k, v in b["ash"].items() if "Commit" in k); au = sum(v for k, v in b["ash"].items() if "|CPU|" in k); ao = sum(b["ash"].values()) - ac - au
        print(row([b["block"], "U (key `UPDATE`)" if b["arm"] == "U" else "D (`DELETE` + `INSERT`)", f"{b['txns']:,} txns", f"{b['tps']:,.0f} tps"] + [f"{l[p]:,.1f} µs" for p in ("p0", "p25", "p50", "p90", "p99", "p99.9", "p100")]
                  + [f"{b['mean_us']:.1f} µs", f"{b['server_cpu_us_a_txn']:.1f} µs", f"{cw:.1f} µs", f"{ac} / {au} / {ao} samples"]))
    if any(b.get("commit_spans") for b in S[hname]["blocks"]):
        print()
        keys = ["commits", "syncs_waited_1", "syncs_waited_2", "syncs_waited_3", "syncs_waited_4", "syncs_waited_5_or_more", "w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume"]
        print(row(["block", "arm"] + keys)); print(row(["---"] * (len(keys) + 2)))
        for b in S[hname]["blocks"]:
            sp = b.get("commit_spans") or {}
            cells = []
            for k in keys:
                v = sp.get(k)
                cells.append("0 commits" if not v else (f"{v['count']:,} commits" if k.startswith(("commits", "syncs")) else f"{v['total_us'] / max(v['count'], 1):.1f} µs a commit"))
            print(row([b["block"], b["arm"]] + cells))
    print("\nrelation_stats (name, inserts, updates, deletes, purged, key_rebinds):", S[hname]["relation_stats"], "rows", S[hname]["rows_at_end"], S[hname]["retire"])

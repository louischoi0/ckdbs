#!/usr/bin/env python3
"""SCHED-AA-001-S3: the results file's tables from the derivations (s3_derive.py), as markdown rows.
Usage: s3_tables.py <rep1_derive.json> [<rep2_derive.json>]"""
import json, sys

reps = [json.load(open(p)) for p in sys.argv[1:]]


def fmt(v, unit):
    if v is None:
        return "-"
    if unit == "%":
        return f"{v * 100:.2f} %"
    if unit == "us":
        return f"{v:,.1f} µs"
    if unit == "ms":
        return f"{v / 1000:.3f} ms"
    if unit == "/s":
        return f"{v:,.1f}"
    if unit == "n":
        return f"{v:,.3f}"
    if unit == "tps":
        return f"{v:,.0f}"
    return f"{v:,.2f}"


def cell(st, X):
    if "d_pct" not in st:
        return "-", "-", "-"
    lo, hi = st["relabel_95_pct"]
    spread = f"±{max(abs(lo), abs(hi)):.2f} %" if abs(abs(lo) - abs(hi)) < 0.15 * max(abs(lo), abs(hi), 1e-9) else f"{lo:+.2f} to {hi:+.2f} %"
    verdict = ("**outside**" if st["outside"] else "inside") + f", {st['d_blocks_positive']} of {len(st['d_blocks_pct'])} up"
    return f"{st['d_pct']:+.2f} %", spread, verdict


def table(title, rows_):
    print(f"\n### {title}\n")
    for n, r in enumerate(reps, 1):
        print(f"rep{n} ({r['blocks']} blocks of six {r['window_s']} s windows):\n")
        print("| quantity | A | B | `d` B | spread | | C | `d` C | spread | |")
        print("|---|---|---|---|---|---|---|---|---|---|")
        for label, key, unit in rows_:
            b, c = r["pairs"]["B"].get(key), r["pairs"]["C"].get(key)
            if b is None or "arm_mean" not in b:
                print(f"| {label} | not read | | | | | | | | |")
                continue
            am = b["arm_mean"]
            db, sb, vb = cell(b, "B")
            dc, scc, vc = cell(c, "C")
            print(f"| {label} | {fmt(am['A'], unit)} | {fmt(am['B'], unit)} | {db} | {sb} | {vb} | {fmt(am['C'], unit)} | {dc} | {scc} | {vc} |")
        print()


table("The bar: throughput, p50 and p99", [
    ("throughput, driver (tps)", "tps_client", "tps"),
    ("throughput, server (tx/s)", "tx_server_per_s", "tps"),
    ("NOPM, server", "nopm_server", "tps"),
    ("NewOrder p50", "no_p50_us", "ms"), ("NewOrder p99", "no_p99_us", "ms"), ("NewOrder mean", "no_mean_us", "ms"),
    ("Payment p50", "pay_p50_us", "ms"), ("Payment p99", "pay_p99_us", "ms"), ("Payment mean", "pay_mean_us", "ms"),
    ("`COMMIT` p50", "commit_p50_us", "ms"), ("`COMMIT` p99", "commit_p99_us", "ms"),
])
table("The pauses", [
    ("pauses a second", "pauses_per_s", "/s"), ("of them before the first statement", "pauses_first_share", "%"),
    ("of them with no parked task resumed in the gap", "pauses_nothing_share", "%"),
    ("for the writer's kick, a second", "pauses_by_durable_per_s", "/s"), ("for a lock release's, a second", "pauses_by_lock_per_s", "/s"),
    ("pauses a NewOrder", "pauses_a_call_no", "n"), ("pauses a Payment", "pauses_a_call_pay", "n"),
    ("a pause's gap, NewOrder", "pause_gap_no_us", "us"), ("a pause's gap, Payment", "pause_gap_pay_us", "us"),
    ("paused time a NewOrder", "paused_us_a_call_no", "us"), ("paused time a Payment", "paused_us_a_call_pay", "us"),
])
table("H4: the hand-off and the holds", [
    ("BEGIN to commit staged, NewOrder", "hold_no_us", "us"), ("BEGIN to commit staged, Payment", "hold_pay_us", "us"),
    ("a call's poll, NewOrder", "poll_no_us", "us"), ("a call's poll, Payment", "poll_pay_us", "us"),
    ("polls a NewOrder", "polls_a_call_no", "n"), ("polls a Payment", "polls_a_call_pay", "n"),
    ("`app.lock_wait` a wait", "lock_wait_mean_us", "us"), ("`app.lock_wait` waits a second", "lock_wait_per_s", "/s"),
    ("`app.lock_wait` tasks waiting", "lock_wait_tasks", "n"),
    ("a slot's flip to its waiter's resume, cross core", "lock_flip_cross_us", "us"), ("same core", "lock_flip_same_us", "us"),
    ("kick to resume, lock, busy destination", "ktp_lock_busy_us", "us"), ("kick to resume, durable, busy destination", "ktp_durable_busy_us", "us"),
    ("kick to resume, lock, sleeping destination", "ktp_lock_slept_us", "us"), ("kick to resume, durable, sleeping", "ktp_durable_slept_us", "us"),
    ("`w5_resume`", "w5_resume_us", "us"), ("the five commit spans", "w1_to_w5_us", "us"),
    ("`sched.run_queue` a wait", "run_queue_mean_us", "us"), ("`sched.run_queue` waits a second", "run_queue_per_s", "/s"),
    ("`commit.wal_flush` a wait", "wal_flush_mean_us", "us"),
    ("the writer's cycle", "writer_cycle_us", "us"), ("a device sync", "device_sync_us", "us"),
])
table("A kick inside a call's poll", [
    ("durable: stamps inside a call's poll, a second", "inpoll_durable_call_per_s", "/s"),
    ("durable: stamp to the poll's end", "inpoll_durable_to_end_us", "us"), ("durable: stamp to the next boundary", "inpoll_durable_to_boundary_us", "us"),
    ("durable: no boundary left", "inpoll_durable_no_boundary_share", "%"),
    ("lock: stamps inside a call's poll, a second", "inpoll_lock_call_per_s", "/s"),
    ("lock: stamp to the poll's end", "inpoll_lock_to_end_us", "us"), ("lock: stamp to the next boundary", "inpoll_lock_to_boundary_us", "us"),
    ("lock: no boundary left", "inpoll_lock_no_boundary_share", "%"),
    ("busy durable kicks that found a call's body", "kick_at_durable_body_share", "%"), ("a call's tail", "kick_at_durable_tail_share", "%"),
    ("no poll", "kick_at_durable_between_share", "%"),
    ("busy lock kicks that found a call's body", "kick_at_lock_body_share", "%"), ("a call's tail", "kick_at_lock_tail_share", "%"),
    ("no poll", "kick_at_lock_between_share", "%"),
])
table("Server CPU and the reactor", [
    ("server CPU (cores)", "cpu_cores", "n"), ("server CPU a transaction", "cpu_us_per_tx", "us"),
    ("reactor rounds a second", "rounds_per_s", "/s"), ("idle share of the reactors", "idle_share", "%"),
    ("durable resumes after a timeout-ended block, a second", "resumes_durable_after_timeout_block_per_s", "/s"),
    ("wakes that ran nothing, a second", "kick_wake_nothing_per_s", "/s"),
])

for n, r in enumerate(reps, 1):
    print(f"\nrep{n}: switch check {json.dumps(r['switch_check'])}")
    print(f"rep{n}: driver {json.dumps(r['driver'])}")
    print(f"rep{n}: boundary read {json.dumps(r['boundary_read_s'])}; meta_end {json.dumps(r['meta_end'])}")

# ---- from each arm's summed counters (a ratio of sums over the arm's windows) ----
AT = ("no_body", "pay_body", "othercall_body", "no_tail", "pay_tail", "othercall_tail", "generic", "between")
KINDS = ("no", "pay", "generic")


def us(c, key):
    n = c.get(key + "_n", 0)
    return f"{c.get(key + '_sum', 0) / n / 1000:,.1f} µs" if n else "-"


print("\n### Whose poll a kick to a reactor that was not sleeping found (the kicker's read)\n")
print("| rep | arm | cause | kicks, not sleeping | of all its kicks | " + " | ".join(AT) + " |")
print("|---|---|---|---|---|" + "---|" * len(AT))
for n, r in enumerate(reps, 1):
    for a in "ABC":
        c = r["counters_by_arm"][a]
        for cause in ("durable", "lock"):
            tot = sum(c.get(f"p4_kick_at_{cause}_{at}", 0) for at in AT)
            allk = c[f"kicks_{cause}_busy"] + c[f"kicks_{cause}_slept"]
            print(f"| rep{n} | {a} | {cause} | {tot:,} | {tot / allk * 100:.1f} % | " + " | ".join(f"{c.get(f'p4_kick_at_{cause}_{at}', 0) / tot * 100:.1f} %" for at in AT) + " |")

print("\n### A stamp that landed inside a poll, by the poll's kind\n")
print("| rep | arm | cause | poll | stamps | a second | to the poll's end | to the next boundary | no boundary left |")
print("|---|---|---|---|---|---|---|---|---|")
for n, r in enumerate(reps, 1):
    for a in "ABC":
        c, s = r["counters_by_arm"][a], r["arm_seconds"][a]
        for cause in ("durable", "lock"):
            for k in KINDS:
                cnt = c.get(f"p4_to_end_{cause}_{k}_n", 0)
                nb = c.get(f"p4_no_boundary_{cause}_{k}", 0)
                print(f"| rep{n} | {a} | {cause} | {k} | {cnt:,} | {cnt / s:,.1f} | {us(c, f'p4_to_end_{cause}_{k}')} | {us(c, f'p4_to_boundary_{cause}_{k}')} | {nb:,} ({nb / cnt * 100 if cnt else 0:.1f} %) |")

print("\n### A call, by arm\n")
print("| rep | arm | type | calls | a second | BEGIN to body's end | BEGIN to commit staged | polls a call | a poll | boundary visits a call | pauses | a call | before statement 0 | nothing resumed in the gap | a pause's gap | paused a call |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for n, r in enumerate(reps, 1):
    for a in "ABC":
        c, s = r["counters_by_arm"][a], r["arm_seconds"][a]
        for k in ("no", "pay"):
            calls = c.get(f"p4_hold_ns_{k}_n", 0)
            pf, pl = c.get(f"p4_pauses_first_{k}", 0), c.get(f"p4_pauses_later_{k}", 0)
            p = pf + pl
            gap = c.get(f"p4_pause_gap_ns_{k}_sum", 0) / 1000
            print(f"| rep{n} | {a} | {k} | {calls:,} | {calls / s:,.1f} | {us(c, f'p4_body_ns_{k}')} | {us(c, f'p4_hold_ns_{k}')} | {c.get(f'p4_poll_ns_{k}_n', 0) / calls:.3f} | {us(c, f'p4_poll_ns_{k}')} | "
                  f"{(c.get(f'p4_boundaries_{k}', 0) - p) / calls:.2f} | {p:,} | {p / calls:.3f} | {pf / p * 100 if p else 0:.1f} % | {c.get(f'p4_pauses_nothing_{k}', 0) / p * 100 if p else 0:.1f} % | "
                  f"{us(c, f'p4_pause_gap_ns_{k}')} | {gap / calls:,.1f} µs |")

print("\n### A resumed task's round, and the resume, by arm\n")
print("| rep | arm | cause | resumes | after a turn with no block | fresh polls before it | resumed polls before it | round's start to resume | kick to resume, busy | n | kick to resume, slept | n |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|")
ENDS = ("noblock", "timeout", "kick", "fd", "kick_fd")
for n, r in enumerate(reps, 1):
    for a in "ABC":
        c = r["counters_by_arm"][a]
        for cause in ("durable", "lock"):
            res_ = sum(c[f"resumes_{cause}_{e}"] for e in ENDS)
            print(f"| rep{n} | {a} | {cause} | {res_:,} | {c[f'resumes_{cause}_noblock'] / res_ * 100:.1f} % | {us(c, f'before_fresh_ns_{cause}')} | {us(c, f'before_woken_ns_{cause}')} | {us(c, f'since_round_ns_{cause}')} | "
                  f"{us(c, f'kick_to_poll_{cause}_busy')} | {c[f'kick_to_poll_{cause}_busy_n']:,} | {us(c, f'kick_to_poll_{cause}_slept')} | {c[f'kick_to_poll_{cause}_slept_n']:,} |")
    for a in "ABC":
        c = r["counters_by_arm"][a]
        print(f"rep{n} {a}: a slot's flip to its waiter's resume: same core {us(c, 'lock_flip_same')} over {c['lock_flip_same_n']:,}; cross core {us(c, 'lock_flip_cross')} over {c['lock_flip_cross_n']:,}; pauses by cause "
              + json.dumps({k[13:]: v for k, v in c.items() if k.startswith('p4_pauses_by_')}) + "; by mode " + json.dumps({k[15:]: v for k, v in c.items() if k.startswith('p4_pauses_mode_')}))

print("\n### Waits by arm (sys.wait_stats, the NULL-core rows)\n")
print("| rep | event | " + " | ".join(f"{a} count | {a} time | {a} tasks | {a} mean" for a in "ABC") + " |")
print("|---|---|" + "---|" * 12)
for n, r in reversed(list(enumerate(reps, 1))):
    w = r["wait_stats_by_arm"]
    for ev, v in list(w["events"].items())[:9]:
        cells = []
        for a in "ABC":
            cnt, tot = v[a]["count"], v[a]["total_s"]
            cells.append(f"{cnt:,} | {tot:,.1f} s | {tot / w['arm_seconds'][a]:.2f} | " + (f"{tot / cnt * 1e6:,.1f} µs" if cnt else "-"))
        print(f"| rep{n} | {ev} | " + " | ".join(cells) + " |")
    print(f"rep{n}: arm seconds {json.dumps({a: round(s, 1) for a, s in w['arm_seconds'].items()})}")

print("\n### sys.ash by arm\n")
for n, r in reversed(list(enumerate(reps, 1))):
    a_ = r.get("ash_by_arm")
    if not a_:
        continue
    print(f"rep{n}: rows {a_['rows']:,}, outside the window {a_['outside_window']:,}, samples {json.dumps(a_['samples'])}, late {json.dumps(a_['late'])}\n")
    print("| rep | state | event | class | kind | " + " | ".join(f"{a} | {a} share" for a in "ABC") + " |")
    print("|---|---|---|---|---|" + "---|" * 6)
    keys = sorted(set().union(*[a_["by_state_event_class_kind"][a].keys() for a in "ABC"]), key=lambda k: -a_["by_state_event_class_kind"]["A"].get(k, 0))
    for k in keys[:8]:
        st, ev, cl, kd = k.split("|")
        print(f"| rep{n} | {st} | {ev} | {cl} | {kd} | " + " | ".join(f"{a_['by_state_event_class_kind'][a].get(k, 0):,} | {a_['by_state_event_class_kind'][a].get(k, 0) / a_['samples'][a] * 100:.2f} %" for a in "ABC") + " |")
    print()

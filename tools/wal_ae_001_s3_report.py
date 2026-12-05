#!/usr/bin/env python3
"""WAL-AE-001-S3's report over `wal_ae_001_s3.py`'s runs.

    wal_ae_001_s3_report.py RUNS.jsonl [--control A,A2,Acopy] [--test B]

For each unit (`S5_4` whole and by transaction type, `W64` insert and update):
throughput, p50 and p99, each arm's median [min, max] over its passes, with
the waits a transaction by class (ASH share and engine wait microseconds a
transaction) and server CPU a transaction as a diagnostic. A record marked
`outlier` is listed and left out of the figures (its re-run stands).

The bar (bench/README.md "What a change is judged by"), fixed before the
runs were read: the control spread is the pooled [min, max] of the control
arms' passes. The test arm **regresses** when its median throughput is below
that spread or any type's median p50 or p99 is above it, and **gains** when
its throughput is above it or a p50 or p99 below it with no regression.
Each pass's test / A and control / A ratios are shown beside it.
"""
import argparse, json, statistics as st

CLASS = {  # engine wait event -> class
    "commit.wal_flush": "io_commit", "sysio.wal_write": "io_commit", "sysio.wal_roll": "io_commit",
    "sysio.checkpoint": "io_commit", "sysio.page_read": "io_commit", "commit.ceiling_wait": "io_commit",
    "app.lock_wait": "row_lock", "app.lock_conflict": "row_lock",
    "sched.run_queue": "run_queue",
}
ASH_CLASS = {"Commit": "io_commit", "System I/O": "io_commit", "Application": "row_lock",
             "CPU": "cpu", "Scheduler": "run_queue"}


def ash_shares(ash):
    rows = ash.items() if isinstance(ash, dict) else ((f"|||{r.get('wait_class')}", 1) for r in ash)
    tot, by = 0, {}
    for k, n in rows:
        c = ASH_CLASS.get(k.split("|")[-1], "other")
        by[c] = by.get(c, 0) + n
        tot += n
    return {c: round(100 * n / tot, 1) for c, n in by.items()} if tot else {}


def units(r):
    """Yield (unit, figures) for one run record."""
    if r["cell"].startswith("S5"):
        m, d = r["mix"], r.get("d") or {}
        n = (d.get("meta") or {}).get("commits") or 1
        base = {"tput": m["throughput_ops"], "cpu_us": 1e6 * d.get("cpu_s", 0) / n,
                "log_B": (d.get("meta") or {}).get("wal_append_lsn", 0) / n,
                "ash": ash_shares(d.get("ash", {})), "wait_us": waits(d, n)}
        yield r["cell"], dict(base, p50=m["latency"]["p50_us"], p99=m["latency"]["p99_us"])
        for kind, k in (m.get("kinds") or {}).items():
            yield f"{r['cell']} {kind}", {"tput": k["ops"] / m["wall_s"], "p50": k["p50_us"], "p99": k["p99_us"]}
    else:
        for ph, x in r["phases"].items():
            d, n = x["d"], x["rows"] or 1
            yield f"{r['cell']} {ph}", {"tput": x["rows"] / x["window_s"], "p50": x["client_us"]["p50"],
                                        "p99": x["client_us"]["p99"], "cpu_us": 1e6 * d["cpu_s"] / n,
                                        "log_B": d["meta"].get("wal_append_lsn", 0) / n,
                                        "ash": ash_shares(d.get("ash", {})), "wait_us": waits(d, n)}


def waits(d, n):
    by = {}
    for ev, w in (d.get("waits") or {}).items():
        c = CLASS.get(ev)
        if c:
            by[c] = by.get(c, 0) + w["total_us"] / n
    return {c: round(v) for c, v in by.items()}


def med_rng(xs):
    return f"{st.median(xs):,.1f} [{min(xs):,.1f}, {max(xs):,.1f}]" if xs else "-"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("runs")
    ap.add_argument("--control", default="A,A2,Acopy")
    ap.add_argument("--test", default="B")
    a = ap.parse_args()
    ctl = a.control.split(",")
    runs = [json.loads(x) for x in open(a.runs)]
    out = [r for r in runs if r.get("outlier")]
    runs = [r for r in runs if not r.get("outlier")]
    fig = {}  # unit -> arm -> pass -> figures
    for r in runs:
        for u, f in units(r):
            fig.setdefault(u, {}).setdefault(r["arm"], {})[r["pass"]] = f
    print("## Host per run\n\n| pass | pos | cell | arm | run s | others' CPU s 2 s before | during | loadavg |")
    print("|---|---|---|---|---|---|---|---|")
    for r in sorted(runs + out, key=lambda r: r["t"]):
        h = r["host"]
        print(f"| {r['pass']} | {r['pos']} | {r['cell']} | {r['arm']} | {r['run_s']}{' **outlier**' if r.get('outlier') else ''}"
              f" | {h['others_cpu_s_2s_before']} | {h['others_cpu_s_during']} | {' '.join(h['loadavg'])} |")
    verdicts = []
    for u in fig:
        arms = fig[u]
        print(f"\n## {u}\n\n| arm | throughput /s | p50 µs | p99 µs | server CPU µs a txn | log B a txn |")
        print("|---|---|---|---|---|---|")
        for arm in ctl + [a.test]:
            v = list(arms.get(arm, {}).values())
            print(f"| {arm} | " + " | ".join(med_rng([x[k] for x in v if k in x])
                                            for k in ("tput", "p50", "p99", "cpu_us", "log_B")) + " |")
        pool = {k: [x[k] for arm in ctl for x in arms.get(arm, {}).values()] for k in ("tput", "p50", "p99")}
        t = {k: [x[k] for x in arms.get(a.test, {}).values()] for k in ("tput", "p50", "p99")}
        if not t["tput"] or not pool["tput"]:
            continue
        mt = {k: st.median(t[k]) for k in t}
        reg = [k for k, bad in (("throughput", mt["tput"] < min(pool["tput"])), ("p50", mt["p50"] > max(pool["p50"])),
                                ("p99", mt["p99"] > max(pool["p99"]))) if bad]
        gain = [k for k, good in (("throughput", mt["tput"] > max(pool["tput"])), ("p50", mt["p50"] < min(pool["p50"])),
                                  ("p99", mt["p99"] < min(pool["p99"]))) if good]
        verdict = "regresses: " + ", ".join(reg) if reg else ("gains: " + ", ".join(gain) if gain else "inside the controls' spread")
        verdicts.append((u, verdict))
        print(f"\nControls' pooled spread: throughput [{min(pool['tput']):,.1f}, {max(pool['tput']):,.1f}], "
              f"p50 [{min(pool['p50']):,.0f}, {max(pool['p50']):,.0f}], p99 [{min(pool['p99']):,.0f}, {max(pool['p99']):,.0f}]. "
              f"**{a.test}: {verdict}.**\n")
        print("| per pass, arm / A | " + " | ".join(f"{x} tput, p50, p99" for x in ctl[1:] + [a.test]) + " |")
        print("|---" * (len(ctl) + 1) + "|")
        for p in sorted(arms.get("A", {})):
            base = arms["A"][p]
            cells = []
            for arm in ctl[1:] + [a.test]:
                x = arms.get(arm, {}).get(p)
                cells.append(", ".join(f"{x[k] / base[k]:.3f}" for k in ("tput", "p50", "p99")) if x else "-")
            print(f"| {p} | " + " | ".join(cells) + " |")
        if "wait_us" in next(iter(arms.get(a.test, {}).values())):
            print("\n| arm | waits µs a txn, median (io_commit, row_lock, run_queue) | ASH share %, median (io_commit, row_lock, cpu, run_queue) |")
            print("|---|---|---|")
            for arm in ctl + [a.test]:
                v = list(arms.get(arm, {}).values())
                w = ", ".join(f"{st.median([x['wait_us'].get(c, 0) for x in v]):,.0f}" for c in ("io_commit", "row_lock", "run_queue"))
                s = ", ".join(f"{st.median([x['ash'].get(c, 0) for x in v]):.1f}" for c in ("io_commit", "row_lock", "cpu", "run_queue"))
                print(f"| {arm} | {w} | {s} |")
    print("\n## Verdicts\n")
    for u, v in verdicts:
        print(f"- {u}: {v}")


if __name__ == "__main__":
    main()

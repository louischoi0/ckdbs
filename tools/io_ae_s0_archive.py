#!/usr/bin/env python3
"""IO-AE-001-S0: what one page read costs a transaction, read from the perf archive.

`instructions/v3.7.0/workorder-io-ae-001-a-key-warmed-ahead.md` §1.3 and §5 (S0).
Reads `db-perf-archive`'s raw files of one published case and runs nothing:

    python3 -I tools/io_ae_s0_archive.py [--archive DIR] [--case KDS-v3.7.6-AB]

A rep is `cases/DBC0<n>-<case>/r<k>/raw/<rep>/{collect,driver}.json`. Every
figure is `engine_end` less `engine_start`.

The first table is `sys.wait_stats`: `io.page_read` and `io.var_heap_read`
summed over the cores (rows with a core; the merged core row is left out).
`wait/tx` is their time over the transactions of the measured window; the
collector's own interval is a little wider than that window, so both are
upper readings by under a percent. `share` divides by terminals x window over
transactions, a transaction's mean time.

The second is `sys.statement_stats`' `page_reads` by statement shape. **Every
`CALL` of the instance is one row there**, named by whichever template came
first, and it counts the whole bodies: the view cannot split its reads by
template. A run DE discards is counted again (KG-093). Its reads are misses of
the pool, whatever answered them.
"""

import argparse
import collections
import json
import pathlib
import re

READS = ("io.page_read", "io.var_heap_read")


def waits(snapshot):
    """{event: [count, us]} over the cores."""
    out = collections.defaultdict(lambda: [0, 0])
    for core, event, _cls, count, total_us, _max in snapshot["wait_stats"]:
        if core is None or int(core) < 0:
            continue
        out[event][0] += int(count)
        out[event][1] += int(total_us)
    return out


def meta(snapshot, field):
    return next((int(v) for _s, f, v in snapshot["meta"] if f == field), 0)


def shape(text):
    if text.lstrip().upper().startswith("CALL "):
        return "CALL, every template"  # one row whatever it calls: see above
    text = " ".join(text.split())
    verb = text.split(" ", 1)[0]
    table = re.search(r"\b(?:FROM|INTO|UPDATE)\s+(\S+)", text)
    where = re.search(r"\bWHERE\s+(\w+)", text)
    if table is None:
        return text[:40]
    return f"{verb} {table.group(1)}" + (f" by {where.group(1)}" if where else "")


def shapes(snapshot):
    """{shape: [calls, page_reads]}."""
    out = collections.defaultdict(lambda: [0, 0])
    for row in snapshot["statement_stats"]:
        reads = 0 if row[7] in (None, "None") else int(row[7])
        cell = out[shape(row[0])]
        cell[0] += int(row[1])
        cell[1] += reads
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--archive", default="/home/ukjin/workspaces/db-perf-archive")
    ap.add_argument("--case", default="KDS-v3.7.6-AB")
    ap.add_argument("--top", type=int, default=9)
    args = ap.parse_args()

    print("| scenario | rep | tx | reads/tx | var-heap reads/tx | us/read | wait/tx us "
          "| mean tx ms | share % | parked |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    by_shape = {}
    for scenario in ("C01", "C02", "C03", "C04"):
        case = pathlib.Path(args.archive) / "cases" / f"DB{scenario}-{args.case}"
        total = collections.defaultdict(lambda: [0, 0])
        tx_all = 0
        for collect in sorted(case.glob("r*/raw/*/collect.json")):
            snap = json.loads(collect.read_text())
            driver = json.loads((collect.parent / "driver.json").read_text())
            start, end = snap["engine_start"], snap["engine_end"]
            w0, w1 = waits(start), waits(end)
            count = {e: w1[e][0] - w0[e][0] for e in READS}
            us = sum(w1[e][1] - w0[e][1] for e in READS)
            tx = sum(t["commits"] for t in driver["tx"].values())
            mean_us = driver["terminals"] * driver["measure_s"] * 1e6 / tx
            n = sum(count.values())
            parked = meta(end, "pool_would_wait") - meta(start, "pool_would_wait")
            print(f"| {scenario} | {collect.parent.name} | {tx:,} | {n / tx:.2f} "
                  f"| {count['io.var_heap_read'] / tx:.2f} | {us / max(n, 1):.1f} "
                  f"| {us / tx:.1f} | {mean_us / 1000:.2f} | {100 * us / tx / mean_us:.2f} "
                  f"| {parked:,} |")
            s0, s1 = shapes(start), shapes(end)
            for k, (calls, reads) in s1.items():
                total[k][0] += calls - s0[k][0]
                total[k][1] += reads - s0[k][1]
            tx_all += tx
        by_shape[scenario] = (total, tx_all)

    for scenario, (total, tx) in by_shape.items():
        reads = sum(r for _c, r in total.values())
        print(f"\n{scenario}: page_reads by shape, all reps ({reads:,} in all, "
              f"{reads / max(tx, 1):.2f} a transaction)\n")
        print("| shape | calls | page_reads | a call | of all % |")
        print("|---|---|---|---|---|")
        for k, (calls, r) in sorted(total.items(), key=lambda kv: -kv[1][1])[: args.top]:
            print(f"| `{k}` | {calls:,} | {r:,} | {r / max(calls, 1):.3f} "
                  f"| {100 * r / max(reads, 1):.1f} |")


if __name__ == "__main__":
    main()

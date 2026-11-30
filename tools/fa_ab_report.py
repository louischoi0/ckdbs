#!/usr/bin/env python3
"""An interleaved A/B of census cells, round by round.

    tools/fa_ab_report.py <archive> <rounds> <cell-cN> [<cell-cN> ...]

`<archive>` holds `a-r<k>` and `b-r<k>` for k in 1..rounds, each a pass of
`tools/fa_s0_census.py` (arm A the base binary, arm B the changed one, run in
that order inside a round). One line a pass: the longest hold that grew and
its core (`<=` where none did, with the bound), the holds over 10 ms, the
statements the cell's sessions completed, who made the log's syncs, the
ceiling raises counted as carves, the longest roll hold, the mean
`commit.wal_flush` wait, and the probe. Then, per cell, each arm's range and
the per-round ratio of statements, B over A.

`--markdown` prints the same as two tables a cell, every figure with its unit.
"""

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fa_s0_census import FIELDS, delta, longest  # noqa: E402


def row(path):
    rec = json.load(open(path))
    if "failed" in rec:
        return {"failed": rec["failed"]}
    grown, bound = longest(rec, FIELDS[0][1])
    m0, m1 = rec["m0"][0], rec["m1"][0]

    def d(key):
        return int(m1.get(key, 0) - m0.get(key, 0))

    def moved(key):
        return m1.get(key, 0) if m1.get(key, 0) > m0.get(key, 0) else 0

    waits = rec["waits"].get("commit.wal_flush")
    probe = rec["probe"]["inside"]
    return {
        "held_us": grown[0][0] if grown else None,
        "held_core": grown[0][1] if grown else None,
        "bound_us": bound[0],
        "second_us": grown[1][0] if len(grown) > 1 else None,
        "over10": delta(rec, "sched_hold_out_run_over_10ms") +
        delta(rec, "sched_hold_in_run_over_10ms"),
        "statements": rec["action"].get("statements", 0),
        "errors": rec["action"].get("errors", 0),
        "inline": d("contention_syncs_inline"),
        "writer": d("contention_syncs_writer"),
        "carves": d("contention_carves"),
        "carve_us": moved("contention_carve_longest_us"),
        "roll_us": moved("wal_roll_hold_max_us"),
        "flush_us": waits["total_us"] / waits["count"] if waits and waits["count"] else None,
        "p50_us": probe.get("p50_us"), "p99_us": probe.get("p99_us"),
        "max_us": probe.get("max_us"), "n": probe.get("n", 0),
    }


def ms(us):
    return "-" if us is None else f"{us / 1000:.2f} ms"


def held(r):
    if r["held_us"] is None:
        return f"<= {r['bound_us'] / 1000:.2f} ms"
    return f"{r['held_us'] / 1000:.2f} ms on core {r['held_core']}"


def span(values, fmt):
    values = [v for v in values if v is not None]
    if not values:
        return "-"
    lo, hi = fmt(min(values)), fmt(max(values))
    return lo if lo == hi else f"{lo} to {hi}"


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("archive")
    p.add_argument("rounds", type=int)
    p.add_argument("cells", nargs="+")
    p.add_argument("--markdown", action="store_true")
    args = p.parse_args()
    for tag in args.cells:
        rows = {"a": [], "b": []}
        for k in range(1, args.rounds + 1):
            for arm in ("a", "b"):
                rows[arm].append(row(os.path.join(args.archive, f"{arm}-r{k}", f"{tag}.json")))
        if any("failed" in r for arm in rows.values() for r in arm):
            print(f"{tag}: a pass failed: " +
                  "; ".join(r["failed"][:80] for arm in rows.values() for r in arm if "failed" in r))
            continue
        ratios = [b["statements"] / a["statements"] if a["statements"] else None
                  for a, b in zip(rows["a"], rows["b"])]
        if args.markdown:
            print(f"\n**`{tag}`**\n")
            print("| round | arm | held, longest | holds over 10 ms | statements | inline syncs "
                  "| writer syncs | carves | longest carve | longest roll | mean commit wait "
                  "| probe p50 | probe p99 | probe max |")
            print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
            for k in range(args.rounds):
                for arm in ("a", "b"):
                    r = rows[arm][k]
                    flush = "-" if r["flush_us"] is None else f"{r['flush_us']:.0f} µs"
                    print(f"| {k + 1} | {arm.upper()} | {held(r)} | {r['over10']} holds "
                          f"| {r['statements']:,} statements | {r['inline']:,} syncs "
                          f"| {r['writer']:,} syncs | {r['carves']} carves | {ms(r['carve_us'] or None)} "
                          f"| {ms(r['roll_us'] or None)} | {flush} | {r['p50_us']:.0f} µs "
                          f"| {ms(r['p99_us'])} | {ms(r['max_us'])} |")
            print(f"\nStatements, B over A, by round: "
                  + ", ".join(f"{x:.2f}" for x in ratios if x is not None) + ".")
            continue
        print(f"== {tag}")
        for k in range(args.rounds):
            for arm in ("a", "b"):
                r = rows[arm][k]
                flush = "-" if r["flush_us"] is None else f"{r['flush_us']:.0f}us"
                print(f"  {arm}-r{k + 1} held {held(r):<24} over10 {r['over10']:>3} "
                      f"stmts {r['statements']:>7} inline {r['inline']:>6} writer {r['writer']:>6} "
                      f"carves {r['carves']:>3} carve {ms(r['carve_us'] or None):>10} "
                      f"roll {ms(r['roll_us'] or None):>10} flush {flush:>7} "
                      f"probe p50 {r['p50_us']:.0f}us p99 {ms(r['p99_us'])} max {ms(r['max_us'])}")
        for arm in ("a", "b"):
            rs = rows[arm]
            print(f"  {arm}: held {span([r['held_us'] for r in rs], ms)}; over10 "
                  f"{min(r['over10'] for r in rs)} to {max(r['over10'] for r in rs)}; statements "
                  f"{min(r['statements'] for r in rs)} to {max(r['statements'] for r in rs)}; "
                  f"mean commit wait {span([r['flush_us'] for r in rs], lambda v: f'{v:.0f} us')}; "
                  f"probe p99 {span([r['p99_us'] for r in rs], ms)}")
        print("  statements B/A by round: " + ", ".join(f"{x:.2f}" for x in ratios if x is not None))
    return 0


if __name__ == "__main__":
    sys.exit(main())

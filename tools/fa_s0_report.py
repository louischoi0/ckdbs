#!/usr/bin/env python3
"""FA-S0's tables, from the records `tools/fa_s0_census.py` wrote.

    tools/fa_s0_report.py <archive>/run1 <archive>/run2 [...]

One row a cell and core count, a column group a run. Every longest figure
carries the core it was read on (`635.05@c3`); `<=` marks a lifetime maximum
that did not move over the action, which bounds the action and measures
nothing. A cell's flags are those of `fa_s0_census.line()`.

`--rolls` adds, per cell, what the server's own log says of the WAL segment
rolls inside the action's window (`[wal] roll ... hold_us=`): their count, the
longest hold and the sum, so that a roll's share is read apart from the cell's
(the order's section 5).
"""

import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fa_s0_census import CELLS, FIELDS, delta, flags, longest  # noqa: E402

ROLL = re.compile(r"\[wal\] roll .*?start_ns=(\d+) end_ns=(\d+) hold_us=(\d+)")


def ms(us):
    return f"{us / 1000:.2f}"


def show(rec, keys):
    grown, bound = longest(rec, keys)
    parts = [f"{ms(us)}@c{core}" for us, core in grown[:2]]
    if bound[1] is not None and (not grown or bound[0] > grown[0][0]):
        parts.append(f"<={ms(bound[0])}@c{bound[1]}")
    return " ".join(parts) + " ms"


def rolls(run, tag):
    """Every roll the cell's server logged: (count, longest hold, sum), µs."""
    path = os.path.join(run, f"{tag}.s.log")
    if not os.path.exists(path):
        return None
    holds = [int(m.group(3)) for m in ROLL.finditer(open(path, errors="replace").read())]
    return len(holds), max(holds, default=0), sum(holds)


def cell_text(rec):
    if rec is None:
        return "not run"
    if "failed" in rec:
        return f"FAILED: {rec['failed'][:80]}"
    over = delta(rec, "sched_hold_out_run_over_10ms") + delta(rec, "sched_hold_in_run_over_10ms")
    p = rec["probe"]["inside"]
    probe = f"max {ms(p['max_us'])} ms, n {p['n']}" if p else "n/a"
    marks = flags(rec)
    return (f"{rec['action_s']:.3f} s; " +
            "; ".join(f"{label} {show(rec, keys)}" for label, keys in FIELDS) +
            f"; {over} holds over 10 ms; probe {probe}" +
            (f"; [{', '.join(marks)}]" if marks else ""))


def span(values, unit="ms"):
    """`a` or `a - b`, in ms from µs, over the runs that have the figure."""
    values = [v for v in values if v is not None]
    if not values:
        return "-"
    lo, hi = min(values), max(values)
    return f"{ms(lo)} {unit}" if ms(lo) == ms(hi) else f"{ms(lo)} - {ms(hi)} {unit}"


def markdown(runs):
    """One row a cell and core count over every run given: the range of each
    figure. `held` is the longest hold that grew on any core; `elsewhere` the
    longest that grew on a second core, where one did; `roll` the longest WAL
    segment roll hold the cell's server counted over the action
    (`wal_roll_hold_max_us`, read on core 0, the log's owner); `carve` the
    longest transaction-id carve (`contention_carve_longest_us`)."""
    print("| entry | cell | cores | runs | held, longest | on a second core | holds over 10 ms "
          "| of which the longest roll | longest carve | probe, max |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for name, cell in CELLS.items():
        for cores in cell[2]:
            recs = []
            for run in runs:
                path = os.path.join(run, f"{name}-c{cores}.json")
                if os.path.exists(path):
                    rec = json.load(open(path))
                    if "failed" not in rec:
                        recs.append(rec)
            if not recs:
                continue
            held, second, over, roll, carve, probe, marks = [], [], [], [], [], [], set()
            bound = []
            for rec in recs:
                grown, b = longest(rec, FIELDS[0][1])
                held.append(grown[0][0] if grown else None)
                bound.append(b[0] if not grown else None)
                second.append(grown[1][0] if len(grown) > 1 and grown[1][0] >= 5000 else None)
                over.append(delta(rec, "sched_hold_out_run_over_10ms") +
                            delta(rec, "sched_hold_in_run_over_10ms"))
                m0, m1 = rec["m0"][0], rec["m1"][0]
                moved = lambda k: m1.get(k, 0) if m1.get(k, 0) > m0.get(k, 0) else None  # noqa: E731
                roll.append(moved("wal_roll_hold_max_us"))
                carve.append(moved("contention_carve_longest_us"))
                pin = rec["probe"]["inside"]
                probe.append(pin["max_us"] if pin else None)
                marks.update(f for f in flags(rec) if not f.startswith(("probe", "action")))
            if any(v is not None for v in held):
                held_text = span(held)
            else:
                held_text = "<= " + span(bound)
            overs = f"{min(over)}" if min(over) == max(over) else f"{min(over)} - {max(over)}"
            note = f" **{', '.join(sorted(marks))}**" if marks else ""
            print(f"| {cell[0]} | `{name}`{note} | {cores} | {len(recs)} | {held_text} | "
                  f"{span(second)} | {overs} holds | {span(roll)} | {span(carve)} | {span(probe)} |")


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("runs", nargs="+")
    p.add_argument("--rolls", action="store_true")
    p.add_argument("--markdown", action="store_true",
                   help="one table row a cell over every run, each figure as its range")
    p.add_argument("--waits", default="",
                   help="comma-separated wait events to print per cell (count, mean, lifetime max)")
    args = p.parse_args()
    if args.markdown:
        markdown(args.runs)
        return 0
    events = [e for e in args.waits.split(",") if e]
    for name, cell in CELLS.items():
        for cores in cell[2]:
            tag = f"{name}-c{cores}"
            print(f"## {tag}  ({cell[0]}, {cell[1]}): {cell[9]}")
            for run in args.runs:
                path = os.path.join(run, f"{tag}.json")
                rec = json.load(open(path)) if os.path.exists(path) else None
                print(f"  {os.path.basename(run.rstrip('/'))}: {cell_text(rec)}")
                if rec is None or "failed" in rec:
                    continue
                for e in events:
                    w = rec["waits"].get(e)
                    if w and w["count"]:
                        print(f"      {e}: {w['count']} waits, mean "
                              f"{w['total_us'] / w['count']:.1f} us, lifetime max "
                              f"{ms(w['max_us_since_start'])} ms")
                if args.rolls:
                    r = rolls(run, tag)
                    if r and r[0]:
                        print(f"      rolls in the server's life: {r[0]}, longest hold "
                              f"{ms(r[1])} ms, sum {ms(r[2])} ms")
    return 0


if __name__ == "__main__":
    sys.exit(main())

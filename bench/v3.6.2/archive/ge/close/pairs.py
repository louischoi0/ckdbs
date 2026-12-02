#!/usr/bin/env python3
"""pairs.py <close-archive>: GE's close A/B by pair, and H8's and H8a's readings, each figure with its unit.

A is the commit GE opened from (5168f2ee3), B is GE-S1's binary (3ddad5856). From each cell's
out.json (eqbench's `mix` phase, as gcab.py reads it): B over A in rate, p50, p99, server CPU an
operation and `commit.wal_flush` an operation.

The grid (run first, eight cells): at 4 cores and at 1, a1 then b1, and b2 then a2.
Added at 4 cores after the grid was read: a3p then b3p under `perf record` (a pair of another
condition: it counts in no rule), then b4 a4 and a5 b5, plain.

H8, written before the grid ran: GE-S1's counter costs a statement nothing the run can resolve.
Refuted in a cell if B's server CPU an operation is above A's in both of the grid's pairs by more
than the two runs of one binary differ there, or B's rate is below A's in both by more than that.
"The two runs of one binary differ" is read both ways and both are printed: the larger of A's and
B's run-to-run difference in the grid and the smaller.

H8a, written after the profiled pair was read and before the two added plain pairs ran: if B's
server CPU an operation is above A's in both added pairs by more than 1 %, the cost is B's in four
plain pairs of four; if B is at or under A in either, the grid's difference is not shown to be the
binary's. H8 is the rule written for the gate; H8a adds to its reading and does not replace it.

After the four plain pairs: the paired 95 % interval of B less A, and the same pairs with a4's left
out - a4 is the one cell with a flush wait-out of 28.7 µs a commit, a figure of gcsumm.py's table
that this script quotes and does not compute.
"""
import json
import os
import statistics
import sys

root = sys.argv[1].rstrip("/")


def cell(tag):
    p = f"{root}/{tag}/out.json"
    if not os.path.exists(p):
        return None
    o = json.load(open(p))
    m = next(x for x in o["phases"] if x["name"] == "mix")
    ops = m["latency"]["ops"]
    ev = {e["name"]: e["total_us"] for e in m["events"]}
    return {"rate": m["throughput_ops"], "p50": m["latency"]["p50_us"] / 1000, "p99": m["latency"]["p99_us"] / 1000,
            "cpu": m["server_cpu_us_per_op"], "wal": ev.get("commit.wal_flush", 0) / ops}


def pct(b, a):
    return f"{(b / a - 1) * 100:+.1f} %"


def spread(vals):  # (max - min) / min
    return max(vals) / min(vals) - 1


GRID = (("a1", "b1", "the grid, A run first"), ("a2", "b2", "the grid, B run first"))
ADDED = {"c4-t32": (("a3p", "b3p", "added, under `perf`, A run first"), ("a4", "b4", "added, B run first"),
                    ("a5", "b5", "added, A run first")), "c1-t32": ()}
PLAIN_ADDED = tuple((a, b) for a, b, _ in ADDED["c4-t32"] if not a.endswith("p"))
T3_975 = 3.182  # Student's t, 3 degrees of freedom, 97.5 %: four pairs

print("| pair | rate B over A | p50 | p99 | server CPU an operation | `commit.wal_flush` an operation |")
print("|---|---|---|---|---|---|")
notes = []
for g, name in (("c4-t32", "4 cores"), ("c1-t32", "1 core")):
    runs = {}
    for a, b, order in GRID + ADDED[g]:
        A, B = cell(f"{g}-{a}"), cell(f"{g}-{b}")
        if not A or not B:
            continue
        runs[a], runs[b] = A, B
        print(f"| {name}, {order} | {pct(B['rate'], A['rate'])} ({A['rate']:,.0f} -> {B['rate']:,.0f} tps) | "
              f"{A['p50']:.2f} -> {B['p50']:.2f} ms | {A['p99']:.2f} -> {B['p99']:.2f} ms | "
              f"{A['cpu']:,.0f} -> {B['cpu']:,.0f} µs ({pct(B['cpu'], A['cpu'])}) | "
              f"{A['wal']:,.0f} -> {B['wal']:,.0f} µs ({pct(B['wal'], A['wal'])}) |")
    if not all(k in runs for k in ("a1", "b1", "a2", "b2")):
        notes.append(f"- {name}: a run of the grid is missing; no verdict.")
        continue
    line = [f"- **{name}, H8 on the grid's two pairs**:"]
    refuted = {}
    for k, label, worse in (("cpu", "server CPU an operation", 1), ("rate", "rate", -1)):
        da, db = spread([runs["a1"][k], runs["a2"][k]]), spread([runs["b1"][k], runs["b2"][k]])
        moves = [worse * (runs[b][k] / runs[a][k] - 1) for a, b in (("a1", "b1"), ("a2", "b2"))]
        for floor_name, floor in (("larger", max(da, db)), ("smaller", min(da, db))):
            refuted[(k, floor_name)] = all(m > floor for m in moves)
        line.append(f"{label}: A's two runs differ {da * 100:.1f} %, B's {db * 100:.1f} %; B is worse than A by "
                    f"{moves[0] * 100:+.1f} % and {moves[1] * 100:+.1f} % in the two pairs (a negative figure is B better);")
    big = refuted[("cpu", "larger")] or refuted[("rate", "larger")]
    small = refuted[("cpu", "smaller")] or refuted[("rate", "smaller")]
    line.append(f"H8 is **{'refuted' if big else 'not refuted'}** against the larger run-to-run difference"
                f" and {'refuted' if small else 'not refuted'} against the smaller.")
    notes.append(" ".join(line))
    if all(k in runs for pair in PLAIN_ADDED for k in pair):
        moves = [runs[b]["cpu"] / runs[a]["cpu"] - 1 for a, b in PLAIN_ADDED]
        met = all(m > 0.01 for m in moves)
        notes.append(f"- **{name}, H8a on the two added plain pairs**: B's server CPU an operation is "
                     f"{moves[0] * 100:+.1f} % and {moves[1] * 100:+.1f} % against A's; its regression clause (above A by more "
                     f"than 1 % in both) is **{'met' if met else 'not met'}**.")
        pa = [runs[k] for k in ("a1", "a2", "a4", "a5")]
        pb = [runs[k] for k in ("b1", "b2", "b4", "b5")]
        for k, label, unit, fmt in (("cpu", "server CPU an operation", "µs", ",.0f"), ("rate", "rate", "tps", ",.0f")):
            va, vb = [r[k] for r in pa], [r[k] for r in pb]
            notes.append(f"- **{name}, the eight plain runs, {label}**: A {', '.join(format(v, fmt) for v in va)} {unit} "
                         f"(its runs span {spread(va) * 100:.1f} %), B {', '.join(format(v, fmt) for v in vb)} {unit} "
                         f"({spread(vb) * 100:.1f} %); B over A {pct(statistics.mean(vb), statistics.mean(va))} on the means "
                         f"and {pct(statistics.median(vb), statistics.median(va))} on the medians.")
        d = [runs[b]["cpu"] - runs[a]["cpu"] for a, b in (("a1", "b1"), ("a2", "b2")) + PLAIN_ADDED]
        mean_a = statistics.mean(r["cpu"] for r in pa)
        half = T3_975 * statistics.stdev(d) / len(d) ** 0.5
        lo, hi = statistics.mean(d) - half, statistics.mean(d) + half
        notes.append(f"- **{name}, the four plain pairs, B less A in server CPU an operation**: "
                     f"{', '.join(format(x, '+.0f') for x in d)} µs; mean {statistics.mean(d):+.1f} µs; the paired 95 % interval "
                     f"(Student's t, 3 degrees of freedom) is {lo:+.1f} to {hi:+.1f} µs, {lo / mean_a * 100:+.1f} to "
                     f"{hi / mean_a * 100:+.1f} % of A's mean.")
        d3 = [runs[b]["cpu"] - runs[a]["cpu"] for a, b in (("a1", "b1"), ("a2", "b2"), ("a5", "b5"))]
        a3 = [runs[k]["cpu"] for k in ("a1", "a2", "a5")]
        notes.append(f"- **{name}, the same with the pair of `a4` left out** (the one cell with a flush wait-out of "
                     f"28.7 µs a commit; gcsumm.py's table): B less A {', '.join(format(x, '+.0f') for x in d3)} µs, "
                     f"{pct(statistics.mean(runs[k]['cpu'] for k in ('b1', 'b2', 'b5')), statistics.mean(a3))} on the means; "
                     f"every plain run of B ({min(r['cpu'] for r in pb):,.0f} to {max(r['cpu'] for r in pb):,.0f} µs) is above "
                     f"every such run of A ({min(a3):,.0f} to {max(a3):,.0f} µs).")
print()
print("\n".join(notes))

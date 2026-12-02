#!/usr/bin/env python3
"""pairs2.py <close2-archive> <cells.json>: GE's second close A/B by pair, and H9's reading.

A is the commit GE opened from (5168f2ee3), B' is GE's closing server (a20f3c1cc: GE-S1's counter
with `high_lsn_` beside `head_`). From each cell's out.json (eqbench's `mix` phase, as gcab.py reads
it): server CPU an operation, rate, p50, p99, `commit.wal_flush` an operation; from cells.json
(gcsumm.py --json): the flush wait-out a commit (`contention_wal_flush_wait_out_us` over the parked
commits of the window), read beside each cell's CPU.

The pairs, in the order they ran: 4 cores 1 to 4, 1 core 1, 4 cores 5 to 8, 1 core 2; an odd pair
ran A first, an even one B' first.

H9, written and noted (msync) before any cell ran: a20f3c1cc costs a statement nothing the A/B
resolves at 4 cores. d = B' less A in server CPU an operation, by pair. Refuted - a measured
regression - if
  (i)   the paired 95 % interval of d (Student's t, n - 1 degrees of freedom) over all pairs run
        lies wholly above 0, or
  (ii)  the same interval over the pairs with no cell whose flush wait-out exceeds 5 us a commit
        lies wholly above 0 (the first A/B: 0.7 to 1.7 us in 9 of its 10 cells at 4 cores, 28.7 in
        `a4`), or
  (iii) B' is above A in so many pairs that a one-sided sign test is under 5 % (7 of 8).
One core, as H8 read it: refuted if B' is above A in both pairs by more than the larger of the two
binaries' run-to-run differences there. Rate is printed beside and rules nothing.
"""
import json
import math
import os
import statistics
import sys

root = sys.argv[1].rstrip("/")
summ = {c["tag"]: c for c in json.load(open(sys.argv[2]))}
T975 = {1: 12.706, 2: 4.303, 3: 3.182, 4: 2.776, 5: 2.571, 6: 2.447, 7: 2.365}  # Student's t, 97.5 %
WAIT_OUT_US = 5.0


def cell(tag):
    p = f"{root}/{tag}/out.json"
    if not os.path.exists(p):
        return None
    o = json.load(open(p))
    m = next(x for x in o["phases"] if x["name"] == "mix")
    ops = m["latency"]["ops"]
    ev = {e["name"]: e["total_us"] for e in m["events"]}
    s = summ.get(tag, {})
    n = s.get("commits") or 0
    wo = s.get("meta", {}).get("contention_wal_flush_wait_out_us", 0) / n if n else None
    return {"rate": m["throughput_ops"], "p50": m["latency"]["p50_us"] / 1000, "p99": m["latency"]["p99_us"] / 1000,
            "cpu": m["server_cpu_us_per_op"], "wal": ev.get("commit.wal_flush", 0) / ops, "wo": wo}


def pct(b, a):
    return f"{(b / a - 1) * 100:+.1f} %"


def wo(v):
    return "not read" if v is None else f"{v:.1f}"


def interval(d):  # the paired 95 % interval, or None under two pairs
    if len(d) < 2:
        return None
    half = T975[len(d) - 1] * statistics.stdev(d) / len(d) ** 0.5
    return statistics.mean(d) - half, statistics.mean(d) + half


def sign_p(above, n):  # one-sided: this many or more of n above, each by a fair coin
    return sum(math.comb(n, k) for k in range(above, n + 1)) / 2 ** n


ORDER = (("c4-t32", "4 cores", range(1, 9)), ("c1-t32", "1 core", range(1, 3)))
print("| pair | ran first | server CPU an operation, A -> B' | B' less A | flush wait-out a commit, A; B' | rate | p50 | p99 | `commit.wal_flush` an operation |")
print("|---|---|---|---|---|---|---|---|---|")
got = {}
for g, name, ns in ORDER:
    got[g] = []
    for n in ns:
        A, B = cell(f"{g}-a{n}"), cell(f"{g}-b{n}")
        if not A or not B:
            print(f"| {name}, pair {n} | | not run, or a cell of it has no result | | | | | | |")
            continue
        got[g].append((n, A, B))
        print(f"| {name}, pair {n} | {'A' if n % 2 else 'B-prime'} | {A['cpu']:,.1f} -> {B['cpu']:,.1f} µs | "
              f"{B['cpu'] - A['cpu']:+.1f} µs ({pct(B['cpu'], A['cpu'])}) | {wo(A['wo'])}; {wo(B['wo'])} µs | "
              f"{A['rate']:,.0f} -> {B['rate']:,.0f} tps ({pct(B['rate'], A['rate'])}) | {A['p50']:.2f} -> {B['p50']:.2f} ms | "
              f"{A['p99']:.2f} -> {B['p99']:.2f} ms | {A['wal']:,.0f} -> {B['wal']:,.0f} µs ({pct(B['wal'], A['wal'])}) |")

notes = []
P = got["c4-t32"]
if len(P) < 2:
    notes.append("- **4 cores**: fewer than two pairs ran; H9 has no reading.")
else:
    va, vb = [a["cpu"] for _, a, _ in P], [b["cpu"] for _, _, b in P]
    notes.append(f"- **4 cores, the {len(P)} pairs, server CPU an operation**: A {', '.join(format(v, ',.0f') for v in va)} µs "
                 f"(mean {statistics.mean(va):,.1f}, median {statistics.median(va):,.1f}, its runs span "
                 f"{(max(va) / min(va) - 1) * 100:.1f} %); B' {', '.join(format(v, ',.0f') for v in vb)} µs "
                 f"(mean {statistics.mean(vb):,.1f}, median {statistics.median(vb):,.1f}, {(max(vb) / min(vb) - 1) * 100:.1f} %); "
                 f"B' over A {pct(statistics.mean(vb), statistics.mean(va))} on the means and "
                 f"{pct(statistics.median(vb), statistics.median(va))} on the medians.")
    ra, rb = [a["rate"] for _, a, _ in P], [b["rate"] for _, _, b in P]
    notes.append(f"- **4 cores, rate (rules nothing)**: A mean {statistics.mean(ra):,.0f} tps, B' {statistics.mean(rb):,.0f} "
                 f"({pct(statistics.mean(rb), statistics.mean(ra))}); A's runs span {(max(ra) / min(ra) - 1) * 100:.1f} %, "
                 f"B''s {(max(rb) / min(rb) - 1) * 100:.1f} %.")
    refuted = []
    mean_a = statistics.mean(va)
    clean = [(n, a, b) for n, a, b in P if a["wo"] is not None and b["wo"] is not None
             and a["wo"] <= WAIT_OUT_US and b["wo"] <= WAIT_OUT_US]
    out = [n for n, a, b in P if (n, a, b) not in clean]
    for clause, pairs, label in (("i", P, f"all {len(P)} pairs"),
                                 ("ii", clean, f"the {len(clean)} pairs with no flush wait-out over {WAIT_OUT_US:.0f} µs a commit"
                                               + (f" (left out: pair {', '.join(map(str, out))})" if out else " (none left out)"))):
        d = [b["cpu"] - a["cpu"] for _, a, b in pairs]
        iv = interval(d)
        if iv is None:
            notes.append(f"- **4 cores, H9 ({clause})**, {label}: under two pairs; no reading.")
            continue
        lo, hi = iv
        above = lo > 0
        refuted.append(above)
        notes.append(f"- **4 cores, H9 ({clause})**, {label}: B' less A {', '.join(format(x, '+.1f') for x in d)} µs; mean "
                     f"{statistics.mean(d):+.1f} µs ({statistics.mean(d) / mean_a * 100:+.1f} % of A's mean); the paired 95 % "
                     f"interval (Student's t, {len(d) - 1} degrees of freedom) is {lo:+.1f} to {hi:+.1f} µs, "
                     f"{lo / mean_a * 100:+.1f} to {hi / mean_a * 100:+.1f} % of A's mean: it "
                     f"**{'lies wholly above 0' if above else 'holds 0' if hi >= 0 else 'lies wholly below 0'}**.")
    up = sum(1 for _, a, b in P if b["cpu"] > a["cpu"])
    p = sign_p(up, len(P))
    refuted.append(p < 0.05)
    notes.append(f"- **4 cores, H9 (iii)**: B' is above A in {up} of {len(P)} pairs; a one-sided sign test gives "
                 f"{p * 100:.1f} %, **{'under' if p < 0.05 else 'not under'} 5 %**.")
    notes.append(f"- **4 cores, H9**: **{'refuted - a regression is measured' if any(refuted) else 'not refuted - no regression is measured'}** "
                 f"({sum(refuted)} of its {len(refuted)} clauses met).")

Q = got["c1-t32"]
if len(Q) < 2:
    notes.append(f"- **1 core**: {len(Q)} of 2 pairs ran; the rule needs both and has no reading."
                 + ("".join(f" Pair {n}: A {a['cpu']:,.1f}, B' {b['cpu']:,.1f} µs ({pct(b['cpu'], a['cpu'])})." for n, a, b in Q)))
else:
    va, vb = [a["cpu"] for _, a, _ in Q], [b["cpu"] for _, _, b in Q]
    floor = max(max(va) / min(va) - 1, max(vb) / min(vb) - 1)
    moves = [b["cpu"] / a["cpu"] - 1 for _, a, b in Q]
    ref = all(m > floor for m in moves)
    notes.append(f"- **1 core**: A {', '.join(format(v, ',.1f') for v in va)} µs, B' {', '.join(format(v, ',.1f') for v in vb)} µs; "
                 f"B' against A {moves[0] * 100:+.1f} % and {moves[1] * 100:+.1f} % in the two pairs; the larger run-to-run "
                 f"difference of one binary is {floor * 100:.1f} %; **{'refuted - a regression is measured' if ref else 'not refuted'}**.")
print()
print("\n".join(notes))

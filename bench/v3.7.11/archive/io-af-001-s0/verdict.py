#!/usr/bin/env python3
"""IO-AF-001-S1: Q1 (a) applied to S0's slices, and how far the warm cell overstates
what a window reaches. No new measurement.
    python3 -I verdict.py > verdict.txt

bar    the worst pair of three: cold / warm, passed at 1.30 or more
ask    the same against the cell where the client asked the kernel for the pages first
reach  (cold - ask) / (cold - warm), median: the part of the gap `ask` closes
model  cold p50 / modelled p50, for a window of W pages opened at the first miss:
         warm + L + (n - 1) * max(L / W, c)
       n reads a statement and L us a read, both the cold slice's own; c the floor a
       page, from depth.txt's 64 pages: 775 us by four threads, 555 us by WILLNEED
"""
import json
import os
import statistics

HERE = os.path.dirname(os.path.abspath(__file__))
rows = [json.loads(line) for line in open(os.path.join(HERE, "slices.jsonl"))]
at = {(r["cell"], r["shape"], r["mode"], r["round"]): r for r in rows if not r["errors"]}
shapes = [f"{t}:{o}{n}" for t in "bh" for o in "sc" for n in (8, 64, 512)] + \
    ["b:in8", "b:in64", "b:join64", "b:up64"]
FLOOR = {"threads": 775 / 64, "WILLNEED": 555 / 64}


def pairs(shape, mode, over, f):
    return [f(at[("cold", shape, mode, n)]) / f(at[(over, shape, mode, n)])
            for n in (1, 2, 3) if (over, shape, mode, n) in at and ("cold", shape, mode, n) in at]


def med(cell, shape, mode, f):
    return statistics.median(f(at[(cell, shape, mode, n)]) for n in (1, 2, 3)
                             if (cell, shape, mode, n) in at)


def worst(values):
    return f"{min(values):.2f}" + ("" if len(values) == 3 else f" ({len(values)} pairs)")


p50 = lambda r: r["stmt"]["p50_us"]
hot = lambda r: r["hot"]["p99_us"]
print("| shape | bar, p50 | bar, never-miss p99 | ask, p50 | ask, never-miss p99 | reach, p50 "
      "| model W=4, threads | W=4 / 8 / 32, WILLNEED |")
print("|---|---|---|---|---|---|---|---|")
for s in shapes:
    mode = "closed" if ("cold", s, "closed", 1) in at else "open"
    opened = ("cold", s, "open", 1) in at
    cold, warm, ask = (med(c, s, mode, p50) for c in ("cold", "warm", "ask"))
    n = med("cold", s, mode, lambda r: r["reads"] / r["statements"])
    us = med("cold", s, mode, lambda r: r["read_us"] / max(1, r["reads"]))

    def model(w, arm):
        return cold / (warm + us + (n - 1) * max(us / w, FLOOR[arm]))

    print(f"| {s} | {worst(pairs(s, mode, 'warm', p50))} | "
          f"{worst(pairs(s, 'open', 'warm', hot)) if opened else '-'} | "
          f"{worst(pairs(s, mode, 'ask', p50))} | "
          f"{worst(pairs(s, 'open', 'ask', hot)) if opened else '-'} | "
          f"{100 * (cold - ask) / (cold - warm):.0f} % | {model(4, 'threads'):.1f} | "
          + " / ".join(f"{model(w, 'WILLNEED'):.1f}" for w in (4, 8, 32)) + " |")

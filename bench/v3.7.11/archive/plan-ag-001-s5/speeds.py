#!/usr/bin/env python3
"""PLAN-AG-001-S5: `again.json` judged as `rule.md`'s amendment has it: the mean
of `new` over the base pair, and the loads of each arm in the slower of the two
speeds a cell's loads fall into. speeds.py again.json"""
import json
import statistics as st
import sys
from math import comb

rows = json.load(open(sys.argv[1]))["rows"]
for cell in dict.fromkeys(r["cell"] for r in rows):
    p50, p99 = {}, {}
    for r in rows:
        if r["cell"] == cell:
            p50.setdefault(r["arm"], []).append(r["p50"])
            p99.setdefault(r["arm"], []).append(r["p99"])
    every = sorted(sum(p50.values(), []))
    gap, cut = max((y - x, (x + y) / 2) for x, y in zip(every, every[1:]))
    old, new = p50["base"] + p50["base2"], p50["new"]
    slow = {a: sum(v > cut for v in x) for a, x in p50.items()}
    held, total, n = slow["new"], sum(slow.values()), len(new)
    fisher = sum(comb(total, i) * comb(len(every) - total, n - i)
                 for i in range(held, min(total, n) + 1)) / comb(len(every), n)
    fast = st.mean([v for v in new if v <= cut]) / st.mean([v for v in old if v <= cut])
    print(f"{cell} | loads {n} | medians p50 " + " ".join(f"{a} {st.median(x):,.1f}" for a, x in p50.items())
          + " p99 " + " ".join(f"{a} {st.median(x):,.1f}" for a, x in p99.items())
          + f" | mean ratio p50 {st.mean(new) / st.mean(old):.4f} p99 {st.mean(p99['new']) / st.mean(p99['base'] + p99['base2']):.4f}"
          f" | slow above {cut:,.0f}: {slow}, Fisher {fisher:.3f} | inside the fast speed {fast:.4f}")

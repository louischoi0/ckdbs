#!/usr/bin/env python3
"""Read-only: summarize stmt.out - the B/A server CPU a call of the explicit statements (CALL, BEGIN, COMMIT left out) per cell and rep.
Run: python3 -I stmt_ratios.py stmt.out"""
import re, sys, statistics as st
cell = rep = None
rows = {}
for ln in open(sys.argv[1]):
    m = re.match(r"== (\w+) r(\d) ", ln)
    if m:
        cell, rep = m.group(1), int(m.group(2)); continue
    m = re.match(r"\s+(.+?)\s+([\d.]+) ->\s+([\d.]+) \(([\d.]+)\) \|\s+([\d.]+) ->\s+([\d.]+) \(([\d.]+)\) \| (\d+), (\d+)", ln)
    if m:
        rows.setdefault((cell, rep), {})[m.group(1)] = (float(m.group(4)), float(m.group(7)), float(m.group(2)), float(m.group(3)))
print("B/A of server CPU a call over the explicit statements (every shape but CALL, BEGIN, COMMIT); n = shapes")
for (cell, rep), d in rows.items():
    r = {k: v[0] for k, v in d.items() if k not in ("CALL", "BEGIN", "COMMIT")}
    lo = min(r, key=r.get); hi = max(r, key=r.get)
    print(f"{cell} r{rep}: n {len(r)}, min {r[lo]:.3f} ({lo}), median {st.median(r.values()):.3f}, max {r[hi]:.3f} ({hi}); CALL {d['CALL'][0] if 'CALL' in d else float('nan'):.3f}; BEGIN {d['BEGIN'][0]:.3f}; COMMIT {d['COMMIT'][0]:.3f}")
print("\nper cell over its three reps: min / median / max of the shapes' ratios")
for cell in ("C02m", "C04m", "C02x"):
    vals = [v[0] for (c, r), d in rows.items() if c == cell for k, v in d.items() if k not in ("CALL", "BEGIN", "COMMIT")]
    print(f"{cell}: n {len(vals)}, min {min(vals):.3f}, median {st.median(vals):.3f}, max {max(vals):.3f}, below 1.0: {sum(1 for x in vals if x < 1.0)}")
print("\nthe stock-level join (a walk that touches no template): B/A CPU a call by rep")
for cell in ("C02m", "C04m", "C02x"):
    print(cell, [f"{rows[(cell, r)]['stock-level join'][0]:.3f} ({rows[(cell, r)]['stock-level join'][2]:.0f} -> {rows[(cell, r)]['stock-level join'][3]:.0f} us)" for r in (1, 2, 3)])
print("\nCALL B/A CPU a call by rep")
for cell in ("C02m", "C04m"):
    print(cell, [f"{rows[(cell, r)]['CALL'][0]:.3f} ({rows[(cell, r)]['CALL'][2]:.0f} -> {rows[(cell, r)]['CALL'][3]:.0f} us)" for r in (1, 2, 3)])

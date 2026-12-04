#!/usr/bin/env python3
"""h1_check.py <run-dir>: WAL-AB-002's H1 over an s0_h1.sh run (WAL-AB-003-S0).

At each level: the cells' rate (eqbench's mix `throughput_ops`) and server CPU an operation
(`server_cpu_us_per_op`), and the spread (max - min) / min of each - H1's first test holds at a
level if both are <= 5 %; and each cell's probe (flushprobe.py's sync p50) against the level's
first - the second test holds if every one is within 5 %. A cell whose rc is not 0 or which
has a FAIL file is listed and left out of the spread.
"""
import json, os, re, sys

run = sys.argv[1]
probe = {}
for line in open(os.path.join(run, "probes.txt")):
    tag, _, rest = line.partition(" ")
    m = re.search(r'"sync".*?"p50":\s*([0-9.]+)', rest)
    if m and tag not in probe:
        probe[tag] = float(m.group(1))
rows = {}
for line in open(os.path.join(run, "cells.txt")):
    tag, arm, cores, dur, level, cmode = line.split()
    d = os.path.join(run, tag)
    rc = open(d + "/rc").read().strip() if os.path.exists(d + "/rc") else "none"
    bad = rc.split()[1:2] != ["0"] or os.path.exists(d + "/FAIL")
    m = next(p for p in json.load(open(d + "/out.json"))["phases"] if p["name"] == "mix")
    rows.setdefault(level, []).append((tag, m["throughput_ops"], m["server_cpu_us_per_op"], probe.get(tag), bad, rc))
spread = lambda v: (max(v) - min(v)) / min(v) * 100
print("| level | cell | rate (tps) | server CPU an op (µs) | probe sync p50 (µs) | probe against the level's first | rc |")
print("|---|---|---|---|---|---|---|")
verdict = []
for level, R in rows.items():
    first = next((r[3] for r in R if r[3] is not None and not r[4]), None)
    for tag, rate, cpu, p, bad, rc in R:
        dp = "-" if p is None or first is None else "%+.1f %%" % ((p - first) / first * 100)
        print("| %s | %s | %s | %.0f | %s | %s | %s%s |" % (level, tag, format(round(rate), ","), cpu,
              "-" if p is None else "%.1f" % p, dp, rc, " FAIL" if bad else ""))
    ok = [r for r in R if not r[4]]
    if len(ok) < 2:
        verdict.append((level, "under two good cells", None, None, None))
        continue
    sr, sc = spread([r[1] for r in ok]), spread([r[2] for r in ok])
    P = [abs(r[3] - first) / first * 100 for r in ok if r[3] is not None] if first else []
    if not P:
        verdict.append((level, "no probe parsed", None, None, None))
        continue
    pw = max(P)
    verdict.append((level, "%d cells" % len(ok), sr, sc, pw))
print()
print("| level | cells | rate spread | CPU an op spread | widest probe from the first | H1 |")
print("|---|---|---|---|---|---|")
for level, n, sr, sc, pw in verdict:
    if sr is None:
        print("| %s | %s | - | - | - | not read |" % (level, n))
        continue
    holds = sr <= 5 and sc <= 5 and pw <= 5
    print("| %s | %s | %.1f %% | %.1f %% | %.1f %% | %s |" % (level, n, sr, sc, pw, "holds" if holds else "refuted"))

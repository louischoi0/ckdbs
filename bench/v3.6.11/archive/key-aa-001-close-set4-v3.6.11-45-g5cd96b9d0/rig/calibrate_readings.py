#!/usr/bin/env python3
"""KEY-AA-001-S6, set 4: how the two readings of the spread rule behave, for one latency figure with n reps an arm drawn
from a normal distribution (B shifted by `d` standard deviations, worse = higher). Seeded; prints, for each n:
  per-rep  - P(some B rep above A's highest)          (the close's first reading)
  median   - P(B's median above A's highest)          (Q17's reading)
No figure of the cell enters it: it calibrates the readings, not the engine.  usage: calibrate_readings.py"""
import random
import statistics

random.seed(20261205)
TRIALS = 100_000
print("| n an arm | B worse by | per-rep reading fires | median reading fires |")
print("|---|---|---|---|")
for d in (0.0, 0.5, 1.0):
    for n in (2, 6, 12):
        per = med = 0
        for _ in range(TRIALS):
            a = [random.gauss(0, 1) for _ in range(n)]
            b = [random.gauss(d, 1) for _ in range(n)]
            hi = max(a)
            per += max(b) > hi
            med += statistics.median(b) > hi
        print(f"| {n} | {d} sd | {100 * per / TRIALS:.1f} % | {100 * med / TRIALS:.1f} % |")

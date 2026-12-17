#!/usr/bin/env python3
"""The close A/B's tables from close_ab.json. `close_report.py close_ab.json`

Per cell and arm the median over rounds, with the rounds' range. B is read
against the range of A and A2 together, the same binary: `inside`, or the side
it leaves it on.
"""
import json
import statistics
import sys

doc = json.load(open(sys.argv[1]))
UNITS = {"tps": "tps", "p50": "µs", "p99": "µs", "cpu_us": "µs"}
names = list(dict.fromkeys(r["arm"] for r in doc["runs"]))
for metric, unit in UNITS.items():
    print(f"\n| {metric} | " + " | ".join(names) + " | B / A and A2 | B against A and A2's range |")
    print("|---" * (len(names) + 3) + "|")
    for cell in doc["runs"][0]["cells"]:
        got = {n: [r["cells"][cell][metric] for r in doc["runs"] if r["arm"] == n] for n in names}
        base, b = got["A"] + got["A2"], statistics.median(got["B"])
        side = "inside" if min(base) <= b <= max(base) else "above" if b > max(base) else "below"
        shown = [f"{statistics.median(v):,.5g} ({min(v):,.5g} to {max(v):,.5g}) {unit}" if metric != "tps" else
                 f"{statistics.median(v):,.0f} ({min(v):,} to {max(v):,}) {unit}" for v in got.values()]
        print(f"| {cell} | " + " | ".join(shown) +
              f" | {100 * (b / statistics.median(base) - 1):+.1f} % | {side} |")
print("\npercentiles, median over rounds (µs): p0 p25 p50 p95 p99; busy share")
for cell in doc["runs"][0]["cells"]:
    for n in names:
        rs = [r["cells"][cell] for r in doc["runs"] if r["arm"] == n]
        print(f"| {cell} | {n} | " + " | ".join(
            f"{statistics.median(x[p] for x in rs):.1f}" for p in ("p0", "p25", "p50", "p95", "p99")) +
            f" | {statistics.median(x['busy'] for x in rs):.2f} | {sum(x['refused'] for x in rs)} |")
for r in doc["runs"]:
    if r["waits"]:
        print("\nwaits", r["arm"], r["waits"]["ash"],
              [w for w in r["waits"]["wait_stats"] if w[0] == "0" and w[4] != "0"])
print("\nloadavg", [r["loadavg"].split()[0] for r in doc["runs"]], "builds", [r["builds"] for r in doc["runs"]])

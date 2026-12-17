#!/usr/bin/env python3
"""H5's table from h5.txt: per shape and arm, the median over runs of each
run's p50 (ns), with the runs' range. `h5_report.py h5.txt`"""
import collections
import statistics
import sys

runs = collections.defaultdict(list)
arm = None
for line in open(sys.argv[1]):
    if line.startswith("### "):
        arm = line.split()[2]
    elif not line.startswith("shape"):
        name, (parse, _, compiled, _) = line[:40].strip(), map(int, line[40:].split())
        runs[name, "parse", arm].append(parse)
        runs[name, "compile", arm].append(compiled)
for name, what in dict.fromkeys(k[:2] for k in runs):
    a, b = runs[name, what, "a"], runs[name, what, "b"]
    ma, mb = statistics.median(a), statistics.median(b)
    side = "inside" if min(a) <= mb <= max(a) else "above" if mb > max(a) else "below"
    print(f"{name:40} {what:8} A {ma:6.0f} ({min(a)}-{max(a)})  B {mb:6.0f} ({min(b)}-{max(b)})  "
          f"{mb - ma:+5.0f} ns {100 * (mb / ma - 1):+5.1f} %  {side} A's range")

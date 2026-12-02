#!/usr/bin/env python3
"""perfdiff.py <cell-A> <cell-B>: two cells' perf.self.txt set side by side, each figure with its unit.

perf.self.txt is `perf report --no-children --sort comm,sym --percent-limit 0.3` of the server's
20 s sample (GC's cell, mode "perf"): a symbol under 0.3 % of a cell's samples is not listed there,
so a symbol absent from one cell is "under 0.3 %" there and its difference is not known: it is
left out of the ranking. Printed: the samples and cycles of each cell, every listed symbol of the
log's span statistics and of the commit's park that reads them (CommitSpanLog, its Ring,
SyncDevice, DataSyncer, BeginCommitWait, EndCommitWait), the twelve symbols listed in both cells
whose share differs most, and the symbols listed in one cell only.
"""
import re
import sys


def load(d):
    syms, head = {}, {}
    for line in open(d + "/perf.self.txt"):
        m = re.match(r"# Event count \(approx\.\): (\d+)", line)
        if m:
            head["cycles"] = int(m.group(1))
        m = re.match(r"\s*([\d.]+)%\s+(\S+)\s+\[(.)\]\s+(.*)", line)
        if m:
            syms[(m.group(2), m.group(4).strip())] = float(m.group(1))
    exact = re.search(r"\((\d+) samples\)", open(d + "/perf.record.txt").read())
    head["n"] = int(exact.group(1)) if exact else 0
    return syms, head


(a, ha), (b, hb) = load(sys.argv[1]), load(sys.argv[2])
print(f"- A ({sys.argv[1]}): {ha['n']:,} samples, {ha['cycles'] / 1e9:,.1f} billion cycles in the 20 s; "
      f"listed symbols sum to {sum(a.values()):.1f} %.")
print(f"- B ({sys.argv[2]}): {hb['n']:,} samples, {hb['cycles'] / 1e9:,.1f} billion cycles in the 20 s "
      f"({(hb['cycles'] / ha['cycles'] - 1) * 100:+.1f} % against A); listed symbols sum to {sum(b.values()):.1f} %.")
own = sorted(k for k in set(a) | set(b)
             if re.search(r"CommitSpanLog|Ring::|SyncDevice|DataSyncer|BeginCommitWait|EndCommitWait", k[1]))
print(f"- Symbols of the span statistics or of the commit's park listed in either cell (0.3 % or over): {len(own)}"
      + ("." if not own else ": " + "; ".join(f"`{k[1][:60]}` A {a.get(k, 0):.2f} %, B {b.get(k, 0):.2f} %" for k in own) + "."))
print()
print("| thread | symbol | A | B | B less A |")
print("|---|---|---|---|---|")
for k in sorted(set(a) & set(b), key=lambda k: (-abs(b[k] - a[k]), k))[:12]:
    print(f"| {k[0]} | `{k[1][:70]}` | {a[k]:.2f} % | {b[k]:.2f} % | {b[k] - a[k]:+.2f} points |")
print()
for name, x, y in (("A", a, b), ("B", b, a)):
    only = sorted(k for k in x if k not in y)
    print(f"- Listed in {name} only (under 0.3 % in the other): "
          + ("none." if not only else "; ".join(f"`{k[1][:50]}` {x[k]:.2f} %" for k in only) + "."))

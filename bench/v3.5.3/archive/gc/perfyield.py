#!/usr/bin/env python3
"""perfyield.py < `perf script -F comm,ip,sym` text

Who calls the yield (the order's H6): of the samples whose call chain holds a
frame named *sched_yield* (libc's or the kernel's entry), the share of all
samples, by thread name and by the nearest engine frame above the yield (the
first `kds::` symbol on the chain, the innermost first). A sample is a block of
lines - `comm` on its first, then an address and a symbol a line, innermost
first - ended by a blank line.
"""
import collections
import sys

total = 0
hit = collections.Counter()
by_comm = collections.Counter()
comm, frames = None, []


def close():
    global total, comm, frames
    if comm is None:
        return
    total += 1
    at = next((i for i, f in enumerate(frames) if "sched_yield" in f), None)
    if at is not None:
        caller = next((f for f in frames[at + 1:] if f.startswith("kds::")), "no engine frame")
        outer = next((f for f in frames[at + 1:] if f.startswith("kds::") and f != caller), "")
        hit[(comm, caller.split("(")[0], outer.split("(")[0])] += 1
        by_comm[comm] += 1
    comm, frames = None, []


for line in sys.stdin:
    if not line.strip():
        close()
    elif not line[0].isspace():
        close()
        comm = line.split()[0] if line.split() else "?"
    else:
        ip, _, sym = line.strip().partition(" ")
        frames.append(sym.strip() or ip)
close()
n = sum(hit.values())
print(f"samples {total}; with a sched_yield frame {n} ({100 * n / total if total else 0:.2f} %)")
for c, k in by_comm.most_common():
    print(f"  thread {c}: {k} ({100 * k / total:.2f} %)")
print("| thread | nearest engine frame above the yield | its caller | samples | share of all samples |")
print("|---|---|---|---|---|")
for (c, caller, outer), k in hit.most_common(15):
    print(f"| {c} | `{caller}` | `{outer}` | {k} | {100 * k / total:.2f} % |")

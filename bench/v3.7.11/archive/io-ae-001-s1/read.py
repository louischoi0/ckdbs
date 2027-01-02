#!/usr/bin/env python3
"""rule.md applied to a run: `read.py run3.json`, `run2-slices.jsonl` or `run1.log`.

One line a cell, its rounds in order. `!` marks a cell of an arm with batches due
and never sent, whose p99 reads low (rule 3): the writer's void its p99, the point
readers' theirs. A log has only their sum, which voids both.
"""
import json
import re
import sys

R = {}


def rows(path):
    if path.endswith(".log"):
        for line in open(path):
            m = re.match(r"c(\d) r(\d) (\S+)\s+k=(\d+)\s+batches/s=(\S+)\s+writer p50=(\S+) p99=(\S+) "
                         r"hot p50=(\S+) p99=(\S+) core_reads=(\S+) parks=\S+ unsent=(\d+)", line)
            if m:
                g = m.groups()
                yield (int(g[0]), int(g[3]), g[2], int(g[1])), (*map(float, g[4:]), float(g[10]))
        return
    text = open(path).read()
    for r in (json.loads(text)["slices"] if path.endswith(".json") else map(json.loads, text.splitlines())):
        w, h, u = r["writer_late"], r["hot_late"], r["unsent"]
        yield (r["cores"], r["k"], r["arm"], r["round"]), (
            r["batches_s"], w["p50_us"], w["p99_us"], h["p50_us"], h["p99_us"], r["reads_on_a_core"],
            u["writer"], u["hot"])


NAMES = ("tps", "w50", "w99", "h50", "h99", "reads", "uw", "uh")
for key, vals in rows(sys.argv[1]):
    R[key] = dict(zip(NAMES, vals))


def med(xs):
    return sorted(xs)[len(xs) // 2]


for c, k, arm in sorted({x[:3] for x in R}):
    base = "TA" if arm[0] == "T" else "A"
    rounds = [r for r in (1, 2, 3) if (c, k, arm, r) in R and (c, k, base, r) in R]
    if not rounds:
        continue
    a, b = [R[c, k, arm, r] for r in rounds], [R[c, k, base, r] for r in rounds]

    def cell(n, unit, due=None):
        return " / ".join(f"{x[n]:,.0f}{'!' if due and x[due] else ''}" for x in a) + unit

    out = (f"| {c} | {k} | {arm} | {cell('tps', ' a second')} | {cell('w50', ' µs')} | {cell('w99', ' µs', 'uw')} "
           f"| {cell('h50', ' µs')} | {cell('h99', ' µs', 'uh')} | {cell('reads', ' reads')}")
    if arm == base:
        print(out + " | - | - |")
        continue
    ratio = lambda n: [x[n] / y[n] for x, y in zip(a, b)]  # noqa: E731
    p50 = all(med([x[n] for x in a]) <= max(y[n] for y in b) for n in ("w50", "h50"))
    if base == "TA":
        what = [("throughput", all(v >= 1.05 for v in ratio("tps")))]
    else:
        what = [("p99", all(v <= .95 for v in ratio("w99")) and not any(x["uw"] for x in a)),
                ("point p99", all(v <= .95 for v in ratio("h99")) and not any(x["uh"] for x in a))]
    got = [w for w, ok in what if ok] if p50 and len(rounds) == 3 else []
    print(f"{out} | {' '.join(f'{v:.2f}' for v in ratio('tps' if base == 'TA' else 'w99'))} "
          f"| {', '.join(got) or '-'} |")

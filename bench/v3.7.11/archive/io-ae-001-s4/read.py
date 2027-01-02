#!/usr/bin/env python3
"""rule.md applied: `read.py` prints each arm against its base, pair by pair.

`!` marks a pair, or in the budget table a round, that is not valid: a writer's
batch unsent, an error or a wrong reply. Reads are on a core, a batch, both kinds
of park taken out.
"""
import json
import os
import statistics

HERE = os.path.dirname(os.path.abspath(__file__))


def load(name):
    return {(r["arm"], r["k"], r["round"]): r
            for r in map(json.loads, open(f"{HERE}/{name}-slices.jsonl"))}


def reads(r):
    return r["reads_on_a_core"] / r["batches"]


def not_the_warms(r):
    """Pages the writer faulted in itself, a batch: every fault less the warm's."""
    m = r["meta"]
    return (m["pool_misses"] - m["pool_would_wait"] - m["warm_pages_read"]) / r["batches"]


def pairs(run, arm, base, k):
    rows = load(run)
    for rnd in sorted({x[2] for x in rows}):
        a, b = rows.get((arm, k, rnd)), rows.get((base, k, rnd))
        if a is None or b is None:
            continue
        bad = any(x["unsent"]["writer"] or x["errors"] or x["wrong_reply"] for x in (a, b))
        f = lambda r, w: r[w]["p50_us"]  # noqa: E731
        print(f"| {run} | {arm} / {base} | {k} | {rnd}{'!' if bad else ''} "
              f"| {a['batches_s']:,.0f} / {b['batches_s']:,.0f} a second, {a['batches_s'] / b['batches_s']:.2f} "
              f"| {f(a, 'writer_late'):,.0f} / {f(b, 'writer_late'):,.0f} µs, "
              f"{f(a, 'writer_late') / f(b, 'writer_late'):.2f} "
              f"| {reads(a):.1f} / {reads(b):.1f} reads, {reads(a) / reads(b):.2f} "
              f"| {f(a, 'hot_late'):,.0f} / {f(b, 'hot_late'):,.0f} µs, {f(a, 'hot_late') / f(b, 'hot_late'):.2f} |")


print("| mount | arms | K | round | batches | writer p50 | reads on a core a batch | point p50 |")
print("|---|---|---|---|---|---|---|---|")
for args in (("gated", "W10", "O10", 64), ("gated", "W10", "A", 8), ("main", "W10", "O10", 64),
             ("main", "W10", "B10", 64), ("main", "W100", "O100", 64), ("main", "W10", "A", 8),
             ("main", "W10", "A", 1), ("main", "TW", "TA", 8), ("main", "TW", "TB", 8),
             ("main", "TW", "TA", 1), ("main", "TW", "TB", 1), ("budget", "TW/g", "TA/g", 8)):
    pairs(*args)

print("\n| mount, `WARM` at K = 64 | round | reads on a core a batch | the writer's own | the warm's share of the keys named "
      "| `io.page_read`, parks in it |\n|---|---|---|---|---|---|")
for run in ("gated", "main"):
    rows = load(run)
    for (arm, k, rnd), r in sorted(rows.items()):
        if arm == "W10" and k == 64:
            us = lambda x: x["waits"]["io.page_read"]["total_us"] / 1000  # noqa: E731
            print(f"| {run} | {rnd} | {reads(r):.1f} reads | {not_the_warms(r):.1f} reads "
                  f"| {100 * r['meta']['warm_pages_read'] / r['meta']['warm_keys']:.0f} % "
                  f"| {us(r):,.0f} ms, one `SELECT`'s {us(rows["O10", k, rnd]):,.0f} |")

print("\n| arm | K | batches | writer p50 | reads on a core a batch | of them the writer's own | point p50 | hints refused | dropped, room "
      "| untouched of read |\n|---|---|---|---|---|---|---|---|---|---|")
rows = load("budget")
for arm, k in dict.fromkeys(x[:2] for x in rows if x[0][:2] in ("W1", "TW") and not x[0].endswith("/g")):
    got = [r for x, r in sorted(rows.items(), key=lambda i: i[0][2]) if x[:2] == (arm, k)]
    med = lambda f: statistics.median(map(f, got))  # noqa: E731
    m = lambda w: sum(r["meta"].get(w, 0) for r in got)  # noqa: E731
    each = lambda f: " ".join(  # noqa: E731
        f"{f(r):,.0f}{'!' if r['unsent']['writer'] else ''}" for r in got)
    print(f"| {arm} | {k} | {med(lambda r: r['batches_s']):,.0f} a second "
          f"({each(lambda r: r['batches_s'])}) "
          f"| {med(lambda r: r['writer_late']['p50_us']):,.0f} µs "
          f"({each(lambda r: r['writer_late']['p50_us'])}) "
          f"| {med(reads):.1f} reads | {med(not_the_warms):.1f} reads | {med(lambda r: r['hot_late']['p50_us']):,.0f} µs "
          f"| {m('warm_reads_refused'):,.0f} hints | {m('warm_dropped_room'):,.0f} keys "
          f"| {m('warm_pages_untouched'):,.0f} of {m('warm_pages_read'):,.0f} pages |")

print("\n| mount, last round | page reads | parks | other waits | ASH samples |\n|---|---|---|---|---|")
for run, last, arms in (("gated", 4, None), ("main", 6, ("W10", "O10", "W100", "A")),
                        ("budget", 4, ("TW/b64", "TA/g", "TW/g"))):
    for (arm, k, rnd), r in sorted(load(run).items()):
        if rnd != last or (arms and arm not in arms):
            continue
        w = {e: v for e, v in r["waits"].items() if not e.startswith("idle.")}
        pr = w.pop("io.page_read", {"count": 0, "total_us": 0})
        w.pop("cpu.on_cpu", None)
        top = sorted(w.items(), key=lambda x: -x[1]["total_us"])[:3]
        ash = sorted(((e, n) for e, n in r["ash"].items() if not e.startswith("idle")), key=lambda x: -x[1])[:3]
        print(f"| {run} {arm}, K = {k} | {pr['count']:,} reads, {pr['total_us'] / 1000:,.0f} ms "
              f"| {r['meta']['contention_miss_reruns']:,.0f} + {r['meta']['warm_parks']:,.0f} parks | "
              + ", ".join(f"`{e}` {v['total_us'] / 1000:,.0f} ms" for e, v in top) + " | "
              + ", ".join(f"`{e}` {n} samples" for e, n in ash) + " |")

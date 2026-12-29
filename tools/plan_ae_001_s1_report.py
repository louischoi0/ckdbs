#!/usr/bin/env python3
"""PLAN-AE-001-S1's tables from `plan_ae_001_s1.py`'s output.

A cell's ratio is index over scan, one a round (a round's three arms are its
interleaved pair). An arm is better by Q1's bar when, in every round, the other's
p50 is 15 % or more above its own; the pooled p99 and the median throughput are
shown beside it. The floor is `none` over `index`, one plan run twice. The
crossover is the share at which a round's p50 ratio reaches 1, interpolated on
logarithms between the ladder's neighbouring values of `ld`.

The price: `index = a + b x (rows matched) + c x (rows returned)` and `walk = a +
b x (rows examined) + c x (rows returned)`, where a walk under a LIMIT examines
`limit / share` rows, as on scattered data. Fitted by relative least squares on
`n100k`'s p50s alone, then asked for the arm of every cell of every relation.

    plan_ae_001_s1_report.py OUT.json [TOPUP.json]
"""
import json
import math
import statistics
import sys

BAR = 1.15


def by_round(cell, arm, name):
    return [b[name] for b in sorted(cell["blocks"], key=lambda b: b["round"]) if b["arm"] == arm]


def ratios(cell, a, b, name="p50"):
    return [x / y for x, y in zip(by_round(cell, a, name), by_round(cell, b, name))]


def verdict(cell):
    r = ratios(cell, "index", "scan")
    if min(r) >= BAR:
        return "scan"
    if max(r) <= 1 / BAR:
        return "index"
    return "-"


def crossings(cells, n, r, limit=False):
    """Every share at which round `r`'s ratio crosses 1 along the `ld` ladder."""
    points = sorted((c["matched"] / n, ratios(c, "index", "scan")[r]) for k, c in cells.items()
                    if k.startswith("ld=") and ".." not in k and bool(c["limit"]) == limit)
    out = []
    for (s0, q0), (s1, q1) in zip(points, points[1:]):
        if (q0 < 1) != (q1 < 1):
            f = -math.log(q0) / (math.log(q1) - math.log(q0))
            out.append(math.exp(math.log(s0) + f * (math.log(s1) - math.log(s0))))
    return out


def counts(cell, n, arm):
    m, limit = cell["matched"], cell["limit"]
    back = min(limit, m) if limit else m
    return [1, m if arm == "index" else (min(n, limit * n / m) if limit else n), back]


def solve(a, y):
    """Gauss-Jordan on a small square system."""
    m = [row[:] + [v] for row, v in zip(a, y)]
    for i in range(len(m)):
        k = max(range(i, len(m)), key=lambda r: abs(m[r][i]))
        m[i], m[k] = m[k], m[i]
        m[i] = [x / m[i][i] for x in m[i]]
        for r in range(len(m)):
            if r != i:
                m[r] = [x - m[r][i] * z for x, z in zip(m[r], m[i])]
    return [row[-1] for row in m]


def fit(cells, n, arm):
    rows = [[x / c["pooled"][arm]["p50"] for x in counts(c, n, arm)] for k, c in cells.items() if ".." not in k]
    return solve([[sum(r[i] * r[j] for r in rows) for j in range(3)] for i in range(3)],
                 [sum(r[i] for r in rows) for i in range(3)])


def price(relations):
    base = relations["n100k"]
    coef = {arm: fit(base["cells"], base["rows"], arm) for arm in ("index", "scan")}
    print("\n## The price fitted on n100k\n")
    print("index: %.2f us + %.4f a row matched + %.4f a row returned" % tuple(coef["index"]))
    print("walk:  %.2f us + %.4f a row examined + %.4f a row returned" % tuple(coef["scan"]))
    for name, rel in relations.items():
        n, wrong = rel["rows"], []
        for key, c in rel["cells"].items():
            said = {a: sum(x * y for x, y in zip(coef[a], counts(c, n, a))) for a in coef}
            q = c["pooled"]["index"]["p50"] / c["pooled"]["scan"]["p50"]
            if (said["index"] < said["scan"]) != (q < 1):
                wrong.append(f"{key} (measured {q:.2f}, priced {said['index'] / said['scan']:.2f})")
        print(f"{name}: {len(rel['cells'])} cells, wrong arm in {len(wrong)}: {', '.join(wrong)}")


def table(cells, n):
    print("| cell | share | index p50 | scan p50 | index / scan, by round | index p99 | scan p99 "
          "| index QPS | scan QPS | server CPU, index / scan | better by the bar |")
    print("|" + "---|" * 11)
    for key, c in cells.items():
        qps = {x: statistics.median(by_round(c, x, "qps")) for x in ("index", "scan")}
        cpu = {x: statistics.median(by_round(c, x, "server_us")) for x in ("index", "scan")}
        p = c["pooled"]
        print(f"| `{key}` | {100 * c['matched'] / n:.4g} % | {p['index']['p50']:,.0f} µs | {p['scan']['p50']:,.0f} µs | "
              + ", ".join(f"{x:.2f}" for x in ratios(c, "index", "scan"))
              + f" | {p['index']['p99']:,.0f} µs | {p['scan']['p99']:,.0f} µs | {qps['index']:,.0f} /s | {qps['scan']:,.0f} /s"
              + f" | {cpu['index']:,.0f} / {cpu['scan']:,.0f} µs | {verdict(c)} |")


def distribution(cells):
    print("\n| cell | arm | calls | p0 | p25 | p50 | p95 | p99 |\n|" + "---|" * 8)
    for key, c in cells.items():
        for arm in ("none", "index", "scan"):
            if arm in c["pooled"]:
                p = c["pooled"][arm]
                print(f"| `{key}` | {arm} | {p['ops']:,} calls | "
                      + " | ".join(f"{p[f'p{q}']:,.1f} µs" for q in (0, 25, 50, 95, 99)) + " |")


def main():
    d = json.load(open(sys.argv[1]))
    for more in sys.argv[2:]:
        d["relations"].update(json.load(open(more))["relations"])
    print(f"{d['started']} to {d.get('ended')}; not run: {d['not_run'] or 'none'}")
    for name, rel in d["relations"].items():
        n, cells = rel["rows"], rel["cells"]
        print(f"\n## {name}: {n:,} rows, {rel['kind']}, {rel['layout']}, {rel['width']}, "
              f"{rel['frames']} frames, load {rel['load_s']} s\n")
        table(cells, n)
        print()
        for what, slow in (("100 us and over", True), ("under 100 us", False)):
            floor = [x for c in cells.values() if (c["pooled"]["index"]["p50"] >= 100) == slow
                     for x in ratios(c, "none", "index")]
            if not floor:
                continue
            print(f"floor, none / index p50, cells of {what}: {min(floor):.3f} to {max(floor):.3f}, median "
                  f"{statistics.median(floor):.3f}, {sum(abs(x - 1) > 0.05 for x in floor)} of {len(floor)} past 5 %")
        for limit in (False, True):
            print("crossover by round" + (", LIMIT 10:" if limit else ":"),
                  [[f"{100 * s:.2f} %" for s in crossings(cells, n, r, limit)] for r in range(3)])
        print("device bytes read in timed blocks:", sum(b["read_bytes"] for c in cells.values() for b in c["blocks"]))
        client = max((b["client_us"] / (b["wall_s"] / b["calls"] * 1e6), k, b["arm"])
                     for k, c in cells.items() for b in c["blocks"])
        print("largest client share of a call:", client)
        if rel["sat"]:
            print(f"\nsaturated, {d['sessions']} sessions; server busy "
                  f"{min(b['busy'] for c in rel['sat'].values() for b in c['blocks']):.2f} at least\n")
            table(rel["sat"], n)
        for arm in ("index", "scan"):
            waits, ash, wall = {}, {}, 0
            for c in cells.values():
                for b in c["blocks"]:
                    if b["arm"] == arm and "waits" in b:
                        wall += b["wall_s"]
                        for k, v in b["waits"].items():
                            waits[k] = waits.get(k, 0) + v[1]
                        for k, v in b["ash"].items():
                            ash[k] = ash.get(k, 0) + v
            print(f"\nwaits, last round, {arm}: {wall:.1f} s timed;",
                  sorted(((v, k) for k, v in waits.items()), reverse=True)[:6])
            print("  ash:", ash)
    price(d["relations"])
    print("\n## Distributions, three rounds pooled")
    for name, rel in d["relations"].items():
        for what in ("cells", "sat"):
            if rel[what]:
                print(f"\n### {name}" + (", saturated" if what == "sat" else ""))
                distribution(rel[what])


if __name__ == "__main__":
    main()

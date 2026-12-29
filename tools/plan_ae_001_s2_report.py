#!/usr/bin/env python3
"""PLAN-AE-001-S2's tables from `plan_ae_001_s2.py`'s output.

A cell's captured arm is `none`. A forced arm beats it by Q1's bar when `none`'s
p50 is 15 % or more above that arm's in every round. Two readings a cell: against
the best **order** (the engine's own access to each relation, what H3 asks) and
against the best **arm** (a walk of `t`, or the join key's index pinned).

`model` is `exec::EstimateChain` written again for these shapes (no build, no
posterior), so that the order it would choose from the true share can be read
without a build; it is checked against every `soon` capture's order and `switch=`.

    plan_ae_001_s2_report.py CAPTURE.json OUT.json
"""
import json
import re
import statistics
import sys


from plan_ae_001_s2 import ORDERS

BAR, DESCENT = 1.15, 20.0


def model(cell, order, design, share, size):
    """The cost of `order`, in walked rows, with the skewed equality keeping `share`;
    `size` is each relation's prior as the engine published it."""
    shape, limit = cell[0], cell[3]
    rows, cost, seen = 1.0, 0.0, ""
    for rel in order:
        r = size[rel]
        if rel == "t":
            own = r * share
            matches = own / size["c"] if "c" in seen else own
            keyed = "c" in seen and design == "pair"
            each = DESCENT + (matches if keyed else own) * (1 + DESCENT)
        elif rel == "c":
            own = r * (0.01 if shape == "j2" else 1)
            if "t" in seen:
                each, matches = DESCENT, own / r * (1 / size["g"] if "g" in seen else 1)
            elif "g" in seen:
                matches = r / size["g"]
                each = DESCENT + matches * (1 + DESCENT)
            else:
                matches = own
                each = DESCENT + own * (1 + DESCENT) if shape == "j2" else r
        else:
            each, matches = (DESCENT, 0.01) if "c" in seen else (r, r * 0.01)
        cost, rows, seen = cost + rows * each, rows * matches, seen + rel
    return cost * min(1.0, limit / max(rows, 1.0)) if limit else cost


def choice(cell, design, share, size):
    """The search's answer: the cheapest order, the written one unless beaten by 10 %."""
    orders = ORDERS[cell[0]]
    costs = {o: model(cell, o, design, share, size) for o in orders}
    best = min(orders, key=costs.get)
    return best if costs[best] < 0.9 * costs[orders[0]] else orders[0], costs


def parse(key):
    m = re.match(r"(j\d) (\w+)=(\d+)(?: L(\d+))?$", key)
    return m[1], m[2], int(m[3]), int(m[4] or 0)


def sizes(x):
    return {k: float(v) for k, v in x["priors"].items() if v}


def captures(d):
    print("\n## Captures\n\n| volume | shape | first value | asked again | blind | captured | posteriors then "
          "| switch, engine / model | model's order |\n|" + "---|" * 9)
    wrong = 0
    for x in d["captures"]:
        cell = parse(x["cell"])
        orders = {v[1] for v in x["captured"].values()}
        said, costs = choice(cell, x["relation"].split("-")[0], 0.01, sizes(x))
        made = next((y for y in x["lines"] if y and "capture=first" in y), "")
        switch = re.search(r"switch=([\d.]+)", made)
        mine = costs[said] / costs[ORDERS[cell[0]][0]]
        if x["when"] == "soon" and orders != {said}:
            wrong += 1
        print(f"| {x['relation']} | `{x['cell']}` | {x['first']} | {x['when']} | {x['blind']['order']} "
              f"| {'/'.join(sorted(orders))} | {x['after']['posteriors']} "
              f"| {switch[1] if switch else '-'} / {mine:.3f} | {said} |")
    print(f"\n`soon` captures whose order the model misses: {wrong}")


def by_round(cell, arm, name="p50"):
    return [b[name] for b in sorted(cell["blocks"], key=lambda b: b["round"]) if b["arm"] == arm]


def ratios(cell, a, b, name="p50"):
    return [x / y for x, y in zip(by_round(cell, a, name), by_round(cell, b, name))]


def show(xs):
    return ", ".join(f"{x:.2f}" if x < 100 else f"{x:.0f}" for x in xs)


def relation(name, rel):
    n = rel["rows"]
    print(f"\n## {name}: load {rel['load_s']} s, priors {rel.get('priors')}\n")
    print("| cell | share | rows returned | captured | none p50 | best order | none / it, by round | best arm "
          "| none / it, by round | p99 none / arm | QPS none / arm | true share's order | H3 | Q1 |\n|" + "---|" * 14)
    floor = []
    for key, c in rel["cells"].items():
        cell, p = parse(key), c["pooled"]
        took = c["checks"][0]["none"]["order"]
        orders = [a for a in p if a != "none" and "+" not in a]
        order = min(orders, key=lambda a: p[a]["p50"])
        arm = min((a for a in p if a != "none"), key=lambda a: p[a]["p50"])
        floor += ratios(c, "none", took)
        ro, ra = ratios(c, "none", order), ratios(c, "none", arm)
        qps = {a: statistics.median(by_round(c, a, "qps")) for a in ("none", arm)}
        said = choice(cell, rel["design"], c["matched"] / n, sizes(rel))[0]
        print(f"| `{key}` | {100 * c['matched'] / n:.3g} % | {min(c['due'])} to {max(c['due'])} | {took} "
              f"| {p['none']['p50']:,.0f} µs | {order}, {p[order]['p50']:,.0f} µs | {show(ro)} "
              f"| {arm}, {p[arm]['p50']:,.0f} µs | {show(ra)} | {p['none']['p99']:,.0f} / {p[arm]['p99']:,.0f} µs "
              f"| {qps['none']:,.0f} / {qps[arm]:,.0f} | {said} "
              f"| {'loses' if min(ro) >= BAR and order != took else '-'} | {'loses' if min(ra) >= BAR else '-'} |")
    print(f"\nfloor, none / its own order forced: {min(floor):.3f} to {max(floor):.3f}, median "
          f"{statistics.median(floor):.3f}, {sum(abs(x - 1) > 0.15 for x in floor)} of {len(floor)} past 15 %")
    print("captured in every round:", {k: sorted({c["checks"][r]["none"]["order"] for r in range(len(c["checks"]))})
                                       for k, c in rel["cells"].items()
                                       if len({x["none"]["order"] for x in c["checks"]}) > 1} or "one order a cell")
    print("cut, by rows touched:", {k: c["cut"] for k, c in rel["cells"].items() if c["cut"]} or "none")
    print("device bytes read in timed blocks:", sum(b["read_bytes"] for c in rel["cells"].values() for b in c["blocks"]))
    print("largest client share of a call:", max(
        (round(b["client_us"] / (b["wall_s"] / b["calls"] * 1e6), 2), k, b["arm"])
        for k, c in rel["cells"].items() for b in c["blocks"]))
    print("\n| cell | arm | p50 by round | calls | p0 | p25 | p50 | p95 | p99 | QPS | server CPU |\n|" + "---|" * 11)
    for what in ("cells", "sat"):
        for key, c in rel[what].items():
            for arm, p in c["pooled"].items():
                busy = f", busy {min(b['busy'] for b in c['blocks'] if b['arm'] == arm):.2f}" if what == "sat" else ""
                print(f"| `{key}`{', 4 sessions' + busy if what == 'sat' else ''} | {arm} | {show(by_round(c, arm))} | {p['ops']} | "
                      + " | ".join(f"{p[f'p{q}']:,.1f} µs" for q in (0, 25, 50, 95, 99))
                      + f" | {statistics.median(by_round(c, arm, 'qps')):,.0f} /s"
                      + f" | {statistics.median(by_round(c, arm, 'server_us')):,.1f} µs |")
    kinds = {}
    for c in rel["cells"].values():
        for b in c["blocks"]:
            if "waits" in b:
                w = kinds.setdefault("none" if b["arm"] == "none" else "forced", [0, {}, {}])
                w[0] += b["wall_s"]
                for k, v in b["waits"].items():
                    w[1][k] = w[1].get(k, 0) + v[1]
                for k, v in b["ash"].items():
                    w[2][k] = w[2].get(k, 0) + v
    for k, (wall, waits, ash) in kinds.items():
        print(f"\nwaits, last round, {k}: {wall:.1f} s timed; "
              + ", ".join(f"{e} {us / 1e6:.2f} s" for us, e in sorted(((v, e) for e, v in waits.items()), reverse=True)[:6])
              + f"; ash {ash}")


def price_captures(d, caps):
    """Each order some capture fixed, by the first value and the wait, priced at every value read."""
    print("\n## What a captured order costs at each value: its p50 over the best order's, by round\n")
    print("| volume | shape | order | captured by | value, share | its p50 | best order | ratio by round | loses |\n|" + "---|" * 9)
    for name in dict.fromkeys(x["relation"] for x in caps["captures"]):
        if name not in d["relations"]:
            continue
        rel, fixed = d["relations"][name], {}
        for x in caps["captures"]:
            if x["relation"] == name:
                shape, col, _, limit = parse(x["cell"])
                for order in {v[1] for v in x["captured"].values()}:
                    fixed.setdefault((shape, col, limit), {}).setdefault(order, []).append(f"{x['first']} {x['when']}")
        for (shape, col, limit), orders in fixed.items():
            for order, by in orders.items():
                for key, c in rel["cells"].items():
                    if parse(key)[:2] + (parse(key)[3],) != (shape, col, limit):
                        continue
                    p = c["pooled"]
                    best = min((a for a in p if a != "none" and "+" not in a), key=lambda a: p[a]["p50"])
                    ratio = ratios(c, order, best)
                    print(f"| {name} | {shape} {col}{f' L{limit}' if limit else ''} | {order} | {', '.join(by)} "
                          f"| {parse(key)[2]}, {100 * c['matched'] / rel['rows']:.3g} % | {p[order]['p50']:,.0f} µs "
                          f"| {best}, {p[best]['p50']:,.0f} µs | {show(ratio)} | {'loses' if min(ratio) >= BAR else '-'} |")


def oracle(d):
    """Were a true share handed to the model: is the order it names within the bar of the best?"""
    print("\n## The order the model names from the true share, against the best order measured\n")
    for name, rel in d["relations"].items():
        tally = {"cells": len(rel["cells"]), "captured loses": [], "named loses": [], "not timed": []}
        for key, c in rel["cells"].items():
            p, cell = c["pooled"], parse(key)
            said = choice(cell, rel["design"], c["matched"] / rel["rows"], sizes(rel))[0]
            best = min((a for a in p if a != "none" and "+" not in a), key=lambda a: p[a]["p50"])
            if min(ratios(c, "none", best)) >= BAR:
                tally["captured loses"].append(key)
            if said not in p:
                tally["not timed"].append(key)
            elif min(ratios(c, said, best)) >= BAR:
                tally["named loses"].append(key)
        print(f"{name}: {tally}")


def steps(d):
    print("\n## Steps, round 0\n")
    for name, rel in d["relations"].items():
        for key, c in rel["cells"].items():
            for arm, x in c["checks"][0].items():
                print(f"{name} {key} {arm}: " + " ; ".join(x["steps"]))


def main():
    caps = json.load(open(sys.argv[1]))
    captures(caps)
    if len(sys.argv) > 2:
        d = json.load(open(sys.argv[2]))
        print(f"\n{d['started']} to {d.get('ended')}; not run: {d['not_run'] or 'none'}")
        for name, rel in d["relations"].items():
            relation(name, rel)
        price_captures(d, caps)
        oracle(d)
        steps(d)


if __name__ == "__main__":
    main()

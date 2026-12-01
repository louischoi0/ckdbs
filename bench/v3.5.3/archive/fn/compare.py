#!/usr/bin/env python3
"""compare.py <summ.json>: FN-S2's and FN-S3's floor table, a row a cell.

Input is `summ.py --json`'s output for one stage. Cells are named
`r<round>-w<warehouses>-t<terminals>-<engine>`. A spread is (max - min) /
mean of an engine's two rounds, and is "-" where the cell has one round.
PostgreSQL's round 2 ran with pg_stat_statements, track_io_timing and
eqbench's 1 ms wait sampler; its round 1 ran with none of them.
"""
import json, re, sys

cells = json.load(open(sys.argv[1]))
by = {}
for c in cells:
    m = re.fullmatch(r"r(\d)-w(\d+)-t(\d+)-(kds|pg)", c["tag"])
    if m and "tps" in c:
        by.setdefault((int(m.group(2)), int(m.group(3))), {}).setdefault(m.group(4), {})[int(m.group(1))] = c


def spread(v):
    return None if len(v) < 2 else (max(v) - min(v)) / (sum(v) / len(v))


def top(c, n=3):
    return ", ".join(f"{e['name']} {e['us_per_op']:.0f}" for e in c["events"][:n]) or "-"


pct = lambda x: "-" if x is None else f"{x * 100:.0f} %"
print("| warehouses | terminals | KDS tps r1 | KDS tps r2 | KDS spread | PG tps r1 (timed) | PG tps r2 (profile) | PG spread | KDS / PG, r1 | KDS / PG, means | larger spread |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
for (w, t), e in sorted(by.items()):
    k, p = e.get("kds", {}), e.get("pg", {})
    kv, pv = [k[r]["tps"] for r in sorted(k)], [p[r]["tps"] for r in sorted(p)]
    f = lambda d, r: f"{d[r]['tps']:.0f}" if r in d else "-"
    r1 = f"{k[1]['tps'] / p[1]['tps']:.2f}" if 1 in k and 1 in p else "-"
    means = f"{(sum(kv) / len(kv)) / (sum(pv) / len(pv)):.2f}" if kv and pv else "-"
    sp = [s for s in (spread(kv), spread(pv)) if s is not None]
    print(f"| {w} | {t} | {f(k, 1)} | {f(k, 2)} | {pct(spread(kv))} | {f(p, 1)} | {f(p, 2)} | {pct(spread(pv))} | {r1} | {means} | {pct(max(sp)) if sp else '-'} |")
print("\n| warehouses | terminals | KDS p50 / p95 / p99 ms, r1 | PG p50 / p95 / p99 ms, r1 | KDS server CPU µs/op, r1 | PG server CPU µs/op, r1 | KDS waits µs/op, r1 | KDS tx/sync, r1 | PG waits µs/op, r2 (sampled) |")
print("|---|---|---|---|---|---|---|---|---|")
for (w, t), e in sorted(by.items()):
    k, p = e.get("kds", {}).get(1), e.get("pg", {}).get(1)
    p2 = e.get("pg", {}).get(2)
    lat = lambda c: "-" if not c else " / ".join(f"{c['lat'][q] / 1000:.2f}" for q in ("p50_us", "p95_us", "p99_us"))
    txs = "-" if not k or not k.get("wal") or k["wal"]["tx_per_sync"] is None else f"{k['wal']['tx_per_sync']:.2f}"
    print(f"| {w} | {t} | {lat(k)} | {lat(p)} | {k['cpu']:.0f} | {p['cpu']:.0f} | {top(k)} | {txs} | {top(p2, 4) if p2 else '-'} |" if k and p else f"| {w} | {t} | incomplete |")

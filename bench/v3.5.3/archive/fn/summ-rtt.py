#!/usr/bin/env python3
"""summ-rtt.py <s3a-dir>: FN-S3a's tables from its cells (w<W>-rtt<US>-<engine>/
out.json, window.json, rtt.txt). Reads; measures nothing."""
import json, os, re, statistics as st, sys

d = sys.argv[1]
C = {}
for tag in sorted(os.listdir(d)):
    m = re.fullmatch(r"w(\d+)-rtt(\d+)-(kds|pg)", tag)
    if not m or not os.path.exists(f"{d}/{tag}/out.json"):
        continue
    o = json.load(open(f"{d}/{tag}/out.json"))
    w = json.load(open(f"{d}/{tag}/window.json")) if os.path.exists(f"{d}/{tag}/window.json") else {}
    mix = [p for p in o["phases"] if p["name"] == "mix"][0]
    rtt = dict(kv.split("=") for kv in open(f"{d}/{tag}/rtt.txt").read().split() if "=" in kv)
    C[(int(m[1]), int(m[2]), m[3])] = {"o": o, "w": w, "mix": mix, "rtt": rtt, "tag": tag,
                                      "fail": os.path.exists(f"{d}/{tag}/FAIL"), "rc": open(f"{d}/{tag}/rc").read().split()[2]}
keys = sorted({k[:2] for k in C})
ghz = lambda w, k: st.mean(v for v in w[k].values() if v) / 1e6
tps = lambda c: c["mix"]["throughput_ops"]
ev = lambda c, name: sum(e["total_us"] for e in c["mix"]["events"] if e["name"] == name) / c["mix"]["latency"]["ops"]

print("## the cells\n")
print("| warehouses | added round trip | round trip measured before the cell, p50 (KDS cell, PG cell) | KDS | PostgreSQL | KDS / PG | KDS of its 0 us cell | PG of its 0 us cell |")
print("|---|---|---|---|---|---|---|---|")
for wh, us in keys:
    k, p = C.get((wh, us, "kds")), C.get((wh, us, "pg"))
    if not (k and p):
        continue
    k0, p0 = C.get((wh, 0, "kds")), C.get((wh, 0, "pg"))
    print(f"| {wh} | {us} µs | {k['rtt']['rtt_us_p50']} µs, {p['rtt']['rtt_us_p50']} µs | {tps(k):,.0f} tps | {tps(p):,.0f} tps | "
          f"{tps(k) / tps(p):.2f} | {tps(k) / tps(k0):.2f} | {tps(p) / tps(p0):.2f} |")

print("\n## latency of the mix, all kinds\n")
print("| warehouses | added round trip | engine | p0 | p25 | p50 | p95 | p99 | mean | server CPU an operation | client CPU an operation |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
for (wh, us, e), c in sorted(C.items()):
    L = c["mix"]["latency"]
    print(f"| {wh} | {us} µs | {e} | " + " | ".join(f"{L[q] / 1000:.2f} ms" for q in ("p0_us", "p25_us", "p50_us", "p95_us", "p99_us", "mean_us"))
          + f" | {c['mix']['server_cpu_us_per_op']:.0f} µs | {c['mix']['client_cpu_us_per_op']:.0f} µs |")

print("\n## the row lock wait and the commit wait\n")
print("| warehouses | added round trip | KDS `app.lock_wait` an operation | KDS `commit.wal_flush` an operation | KDS lock waits in the window, of the 16,384 rows `sys.lock_waits` holds (n, mean, max) | PG backends waiting on `Lock:transactionid` (mean a sample, of the 32 terminals' and one more session the harness holds) | PG on `LWLock:WALWrite` | PG `idle in transaction`, `ClientRead` |")
print("|---|---|---|---|---|---|---|---|")
for wh, us in keys:
    k, p = C.get((wh, us, "kds")), C.get((wh, us, "pg"))
    if not (k and p):
        continue
    lw = k["w"].get("kds", {}).get("lock_waits", {})
    n, tot, mx = sum(v[0] for v in lw.values()), sum(v[1] for v in lw.values()), max([v[2] for v in lw.values()] or [0])
    A = p["w"].get("pg_activity", {"instants": 0, "groups": []})
    inst = A["instants"] or 1
    g = lambda state, typ, event: sum(x[3] for x in A["groups"] if (x[0], x[1], x[2]) == (state, typ, event)) / inst
    print(f"| {wh} | {us} µs | {ev(k, 'app.lock_wait'):,.0f} µs | {ev(k, 'commit.wal_flush'):,.0f} µs | "
          f"{n:,}, {tot / n / 1000 if n else 0:.2f} ms, {mx / 1000:.1f} ms | {g('active', 'Lock', 'transactionid'):.1f} | "
          f"{g('active', 'LWLock', 'WALWrite'):.1f} | {g('idle in transaction', 'Client', 'ClientRead'):.1f} |")

print("\n## Waits (last run): every cell ran once and is its own last run\n")
print("| cell | tps | window | `sys.ash` samples (instants a core; late) | by class | top events | `sys.wait_stats`, all cores, an operation (top 5) | `ash_busy` / `ash_dropped` / `lock_waits_dropped` |")
print("|---|---|---|---|---|---|---|---|")
for (wh, us, e), c in sorted(C.items()):
    if e != "kds" or "ash" not in c["w"]:
        continue
    A, K = c["w"]["ash"], c["w"]["kds"]
    tot = A["samples"] or 1
    cls, evs = {}, {}
    for core, state, event, cl, cnt, late in A["groups"]:
        cls[cl] = cls.get(cl, 0) + cnt
        evs[f"{state} `{event}`"] = evs.get(f"{state} `{event}`", 0) + cnt
    top = lambda g, n: ", ".join(f"{k} {v * 100 / tot:.0f} %" for k, v in sorted(g.items(), key=lambda kv: -kv[1])[:n])
    ops = tps(c) * c["w"]["window_s"]
    ws = [r for r in K["wait_stats"] if r[0] is None] or K["wait_stats"]
    inst = ", ".join(f"{k}: {v}" for k, v in A["instants_by_core"].items())
    print(f"| {c['tag']} | {tps(c):,.0f} tps | {c['w']['window_s']:.1f} s | {A['samples']:,} ({inst}; {sum(x[5] for x in A['groups'])}) | {top(cls, 4)} | "
          f"{top(evs, 4)} | {', '.join(f'`{r[1]}` {r[4] / ops:,.0f} µs' for r in ws[:5])} | "
          f"{K['meta_end'].get('ash_busy')} / {K['meta_end'].get('ash_dropped')} / {K['meta_end'].get('lock_waits_dropped')} |")
print()
print("| cell | tps | window | `pg_stat_activity` instants at 10 Hz | client backends by state and wait event, mean a sample (top 6) |")
print("|---|---|---|---|---|")
for (wh, us, e), c in sorted(C.items()):
    if e != "pg" or "pg_activity" not in c["w"]:
        continue
    A = c["w"]["pg_activity"]
    inst = A["instants"] or 1
    print(f"| {c['tag']} | {tps(c):,.0f} tps | {c['w']['window_s']:.1f} s | {A['instants']} | "
          + ", ".join(f"{x[0]} `{x[1]}:{x[2]}` {x[3] / inst:.1f}" for x in A["groups"][:6]) + " |")

print("\n## placement, clock and the harness (FN-R7)\n")
print("| cell | governor | server CPUs' frequency, mean, window start / end | lowest CPU start / end | harness CPUs used | harness share of CPUs 16-23 | round trip armed | checks | failed transactions | the cell, wall |")
print("|---|---|---|---|---|---|---|---|---|---|")
for (wh, us, e), c in sorted(C.items()):
    w = c["w"]
    lo = lambda k: min(v for v in w[k].values() if v) / 1e6
    armed = "-" if not us else ("yes" if w.get("rtt_armed", {}).get("rc") == 0 and not c["fail"] else "NO")
    print(f"| {c['tag']} | {', '.join(w['governor'])} | {ghz(w, 'server_khz_start'):.2f} / {ghz(w, 'server_khz_end'):.2f} GHz | "
          f"{lo('server_khz_start'):.2f} / {lo('server_khz_end'):.2f} GHz | {w.get('harness_cpus_used', 0):.2f} CPUs | "
          f"{w.get('harness_share', 0) * 100:.1f} % | {armed} | {sum(1 for x in c['o']['checks'] if x['ok'])}/{len(c['o']['checks'])} | "
          f"{len(c['mix']['errors'])} | {c['rc']} |")

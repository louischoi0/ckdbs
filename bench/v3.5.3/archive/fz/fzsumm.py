#!/usr/bin/env python3
"""fzsumm.py <cell-dir> [<cell-dir> ...] [--json out.json]: FZ's cells as markdown tables.

Every figure is a delta between the first and the last 1 Hz sample of
fzsample.py inside the cell's mix window (window.json), or the client's own
(out.json). Per core (KDS): `sys.run_queue_waits`' parts, `sys.wait_stats`'
events, `poll.foreground`'s time over the window (the core's busy fraction in
statement polls), the sessions the placer's `load_c<n>_sessions` reads at
every sample (min, mean, max), and its moves out. Threads (both engines):
on-CPU and OS run-queue wait from schedstat.
"""
import gzip, json, os, sys


def samples(d):
    p = d + "/samples.jsonl"
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")


def kv(path):
    return dict(x.split("=", 1) for x in open(path).read().split())


def load(d):
    c = {"tag": os.path.basename(d.rstrip("/")), "dir": d}
    c["shape"] = kv(d + "/shape.txt")
    c["rc"] = open(d + "/rc").read().strip() if os.path.exists(d + "/rc") else "no rc"
    if not os.path.exists(d + "/out.json"):
        return c
    o = json.load(open(d + "/out.json"))
    m = next(p for p in o["phases"] if p["name"] == "mix")
    L = m["latency"]
    c.update(tps=m["throughput_ops"], lat=L, cpu=m["server_cpu_us_per_op"],
             failed=o["meta"]["mix"]["transactions_failed"],
             checks=f'{sum(1 for k in o["checks"] if k["ok"])}/{len(o["checks"])}',
             events={e["name"]: e["total_us"] / L["ops"] for e in m.get("events", []) if e["total_us"] > 0})
    w = json.load(open(d + "/window.json"))
    c["harness_share"] = w.get("harness_share")
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(x) for x in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    c["samples"] = len(S)
    if len(S) < 2:
        return c
    a, b = S[0], S[-1]
    dt = b["t"] - a["t"]
    c["dt"] = dt
    if c["shape"]["engine"] == "kds":
        c.update(reduce_kds(S, a, b, dt, c["tps"]))
    thr = "threads" if "threads" in b else "procs"
    agg = {}
    for k, v in b[thr].items():
        if k not in a[thr]:
            continue
        g = agg.setdefault(v[0], [0, 0.0, 0.0, []])
        on = (v[1] - a[thr][k][1]) / dt / 1e6
        rq = (v[2] - a[thr][k][2]) / dt / 1e6
        g[0] += 1; g[1] += on; g[2] += rq; g[3].append((on, rq))
    c["threads"] = agg
    return c


def reduce_kds(S, a, b, dt, tps):
    o = {}
    def rq(s):
        return {(r[0], r[1]): r[2:] for r in s["rq"]}
    def wt(s):
        return {(r[0], r[1]): r[2:] for r in s["waits"]}
    A, B, WA, WB = rq(a), rq(b), wt(a), wt(b)
    cores = sorted({k[0] for k in B if k[0] is not None})
    per = {}
    for core in cores + [None]:
        r = {}
        for part in ("submitted", "yielded", "resumed", "poll.foreground", "poll.system"):
            n = B[(core, part)][0] - A[(core, part)][0]
            t = B[(core, part)][1] - A[(core, part)][1]
            r[part] = (n / dt, t / dt, B[(core, part)][2])  # a second: count, us; longest us since start
        for ev in ("sched.run_queue", "commit.wal_flush", "app.lock_wait"):
            n = WB.get((core, ev), [0, 0])[0] - WA.get((core, ev), [0, 0])[0]
            t = WB.get((core, ev), [0, 0])[1] - WA.get((core, ev), [0, 0])[1]
            r[ev] = (n / dt, t / dt)
        if core is not None:
            ses = [int(s["meta"].get(f"load_c{core}_sessions", 0)) for s in S]
            r["sessions"] = (min(ses), sum(ses) / len(ses), max(ses))
            mv = lambda s: int(s["meta"].get(f"load_c{core}_moves_out", 0))
            r["moves_out"] = mv(b) - mv(a)
            st = lambda s, f: int(s["meta"].get(f"load_c{core}_{f}", 0))
            r["statements"] = ((st(b, "heads") - st(a, "heads")) + (st(b, "inside") - st(a, "inside"))) / dt
        per[core] = r
    o["per"] = per
    o["statements"] = sum(per[c]["statements"] for c in cores)
    if o["statements"] == 0:
        # One core: `sys.meta` has no `load_c*` fields; the submissions a
        # second stand in (a background task's included). Above one core
        # `heads + inside` equals `submitted`'s count in every S2 cell; a
        # yield is a statement's second turn, not a second statement.
        o["statements"] = per[None]["submitted"][0]
        for c in cores:
            per[c]["statements"] = per[c]["submitted"][0]
    return o


def f0(x):
    return f"{x:,.0f}"


def main(argv):
    out = None
    if "--json" in argv:
        i = argv.index("--json"); out = argv[i + 1]; argv = argv[:i] + argv[i + 2:]
    C = [load(d) for d in argv]
    print("| cell | engine | cores | terminals | warehouses | durability | placement | tps | p50 ms | p95 ms | p99 ms | server CPU µs/op | checks | failed | harness share | rc |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in C:
        s = c["shape"]
        if "tps" not in c:
            print(f"| {c['tag']} | {s['engine']} | {s['cores']} | {s['terminals']} | {s['warehouses']} | {s['durability']} | {s['placement']} | - | - | - | - | - | - | - | - | {c['rc']} |")
            continue
        L = c["lat"]
        hs = c.get("harness_share")
        print(f"| {c['tag']} | {s['engine']} | {s['cores']} | {s['terminals']} | {s['warehouses']} | {s['durability']} | {s['placement']} | {c['tps']:,.0f} | {L['p50_us']/1000:.2f} | {L['p95_us']/1000:.2f} | {L['p99_us']/1000:.2f} | {c['cpu']:.0f} | {c['checks']} | {c['failed']} | {hs if hs is None else f'{hs*100:.1f} %'} | {c['rc']} |")
    print()
    print("Waits an operation (µs) and as a share of the mean latency; a statement's queue wait by cause:")
    print()
    print("| cell | statements/op | `sched.run_queue` µs/op (share) | `commit.wal_flush` µs/op (share) | `app.lock_wait` µs/op (share) | submitted µs a statement | yielded: n/s, µs each | resumed: n/s, µs each | longest `foreground` poll since the start, ms |")
    print("|---|---|---|---|---|---|---|---|---|")
    for c in C:
        if "per" not in c:
            continue
        T, tps, lat = c["per"][None], c["tps"], c["lat"]["mean_us"]
        def per_op(ev):
            v = T[ev][1] / tps
            return f"{f0(v)} ({v / lat * 100:.0f} %)"
        sub = T["submitted"]; yl = T["yielded"]; rs = T["resumed"]
        print(f"| {c['tag']} | {c['statements']/tps:.1f} | {per_op('sched.run_queue')} | {per_op('commit.wal_flush')} | {per_op('app.lock_wait')} | "
              f"{sub[1]/max(sub[0],1):.1f} | {f0(yl[0])}, {yl[1]/max(yl[0],1):.1f} | {f0(rs[0])}, {rs[1]/max(rs[0],1):.1f} | {T['poll.foreground'][2]/1000:.1f} |")
    print()
    print("By core: a statement's submitted wait (µs), statements/s, busy in statement polls, sessions (min / mean / max over the samples), the placer's moves out:")
    print()
    print("| cell | core | submitted µs | statements/s | `poll.foreground` busy | sessions | moves out | `commit.wal_flush` ms/s | resumed µs each |")
    print("|---|---|---|---|---|---|---|---|---|")
    for c in C:
        if "per" not in c:
            continue
        for core, r in c["per"].items():
            if core is None:
                continue
            sub = r["submitted"]; rs = r["resumed"]
            print(f"| {c['tag']} | {core} | {sub[1]/max(sub[0],1):.1f} | {f0(r['statements'])} | {r['poll.foreground'][1]/1e4:.1f} % | "
                  f"{r['sessions'][0]} / {r['sessions'][1]:.1f} / {r['sessions'][2]} | {r['moves_out']} | {r['commit.wal_flush'][1]/1000:.0f} | {rs[1]/max(rs[0],1):.1f} |")
    print()
    print("Threads (schedstat over the window): by name, threads, on-CPU ms/s, OS run-queue wait ms/s; the busiest four threads' run delay:")
    print()
    print("| cell | threads | busiest four: on-CPU, run delay ms/s |")
    print("|---|---|---|")
    for c in C:
        if "threads" not in c:
            continue
        names = "; ".join(f"{n} x{g[0]}: {g[1]:.0f}, {g[2]:.1f}" for n, g in sorted(c["threads"].items(), key=lambda x: -x[1][1]))
        top = sorted((p for g in c["threads"].values() for p in g[3]), key=lambda p: -p[0])[:4]
        print(f"| {c['tag']} | {names} | " + ", ".join(f"{on:.0f}/{rq:.1f}" for on, rq in top) + " |")
    if out:
        json.dump(C, open(out, "w"), default=str, indent=1)


if __name__ == "__main__":
    main(sys.argv[1:])

#!/usr/bin/env python3
"""summ-aa.py <s1a-dir>: FN-S1a's tables from the close driver's JSONL
(shared-r*.jsonl, split-r*.jsonl, q7-*.jsonl). Reads; measures nothing."""
import glob, json, os, statistics as st, sys

d = sys.argv[1]
runs = []  # one dict a cell run
for path in sorted(glob.glob(os.path.join(d, "*.jsonl"))):
    name = os.path.basename(path)[:-6]
    arm, rnd = (name.rsplit("-r", 1) + ["1"])[:2] if name.startswith(("shared", "split")) else (name, "1")
    for line in open(path):
        r = json.loads(line)
        r["arm"], r["rnd"] = arm, int(rnd)
        runs.append(r)


def spread(xs):
    return (max(xs) - min(xs)) / st.mean(xs) * 100


def khz(r, key):
    v = [x for x in r["placement"][key].values() if x]
    return st.mean(v) / 1e6


cells = sorted({r["cell"] for r in runs}, key=lambda c: (int(c.rsplit("-c", 1)[1]), c))
arms = [a for a in ("shared", "split", "q7-1-a-cpu", "q7-4-a-cpu") if any(r["arm"] == a for r in runs)]
print("## spread: one binary, every run of a cell in an arm\n")
print("| cell | arm | runs | statements/s min / median / max | spread | p50 min / max | p50 spread | server CPU a statement min / max | client CPUs used | client share | server CPUs GHz, start / end (mean of means; lowest run) |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
for c in cells:
    for a in arms:
        rs = [r for r in runs if r["cell"] == c and r["arm"] == a]
        if not rs:
            continue
        t = [r["stmt_per_s"] for r in rs]
        p = [r["lat_us"]["50"] for r in rs]
        u = [r["cpu_us_per_stmt"] for r in rs]
        k0, k1 = [khz(r, "server_khz_start") for r in rs], [khz(r, "server_khz_end") for r in rs]
        print(f"| {c} | {a} | {len(rs)} | {min(t):,.0f} / {st.median(t):,.0f} / {max(t):,.0f} /s | {spread(t):.0f} % | "
              f"{min(p):.0f} / {max(p):.0f} µs | {spread(p):.0f} % | {min(u):.1f} / {max(u):.1f} µs | "
              f"{st.mean(r['placement']['client_cpus_used'] for r in rs):.2f} CPUs | "
              f"{st.mean(r['placement']['client_share'] for r in rs) * 100:.1f} % | "
              f"{st.mean(k0):.2f} / {st.mean(k1):.2f} GHz; {min(k0):.2f} / {min(k1):.2f} GHz |")

print("\n## A against A: B over A inside a round, the same binary\n")
print("| cell | arm | throughput B/A - 1, rounds 1, 2, 3 | largest | server CPU a statement B/A - 1 | largest | p50 B/A - 1 | largest |")
print("|---|---|---|---|---|---|---|---|")
for c in cells:
    for a in ("shared", "split"):
        row = {"stmt_per_s": [], "cpu_us_per_stmt": [], "p50": []}
        for rnd in (1, 2, 3):
            ab = {r["label"]: r for r in runs if r["cell"] == c and r["arm"] == a and r["rnd"] == rnd}
            if len(ab) == 2:
                row["stmt_per_s"].append(ab["B"]["stmt_per_s"] / ab["A"]["stmt_per_s"] - 1)
                row["cpu_us_per_stmt"].append(ab["B"]["cpu_us_per_stmt"] / ab["A"]["cpu_us_per_stmt"] - 1)
                row["p50"].append(ab["B"]["lat_us"]["50"] / ab["A"]["lat_us"]["50"] - 1)
        f = lambda xs: ", ".join(f"{x * 100:+.1f} %" for x in xs)
        m = lambda xs: f"{max(abs(x) for x in xs) * 100:.1f} %" if xs else "-"
        print(f"| {c} | {a} | {f(row['stmt_per_s'])} | {m(row['stmt_per_s'])} | {f(row['cpu_us_per_stmt'])} | "
              f"{m(row['cpu_us_per_stmt'])} | {f(row['p50'])} | {m(row['p50'])} |")

print("\n## percentiles: the median over an arm's runs of each percentile\n")
print("| cell | arm | p0 | p25 | p50 | p90 | p99 | mean |")
print("|---|---|---|---|---|---|---|---|")
for c in cells:
    for a in arms:
        rs = [r for r in runs if r["cell"] == c and r["arm"] == a]
        if rs:
            q = lambda k: st.median(r["lat_us"][k] for r in rs)
            print(f"| {c} | {a} | {q('0'):.0f} µs | {q('25'):.0f} µs | {q('50'):.0f} µs | {q('90'):.0f} µs | {q('99'):.0f} µs | "
                  f"{st.median(r['lat_mean_us'] for r in rs):.0f} µs |")

print("\n## FN-Q7's control: the rate against the driver's CPU\n")
print("| cell | driver's CPUs | clients a CPU | statements/s (A, B) | client CPUs used | client share | p50 |")
print("|---|---|---|---|---|---|---|")
for c in cells:
    for a, ncpu in (("split", 16), ("q7-1-a-cpu", 4), ("q7-4-a-cpu", 1)):
        rs = [r for r in runs if r["cell"] == c and r["arm"] == a and (a != "split" or r["rnd"] == 1)]
        if rs:
            print(f"| {c} | {ncpu} | {4 / ncpu:g} | {', '.join(f'{r['stmt_per_s']:,.0f}' for r in rs)} /s | "
                  f"{st.mean(r['placement']['client_cpus_used'] for r in rs):.2f} CPUs | "
                  f"{st.mean(r['placement']['client_share'] for r in rs) * 100:.0f} % | "
                  f"{st.mean(r['lat_us']['50'] for r in rs):.0f} µs |")

print("\n## Waits (last run): round 3, `ash_interval_ms = 100`\n")
print("| cell | arm | binary | statements/s | window | waits a statement, `sys.wait_stats` (top 4) | `sys.ash` samples (instants a core) | by state and event | late | `ash_busy` / `ash_dropped` |")
print("|---|---|---|---|---|---|---|---|---|---|")
for c in cells:
    for a in ("shared", "split"):
        for r in [r for r in runs if r["cell"] == c and r["arm"] == a and "ash" in r]:
            n = r["statements"]
            w = sorted(r["waits_us"].items(), key=lambda kv: -kv[1][1])[:4]
            ws = ", ".join(f"`{e}` {v[1] / n:.1f} µs" for e, v in w)
            A = r["ash"]
            tot = A["samples"] or 1
            g = {}
            for core, state, event, cls, cnt, late in A["groups"]:
                k = f"{state} `{event}`"
                g[k] = g.get(k, 0) + cnt
            gs = ", ".join(f"{k} {v * 100 / tot:.0f} %" for k, v in sorted(g.items(), key=lambda kv: -kv[1])[:4])
            late = sum(x[5] for x in A["groups"])
            inst = ", ".join(f"core {k}: {v}" for k, v in A["instants_by_core"].items())
            print(f"| {c} | {a} | {r['label']} | {r['stmt_per_s']:,.0f} /s | {r['window_s']:.1f} s | {ws} | {A['samples']} ({inst}) | {gs} | "
                  f"{late} | {A['meta'].get('ash_busy')} / {A['meta'].get('ash_dropped')} |")

print("\n## host\n")
la = [float(r["loadavg"]) for r in runs]
print(f"load average (1 min) a cell: {min(la):.2f} to {max(la):.2f}; governors read: "
      f"{sorted({g for r in runs for g in r['placement']['governor']})}; bad statements: {sum(r['bad'] for r in runs)}; runs: {len(runs)}")

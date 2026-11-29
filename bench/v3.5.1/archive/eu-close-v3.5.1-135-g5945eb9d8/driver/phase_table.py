"""Pooled client latency per s1 phase: windows 1 and 2 together (6 runs per arm for old and new)."""
import json, os, statistics as st, sys
R = sys.argv[1]
cores = sys.argv[2]  # c1 or c4
PH = ["read-bar-lookup", "read-join-point", "qps-bar-lookup-warm", "qps-point-join-warm", "qps-bar-lookup-cold", "qps-point-join-cold",
      "join-conn-1", "join-conn-2", "join-conn-4", "join-conn-8", "read-bar-range", "qps-bar-range-warm", "qps-bar-range-cold",
      "read-day-slice", "read-symbol-history", "qps-symbol-history-warm", "agg-global", "agg-by-symbol"]


def runs(arm):
    out = []
    for pre in ("s1", "bs1"):
        for k in (1, 2, 3):
            p = f"{R}/{pre}{cores}_{arm}_r{k}/out.json"
            if os.path.exists(p):
                out.append(json.load(open(p)))
    return out


def get(js, name, key):
    v = []
    for j in js:
        for x in j["phases"]:
            if x["name"] == name:
                v.append(x["latency"][key])
    return v


O, N = runs("old"), runs("new")
print(f"| phase | ops | p0 OLD / NEW | p25 OLD / NEW | p50 OLD [min-max] | p50 NEW [min-max] | p50 change | OLD p50 spread (floor) | p95 OLD / NEW | p99 OLD / NEW |")
print("|---|---|---|---|---|---|---|---|---|---|")
for ph in PH:
    o50, n50 = get(O, ph, "p50_us"), get(N, ph, "p50_us")
    if not o50:
        continue
    m = lambda js, key: st.median(get(js, ph, key))
    mo, mn = st.median(o50), st.median(n50)
    sp = (max(o50) - min(o50)) / mo * 100
    ops = int(get(O, ph, "ops")[0])
    print(f"| {ph} | {ops} | {m(O,'p0_us'):.1f} / {m(N,'p0_us'):.1f} | {m(O,'p25_us'):.1f} / {m(N,'p25_us'):.1f} | {mo:.1f} [{min(o50):.1f}-{max(o50):.1f}] | {mn:.1f} [{min(n50):.1f}-{max(n50):.1f}] | {(mn-mo)/mo*100:+.1f} % | {sp:.1f} % | {m(O,'p95_us'):.1f} / {m(N,'p95_us'):.1f} | {m(O,'p99_us'):.1f} / {m(N,'p99_us'):.1f} |")
print(f"\nruns per arm: OLD {len(O)}, NEW {len(N)}")

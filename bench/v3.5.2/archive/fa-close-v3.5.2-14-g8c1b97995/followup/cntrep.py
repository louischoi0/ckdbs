import json, statistics as st
P = {"A peer": "A-peer", "B core0": "B-zero", "B peer": "B-peer"}
D = {k: json.load(open(f"/tmp/fa/cnt-{v}.json")) for k, v in P.items()}


def deltas(r, a="m0", b="m1"):
    o = {}
    for k in r[b]:
        try:
            o[k] = (float(r[b][k]) - float(r[a][k])) / 200
        except (TypeError, ValueError):
            pass
    return o


def med(runs, a="m0", b="m1"):
    ds = [deltas(r, a, b) for r in runs if a in r and b in r]
    return {k: st.median(d[k] for d in ds) for k in ds[0]} if ds else {}


M = {k: med(v["runs"]) for k, v in D.items()}
C0 = med(D["B peer"]["runs"], "p0", "p1")
print("placement | cores | cpu us/stmt | wall ms/stmt | foreground polls/stmt")
for k, v in D.items():
    rs = v["runs"]
    print(k, [r["core"] for r in rs], [round(r["cpu_us_per_stmt"]) for r in rs], [round(r["wall_ms_per_stmt"], 3) for r in rs],
          [round(deltas(r)["sched.sched_foreground_polls"], 2) for r in rs])
print("\nfields differing B peer vs either other (>1% or >0.5 abs), per statement (median of 3 loops):")
print("field | A peer | B core0 | B peer | B peer, core 0 meta (parked session)")
for f in sorted(M["B peer"]):
    a, b, p = M["A peer"].get(f, 0), M["B core0"].get(f, 0), M["B peer"][f]

    def far(x):
        return abs(p - x) > 0.5 or (abs(p - x) > 0.01 * max(abs(p), abs(x)))
    if far(a) or far(b):
        print(f"{f} | {a:.3f} | {b:.3f} | {p:.3f} | {C0.get(f, float('nan')):.3f}")
print("\nunmoved in all:", sum(1 for f in M["B peer"] if all(abs(M[k].get(f, 0)) < 1e-9 for k in M)))
print("\ncore0 meta delta (B peer placement) nonzero:")
for f, v in sorted(C0.items()):
    if abs(v) > 1e-9:
        print(f, round(v, 3))

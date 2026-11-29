#!/usr/bin/env python3
import json, glob, os, statistics as st, sys
R = "/home/ukjin/bench-runs/el-close/runs"
rows = {}
for f in glob.glob(R + "/*/out.json"):
    o = json.load(open(f)); rows.setdefault((o["cell"], o["size"], o["arm"]), []).append(o)
def med(x): return st.median(x)
def spread(x): m = med(x); return (max(x) - min(x)) / m * 100 if m else 0
def f(x, p=2): return ("%." + str(p) + "f") % x
out = []
out.append("| cell | rows | arm | runs | stmt CPU/call us med [min-max] | spread | proc CPU/call us | qps med | p0 | p25 | p50 | p90 | p99 | max | checks |")
out.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
delta = []
for (c, s, a), L in sorted(rows.items(), key=lambda k: ("SUID".index(k[0][0]), k[0][1], k[0][2])):
    cp = [o["stmt_cpu_us_per_call"] for o in L]
    out.append("| %s | %d | %s | %d | %s [%s-%s] | %s %% | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
        c, s, a, len(L), f(med(cp), 3), f(min(cp), 3), f(max(cp), 3), f(spread(cp), 1),
        f(med([o["proc_cpu_us_per_call"] for o in L]), 2), f(med([o["qps"] for o in L]), 0),
        *[f(med([o[k] for o in L]), 1) for k in ("p0", "p25", "p50", "p90", "p99", "max")],
        "%d/%d ok" % (sum(o["check_ok"] for o in L), len(L))))
print("\n".join(out))
print()
print("| cell | rows | metric | A med | B med | B vs A | A spread | B spread | verdict | rounds B<A / n |")
print("|---|---|---|---|---|---|---|---|---|---|")
for (c, s) in sorted({(k[0], k[1]) for k in rows}, key=lambda k: ("SUID".index(k[0]), k[1])):
    A = sorted(rows[(c, s, "A")], key=lambda o: o["round"]); B = sorted(rows[(c, s, "B")], key=lambda o: o["round"])
    for m, key in (("stmt CPU us", "stmt_cpu_us_per_call"), ("proc CPU us", "proc_cpu_us_per_call"), ("p50 us", "p50"), ("p99 us", "p99"), ("qps", "qps")):
        a = [o[key] for o in A]; b = [o[key] for o in B]
        d = (med(b) / med(a) - 1) * 100
        fl = max(spread(a), spread(b))
        lo, hi = (min(a), max(a)), (min(b), max(b))
        overlap = not (hi[1] < lo[0] or lo[1] < hi[0])
        v = "inside floor" if abs(d) <= fl else "EXCEEDS floor" + ("" if not overlap else " (ranges overlap)")
        wins = sum(1 for x, y in zip(a, b) if y < x)
        out2 = "| %s | %s | %s | %s | %s | %+.1f %% | %.1f %% | %.1f %% | %s | %d/%d |" % (
            c, s if c != "D" else "21K->1K", m, f(med(a), 3), f(med(b), 3), d, spread(a), spread(b), v, wins, len(a))
        print(out2)
print()
print("waits (median per-call us, delta across measured phase, event: count/total_us per call), A then B")
for (c, s, a), L in sorted(rows.items(), key=lambda k: ("SUID".index(k[0][0]), k[0][1], k[0][2])):
    ev = {}
    for o in L:
        for k, (cn, tu) in o["waits_delta"].items():
            ev.setdefault(k, []).append((cn / o["n"], tu / o["n"]))
    top = sorted(ev.items(), key=lambda kv: -med([x[1] for x in kv[1]]))[:4]
    print(c, s, a, "; ".join("%s %.2f/call %.2f us/call" % (k, med([x[0] for x in v]), med([x[1] for x in v])) for k, v in top))

import json, glob, statistics as st
R = "/home/ukjin/bench-runs/el-close/runs"
rows = {}
for f in glob.glob(R + "/*/out.json"):
    o = json.load(open(f)); rows.setdefault((o["cell"], o["size"], o["arm"]), []).append(o)
K = lambda k: ("SUID".index(k[0]), k[1], k[2])
print("per run, round:stmtCPU/p50/p99/qps (* = disturbed: p99 >= 300 us)")
for k in sorted(rows, key=K):
    print(k[0], k[1], k[2], " ".join("r%d:%.2f/%.0f/%.0f/%.0f%s" % (o["round"], o["stmt_cpu_us_per_call"], o["p50"], o["p99"], o["qps"], "*" if o["p99"] >= 300 else "") for o in sorted(rows[k], key=lambda o: o["round"])))
print()
print("| cell | rows | arm | undisturbed runs | stmt CPU med [min-max] us | spread | p0 | p25 | p50 | p90 | p99 | max | qps med |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
und = {}
m = st.median
for k in sorted(rows, key=K):
    L = [o for o in rows[k] if o["p99"] < 300]; und[k] = L
    if not L: print("| %s | %s | %s | 0/6 | - |" % k); continue
    cp = [o["stmt_cpu_us_per_call"] for o in L]
    print("| %s | %s | %s | %d/6 | %.3f [%.3f-%.3f] | %.1f %% | %s | %.0f |" % (k[0], k[1], k[2], len(L), m(cp), min(cp), max(cp), (max(cp) - min(cp)) / m(cp) * 100,
          " | ".join("%.1f" % m([o[x] for o in L]) for x in ("p0", "p25", "p50", "p90", "p99", "max")), m([o["qps"] for o in L])))
print()
print("| cell | rows | metric | A | B | B vs A | floor (larger spread) | verdict |")
print("|---|---|---|---|---|---|---|---|")
sp = lambda x: (max(x) - min(x)) / st.median(x) * 100
for c, s in sorted({(k[0], k[1]) for k in rows}, key=lambda k: ("SUID".index(k[0]), k[1])):
    A, B = und[(c, s, "A")], und[(c, s, "B")]
    if not A or not B: continue
    for mm, key in (("stmt CPU us", "stmt_cpu_us_per_call"), ("p50 us", "p50"), ("p99 us", "p99")):
        a = [o[key] for o in A]; b = [o[key] for o in B]
        d = (m(b) / m(a) - 1) * 100; fl = max(sp(a), sp(b))
        print("| %s | %s | %s | %.3f (n=%d) | %.3f (n=%d) | %+.1f %% | %.1f %% | %s |" % (c, s, mm, m(a), len(a), m(b), len(b), d, fl, "inside floor" if abs(d) <= fl else "EXCEEDS"))

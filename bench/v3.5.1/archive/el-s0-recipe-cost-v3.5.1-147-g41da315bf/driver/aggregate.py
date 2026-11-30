#!/usr/bin/env python3
import json, glob, statistics as st, collections, sys
runs = sys.argv[1]
cells = ["A", "R16", "R64", "RN"]
D = collections.defaultdict(list)
for f in sorted(glob.glob(runs + "/*_r[0-9]*/out.json")):
    d = json.load(open(f)); D[d["cell"]].append(d)
def spread(xs):
    m = st.median(xs); return (max(xs) - min(xs)) / m * 100
out = []
P = out.append
P("### per round (client wall time of one call, us; cps = n/elapsed)")
P("| cell | round | cps | p0 | p25 | p50 | p90 | p99 | max | mean | server proc CPU us/call |")
P("|---|---|---|---|---|---|---|---|---|---|---|")
for c in cells:
    for d in D[c]:
        P("| %s | %d | %.0f | %.0f | %.0f | %.0f | %.0f | %.0f | %.0f | %.0f | %.1f |" % (c, d["round"], d["cps"], d["p0"], d["p25"], d["p50"], d["p90"], d["p99"], d["max"], d["mean"], d["server_cpu_us_per_call"]))
P("")
P("### median of rounds and run-to-run spread ((max-min)/median, %)")
P("| cell | rounds | cps med | cps spread | p0 med | p25 med | p50 med | p50 spread | p90 med | p99 med | p99 spread | max med | proc CPU/call med | CPU spread |")
P("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
M = {}
for c in cells:
    L = D[c]
    g = lambda k: [d[k] for d in L]
    M[c] = {k: st.median(g(k)) for k in ["cps", "p0", "p25", "p50", "p90", "p99", "max", "server_cpu_us_per_call", "mean"]}
    M[c]["sp"] = {k: spread(g(k)) for k in ["cps", "p50", "p99", "server_cpu_us_per_call"]}
    P("| %s | %d | %.0f | %.1f | %.0f | %.0f | %.0f | %.1f | %.0f | %.0f | %.0f | %.0f | %.1f | %.1f |" % (
        c, len(L), M[c]["cps"], M[c]["sp"]["cps"], M[c]["p0"], M[c]["p25"], M[c]["p50"], M[c]["sp"]["p50"], M[c]["p90"], M[c]["p99"], M[c]["sp"]["p99"], M[c]["max"], M[c]["server_cpu_us_per_call"], M[c]["sp"]["server_cpu_us_per_call"]))
P("")
P("### EL-Q2 (a): recipe vs plain, medians of rounds")
P("| cell | cps med | delta cps vs A | p50 med | delta p50 vs A (us) | larger of the two cells' p50 spread (us) | larger of the two cells' cps spread (cps) | beyond floor (p50, cps) |")
P("|---|---|---|---|---|---|---|---|")
for c in cells[1:]:
    dc = M[c]["cps"] - M["A"]["cps"]; dp = M[c]["p50"] - M["A"]["p50"]
    sp50 = max(M[c]["sp"]["p50"] * M[c]["p50"], M["A"]["sp"]["p50"] * M["A"]["p50"]) / 100
    scps = max(M[c]["sp"]["cps"] * M[c]["cps"], M["A"]["sp"]["cps"] * M["A"]["cps"]) / 100
    P("| %s | %.0f | %+.0f (%+.1f%%) | %.0f | %+.0f (%+.1f%%) | %.1f | %.0f | %s, %s |" % (c, M[c]["cps"], dc, dc / M["A"]["cps"] * 100, M[c]["p50"], dp, dp / M["A"]["p50"] * 100, sp50, scps, abs(dp) > sp50, abs(dc) > scps))
P("")
P("### wait_stats delta over the measured phase (core NULL = total row), per call: count/call, us/call; median of rounds")
evs = collections.OrderedDict()
for c in cells:
    for d in D[c]:
        for k in d["waits_delta"]: evs[k] = 1
P("| event | " + " | ".join(cells) + " |")
P("|---|" + "---|" * len(cells))
for e in evs:
    row = []
    for c in cells:
        cs = [d["waits_delta"].get(e, [0, 0])[0] / d["n"] for d in D[c]]
        us = [d["waits_delta"].get(e, [0, 0])[1] / d["n"] for d in D[c]]
        row.append("%.2f x, %.1f us" % (st.median(cs), st.median(us)))
    P("| %s | %s |" % (e, " | ".join(row)))
P("")
P("### engine statement CPU (sys.statement_stats cpu_us/calls, whole run incl. warmup), us per call, median of rounds")
shapes = collections.OrderedDict()
for c in cells:
    for d in D[c]:
        for calls, cpu, text in d["statement_stats"]:
            key = text.split("(")[0].split(" VALUES")[0].strip() if text.startswith("INSERT INTO tok") else text
            if text.startswith(("CREATE", "SELECT", "INSERT INTO acct")): continue
            shapes[key] = 1
P("| statement | " + " | ".join(cells) + " |")
P("|---|" + "---|" * len(cells))
for s in shapes:
    row = []
    for c in cells:
        xs = []
        for d in D[c]:
            for calls, cpu, text in d["statement_stats"]:
                key = text.split(" VALUES")[0].strip() if text.startswith("INSERT INTO tok") else text
                if key.startswith(s[:25]) and text == (text if True else 0) and key == s or text == s:
                    if int(calls) > 100: xs.append(int(cpu) / int(calls))
        row.append("%.2f" % st.median(xs) if xs else "-")
    P("| %s | %s |" % (s[:70], " | ".join(row)))
P("")
P("bal check: " + ", ".join("%s r%d %s" % (c, d["round"], "ok" if d["bal"] == d["bal_expected"] else "MISMATCH") for c in cells for d in D[c]))
print("\n".join(out))

# Aggregates out/cells.jsonl: per (mode, depth, backend) the three reps' rate
# range and median, and median-of-reps percentiles; H2 per depth: ring's
# lowest rate above threads' highest (outside the spread).
import json, sys, statistics as st
rows=[json.loads(l) for l in open(sys.argv[1])]
key=lambda r:(r["mode"],r["depth"],r["backend"])
g={}
for r in rows: g.setdefault(key(r),[]).append(r)
med=lambda xs:st.median(xs)
f=lambda x:f"{x:,.1f} µs"
print("| mode | qd | backend | reps | rate min-max | rate median | p0 | p25 | p50 | p90 | p99 | p99.9 | max | CPU a read | device reads / read |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for k in sorted(g, key=lambda k:(k[0],k[1],k[2]!="threads")):
    rs=g[k]; m=lambda c:med([r[c] for r in rs])
    rates=[r["rate"] for r in rs]
    dr=sum(r["dev_reads"] for r in rs)/max(1,sum(r["reads"] for r in rs))
    print(f"| {k[0]} | {k[1]} | {k[2]} | {len(rs)} runs | {min(rates):,.0f}-{max(rates):,.0f} reads/s | {med(rates):,.0f} reads/s | "+" | ".join(f(m(c)) for c in ["p0_us","p25_us","p50_us","p90_us","p99_us","p999_us","max_us"])+f" | {m('cpu_us_per_read'):.2f} µs | {dr:.3f} reads |")
print()
print("| mode | qd | threads rate max | ring rate min | ring / threads (medians) | outside the spread |")
print("|---|---|---|---|---|---|")
for mode in ["buffered","direct"]:
  for d in [1,4,8,16,32]:
    t=g.get((mode,d,"threads"),[]); r=g.get((mode,d,"ring"),[])
    if not t or not r: continue
    tm=max(x["rate"] for x in t); rm=min(x["rate"] for x in r)
    ratio=med([x["rate"] for x in r])/med([x["rate"] for x in t])
    out="ring above" if rm>tm else ("ring below" if max(x["rate"] for x in r)<min(x["rate"] for x in t) else "no")
    print(f"| {mode} | {d} | {tm:,.0f} reads/s | {rm:,.0f} reads/s | {ratio:.2f}x | {out} |")
print()
print("short reads:", sum(r["short"] for r in rows), "cells:", len(rows))

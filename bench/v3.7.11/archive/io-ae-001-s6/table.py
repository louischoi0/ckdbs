"""IO-AE-001-S6: each gate's figures as Markdown rows. table.py GATE.json ..."""
import json, statistics, sys, os
sys.path.insert(0, os.environ.get("TOOLS", "tools"))
import key_ab_001_close as close
for path in sys.argv[1:]:
    rows=[r for r in json.load(open(path)) if r["part"]=="oltpc" and not r["sampled"]]
    for c in dict.fromkeys(r["config"] for r in rows):
        mine=[r for r in rows if r["config"]==c]; base=[r for r in mine if r["arm"] in("A","A2")]
        arms=[a for a in("B","P","F") if any(r["arm"]==a for r in mine)]
        print(f"\n{os.path.basename(path)} {c}\n| figure | base (spread) | "+" | ".join(arms)+" |\n|"+"---|"*(len(arms)+2))
        m={"tps":lambda r:r["tps"]}
        for k in("new_order","payment","order_status","stock_level"):
            for p in("p50","p99"): m[f"{k} {p} µs"]=lambda r,k=k,p=p:r["lat"][k][p]
        m["server CPU µs a transaction (no bar)"]=lambda r:r["cpu_us_op"]
        for n,f in m.items():
            x=[f(r) for r in base]; med=statistics.median(x); up=n=="tps"; cells=[]
            for a in arms:
                y=[f(r) for r in mine if r["arm"]==a]; v=statistics.median(y); p=close.worse(x,y,up)
                red=(v<min(x) if up else v>max(x)) and p<0.05 and "no bar" not in n
                t=f"{v:,.0f} {100*(v/med-1):+.2f} %, p {p:.3f}"; cells.append(f"**{t}, red**" if red else t)
            print(f"| {n} | {med:,.0f} ({min(x):,.0f} to {max(x):,.0f}) | "+" | ".join(cells)+" |")

import re, sys, statistics as st
R = sys.argv[1]
pats = {"range BETWEEN 890 AND 1090": "s1_daily_bars WHERE id BETWEEN", "symbol_id = 1 scan": "s1_daily_stats WHERE symbol_id = 1"}
for cell in ("bs1c1", "bs1c4"):
    for name, p in pats.items():
        res = {}
        for a in ("old", "oldr", "new"):
            v = []
            for k in (1, 2, 3):
                c = s = 0
                for line in open(f"{R}/{cell}_{a}_r{k}/stats.txt").read().splitlines()[2:]:
                    q = line.split(None, 5)
                    if len(q) == 6 and q[0] == "SELECT" and p in re.sub(r"\s+", " ", q[5]) and q[3] != "NULL":
                        c += int(q[1]); s += int(q[3])
                v.append(s / c)
            res[a] = v
        m = {a: st.median(v) for a, v in res.items()}
        sp = lambda v: (max(v) - min(v)) / st.median(v) * 100
        print(f"| {name} | {cell} | " + " | ".join(f"{m[a]:.1f} [{min(res[a]):.1f}-{max(res[a]):.1f}]" for a in ("old", "oldr", "new")) +
              f" | {(m['new']/m['old']-1)*100:+.1f} % ({sp(res['old']):.1f} %) | {(m['new']/m['oldr']-1)*100:+.1f} % ({sp(res['oldr']):.1f} %) | {(m['oldr']/m['old']-1)*100:+.1f} % |")

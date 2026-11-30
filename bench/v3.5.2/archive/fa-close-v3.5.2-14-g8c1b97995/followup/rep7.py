import json, statistics as st
F = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/bench/v3.5.2/archive/fa-close-v3.5.2-14-g8c1b97995/followup/fa-close-c1-D3.json"
r = json.load(open(F))
by = {(x["round"], x["arm"]): x["cells"] for x in r}
rounds = sorted({x["round"] for x in r})
S = [("sel", "point SELECT (control)"), ("rng100", "range 100 rows"), ("rng2000", "range 2,000 rows"),
     ("rng50000", "range 50,000 rows"), ("walk", "full walk, 0 rows"), ("ins", "INSERT"), ("upd", "point UPDATE"),
     ("del", "point DELETE"), ("updlist", "64-key list UPDATE"), ("walkupd", "walked UPDATE, 0 rows")]
cpu = lambda k, a, s: by[(k, a)][s]["cpu_us_per_stmt"]
print("D/A per round:\n\n| round | " + " | ".join(s[0] for s in S) + " |\n|---|" + "---|" * len(S))
for k in rounds:
    print(f"| {k} | " + " | ".join(f"{cpu(k,'D',s[0])/cpu(k,'A',s[0]):.3f}" for s in S) + " |")
print("\nA2/A per round (same sitting):\n\n| round | " + " | ".join(s[0] for s in S) + " |\n|---|" + "---|" * len(S))
for k in rounds:
    print(f"| {k} | " + " | ".join(f"{cpu(k,'A2',s[0])/cpu(k,'A',s[0]):.3f}" for s in S) + " |")
print("\n| shape | A us median | D us median | D/A median (min..max) | D above A | A2/A median (min..max) | A2 above A | D/A2 median |\n|---|---|---|---|---|---|---|---|")
for sh, name in S:
    q = [cpu(k, "D", sh) / cpu(k, "A", sh) for k in rounds]
    c = [cpu(k, "A2", sh) / cpu(k, "A", sh) for k in rounds]
    d2 = [cpu(k, "D", sh) / cpu(k, "A2", sh) for k in rounds]
    A = st.median(cpu(k, "A", sh) for k in rounds); D = st.median(cpu(k, "D", sh) for k in rounds)
    print(f"| {name} | {A:.1f} | {D:.1f} | **{st.median(q):.3f}** ({min(q):.3f}..{max(q):.3f}) | {sum(1 for x in q if x>1)} of 7 | {st.median(c):.3f} ({min(c):.3f}..{max(c):.3f}) | {sum(1 for x in c if x>1)} of 7 | {st.median(d2):.3f} |")

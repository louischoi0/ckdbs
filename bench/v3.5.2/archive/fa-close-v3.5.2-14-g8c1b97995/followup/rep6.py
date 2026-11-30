import json, statistics as st
F = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/bench/v3.5.2/archive/fa-close-v3.5.2-14-g8c1b97995/followup/fa-close-c1-D.json"
r = json.load(open(F))
by = {(x["round"], x["arm"]): x for x in r}
rounds = sorted({x["round"] for x in r})
S = [("sel", "point SELECT (control)", "1.017 (1.001..1.030)"), ("rng100", "range 100 rows", "0.999 (0.967..1.033)"),
     ("rng2000", "range 2,000 rows", "0.998 (0.949..1.037)"), ("rng50000", "range 50,000 rows", "0.995 (0.925..1.038)"),
     ("walk", "full walk, 0 rows", "1.001 (0.984..1.008)"), ("ins", "INSERT", "1.027 (1.015..1.044)"),
     ("upd", "point UPDATE", "1.043 (1.025..1.051)"), ("del", "point DELETE", "1.028 (1.015..1.044)"),
     ("updlist", "64-key list UPDATE", "1.016 (0.998..1.043)"), ("walkupd", "walked UPDATE, 0 rows", "1.001 (0.988..1.011)")]
print("| round | " + " | ".join(s[0] for s in S) + " |")
print("|---|" + "---|" * len(S))
for k in rounds:
    print(f"| {k} | " + " | ".join(f"{by[(k,'D')]['cells'][s[0]]['cpu_us_per_stmt']/by[(k,'A')]['cells'][s[0]]['cpu_us_per_stmt']:.3f}" for s in S) + " |")
print("\n| shape | A us, median (min..max) | D us, median (min..max) | D/A median (min..max) | D above A | D/A statements/s median | A2/A, section 3 (min..max) |")
print("|---|---|---|---|---|---|---|")
for sh, name, ctl in S:
    A = [by[(k, "A")]["cells"][sh]["cpu_us_per_stmt"] for k in rounds]
    D = [by[(k, "D")]["cells"][sh]["cpu_us_per_stmt"] for k in rounds]
    q = [d / a for a, d in zip(A, D)]
    sp = st.median(by[(k, "D")]["cells"][sh]["stmts_per_s"] / by[(k, "A")]["cells"][sh]["stmts_per_s"] for k in rounds)
    f = lambda v: f"{st.median(v):.1f} ({min(v):.1f}..{max(v):.1f})"
    print(f"| {name} | {f(A)} | {f(D)} | **{st.median(q):.3f}** ({min(q):.3f}..{max(q):.3f}) | {sum(1 for x in q if x > 1)} of {len(q)} | {sp:.3f} | {ctl} |")

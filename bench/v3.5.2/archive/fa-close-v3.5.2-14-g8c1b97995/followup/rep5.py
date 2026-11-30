import json, statistics as st
D = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/bench/v3.5.2/archive/fa-close-v3.5.2-14-g8c1b97995/followup/fa-close-c1-cand.json"
r = json.load(open(D))
by = {(x["round"], x["arm"]): x["cells"] for x in r}
rounds = sorted({x["round"] for x in r})
for sh, name in (("sel", "point SELECT (control)"), ("rng2000", "range 2,000 rows"), ("rng50000", "range 50,000 rows")):
    print(f"\n{name}\n| round | A us | B us | C us | B/A | C/A | loads A/B/C |\n|---|---|---|---|---|---|---|")
    ba, ca = [], []
    for k in rounds:
        a, b, c = (by[(k, x)][sh]["cpu_us_per_stmt"] for x in "ABC")
        ba.append(b / a); ca.append(c / a)
        print(f"| {k} | {a:.1f} | {b:.1f} | {c:.1f} | {b/a:.3f} | {c/a:.3f} |")
    A = [by[(k, "A")][sh]["cpu_us_per_stmt"] for k in rounds]
    B = [by[(k, "B")][sh]["cpu_us_per_stmt"] for k in rounds]
    C = [by[(k, "C")][sh]["cpu_us_per_stmt"] for k in rounds]
    print(f"| median | {st.median(A):.1f} | {st.median(B):.1f} | {st.median(C):.1f} | {st.median(ba):.3f} | {st.median(ca):.3f} |")
    print(f"| min..max | {min(A):.1f}..{max(A):.1f} | {min(B):.1f}..{max(B):.1f} | {min(C):.1f}..{max(C):.1f} | {min(ba):.3f}..{max(ba):.3f} | {min(ca):.3f}..{max(ca):.3f} |")
    sp = lambda sh2, k, x: by[(k, x)][sh]["stmts_per_s"]
    print("stmts/s median A/B/C:", [round(st.median(sp(sh, k, x) for k in rounds), 1) for x in "ABC"])

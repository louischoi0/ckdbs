import json, statistics as st
F = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/bench/v3.5.2/archive/fa-close-v3.5.2-14-g8c1b97995/followup/fa-close-c1-E.json"
r = json.load(open(F))
by = {(x["round"], x["arm"]): x["cells"] for x in r}
rounds = sorted({x["round"] for x in r})
n = len(rounds)
S = [("sel", "point SELECT (control)"), ("ins", "INSERT"), ("upd", "point UPDATE"), ("del", "point DELETE"),
     ("updlist", "64-key list UPDATE"), ("walkupd", "walked UPDATE, 0 rows"), ("rng2000", "range 2,000 rows")]
cpu = lambda k, a, s: by[(k, a)][s]["cpu_us_per_stmt"]
print("| shape | A us (min..max) | A2 us | D us | E us | A2/A med (min..max) [above] | D/A | E/A | D/A2 med | E/A2 med (min..max) [above A2] |")
print("|---|---|---|---|---|---|---|---|---|---|")
for sh, name in S:
    def q(a, b):
        return [cpu(k, a, sh) / cpu(k, b, sh) for k in rounds]
    def f(v):
        return f"{st.median(v):.3f} ({min(v):.3f}..{max(v):.3f}) [{sum(1 for x in v if x > 1)}/{n}]"
    m = lambda a: f"{st.median(cpu(k, a, sh) for k in rounds):.1f}"
    A = [cpu(k, "A", sh) for k in rounds]
    print(f"| {name} | {m('A')} ({min(A):.1f}..{max(A):.1f}) | {m('A2')} | {m('D')} | {m('E')} | {f(q('A2','A'))} | {f(q('D','A'))} | {f(q('E','A'))} | {st.median(q('D','A2')):.3f} | {f(q('E','A2'))} |")
print("\nper-round ratios, INSERT and point UPDATE:\n\n| round | order | ins A2/A | ins D/A | ins E/A | upd A2/A | upd D/A | upd E/A |\n|---|---|---|---|---|---|---|---|")
for k in rounds:
    print(f"| {k} | rotated | " + " | ".join(f"{cpu(k,a,s)/cpu(k,'A',s):.3f}" for s in ("ins", "upd") for a in ("A2", "D", "E")) + " |")

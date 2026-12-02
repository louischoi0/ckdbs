#!/usr/bin/env python3
"""GF-S1: the order's header line on marks and the mark column of GF-Q2's and GF-Q6's rows."""
p = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf/instructions/v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md"
s = open(p).read()
a = "figure is GE's, quoted with its file. **No item of §5 but GF-Q0 carries a\nmark** (§5a)."
assert s.count(a) == 1
s = s.replace(a, "figure is GE's, quoted with its file. **No item of §5 but GF-Q0, GF-Q2\nand GF-Q6 carries a mark**, each CLA's proposal under auto gate (§5a).")
out, n = [], 0
for line in s.split("\n"):
    if (line.startswith("| GF-Q2 |") or line.startswith("| GF-Q6 |")) and line.endswith("| - |"):
        line = line[: -len("| - |")] + "| (a), under auto gate, at GF-S1; §5a |"
        n += 1
    out.append(line)
assert n == 2, n
open(p, "w").write("\n".join(out))
print("ok")

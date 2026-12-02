#!/usr/bin/env python3
"""GF-S1: the order after the stage's review - section 5a's block rewritten, the marks of GF-Q2
and GF-Q6 said as what they are, GF-S2's row, the Status line, and the Stage log entry appended
from s1_stagelog.md."""
R = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf/instructions/"
p = R + "v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md"
s = open(p).read()


def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:60])
    s = s.replace(a, b)


rep("""in workflow mode under auto gate, GF-Q0 in §5a; **H1 refuted, P not
built, and the plan re-formed in §5a's "Recorded at GF-S1"**). What
follows is the order as written.""",
    """in workflow mode under auto gate, GF-Q0 in §5a; **H1 not determined, P
not built, and the plan re-formed in §5a's "Recorded at GF-S1"**). What
follows is the order as written.""")
rep("figure is GE's, quoted with its file. **No item of §5 but GF-Q0, GF-Q2\nand GF-Q6 carries a mark**, each CLA's proposal under auto gate (§5a).",
    "figure is GE's, quoted with its file. **No item of §5 but GF-Q0 carries a\nmark**; GF-Q2's and GF-Q6's conditions were read at GF-S1 and did not\nhold (§5a).")
out, n = [], 0
for line in s.split("\n"):
    if line.startswith("| GF-Q2 |") and line.endswith("| (a), under auto gate, at GF-S1; §5a |"):
        line = line[: -len("| (a), under auto gate, at GF-S1; §5a |")] + "| no mark: H1 was not shown to stand at GF-S1, and nothing of FA-S4 is changed; §5a |"
        n += 1
    elif line.startswith("| GF-Q6 |") and line.endswith("| (a), under auto gate, at GF-S1; §5a |"):
        line = line[: -len("| (a), under auto gate, at GF-S1; §5a |")] + "| no mark: P did not clear the bar at GF-S1, and is not built; §5a |"
        n += 1
    elif line.startswith("| **GF-S2** |") and line.endswith("| documents only; **the operator's own marks**; a stop |"):
        line = line[: -len("| documents only; **the operator's own marks**; a stop |")] + "| documents, **and since GF-S1 one measurement, the one-core cause (§5a, H1b)**; **the operator's own marks**; a stop |"
        n += 1
    out.append(line)
assert n == 3, n
s = "\n".join(out)
i, j = s.index("Recorded at GF-S1 (2026-12-03), each **CLA's proposal"), s.index("## 6. Stages")
s = s[:i] + open("/home/ukjin/bench-runs/gf/s1/s1_marks.md").read().rstrip("\n") + "\n\n" + s[j:]
assert "### GF-S1 landed" not in s
s = s.rstrip("\n") + "\n\n" + open("/home/ukjin/bench-runs/gf/s1/s1_stagelog.md").read().rstrip("\n") + "\n"
open(p, "w").write(s)

p = R + "v3.2.0/index.md"
s = open(p).read()
i = s.index("**GF-S1 landed 2026-12-03** ")
j = s.index("Takes up what GE-S3 left", i)
s = s[:i] + ("**GF-S1 landed 2026-12-03** "
    "(`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`; one pass, 18 cells of 22, the "
    "device probed before each group and not before every cell): the paced build took nothing off the two spans in "
    "four cells and is not built; H1 is not determined by the rules written before the pass, the arm's one-core cell "
    "showing its whole signature with 26 of 38,505 syncs inline; at 4 and 8 cores the arm's rate stayed inside the A/A "
    "spread while it waited out 531 to 2,191 µs of flushes a commit (KG-511); H2 and H3 not determined. The plan is "
    "re-formed in the order's §5a (GF-S2 gains the one-core cause's measurement, H1b; CLA recommends GF-Q7 (b)). "
    "KG-512 entered. ") + s[j:]
b = "No GF-Q item but GF-Q0, GF-Q2 and GF-Q6 is marked, each CLA's proposal under auto gate. |"
assert s.count(b) == 1
s = s.replace(b, "No GF-Q item but GF-Q0 is marked. |")
open(p, "w").write(s)
print("ok")

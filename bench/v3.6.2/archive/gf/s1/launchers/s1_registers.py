#!/usr/bin/env python3
"""GF-S1: the milestone's rows in instructions/milestones.md and instructions/v3.2.0/index.md."""
R = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf/instructions/"
p = R + "milestones.md"
s = open(p).read()
a = "| GF | open | 2026-12-02 | 2026-12-02 | 2026-12-02 |"
assert s.count(a) == 1
s = s.replace(a, "| GF | open | 2026-12-03 | 2026-12-02 | 2026-12-02 |")
open(p, "w").write(s)
p = R + "v3.2.0/index.md"
s = open(p).read()
a = "GF-S1 waits for GE on `dev`. Takes up what GE-S3 left"
assert s.count(a) == 1
s = s.replace(a, "**GF-S1 landed 2026-12-03** "
    "(`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`; one pass, 18 cells of 22, the "
    "device probed before each group and not before every cell, so the 4-core A/A spread is 91 % of the rate): "
    "**H1 refuted** - the arm's one-core rate fell 17 to 29 % against A's two runs with 26 of 38,505 syncs inline, and "
    "the same with FA-S4's call left out, so the cause is not the inline sync and is not found; **the paced build "
    "(`fdatasync` after each 1 MiB) took nothing off the two spans in four cells** (3.9 % and 5.3 % at 4 and 8 cores) "
    "and is not built (GF-Q6 (a), CLA's proposal under auto gate); the arm's fall of the spans (64 to 79 % under each "
    "group's lowest A) came at 4 and 8 cores with 531 to 2,191 µs of flushes waited out a commit (KG-511), server CPU "
    "an operation at 2.3 to 4.3 times and no rate above A's; H2 and H3 not determined (`relaxed` cut, the spread). "
    "The plan is re-formed (the order's §5a): GF-S2 keeps its proof and gains the one-core cause's measurement, R is "
    "not proposed for building while that cause is not found, and CLA recommends GF-Q7 (b). KG-512 entered (GF-S0's "
    "used log directory). Takes up what GE-S3 left")
b = "No GF-Q item but GF-Q0 is marked. |"
assert s.count(b) == 1
s = s.replace(b, "No GF-Q item but GF-Q0, GF-Q2 and GF-Q6 is marked, each CLA's proposal under auto gate. |")
open(p, "w").write(s)
print("ok")

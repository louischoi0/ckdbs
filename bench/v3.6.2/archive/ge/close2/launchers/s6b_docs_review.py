#!/usr/bin/env python3
"""GE-S6's second pass: the review's findings applied to known-gaps.md, the order and the results
template. Each file is read whole, changed in memory, and written only if every anchor matched once."""
import sys

ROOT = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge/"


def patch(path, pairs):
    text = open(ROOT + path).read()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"{path}: anchor matches {text.count(old)} times: {old[:80]!r}")
        text = text.replace(old, new)
    open(ROOT + path, "w").write(text)
    print(f"{path}: {len(pairs)} change(s)")


patch("bench/v3.6.2/archive/ge/close2/results.tmpl.md", [
    ("and\n  on its 11 cells of slow writes less the largest nothing under 14.3 µs;",
     "and with\n  both of its cuts (11 cells) nothing under 14.3 µs;"),
])

patch("docs/inflight/known-gaps.md", [
    ("  it read 33,806 to 45,408 before 12 cells whose log writes took 4 to\n  24 µs on the mean (1 µs in the other 4, and three hours earlier), and\n",
     "  it read 33,780 to 45,408 before 12 cells whose log writes took 4 to\n  24 µs on the mean (1 µs in the other 4; 1 µs, 3 in one cell, in the\n  first A/B 1.5 hours earlier), and\n"),
    ("- **KG-511. A thread that meets another's log write in flight spins until\n  it ends, and where the log's writes are slow that is up to as much\n  server CPU again as the statement's own.**\n",
     "- **KG-511. A thread that meets another's log write in flight spins until\n  it ends, and in cells with slow log writes server CPU an operation\n  tracked that wait at 0.88 µs a µs, up to 691 µs against 354.**\n"),
    ("376 µs and the CPU 386 to 691 µs. Not seen at one core (0.0 µs in every\n  one-core cell).",
     "376 µs and the CPU 386 to 691 µs. Not seen at one core (0.0 µs in both\n  one-core cells, and in the first A/B's four)."),
    ("  the rule written before it ran reads no regression - the closing server\n  less the opening one is -0.7 µs an operation on the mean, above it in 4\n  pairs of 8 - and its paired 95 % interval is -16.5 to +16.2 %, which\n  cannot see 3 %:",
     "  the rule written before it ran did not fire - the closing server less\n  the opening one is -0.7 µs an operation on the mean, above it in 4\n  pairs of 8 - and its paired 95 % interval is -16.5 to +16.2 %, which\n  cannot see 3 %, so the first A/B's cost is not cleared by it:"),
    ("  95 % interval -18.6 to +4.7 µs (-5.3 to +1.3 %); the +11.3 µs the first\n  A/B's three clean pairs read lies outside it. One core: one pair,\n  -0.2 %.",
     "  95 % interval -18.6 to +4.7 µs (-5.3 to +1.3 %); the +11.3 µs the first\n  A/B's three clean pairs read lies outside it, and inside (-21.8 to\n  +14.3) once the cell of the largest wait-out and the four clean cells\n"
     "  are left out. Both of the run's 75 s waits at a slow probe fell before\n  a cell of the closing server. One core: one pair, -0.2 %."),
])

O = "instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md"
patch(O, [
    ("- **The gate is read as: no regression is measured, and GE closes\n  narrow.** H9 is not refuted in any clause (d's mean -0.7 µs; B' above A\n  in 4 pairs of 8). **Its reading has no power**: the interval is -16.5\n  to +16.2 %, and clause (ii) keeps 2 pairs of 8.",
     "- **The gate is read as: no regression is measured, and GE closes\n  narrow - a rule that did not fire, not a clearance of the first A/B's\n  cost.** H9 is not refuted in any clause (d's mean -0.7 µs; B' above A\n"
     "  in 4 pairs of 8). **Its reading has no power at 3 %**: the interval is\n  -16.5 to +16.2 %, and clause (ii) keeps 2 pairs of 8, one of them\n  (pair 7) with B' on a device left idle 75 s and A not."),
    ("  +4.7 µs, and the +11.3 µs the first A/B's clean pairs read lies outside\n  it. **Passed over**:",
     "  +4.7 µs, and the +11.3 µs the first A/B's clean pairs read lies outside\n  it; with the cell of the largest wait-out and the four clean cells left\n"
     "  out the interval is -21.8 to +14.3 µs and holds it. **Whether a close\n  on a rule with no power at 3 % is what (a) meant is the operator's to\n  say; the close is written so that it can be re-opened on KG-510\n  alone.** **Passed over**:"),
    ("  device - H9 did not fire, the budget the word gave is spent to within\n  3 minutes, and the model's interval excludes the cost the stage stopped\n  on;",
     "  device - H9 did not fire, the milestone's budget is spent to within\n  3 minutes (the stage's to within 7), and the model's interval over all\n  16 cells excludes the cost the stage stopped on;"),
    ("  cost a 75 s wait, and the second 1-core pair was not begun. No arm of\n",
     "  cost a 75 s wait, and the second 1-core pair was not begun. **Both\n  waits fell before a B' cell** (`b5`, `b7`), after an A cell on a slow\n  device, so pairs 5 and 7 are not pairs of like cells. No arm of\n"),
    ("- **The time**: 1,903 s in this pass (the builds 226 s, the suite 277 s,\n  the A/B 1,400 s); the stage at 47.6 of the 55 minutes the word gives\n  it, the milestone at about 107 of 110 (110 with GE-S3's idle 166 s).\n",
     ""),
    ("- [measured] **12 of the 16 cells at 4 cores spun 47 to 376 µs a commit\n  waiting flushes out, and that is their CPU**: server CPU an operation\n  is 353.6 µs + 0.88 x the flush wait-out a commit, one line through both\n  binaries' cells (99.0 % of the variance; residuals of 10.8 µs). A\n  device write of the log took 4 to 24 µs on the mean in those cells and\n  1 µs in the other four and in the first A/B; the cause is not\n  determined.",
     "- [measured] **12 of the 16 cells at 4 cores spun 47 to 376 µs a commit\n  waiting flushes out, and their CPU tracks it** (a model written after\n  the cells were read): server CPU an operation is 353.6 µs + 0.88 x the\n"
     "  flush wait-out a commit, one line through both binaries' cells (99.0 %\n  of the variance; residuals of 10.8 µs). A device write of the log took\n  4 to 24 µs on the mean in those cells and 1 µs in the other four (1 µs,\n"
     "  3 in one cell, in the first A/B's ten at 4 cores); the cause is not\n  determined."),
    ("  -18.6 to +4.7 µs** (-5.3 to +1.3 %). The +11.3 µs the first A/B's\n  three clean pairs read for `3ddad5856` lies outside it.\n",
     "  -18.6 to +4.7 µs** (-5.3 to +1.3 %). The +11.3 µs the first A/B's\n  three clean pairs read for `3ddad5856` lies outside it; the term is\n  -10.1 to -4.8 µs with any one cell left out, and its interval is -21.8\n"
     "  to +14.3 µs, holding +11.3, with the cell of the largest wait-out and\n  the four clean cells left out.\n"
     "- [measured] **Both 75 s waits at a slow probe fell before a B' cell**\n  (`b5`, `b7`): pairs 5 and 7 set B' on a rested device against A on a\n  slow one.\n"),
    ("  no cell of `3ddad5856` ran beside the others, and the comparison with\n  the first A/B is across three hours and two device states; a cost\n  under 4.7 µs.",
     "  no cell of `3ddad5856` ran beside the others, and the comparison with\n  the first A/B is across 1.5 hours and two device states; a cost\n  under 4.7 µs; anything in the regime the first A/B read its cost in\n  (log writes of 1 µs) beyond 4 cells."),
    ("commit): the two A/Bs above are it. Stated once: at 4 cores the closing\nserver is not shown to cost a statement more than the opening one, a cost\nunder 4.7 µs an operation (1.3 %) is not excluded by the model and\nnothing under 16 % by the pairs alone;",
     "commit): the two A/Bs above are it. Stated once: at 4 cores the closing\nserver is not shown to cost a statement more than the opening one and\nthe first A/B's cost is not cleared - a cost under 4.7 µs an operation\n"
     "(1.3 %) is not excluded by the model (post hoc) and nothing under 16 %\nby the pairs alone;"),
])

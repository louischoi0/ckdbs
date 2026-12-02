#!/usr/bin/env python3
"""GE-S6's second pass: the review's findings applied to the second A/B's results template. The file is
read whole, changed in memory, and written only if every anchor matched exactly once."""
import sys

P = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge/bench/v3.6.2/archive/ge/close2/results.tmpl.md"
text = open(P).read()
pairs = [
    (text.split("\n", 1)[0],
     "# GE close measurement, second A/B: the closing server (`high_lsn_` moved) against the opening commit - H9 not "
     "refuted at 4 cores, at a resolution of 16 %; with the cells' flush wait-out in a post-hoc model, -7.0 µs an "
     "operation (-18.6 to +4.7)"),
    ("1. **H9, the rule written before any cell ran, is not refuted: no\n   regression is measured at 4 cores.** None of its three clauses is met.\n",
     "1. **H9, the rule written before any cell ran, is not refuted: no\n   regression is measured at 4 cores.** None of its three clauses is met.\n"
     "   **This is a rule that did not fire, not a clearance of the cost the\n   first A/B read.**\n"),
    ("   (-5.3 to +1.3 %). The +11.3 µs the first A/B's clean pairs read for\n   `3ddad5856` lies outside it. This reading is post hoc and rules\n   nothing.\n",
     "   (-5.3 to +1.3 %). The +11.3 µs the first A/B's clean pairs read for\n   `3ddad5856` lies outside it, and outside the interval with the cell\n"
     "   of the largest wait-out left out (to +7.2) or over the 12 spun cells\n   alone (to +8.9); with both cuts it is inside (-21.8 to +14.3). This\n"
     "   reading is post hoc and rules nothing.\n"),
    ("6. **One core: one pair, -0.2 %; the second pair was cut by the cap.**\n",
     "6. **One core: one pair, -0.2 %; the second pair was cut by the cap.**\n"
     "7. **Both of the launcher's 75 s waits fell before a B' cell** (`b5`,\n   `b7`), each after an A cell on a slow device: pairs 5 and 7 set B' on\n"
     "   a rested device against A on a slow one, and pair 7 is one of the two\n   pairs H9's clause (ii) keeps.\n"),
    ("the first A/B; 6.7 and 5.6 before `c4-t32-a6` and `c4-t32-a7`, what\n  else ran then not read) and 6.9 of its 8.0 GiB of swap were in use at\n  23:22 (KST), read once.",
     "the first A/B; 6.7 and 5.6 before `c4-t32-a6` and `c4-t32-a7`, what\n  else ran then not read) and 6.9 of its 8.0 GiB of swap were in use at\n  23:22 (KST), read once from `top` and not archived."),
    ("  ran**; the second 1-core pair was cut at the cap.\n",
     "  ran**; the second 1-core pair was cut at the cap. The cap (1,345 s)\n  bounds when a pair may begin, not when the run ends: the run ended at\n"
     "  1,400 s. The launcher's `CUT` line says \"its second cell could not\n  begin\"; neither cell of that pair began.\n"),
    ("  the wait. The other probes read 33,780 to 45,408. The watchdog wrote a\n  line each minute and no `ORPHAN` (`watchdog`).\n",
     "  the wait. The other probes read 33,780 to 45,408. **Both waits fell\n  before a B' cell**, so `b5` and `b7` ran on a device left idle 75 s and\n"
     "  the A cells before them (`a5`, `a7`) did not. The watchdog wrote a\n  line each minute and no `ORPHAN` (`watchdog`).\n"),
    ("**H9 is not refuted, and the eight pairs could not have refuted it for a\ncost of 3 %.**",
     "**H9 is not refuted, and the eight pairs could not have refuted it for a\ncost of 3 %: the rule did not fire and had no power there.**"),
    ("  time. The first A/B could only estimate that the time is CPU; here it\n  is measured: 0.88 µs of server CPU an operation for each µs waited out\n  a commit, the same line through both binaries' cells, residuals of\n  10.8 µs.\n",
     "  time. The first A/B could only estimate that the time is CPU; here the\n  cells' CPU tracks it (the model, post hoc): 0.88 µs of server CPU an\n"
     "  operation for each µs waited out a commit, the same line through both\n  binaries' cells (no slope of its own for B': -0.006, -0.121 to\n  +0.109), residuals of 10.8 µs.\n"),
    ("24 µs on the mean in the 12 cells and 1 µs in the 4 clean ones (and in\n  the first A/B).",
     "24 µs on the mean in the 12 cells and 1 µs in the 4 clean ones (1 µs,\n  3 in one cell, in the first A/B's ten at 4 cores)."),
    ("syncer's probe did not see it: it read 33,806 to 45,408 before those 12\n  cells.",
     "syncer's probe did not see it: it read 33,780 to 45,408 before those 12\n  cells."),
    ("- **B' against A at one wait-out is -7.0 µs, 95 % interval -18.6 to\n  +4.7 µs.** The first A/B's three clean pairs read `3ddad5856` at\n  +11.3 µs (+3.2 %) over A.\n",
     "- **B' against A at one wait-out is -7.0 µs, 95 % interval -18.6 to\n  +4.7 µs.** The first A/B's three clean pairs read `3ddad5856` at\n  +11.3 µs (+3.2 %) over A. **The term rests on the 12 spun cells**: it\n"
     "  is -10.1 to -4.8 µs with any one cell left out, and with the cell of\n  the largest wait-out and the four clean cells both left out its\n"
     "  interval is -21.8 to +14.3 µs, which holds +11.3. The regime the\n  first A/B read its cost in - log writes of 1 µs - is 4 cells here.\n"),
    ("The same shape three hours earlier, the first A/B of this stage",
     "The same shape 1.5 hours earlier, the first A/B of this stage"),
    ("higher than three hours earlier in the 12 cells that spun on wait-outs,\nand within the earlier ranges in the 4 that did not (3,323 to 3,788 tps\nbut for `c4-t32-a7`; 342 to 365 µs).",
     "higher than 1.5 hours earlier in the 12 cells that spun on wait-outs. In\nthe 4 that did not: 3,323 to 3,788 tps but for `c4-t32-a7`, inside the\n"
     "earlier range; 342 to 365 µs, two cells (342 and 345) under the earlier\nlowest of 346."),
    ("comparison with the first A/B is across three hours and two device\n  states.",
     "comparison with the first A/B is across 1.5 hours and two device\n  states."),
    ("- **That B' costs nothing.** By the model a cost under 4.7 µs (1.3 %) is\n  not excluded; by H9's own interval nothing under 16 % is.\n",
     "- **That B' costs nothing, or that the first A/B's cost is cleared.** By\n  the model (post hoc) a cost under 4.7 µs (1.3 %) is not excluded, and\n"
     "  on its 11 cells of slow writes less the largest nothing under 14.3 µs;\n  by H9's own interval nothing under 16 % is.\n"),
    ("flight yields in a loop until it ends, and each µs of that is 0.88 µs of\n  server CPU.",
     "flight yields in a loop until it ends, and the cells' server CPU rises\n  0.88 µs for each µs of it (the model, post hoc)."),
]
for old, new in pairs:
    if text.count(old) != 1:
        sys.exit(f"anchor matches {text.count(old)} times: {old[:80]!r}")
    text = text.replace(old, new)
open(P, "w").write(text)
print(f"{len(pairs)} changes")

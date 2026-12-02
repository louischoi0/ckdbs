#!/usr/bin/env python3
"""GE-S6: the second review pass applied, and the Review paragraph set. Reads before it writes."""
R = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge/"


def patch(path, pairs):
    s = open(R + path).read()
    for a, b in pairs:
        assert s.count(a) == 1, (path, s.count(a), a[:70])
        s = s.replace(a, b)
    open(R + path, "w").write(s)


patch("bench/v3.6.2/archive/ge/close/results.tmpl.md", [
    ("after six of the eight plain 4-core runs' question had been seen", "after six of the ten 4-core cells had run, four plain and two under\n  `perf`"),
    ("""It falls through the grid's pass (70,392 to 35,377) and
does not through the added ones (54,283 and 45,734; 42,815, 43,436,
61,230 and 35,000):""", """It falls through the grid's pass (70,392 to 35,377) and through the
profiled pair (54,283 and 45,734), and not steadily through the last pass
(42,815, 43,436, 61,230 and 35,000):"""),
    ("`yield` loop behind a 262 ms device write, 29 µs of CPU a commit)", "`yield` loop behind a 262 ms device write, 29 µs a commit in the loop)"),
    ("of magnitude under the 10 µs the pairs read, so it is a candidate and", "of magnitude under what the pairs read (5.5 µs on the four plain\n  pairs' mean, 11 µs with `a4`'s pair left out), so it is a candidate and"),
    ("histogram buckets, written by almost no event.", "histogram buckets, written by almost no event, and the sync ring's own\n  `slots_` pointer, written once."),
])
patch("docs/inflight/known-gaps.md", [
    ("cell whose flushes were waited out for 28.7 µs of CPU a commit (0.7 to", "cell whose flushes were waited out for 28.7 µs a commit in a `yield`\n  loop (0.7 to"),
    ("""them in a mode of about 10 ms that is the device's own, and what brings
  that mode on is not established.**""", """them in a mode of about 10 ms, and what brings that mode on is not
  established.**"""),
])
patch("instructions/v3.2.0/known-gaps-coverage.md", [
    ("most of them in a mode of about 10 ms that is the device's own, and what brings that mode on is not established |",
     "most of them in a mode of about 10 ms, and what brings that mode on is not established |"),
])
patch("bench/v3.6.2/archive/ge/close/pairs.py", [
    ("""plain pairs of four, a measured regression; if B is at or under A in either, the grid's difference
is not shown to be the binary's and the close reads "not resolved inside the spread of A's own
runs".""", """plain pairs of four; if B is at or under A in either, the grid's difference is not shown to be the
binary's. H8 is the rule written for the gate; H8a adds to its reading and does not replace it.

After the four plain pairs: the paired 95 % interval of B less A, and the same pairs with a4's left
out - a4 is the one cell with a flush wait-out of 28.7 µs a commit, a figure of gcsumm.py's table
that this script quotes and does not compute."""),
])
review = """**Review** (`critics-developer`, two passes over the uncommitted tree
against `15ae5e41e`; `summ.sh` and `results.py` re-run, `summary.md` and
the results file rebuilt byte for byte on the second): **the first pass
found the session's reading of the gate an understatement, and the stage
was changed from a narrow close to a stop on it** (§5a). No script bug
that changes a figure. **Applied, first pass**: the gate's wording (H8
named as the rule written for the gate and as refuted, the paired
interval given, the added pairs disclosed as added); the cell `a4`'s
flush wait-outs and the device's state as a covariate; "Counted from the
source" recounted (an acquire load, the store to `high_lsn_`, the second
record beside a data-file sync) and the layout candidate set out with its
offsets and its estimate; `perfdiff.py`'s tie order (its table was not
reproducible), its rows for symbols under the listing's limit in one
cell, and the commit's park in its filter; KG-498's factor (4.3 to 13.6,
not 19), KG-507's lead (1.9 to 2.9 % is every sync of 8.2 ms and over)
and its two figures set the wrong way round, KG-506's "five ways"; "one
core pays nothing" for "shows no cost, under about 1 % not excluded";
that the two added launchers ran with no watchdog and no wait, in the
Stamp, KG-509 and §5a; KG-498's register lead in full; the marks listed a
third time in this entry cut; `pairs.py`'s repeated table and
`perfdiff.py`'s unused read. **Applied, second pass**: the wait-out
worded as time in a `yield` loop, its being CPU kept as the estimate it
is; "the device's own" out of KG-507's lead; H8a's time against the cells
that had run (six of ten, four plain); the probe's fall through the
passes; "10 µs" for the 5.5 to 11 µs the pairs read; this entry's
one-core line tagged `[measured]`; §5a's times in the Estimate form;
`pairs.py`'s docstring. **Stated, not changed**: the three launchers'
`rc=` line prints `date`'s status (the archive keeps what ran; the Stamp
and `summary.md` say what the line is). **Rejected**: a unit in every
cell of the Waits table (`gcwaits.py` is GC's and prints GC's and GE-S3's
landed tables; the results file gives each column's unit above the
table); one launcher for the three (for the next measurement, as the
review itself says, not for an archive of what ran)."""
patch("instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md", [
    ("**Review**: REVIEW_PLACEHOLDER", review),
    ("were waited out for 28.7 µs of CPU a commit (0.7 to 1.7 µs in every", "were waited out for 28.7 µs a commit in a `yield` loop (0.7 to 1.7 µs in every"),
    ("magnitude under the 10 µs the pairs read; the profile lists no symbol", "magnitude under the 5.5 to 11 µs the pairs read; the profile lists no symbol"),
    ("- [verified] **One core shows no cost** (GE-R8)", "- [measured] **One core shows no cost** (GE-R8)"),
    ("""cache line - which is a build input: the suite again (about 5 minutes
  and a build) and an A/B of eight or more runs an arm (about 17
  minutes), with 2 to 5 minutes left of the milestone's 80;""",
     """cache line - which is a build input, so it owes the suite and an A/B
  of eight or more runs an arm. Estimate: 25 to 30 minutes in all
  (basis: GE-S1's suite ran 280 s after its build; 16 cells at 4 cores
  and 4 at one at about 62 s a cell with its probe; confidence: medium),
  with 2 to 5 minutes left of the milestone's 80;"""),
    ("""follows a stopped gate is the operator's): **(a)** the budget lifted by
  about 30 minutes for GE-S6 alone""", """follows a stopped gate is the operator's): **(a)** the budget lifted by
  30 minutes (the estimate above) for GE-S6 alone"""),
])
print("ok")

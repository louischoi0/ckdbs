#!/usr/bin/env python3
"""GE-S6's second pass: the register rows for GE's narrow close. Each file is read whole, changed in
memory and written only if every anchor matched exactly once."""
import sys

ROOT = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge/"
RES2 = "bench/v3.6.2/results-ge-close-layout-overhead-v3.6.2-22-ga20f3c1cc.md"


def patch(path, pairs):
    text = open(ROOT + path).read()
    for old, new in pairs:
        if text.count(old) != 1:
            sys.exit(f"{path}: anchor matches {text.count(old)} times: {old[:70]!r}")
        text = text.replace(old, new)
    open(ROOT + path, "w").write(text)
    print(f"{path}: {len(pairs)} change(s)")


patch("instructions/v3.2.0/known-gaps-coverage.md", [(
    "| KG-510 | Statement scheduling | With GE-S1's counter, server CPU an operation at 4 cores reads 2.3 to 4.5 % higher "
    "in three plain pairs of four; the rule written before the run reads a cost, the cause is not determined, and one core "
    "shows none | GE | GE-S6 | fix | `docs/spec/wait-events.md` | `3ddad5856` | added at GE-S6, which stopped on it |\n",
    "| KG-510 | Statement scheduling | GE-S1's counter read 2.3 to 4.5 % more server CPU an operation at 4 cores in three "
    "plain pairs of four; with its `high_lsn_` moved, a second A/B reads no regression by its rule, at a resolution that "
    "cannot see 3 %, and whether the layout was the cost is not measured | GE | GE-S6 | fix | `docs/spec/wait-events.md` | "
    "`a20f3c1cc` | added at GE-S6's stop; restated at GE's close, which is narrow on it |\n"
    "| KG-511 | WAL | A thread that meets another's log write in flight spins until it ends, and where the log's writes are "
    "slow that is up to as much server CPU again as the statement's own | - | - | - | `docs/spec/wal.md` | `a20f3c1cc` | "
    "added at GE's close |\n")])

patch("instructions/milestones.md", [(
    "| GE | open | 2026-12-02 | 2026-12-02 | 2026-12-02 | - | n/a | - | the commit's two syncs",
    "| GE | closed-narrow | 2026-12-02 | 2026-12-02 | 2026-12-02 | 2026-12-02 | - | - | the commit's two syncs")])

patch("instructions/v3.2.0/index.md", [
    ("each long sync's cause found, and three changes tried as spikes.** **OPEN since 2026-12-02** on `wf-ge` from `5168f2ee3`,",
     "each long sync's cause found, and three changes tried as spikes.** **CLOSED NARROW 2026-12-02** on `wf-ge` from `5168f2ee3`,"),
    ("The fix did not fit the milestone's budget; **GE is not closed and waits for the operator's word** (the order's §5a). "
     "KG-498 and KG-499 restated, KG-506 to KG-510 added.",
     "The fix did not fit the milestone's budget and the stage stopped for the operator's word. **GE-S6 landed, and GE "
     "closed narrow**, on the operator's word of 2026-12-02 (the order's §5a, option (a), the budget lifted by 30 minutes "
     f"for GE-S6): `high_lsn_` moved beside `head_` at `a20f3c1cc` with the two owed comments, the suite 5,852 of 5,852, and "
     f"a second A/B (`{RES2}`; eight pairs at 4 cores, one at one core) in which the rule written before the run reads no "
     "regression - but at a resolution of 16 %, 12 of its 16 cells having spun 47 to 376 µs a commit waiting flushes out "
     "(KG-511: 0.88 µs of server CPU for each µs); with that wait-out in a model written after the cells were read the "
     "closing server is -7.0 µs an operation against the opening one (95 % interval -18.6 to +4.7 µs). **Narrow**: whether "
     "the layout was the cost is not measured, the reading with power is post hoc, one core has one pair, GE-S4 and GE-S5 "
     "are not run, no candidate is built, and no tag is taken (the operator's word). KG-498 and KG-499 restated, KG-506 to "
     "KG-511 added."),
])

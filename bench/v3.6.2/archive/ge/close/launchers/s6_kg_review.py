#!/usr/bin/env python3
"""GE-S6: the review's corrections to known-gaps.md and its register. Reads before it writes."""
R = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge/"
p = R + "docs/inflight/known-gaps.md"
s = open(p).read()


def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:70])
    s = s.replace(a, b)


rep("""  sync in flight is refuted (4.3 to 19 times the measurement). Still not""",
    """  sync in flight is refuted (4.3 to 13.6 times the measurement in GE-S2's
  cells; 8.5 to 19 times on GC-S2's archive,
  `instructions/v3.2.0/ge-s0-census.md`). Still not""")
rep("""  four ways beside the body's write, and one of its starts was refused on""",
    """  five ways beside the body's write (that file's Stamp), and one of its starts was refused on""")
rep("""- **KG-507. The device answers 1.9 to 2.9 % of the log's syncs in about
  10 ms, and what brings that on is not established.**""",
    """- **KG-507. 1.9 to 2.9 % of the log's syncs last 8.2 ms or more, most of
  them in a mode of about 10 ms that is the device's own, and what brings
  that mode on is not established.**""")
rep("""  as many such syncs (850 to 892 a window against 923 to 1,078) and
  lowers what each costs the commits (KG-506).""",
    """  as many such syncs (923 to 1,078 a window with no body against 850 to
  892 with one) and lowers what each costs the commits (KG-506).""")
rep("""its figure; whether
  KG-481's stalled write cells are the same thing is not shown. GE-S3's and
  GE's close's launchers probe before each cell and wait where the probe
  reads under 33,000 syncs""",
    """its figure; whether
  KG-481's stalled write cells are the same thing is not shown. GE-S3's
  launchers and the grid's of GE's close measurement probe before each cell
  and wait where the probe reads under 33,000 syncs (the close's two added
  launchers probe and do not wait)""")
a = s[s.index("- **KG-510. "):s.index("\n- **KG-501. ")]
b = """- **KG-510. With GE-S1's counter, server CPU an operation at 4 cores reads
  2.3 to 4.5 % higher in three plain pairs of four; the rule written
  before the run reads a cost, the cause is not determined, and one core
  shows none.** On `wf-ge`, `5168f2ee3` against `3ddad5856`, 2026-12-02
  (`bench/v3.6.2/results-ge-close-counter-overhead-v3.6.2-18-g3ddad5856.md`;
  scenario 5, `group`, 32 terminals). The counter is the data file's
  syncs on the span log's clock, a log sync classified beside them and
  the bytes an event carried by its length's bucket
  (`wal/commit_span_log.hpp`). At one core server CPU an operation is 211
  and 212 µs against 211 and 211 µs (two runs an arm; under about 1 % is
  not excluded). At 4 cores it is 2.9 and 2.3 % higher with the counter in
  the two pairs planned (346 to 356 µs, 347 to 355 µs), against 0.4 and
  0.2 % between a binary's two runs, which refuted the hypothesis written
  before the run that it would resolve no cost. Three pairs added after
  that reading: 3.0 % lower under `perf`, 3.1 % lower and 4.5 % higher.
  Over the four plain pairs the mean is +1.6 % and the paired 95 %
  interval -3.8 to +6.9 %. The one plain pair that reverses holds the one
  cell whose flushes were waited out for 28.7 µs of CPU a commit (0.7 to
  1.7 µs elsewhere); without it every plain run with the counter (355 to
  364 µs) is above every plain run without (346 to 348 µs). The device's
  state at a cell's start runs the other way in two pairs and is not
  separated. A profile of one pair lists no symbol of the span statistics
  or of the commit's park at 0.3 % of the samples or over. **A candidate,
  read and not measured**: each ring grew by 264 bytes, so the write
  ring's `high_lsn_`, stored at every device write, sits 16 bytes below
  the sync ring's `head_`, which every commit reads on its core as it
  parks (`src/wal/manager.cpp`, `BeginCommitWait`); the estimate from that
  alone is 0.1 to 0.5 µs an operation, an order of magnitude under what
  the pairs read. **GE-S6 stopped on this and GE is not closed**: the fix
  to try - `high_lsn_` beside `busy_`, or the ring aligned to a cache
  line - is a build input, and it and the eight or more runs an arm that
  would read 3 % did not fit the milestone's budget. Cost only. Owner:
  `docs/spec/wait-events.md`; the order is GE's.
"""
s = s.replace(a, b)
open(p, "w").write(s)

p = R + "instructions/v3.2.0/known-gaps-coverage.md"
s = open(p).read()
rep("""| KG-507 | WAL | The device answers 1.9 to 2.9 % of the log's syncs in about 10 ms, and what brings that on is not established |""",
    """| KG-507 | WAL | 1.9 to 2.9 % of the log's syncs last 8.2 ms or more, most of them in a mode of about 10 ms that is the device's own, and what brings that mode on is not established |""")
rep("""| KG-498 | Statement scheduling | A parked `group` commit waits through two device syncs, and `w1_drain` and `w2_flush` are 0.0 to 0.2 % and 0.0 to 0.1 % of the wait |""",
    """| KG-498 | Statement scheduling | A parked `group` commit waits through two device syncs, and `w1_drain` and `w2_flush`, the spans a change to the flush works on, are 0.0 to 0.2 % and 0.0 to 0.1 % of the wait in GC-S2's cells (0.8 and 1.3 % for `w2_flush` in two of the close's cells, on a busier host), so a change to the flush has at most that to take off (none was tried, GC-R1) |""")
rep("""| KG-510 | Statement scheduling | What GE-S1's counter costs a statement at 4 cores is not resolved: about 3 % of its server CPU is not excluded, and one core pays nothing | - | - | - | `docs/spec/wait-events.md` | `3ddad5856` | added at GE's close |""",
    """| KG-510 | Statement scheduling | With GE-S1's counter, server CPU an operation at 4 cores reads 2.3 to 4.5 % higher in three plain pairs of four; the rule written before the run reads a cost, the cause is not determined, and one core shows none | GE | GE-S6 | fix | `docs/spec/wait-events.md` | `3ddad5856` | added at GE-S6, which stopped on it |""")
s = s.replace("| `3ddad5856` | added at GE's close |", "| `3ddad5856` | added at GE-S6 |")
s = s.replace("restated and its row added at GE's close |", "restated and its row added at GE-S6 |")
open(p, "w").write(s)
print("ok")

#!/usr/bin/env python3
"""GF-S1: the review's findings applied to the results template (each replacement asserted)."""
p = "/home/ukjin/bench-runs/gf/s1/results.tmpl.md"
s = open(p).read()


def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:70])
    s = s.replace(a, b)


def cut(a_start, a_end, b):
    """Replace from a_start up to (not including) a_end."""
    global s
    assert s.count(a_start) == 1 and s.count(a_end) == 1, (s.count(a_start), s.count(a_end), a_start[:50])
    i, j = s.index(a_start), s.index(a_end)
    assert i < j
    s = s[:i] + b + s[j:]


rep("# GF-S1: the one-core fall is not the inline sync (H1 refuted), a paced body build takes nothing off the commit's wait in four cells, and the arm's fall comes with 0.5 to 2.2 ms of flushes waited out a commit at 4 and 8 cores",
    "# GF-S1: a paced body build takes nothing off the commit's wait in four cells, the arm's one-core cell has its whole signature with 26 inline syncs (H1 not determined), and at 4 and 8 cores the arm's rate follows the flushes it waits out")
rep("""    `<cell>.bodies`. A is the base binary and notes nothing. **S with no
    variable set was never run against A**, so that S's own code (one
    `getenv` a body, one a start) costs nothing is `[assumed]`.""",
    """    `<cell>.bodies`. A is the base binary and notes nothing. **S with no
    variable set was never run against A**, so that S's own code (two to
    four `getenv` calls a body, one a start, one static's test a MiB of a
    built body) costs nothing is `[assumed]`.""")
rep("""  - **the whole `relaxed` group** (four cells): 55 s were left when it
    came up, after 162 s of waits for the device before the 4-core group
    and 82 s before `strict`;""",
    """  - **the whole `relaxed` group** (four cells): 55 s were left when it
    came up, after 165 s between the first probe's reading and the third's
    before the 4-core group (two waits of 75 s) and 82 s before `strict`
    (one);""")

cut("1. **H1 is refuted: the one-core fall is not the owner's inline sync.**", "3. **P, as `fdatasync` after each 1 MiB,",
    """1. **H1 is not determined by the rules written before the pass, and
   refuted by the order's §3 read alone, on one run.** The figures: the
   arm 1,913 tps against A's 2,299 and 2,690 (-16.8 % against A's lowest
   run, **0.2 points inside the 17.0 % spread**; -28.9 % against its
   highest); the arm-w 1,855 tps (-19.3 %, past the spread, by 52 tps);
   A-w 2,749 tps, 2.2 % over A's higher run.
   - **By `plan.md`**: both -w cells are void - its test was an inline
     count of 0, and they read 8 and 22 - and the arm's own fall is not
     beyond the spread. Not determined.
   - **By the order's §3** (the arm-w under A's lowest by more than the
     spread): refuted, on one run of each.
   - **The plan's void test was wrong as written**: the counter
     (`contention_syncs_inline`) counts every sync the owner's side makes
     (`src/wal/manager.cpp:251`), the policy's or not - 0 to 12 a window
     in the cells above one core, where the policy does not exist.
   - **CLA's reading, beside the rules and not one of them**: FA-S4's
     policy had already given nearly every sync to the writer in every
     one-core cell of this pass (26 to 44 inline a window with the policy
     on, 8 and 22 with its call left out), so "-w" changed little and the
     pair tests nothing here. **The arm's cell has its whole signature all
     the same** - item 2 - with 26 of its 38,505 syncs inline. So in this
     pass what the arm does at one core does not need the inline sync,
     against H1's premise ("the sync stays the reactor's"). GE-S3's arm
     cells, which fell 26 %, had 3,196 and 7,632 inline; this pass says
     nothing of them.
2. **What the one-core arm looks like, its cause not determined.** The
   commit's wait fell from 8.8 and 10.8 ms an operation to 2.2 ms, and the
   operation got longer (p50 14.7 ms against 7.7 and 7.9): `app.lock_wait`
   2,781 µs an operation against 350 and 352, `sched.run_queue` 3,107 µs
   against 1,131 and 1,133, server CPU 239 µs against 211 and 214; 57 % of
   parked commits waited through three or more syncs against 0 %; the log
   synced 38,505 times against 4,188 and 5,071, 699 µs a sync, which is
   the whole window in syncs back to back. **The server's own threads but
   the writer were on a CPU 45 % of the window** (46 and 55 % in A) while
   ASH read 69 % of the sampled sessions as on a CPU or runnable (17 and
   20 % in A) - a sampled state that also holds a session between two
   statements of its transaction. **The writer's thread, on the reactor's
   CPU (KG-499), took 77,020 timeslices against 8,372 and 10,168.** What
   the reactor's thread waits on when it is off the CPU with work queued
   was not sampled.
""")
rep("""4.6 %, inside that group's 28.5 % spread. **What P did do**: the syncs
   of 262 ms and over went from 6 to 10 a window to 0 to 2, the class of
   16.4 to 262 ms rose (115, 159, 279 and 365 syncs against 77 to 166 in
   A), and a body's build took""",
    """4.6 %, inside that group's 28.5 % spread. **What P did do**: the syncs
   of 262 ms and over went from 6 to 10 a window to 0 to 2, the class of
   16.4 to 262 ms rose in three cells of four (115, 279 and 365 syncs
   against 77 to 146 in those groups' A runs; 159 at 4 cores against 78
   and 166), and a body's build took""")
cut("4. **The arm's fall of the two spans is there in every group, and at 4", "5. **H2: `strict` not moved by the rule,",
    """4. **The arm's two spans are under the lowest A run in every group, and
   at 4 and 8 cores its rate is inside the A/A spread in this pass.** The
   spans: 1,864 µs (one core), 1,013 µs (4), 3,794 µs (8), 901 µs
   (`strict`), 64 to 79 % under the lowest A run of each group; beyond
   the group's spread at one core and at 8, not at 4 (86.0 % against A's
   mean, spread 156.3 %) or in `strict` (80.8 %, spread 83.2 %). **The
   parked wait whole fell less, 55 to 76 %**: `w1_drain` + `w2_flush` +
   `w5_resume` rose from 58 to 150 µs a commit to 378 to 903 µs, 17 to
   30 % of the arm's wait. The rate: 3,496 tps at 4 cores between A's
   2,408 and 4,592; 2,418 tps at 8 against 2,167 and 2,392; 3,441 tps in
   `strict` between 2,446 and 3,904. **Server CPU an operation is 2.3 to
   4.3 times A's** - 836 µs against 345 and 347 at 4 cores, 2,523 µs
   against 584 and 585 at 8, 845 µs against 371 and 374 in `strict` -
   **and it tracks the flushes waited out** (KG-511): 542, 2,191 and
   531 µs a commit in the three arm cells against 1 to 2 µs in every A
   and P cell above one core. KG-511's line (353.6 µs + 0.88 x the
   wait-out; fitted after the fact on 16 `group` cells at 4 cores of GE's
   two binaries, wait-outs of 0.7 to 376 µs) gives 831 and 821 µs for the
   two 4-core arm cells that read 836 and 845 - **an extrapolation**: past
   the fitted range, another binary, and one of the two cells `strict`.
   Its slope on the 8-core A runs' 585 µs gives 2,513 µs against the
   2,523 µs read, the 4-core slope on an 8-core cell. A correlation in
   both passes, not a profile. At one core the wait-out is 0 in every
   cell. The longest transaction is 169 to 578 ms in the arm against 440
   to 2,691 ms in A.
""")
rep("""5. **H2: `strict` not moved by the rule, with a band that could not have
   shown a move; `relaxed` not run.** The arm's `strict` rate (3,441 tps)
   and p99 (49.0 ms) are inside A's two runs (2,446 and 3,904 tps; 51.9
   and 110.8 ms; the p99 is 5.7 % under the lower one), and the rule's
   band is 988 to 6,232 tps. **H2 is not determined.**""",
    """5. **H2: `strict` not moved by the rule, whose band shows only a move
   past 60 %; `relaxed` not run.** The arm's `strict` rate (3,441 tps) is
   between A's two runs (2,446 and 3,904 tps) and its p99 (49.0 ms) is
   5.7 % under the lower of A's (51.9 and 110.8 ms); the rule's band is
   988 to 6,232 tps and up to 236.5 ms. **H2 is not determined.**""")
rep("""6. **GF-Q4**: `wal_segments_removed` stepped by 1, 2 or 3 between 1 Hz
   samples (39 steps in the 9 cells where the sampler's session sat on
   core 0; `sys.meta` prints the field there only): a reclaim retired 1
   to 3 segments, against 5 to 12 rolls a window.""",
    """6. **GF-Q4**: `wal_segments_removed` stepped by 1, 2 or 3 between
   samples a second apart (47 steps in the 10 cells where the sampler's
   session sat on core 0; `sys.meta` prints the field there only), against
   5 to 12 rolls a window. A step can hold two reclaims, and one step of 3
   spans unread samples.""")
rep("| P (`fdatasync` a MiB) | **no**: 3.9 % and 5.3 % | `strict` -45.5 % against A's mean, as the group's last cell; `relaxed` not run | not lower (2,554 tps between A's two) |",
    "| P (`fdatasync` a MiB) | **no**: 3.9 % and 5.3 % | `strict` inside the rule's band, which shows only a move past 60 %; -45.5 % against A's mean, as the group's last cell; `relaxed` not run | not lower (2,554 tps between A's two) |")
rep("| the arm, no form of R, as R's ceiling `[assumed]` | 8 cores yes (66.5 % against 15.7 %); 4 cores not shown in this pass (86.0 % against a spread of 156.3 %; shown in GE-S3) | `strict` inside the band, which has no power; `relaxed` not run | **lower**: -16.8 % against A's lowest with a 17.0 % spread here, -19.3 % for the arm-w, -26 % on two pairs in GE-S3 |",
    "| the arm, no form of R, as R's ceiling `[assumed]` | 8 cores yes (66.5 % against 15.7 %); 4 cores not shown in this pass (86.0 % against a spread of 156.3 %; shown in GE-S3) | `strict` inside the same band; `relaxed` not run | **not beyond the spread here** (-16.8 % against A's lowest, spread 17.0 %; the arm-w -19.3 %); **lower in GE-S3** (-26 % on two pairs, both arm runs under every A run of any pass) |")
rep("""**No form is shown to clear the bar.** P as measured fails its first
clause. The arm fails the one-core clause by a cause not found, and what
it takes off the commit's wait at 4 and 8 cores is met by a cost GF does
not take (KG-511).""",
    """**No form is shown to clear the bar.** P as measured fails its first
clause. The arm's one-core clause rests on GE-S3's two pairs - this
pass's one run is inside its spread by 0.2 points - with no cause found,
and at 4 and 8 cores what it takes off the commit's wait comes with a
cost GF does not take (KG-511).""")
rep("""H1's line reads the rule's letter (the arm-w under the line). The -w
cells' inline counts are 22 and 8, not 0; "What was found" 1 says what
that does to the rule.

""", "")
rep("""the timed window, 32 sessions; the exact figures are eqbench's
`sys.wait_stats` deltas over the mix.""", """the timed window, 32 sessions; the exact figures are eqbench's
`sys.wait_stats` deltas over the mix, an operation.""")
rep("""them (KG-499): in A and P it waits 11.9 to 15.7 s of the 27 s for that
CPU over 8,372 to 10,451 timeslices; in the two arm cells 9.0 and 9.3 s
over 72,486 and 77,020.""",
    """them (KG-499): in A, A-w and P it waits 11.9 to 15.7 s of the 27 s for
that CPU over 8,372 to 10,451 timeslices; in the two arm cells 9.0 and
9.3 s over 72,486 and 77,020.""")
rep("""| 8 cores, `group` | the two spans | 7,724 µs, 9,013 µs | 10,494 µs, 12,138 µs | 3,386 µs, 3,847 µs | 3,794 µs |
""", """| 8 cores, `group` | the two spans | 7,724 µs, 9,013 µs | 10,494 µs, 12,138 µs | 3,386 µs, 3,847 µs | 3,794 µs |
| 8 cores, `group` | server CPU an operation | 585 µs, 581 µs | 585 µs, 584 µs | 830 µs, 681 µs | 2,523 µs |
| 4 cores, `group` | flushes waited out a commit | 1.8 µs, 4.8 µs | 2 µs, 1 µs | 634 µs, 522 µs | 542 µs |
| 8 cores, `group` | flushes waited out a commit | 7.7 µs, 1.0 µs | 2 µs, 1 µs | 192 µs, 0.8 µs | 2,191 µs |
| 1 core, `group` | flushes waited out a commit | 0 µs, 0 µs | 0 µs, 0 µs | 0 µs, 0 µs | 0 µs |
""")
cut("**The 8-core arm is where the two passes part**", "## What is not established",
    """The wait-out rows of GE-S3 are read here from its archive
(`archive/ge/s3/<cell>/gcsamples.jsonl.gz`, `contention_wal_flush_wait_out_us`
over the window by the parked commits, as `s1_summ.py` and GE's
`close2/covar.py` divide it); GE-S3's file did not print them.

**The 8-core arm is where the two passes part, and the wait-out is what
parts with it**: its spans are GE-S3's (3,794 µs against 3,386 and 3,847)
and its rate is not (2,418 tps against 4,430 and 4,591). GE-S3's two
8-core arm cells waited out 192 and 0.8 µs of flushes a commit at 830 and
681 µs of server CPU an operation; this pass's waited out 2,191 µs at
2,523 µs. At 4 cores the arm waited out 522 to 634 µs in both passes, and
its rate was inside the A runs in both. **The same arm, with the same
pool, read 0.8 µs and 2,191 µs at 8 cores**, so the pooled bodies being
out of the page cache does not by itself make the wait-out; what does is
not read (the device wrote 7.4 ms a write in this pass's cell and 3.1 to
3.5 ms in GE-S3's).

""")
cut("- **Why the one-core rate falls with the arm.**", "- **P's `sync_file_range` form**, and whether",
    """- **Why the one-core operation gets longer with the arm**, and whether
  its rate falls beyond a spread: one run here, inside the spread by 0.2
  points. The lock wait, the run queue's wait, the syncs a commit waits
  through and the writer's timeslices all rise, and which is cause and
  which effect is not separated.
- **H2**: `relaxed` was not run, and `strict`'s band is 59.6 % wide.
- **H3 at 4 cores**, and every 4-core reading that needs the spread (the
  Stamp's "Not as the order says").
""")
cut("- **Whether a form of R would wait flushes out as the arm does.**", "- **That S with no switch set equals A.**",
    """- **What makes the arm wait flushes out** - 0.8 to 2,191 µs a commit
  at 8 cores over three cells of two passes - and so whether a form of R
  would. Not profiled in either pass.
- **Whether P's or the arm's place in a group moved its reading**: each
  ran once, at a fixed place.
""")
i = s.index("A parked commit's wait is not the bound on the rate")
s = s[:i] + """The two spans are not the bound on the rate that they look like. With
the body's build off the device the parked wait fell 55 to 76 %, and the
sessions met what stood behind it: at one core a longer operation by lock
and run-queue waits; at 4 and 8 cores 0.5 to 2.2 ms a commit of spinning
behind another thread's log write (KG-511), with server CPU an operation
at 2.3 to 4.3 times A's. Pacing the build moved the longest syncs into the
next class down and left the wait where it was. Removing the body's build
(KG-506) alone bought, in this pass, a shorter longest transaction (169
to 578 ms against 440 to 2,691 ms) and no rate; in GE-S3's 8-core cells,
where the flushes waited out stayed under 200 µs a commit, it bought
56 %.
"""
open(p, "w").write(s)

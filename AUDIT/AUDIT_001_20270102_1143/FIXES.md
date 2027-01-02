# AUDIT_001 - what was fixed

Fixed on six branches from `a8d406cad`, merged on `audit-001-integration`; the
code stands at `ffc460aa9`. 39 of the 212 findings, all 21 rated critical or
high among them, and H2, recorded before the audit. That left 173 (60 medium,
113 low), three of them quiet-wrong: 12-1 (medium), 07-5 and 23-7 (low).
**Sections 6 to 8 are the later goal run's: a verdict for each of the 173.**
No superblock, WAL record, page layout, fingerprint, setting, flag or keyword
changed.

**How each was checked.** A test that fails without the fix; an adversarial
review of each group (six repairs came of it) and one of the merge; the audit's
own script run again on the merged Release server where one exists
(`repro/out/` before, `repro/out-fixed/` after). "Script" below names it.

## 1. Fixes

| Finding | Commit | What holds now | Script |
|---|---|---|---|
| 23-1 | `48c6ce0e6` | A subquery inside time arithmetic counts toward the nesting cap of 4 | `r23`: 64,025 bytes refused, server alive (was SIGSEGV at 19,225) |
| 23-2 | `4d0720ec9` | A set-operation chain is compiled, run and freed in loops | `r23`: 20,000 operands answered (was SIGSEGV at 9,000) |
| 23-2, same root | `1aad5954b`, `51967df82` | A `USING` list builds a balanced tree; a join that would exhaust the thread's stack is refused | - |
| 23-3, 23-4 | `52befd5b8`, `52cb5d570` | An OR or IN group past 4,096 is refused where it passes; duplicate names are found through a set | - |
| 11-4, 11-5 | `50ff8beb5`, `77f756629` | `IN ((SELECT ...))` is the table subquery; an `ORDER BY` position past int64 is refused | `r11` |
| 23-9 | `9a74d7563` | `PURGE 'INDEX' x` is refused | - |
| 24-1 | `fa6440a34` | A `DROP CABIN` beside a recording walk banks nothing | `r24b`: 0 of 965 rounds (was 3 of 47) |
| 22-1 | `94503008a` | The growth no descent could read is refused; the index stays readable | `r22r`: refused at 65,536 rows and read on |
| 07-1 | `f8905ce41`, `f43d16c3e` | A listener out of descriptors pauses 100 ms, the standby's included; the log keeps 16 descriptors for its rolls | - |
| 08-4 | `6cb13e5a9` | A second `BACKUP ABORT` is refused while the first joins the copier | - |
| 18-1 | `a04860d03` | Recovery's undo accepts a missing row an older insert of its chain explains | `r18`: 8 of 8 kills mount (5 of 8 refused) |
| 32-1 | `4bddc7eb3` | A spill on a page still its former owner's is an append never redone | - |
| 06-1 | `5da1d2a95` | A crash loser's reclaim takes nothing of the relation that reused its oid | `repro_06_1`: 2 of 2 |
| 15-1, 15-2 | `70b1bb4f3`, `4c96fc81f` | A Cabin row an open transaction wrote is not dropped | `r15` |
| 15-3 | `433af4034` | A taken name is worded with no catalog page held | - |
| 15-4, 02-2 | `d2fbcebeb` | A column its own transaction rewrote is not renamed | `r15` |
| 16-1 | `7e3848935`, `81ef8c835` | A volume whose free map reads as never written is refused, nothing written | `r16`: 0 pages rewritten, mounts once page 1 is back |
| 18-2, 17-1 | `71980e170`, `338f26ffc` | A damaged earlier segment, and a log directory read part-way, refuse | - |
| 18-3, 08-1 | `7b7a1f99f`, `917746e74`, `e20bc0f31` | An archive's last segment must read to its seal; a hole is refused by name | - |
| 08-5 | `d929ccc44` | A time past the archive's end says what point was reached | - |
| 08-3 | `4abb93aa4` | The data file takes its name last; a plain start refuses an unfinished restore | - |
| 08-2 | `c5d76f77f` | A data file from outside the backup's window is refused | - |
| 02-1, 31-1, 31-2 | `f5e41898e`, `6067b7bbe` | A statement binds from a catalog memo no older than its view | `r02b`, `r31b`: 0 dangling of 256 rounds (was 249 of 465); `r31c`: 0 of 74 rounds past the race window missed the row (was 124 of 124) |
| 02-3 | `f26b1195a` | `DROP TABLE` resolves its name again under the `X` | - |
| 02-4, in part | `5e8b5c16b` | An expression or predicate Cabin compiles under the `X`; a relation already broken is not repaired | - |
| 01-1 | `dca9dbbc2` | A `CALL`'s rows leave after its commit | `r01`: 30,000 rows to the slow client |
| H2 | `e67368856` | A row only a rolled-back writer's version matched is no target | `rH2` |
| 09-1 | `f93afefbd` | A sub-chain's projected column counts as a reference | `r09`; section 2 |
| 10-1, 10-2, 03-1, 03-2 | `49b9b6bf4` | No leaf is held while nested work runs | `r10`: the join's own core waits, the other does not |
| 10-3 | `49b9b6bf4` | One row budget for a write's collection pass | - |

H2 and 03-1 rewrote the same pass. The merge (`38eb87ef2`) is its own code, so
it has its own tests (`CollectedVersionsRigTest`, `ffc460aa9`); three mutations
of it each fail them.

Proved by no run: the two-core deadlocks of 10-2 and 15-3 (the tests pin the
latch order), 32-1 end to end, and the printing of 08-5's notice.

## 2. Differential against SQLite, Release

| Run | Before (`08b0c1efe`) | After (`ffc460aa9`) |
|---|---|---|
| Random `SELECT`, outer columns projected, 2 cores, seed 12 | 11 differences and 5 refusals in 18,528 | 0 in 167,490 |
| The same, 1 core, seed 11 | not run | 0 in 265,718 |
| `UPDATE`/`DELETE` with a subquery, 2 cores, seed 14 | 0 in 185,713 | 0 in 40,831 |
| The same, seed 13 | not run | 0 in 165,213 |

The counts differ because the runs are cut by time on a busy host; interleaved
and pinned, three pairs of 7 s agreed (writes 38,681 to 39,195, reads 32,822 to
34,989). That is not a measurement of the overhead. The write arm found nothing
before the fixes either, so it shows no regression and proves no fix. The
`After` runs used the build of `38eb87ef2`, whose code `ffc460aa9` changes only
in comments and tests.

## 3. Behaviour that changed

- **A write whose `WHERE` holds an uncorrelated `IN` or scalar subquery can now
  be refused `ResourceExhausted`** where it was accepted, as the `SELECT` of the
  same `WHERE` already was (`repro/r_budget.py`): the subquery runs per row and
  all runs share `max_rows_touched` (100,000,000 by default), which 100,000 rows
  against a subquery of 1,000 that matches none reach. Nothing is written first.
- `DROP CABIN` inside the transaction that made the Cabin's table is refused.
- A volume damaged in a log segment before its last is refused at mount and
  needs a restore; it opened short before.
- `INSERT ... SELECT`, or an `ON CONFLICT` arm with a subquery, that meets a
  concurrent DDL is refused `TXN_CONFLICT retryable=1`.
- A join of some thousands of relations is refused by the stack left, a
  different number in each build.

## 4. Questions for the operator

1. 09-2 and 10-4, in step 5 of the report's order, were left out as performance
   work: answering an uncorrelated `IN` or scalar subquery once per statement,
   for a `SELECT` and a write alike, would lift the first limit of section 3.
   Build it, and under which measurement method?
2. 07-1: a cap or a deadline on connections that have not finished their
   handshake (KG-370)?
3. 23-3: a cap on `NOT IN` and top-level `AND` lists, and a fixed longest join?
4. 08-5: should a time past the archive's end be refusable?
5. 01-1: a byte cap on a `CALL`'s held reply where the portal has no row cap?
6. 02-4: how is a relation with a broken stored Cabin key recovered?
7. 15-1: make `DROP CABIN` transactional?
8. The report's section 6 (scaling) needs a method named; its section 7 is
   deletions. Neither was started.

## 5. Checks

- Full suite at `ffc460aa9`, Debug, `ctest -LE bs-nightly -j4`: 7,035 passed, 0
  failed, 2 skipped (`CatalogPageCeilingTest`), 2 disabled
  (`StrictMarkerSnapshotRigTest`); none of the four is this work's. What is
  committed after it is documents and scripts only.
- Not executed: `bs-nightly`, sanitizer builds, fuzzers.
- Overhead: not measured.
- Found on the way, not fixed: KG-560, a debug build's abort on nine nested walks.

## 6. The 173 that were left (goal run G1798881152072)

Worked on `goal-1798881152065-r1` from `8451f9504`; the code stands at
`6cfc677ed`. Each premise was read again in that code before its verdict.

| Verdict | Count | Meaning |
|---|---|---|
| fixed | 110 | Built and kept. 12-1, 07-5 and 23-7 are among them, and every risk or quiet-wrong finding that is not below as "operator" or "deferred" |
| already | 9 | The code no longer does it (AUDIT_002, goal run G1798859459282, `7ee54bbca`) |
| deferred | 33 | The premise holds; not built, and the row says what would decide it |
| reverted | 8 | Built, measured, no effect shown, taken out |
| operator | 13 | Needs a decision; section 7 |

No finding was refuted: no premise read false. None was left unread.

**How each was checked.** A cell run with its source hunk taken out and seen to
fail, then with it in place, except where the row says otherwise: documents,
20-11 and part of 07-13 and 07-9 (no cell), 15-5 and the second cell of 07-3
(pass on the old code too). Performance changes are held to "the figure moved
beside a control arm", method and figure in the row; 11-3, 19-5 and 24-2 were
measured only together with 11-1, 34-3 and 10-6, and 02-6's gain (-4.8 %) has
overlapping ranges. Four adversarial reviews
of the merged branches found two defects made here, both repaired: 19-1's
`lock_wake = first` path (`4f15319e4`) and 06-3's first form, which stranded
pages behind a chain page reused mid-reclaim (`ec7b20e8c`, `c775c911c`). One
older defect came out as well: on a full pool a bind said "relation oid N no
longer exists" (`86781a24e`).

`git bisect` trap: `b85f0f42b` and `40c498640` do not compile alone,
`801da4749` and `30f828084` are partly inert alone, and `d3e0e8adf` leaks pages
without `ec7b20e8c`.

### What changed for a user

- **A stored plan made from a `SELECT` whose select list holds a literal (a
  distance to a constant) must be dropped and made again** (12-1): its rules
  were numbered too high, so its `ELSE` runs.
- `BEGIN` refuses a clause written twice (04-5); a result heading or field
  count past 65,535 is refused, naming `AS` (07-5); an `IN` list of the query
  layer stops at 4,094 values (23-8); `CREATE TABLE <name>` with no column list
  is a syntax refusal at its byte (01-4); the server's number flags take whole
  numbers only, and `--add-user` is refused beside a restore, a verify or a
  standby (05-5).
- The load endpoint no longer offers a capability it does not answer, and
  refuses a TLS demand it cannot meet (07-7, 07-8).
- `pool_misses` counts completed device reads (20-9): figures are not
  comparable across `f5a03f0d8`.
- No superblock, WAL record, page layout, fingerprint hash, setting or keyword
  changed.

### Every finding

The evidence column names the file that holds the row: what was built, the
cell, the figures, or what would decide a deferred one.

| Finding | Verdict | Evidence |
|---|---|---|
| 01-2 | fixed `30f828084` | [a1](verdicts/a1.md) |
| 01-3 | fixed `10a858d51` | [a1](verdicts/a1.md) |
| 01-4 | fixed `9627fb53d` | [d1](verdicts/d1.md) |
| 01-5 | fixed `4653d9c65` | [a1](verdicts/a1.md) |
| 02-5 | fixed `801da4749` | [a1](verdicts/a1.md) |
| 02-6 | fixed `86e67b584` | [p1](verdicts/p1.md) |
| 02-7 | deferred | [d1](verdicts/d1.md) |
| 03-3 | fixed `878b31d9b` | [p1](verdicts/p1.md) |
| 03-4 | fixed `b85f0f42b` | [a1](verdicts/a1.md) |
| 04-1 | already `f618e96ee` | [p3](verdicts/p3.md) |
| 04-2 | reverted | [p3](verdicts/p3.md) |
| 04-3 | fixed `976d59d5a` | [a1](verdicts/a1.md) |
| 04-4 | fixed `7dac3037e` | [p1](verdicts/p1.md) |
| 04-5 | fixed `ce73eb66f` | [a1](verdicts/a1.md) |
| 04-6 | fixed `7b3e2d587` | [a1](verdicts/a1.md) |
| 05-1 | fixed `f2f2be492` | [p3](verdicts/p3.md) |
| 05-2 | fixed `f2f2be492` | [p3](verdicts/p3.md) |
| 05-3 | operator | [a2](verdicts/a2.md) |
| 05-4 | fixed `26018cd6e` | [a2](verdicts/a2.md) |
| 05-5 | fixed `26018cd6e` | [a2](verdicts/a2.md) |
| 05-6 | fixed `30f828084` | [a1](verdicts/a1.md) |
| 05-7 | deferred | [d1](verdicts/d1.md) |
| 06-2 | fixed `ec7b20e8c` | [a4](verdicts/a4.md) |
| 06-3 | fixed `ec7b20e8c`, `d3e0e8adf` | [p1](verdicts/p1.md) |
| 06-4 | fixed `819d97929` | [a4](verdicts/a4.md) |
| 06-5 | deferred | [p1](verdicts/p1.md) |
| 06-6 | deferred | [p3](verdicts/p3.md) |
| 06-7 | fixed `819d97929` | [a4](verdicts/a4.md) |
| 06-8 | deferred | [d1](verdicts/d1.md) |
| 07-2 | fixed `36532f041` | [a2](verdicts/a2.md) |
| 07-3 | fixed `7972d760d` | [a2](verdicts/a2.md) |
| 07-4 | fixed `7972d760d` | [a2](verdicts/a2.md) |
| 07-5 | fixed `b0453f546` | [a2](verdicts/a2.md) |
| 07-6 | fixed `7972d760d`, `9d6aee492` | [a2](verdicts/a2.md) |
| 07-7 | fixed `9d6aee492` | [a2](verdicts/a2.md) |
| 07-8 | fixed `9d6aee492` | [a2](verdicts/a2.md) |
| 07-9 | fixed `36532f041`, `7972d760d` | [a2](verdicts/a2.md) |
| 07-10 | deferred | [p1](verdicts/p1.md) |
| 07-11 | deferred | [p1](verdicts/p1.md) |
| 07-12 | operator | [d1](verdicts/d1.md) |
| 07-13 | (1) fixed; (2) operator; (3) fixed; (4) fixed `36532f041`, `7972d760d`, `cb87d519e` | [a2](verdicts/a2.md) |
| 07-14 | fixed `9627fb53d` | [d1](verdicts/d1.md) |
| 08-6 | fixed `8f3594695`, part operator | [a2](verdicts/a2.md) |
| 08-7 | fixed `8f3594695` | [a2](verdicts/a2.md) |
| 08-8 | fixed `1a37abb49` | [p1](verdicts/p1.md) |
| 08-9 | fixed `723f21a03` | [a2](verdicts/a2.md) |
| 08-10 | fixed `723f21a03` | [a2](verdicts/a2.md) |
| 08-11 | fixed `9627fb53d` | [d1](verdicts/d1.md) |
| 09-2 | operator | [parent](verdicts/parent.md) |
| 09-3 | operator | [parent](verdicts/parent.md) |
| 09-4 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 09-5 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 10-4 | operator | [parent](verdicts/parent.md) |
| 10-5 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 10-6 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 10-7 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 10-8 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 10-9 | deferred | [parent](verdicts/parent.md) |
| 10-10 | fixed `22489bbf3` | [d1](verdicts/d1.md) |
| 11-1 | fixed `9261f8e6c` | [parent](verdicts/parent.md) |
| 11-2 | fixed `9261f8e6c` | [parent](verdicts/parent.md) |
| 11-3 | fixed `9261f8e6c` | [parent](verdicts/parent.md) |
| 11-6 | fixed `7b3e2d587` | [a1](verdicts/a1.md) |
| 11-7 | operator | [d1](verdicts/d1.md) |
| 12-1 | fixed `c2f90a1da` | [a1](verdicts/a1.md) |
| 12-2 | operator `7b3e2d587 (manual sentence only)` | [a1](verdicts/a1.md) |
| 12-3 | reverted | [p3](verdicts/p3.md) |
| 12-4 | fixed `22489bbf3` | [d1](verdicts/d1.md) |
| 12-5 | fixed `b59930a8f` | [a1](verdicts/a1.md) |
| 13-1 | fixed `aca7b78b2` | [p1](verdicts/p1.md) |
| 13-2 | fixed `7dac3037e` | [p1](verdicts/p1.md) |
| 13-3 | fixed `016c65c6a` | [p1](verdicts/p1.md) |
| 13-4 | fixed `d63d821fc` | [p1](verdicts/p1.md) |
| 13-5 | reverted | [p3](verdicts/p3.md) |
| 13-6 | fixed `2f3356cab` | [a4](verdicts/a4.md) |
| 13-7 | fixed `eff594922` | [a4](verdicts/a4.md) |
| 13-8 | deferred | [p1](verdicts/p1.md) |
| 13-9 | deferred | [p1](verdicts/p1.md) |
| 14-1 | already `f618e96ee` | [p3](verdicts/p3.md) |
| 14-2 | fixed `40c498640` | [a1](verdicts/a1.md) |
| 14-3 | fixed `47f81cffd` | [a3](verdicts/a3.md) |
| 14-4 | fixed `1c078f1f3` | [a3](verdicts/a3.md) |
| 14-5 | fixed `8dcb08933` | [p1](verdicts/p1.md) |
| 14-6 | fixed `7dac3037e` | [p1](verdicts/p1.md) |
| 14-7 | deferred | [p3](verdicts/p3.md) |
| 14-8 | fixed `10a858d51` | [a1](verdicts/a1.md) |
| 15-5 | fixed `af5726c3c` | [p3](verdicts/p3.md) |
| 15-6 | deferred | [p3](verdicts/p3.md) |
| 15-7 | fixed `1a37abb49` | [p1](verdicts/p1.md) |
| 15-8 | fixed `1a37abb49` | [p1](verdicts/p1.md) |
| 15-9 | fixed `5ebc8bd78` | [a3](verdicts/a3.md) |
| 15-10 | fixed `22489bbf3` | [d1](verdicts/d1.md) |
| 16-2 | fixed `10a858d51` | [a1](verdicts/a1.md) |
| 16-3 | fixed `d4c9d40db` | [a3](verdicts/a3.md) |
| 16-4 | fixed `cb87d519e`, part operator | [a2](verdicts/a2.md) |
| 16-5 | deferred | [p3](verdicts/p3.md) |
| 16-6 | deferred | [p3](verdicts/p3.md) |
| 16-7 | fixed `972f38a27` | [a1](verdicts/a1.md) |
| 16-8 | fixed `22489bbf3` | [d1](verdicts/d1.md) |
| 17-2 | deferred | [p2](verdicts/p2.md) |
| 17-3 | fixed `b95e39c2a` | [a4](verdicts/a4.md) |
| 17-4 | fixed `30a05f896` | [d1](verdicts/d1.md) |
| 18-4 | deferred | [p2](verdicts/p2.md) |
| 18-5 | deferred | [p2](verdicts/p2.md) |
| 18-6 | deferred | [p2](verdicts/p2.md) |
| 18-7 | fixed `30a05f896` | [d1](verdicts/d1.md) |
| 19-1 | fixed `ff728000a` | [a3](verdicts/a3.md) |
| 19-2 | operator | [a3](verdicts/a3.md) |
| 19-3 | fixed `35f10e625` | [p3](verdicts/p3.md) |
| 19-4 | already `7ee54bbca` | [p3](verdicts/p3.md) |
| 19-5 | fixed `9cf19cb79` | [p3](verdicts/p3.md) |
| 19-6 | already `e38fe66d8` | [d1](verdicts/d1.md) |
| 19-7 | fixed `c22689178` | [a3](verdicts/a3.md) |
| 20-1 | reverted | [p2](verdicts/p2.md) |
| 20-2 | reverted | [p2](verdicts/p2.md) |
| 20-3 | fixed `a4180f47c` | [a4](verdicts/a4.md) |
| 20-4 | deferred | [p2](verdicts/p2.md) |
| 20-5 | fixed `ba6db2b89` | [p2](verdicts/p2.md) |
| 20-6 | already `f618e96ee` | [p2](verdicts/p2.md) |
| 20-7 | deferred | [p2](verdicts/p2.md) |
| 20-8 | reverted | [p2](verdicts/p2.md) |
| 20-9 | fixed `f5a03f0d8` | [a4](verdicts/a4.md) |
| 20-10 | operator | [a4](verdicts/a4.md) |
| 20-11 | fixed `0c4722d70` | [a4](verdicts/a4.md) |
| 20-12 | fixed `30a05f896` | [d1](verdicts/d1.md) |
| 20-13 | deferred | [p2](verdicts/p2.md) |
| 21-1 | fixed `33f903b4e` | [a4](verdicts/a4.md) |
| 21-2 | fixed `0c4722d70`, `eb12df919` | [a4](verdicts/a4.md) |
| 21-3 | fixed `74b0e24c9` | [p2](verdicts/p2.md) |
| 21-4 | fixed `725ab13b3` | [p2](verdicts/p2.md) |
| 21-5 | deferred | [p2](verdicts/p2.md) |
| 21-6 | fixed `eff594922` | [a4](verdicts/a4.md) |
| 21-7 | operator | [d1](verdicts/d1.md) |
| 21-8 | fixed `8f8250811` | [a4](verdicts/a4.md) |
| 21-9 | fixed `30a05f896` | [d1](verdicts/d1.md) |
| 22-2 | fixed `98578989b` | [p2](verdicts/p2.md) |
| 22-3 | operator | [p2](verdicts/p2.md) |
| 22-4 | deferred | [p2](verdicts/p2.md) |
| 22-5 | reverted | [p2](verdicts/p2.md) |
| 22-6 | deferred | [p2](verdicts/p2.md) |
| 22-7 | fixed in part `98578989b` | [p2](verdicts/p2.md) |
| 22-8 | deferred | [p2](verdicts/p2.md) |
| 22-9 | fixed `67ea9afa8` | [a4](verdicts/a4.md) |
| 22-10 | fixed `30a05f896` | [d1](verdicts/d1.md) |
| 23-5 | fixed `eeabb0554` | [p1](verdicts/p1.md) |
| 23-6 | deferred | [p1](verdicts/p1.md) |
| 23-7 | fixed `c2f90a1da` | [a1](verdicts/a1.md) |
| 23-8 | fixed `b9f9ca61f` | [a1](verdicts/a1.md) |
| 23-10 | fixed `22489bbf3` | [d1](verdicts/d1.md) |
| 24-2 | fixed `e11619faf` | [parent](verdicts/parent.md) |
| 24-3 | reverted | [p1](verdicts/p1.md) |
| 24-4 | deferred `b33fc71ae` | [a3](verdicts/a3.md) |
| 24-5 | fixed `c7f69d64d` | [a3](verdicts/a3.md) |
| 24-6 | fixed `0bf59d136`, `a4f37abfc` | [a3](verdicts/a3.md) |
| 24-7 | operator | [d1](verdicts/d1.md) |
| 24-8 | fixed `5165a682a` | [d1](verdicts/d1.md) |
| 25-1 | fixed `00cfe1b12` | [a2](verdicts/a2.md) |
| 25-2 | fixed `05505bee2` | [a3](verdicts/a3.md) |
| 25-3 | operator `e0392bd00` | [a3](verdicts/a3.md) |
| 25-4 | deferred | [p3](verdicts/p3.md) |
| 25-5 | deferred | [p3](verdicts/p3.md) |
| 25-6 | fixed `5165a682a` | [d1](verdicts/d1.md) |
| 25-7 | deferred | [p3](verdicts/p3.md) |
| 25-8 | deferred | [p3](verdicts/p3.md) |
| 25-9 | fixed `5165a682a` | [d1](verdicts/d1.md) |
| 25-10 | fixed `cb87d519e` | [a2](verdicts/a2.md) |
| 34-1 | already `7ee54bbca` | [p3](verdicts/p3.md) |
| 34-2 | deferred | [p3](verdicts/p3.md) |
| 34-3 | fixed `9cf19cb79` | [p3](verdicts/p3.md) |
| 34-4 | already `7ee54bbca` | [p3](verdicts/p3.md) |
| 34-5 | already `f618e96ee` | [p3](verdicts/p3.md) |
| 34-6 | deferred | [p3](verdicts/p3.md) |
| 34-7 | already `7ee54bbca` | [p3](verdicts/p3.md) |

## 7. Operator decisions, with options and a recommendation

None of these is built. `[design]` throughout: CLA's proposals, no operator
mark. The eight questions of section 4 first.

| Question | Options | Recommendation, basis, trade-off |
|---|---|---|
| 1. Hoist an uncorrelated `IN`, `NOT IN` or scalar subquery (09-2, 10-4) | (a) a statement-local answer: the scalar's value, or a hash set with "holds NULL" and "is empty" flags, capped by `join_build_max_rows`, past the cap today's path; (b) correct `parser-v2.md` to what runs; (c) leave | **(a)**, as its own order, `DEV-TMPFS` for the statement cells and a differential with `NOT IN` over NULLs. Basis: the same hoist of an `EXISTS` read 1.94 to 0.50 ms (09-5); it also lifts section 3's first limit. Trade-off: memory a statement, and a `[quiet-wrong]` class if a correlated subquery were taken for an uncorrelated one |
| 2. Connections before their handshake ends (07-1, KG-370) | (a) a fixed handshake deadline; (b) a cap on their number; (c) leave | **(a)**, 10 s: it needs no count, and frees what (b) would only refuse. Trade-off: a client behind a slow TLS path is cut. New behaviour either way, a constant or a setting |
| 3. A cap on `NOT IN` and top-level `AND` lists, and a fixed longest join (23-3) | (a) the 4,096 of an `OR` or `IN` group for both, and 64 relations a join; (b) leave the input's 16 MiB and the stack check as the bounds | **(a)** for the lists: one rule for every list, and a refusal at its byte. For the join keep the stack check until a number is wanted for portability between builds. Trade-off: a generated `NOT IN` past 4,096 is refused |
| 4. A time target past the archive's end (08-5) | (a) refuse, with the last mark named, unless `--restore-target latest` is asked; (b) as now: open at the last mark and say so | **(a)**: an operator who names a time the archive does not reach has lost data, and the run is the place to learn it. Trade-off: a scripted restore to "now" must ask for `latest` |
| 5. A byte cap on a `CALL`'s held reply (01-1) | (a) the connection's 16 MiB (`kMaxFrame`), refused `ResourceExhausted` and rolled back; (b) leave, bounded by rows | **(a)**: the reply is held whole by design, so its bound belongs in bytes. Trade-off: a template that returns more stops working and needs a `LIMIT` |
| 6. A relation with a broken stored Cabin key (02-4) | (a) `DROP CABIN` finds the row by its stored text, as 14-2 now does for an extension's function; (b) a mount-time repair; (c) restore | **(a)**: the path exists since 14-2 (`40c498640`) and only its condition widens. Trade-off: none found; the shape needs a volume written before `5e8b5c16b` |
| 7. `DROP CABIN` inside a transaction (15-1) | (a) transactional, as `DROP INDEX` is; (b) autocommit only, refused inside `BEGIN`; (c) as now: refused only where the table is the transaction's own | **(c)** until asked for: no wrong answer is left, and (a) is a stage of catalog work. Trade-off: one act stands after a `ROLLBACK` |
| 8. Scaling and deletions | Answered by this run: section 6 | - |

Raised by the findings below; each row's options are in section 6.

| Finding | Decision | Recommendation |
|---|---|---|
| 12-2 | Show a captured plan whose relations have grown since | Yes, report only |
| 09-3 | Keep a ranged index over an ordered walk | Yes |
| 19-2 | A byte bound on a transaction's rollback trail | Yes, a new limit |
| 08-6 | Close the archive gate for a slow archive too | Yes |
| 16-4 | Reopen the log on `SIGHUP` | Yes, first of the two |
| 05-3 | `SET PRIORITY` needs `readwrite` | Yes |
| 20-10 | Seed the page checksum with the page id | With the next superblock move |
| 21-7 | Drop the 8-byte hint of a Bound Cabin entry | With the same move |
| 07-12 | One listener: load frames on the default port | As its own order |
| 24-7 | Reduce the Cabin controller to a report | Yes |
| 11-7, 25-3, 10-5, 07-13 | Keep as they are | - |
| 06-3, 06-2 | BF-Q18 (c) ruled one map sync a page of a chain; the code now syncs once a map region | Mark it: the ruling's guarantee holds, a reclaim's p99.9 falls from 63-142 ms to about 0.5 ms |
| - | `sort_max_rows` and `join_build_max_rows` count rows, not bytes (KG-542): a query-layer join of 2 x 2,000 rows held 1.35 GiB within its cap, the likeliest cause (not proven) of the audit's server the kernel killed at 13.7 GB. 11-1 took that query to 75 MiB; the caps still count rows | A byte budget a statement, a new setting |
| 22-3 | An append cut for an ascending index's rightmost leaf, as the clustered tree has | Yes: no format change, about half the leaves for an ascending index and for every issued-id heap's Keystone index. `index.md` IX4a marks the midpoint `[PROPOSED]`. Trade-off: a later out-of-order key divides a full leaf |
| 07-13 (2) | Drain the replies at `C_TERMINATE` before the close | No: keep the one best-effort flush the manual now states |
| - | The threshold that calls a core saturated (`kSaturatedPpm`, 05-2) is CLA's own number | Mark it or name another; it is `[provisional]` |

## 8. Checks of this run

**Suite**, on `6cfc677ed`, Debug, `-LE bs-nightly`, `-j4`, `TMPDIR` on
`/dev/shm`: **7,050 passed, 0 failed, 2 skipped, 2 disabled**. An earlier run
with `TMPDIR` on the NVMe had five failures in `ExpeditorTest` and
`DdlFenceRigTest`; one of them recorded a directory sync of 14.3 s against the
cell's limit of 20 s, and all five passed on tmpfs. They are read as the
drive's, not proven so.

**Comparison** of the whole branch at `4f03ebb0b`, C01, C02 and C04, method `DEV-ASIS`, two
cells an arm, against this run's start (`8451f9504`) and against the code before
this audit's first 39 fixes and AUDIT_002 (`5d72a3a47`): no regression against
either, by the rule fixed before the first cell. NOPM against the start: C01
+7.0 % (ranges disjoint), C02 +5.8 % (ranges overlap), C04 +9.5 % (ranges
barely disjoint). The start commit against `5d72a3a47` reads a regression in C02
(-5.4 %, p99.9 31.95 to 55.47 ms, ranges overlap), which the last commit does
not show. File:
`bench/v3.7.12/results-goal-g1798881152072-audit-001-remainder-v3.7.12-162-g4f03ebb0b.md`.

**Found on the way.**

- On a full buffer pool a `CALL` said its template's relation was gone and the
  template to be dropped (`FirstGoneRelation`); it answers the pool's refusal
  now (`4f03ebb0b`), and so does `sys.templates` (`6cfc677ed`). Eight older callers
  of the same kind are KG-563, not fixed.
- 15-8's shorter scan starved the writer of an existing race cell
  (`ConvertColumnRigTest.ASchemaScanMeetsTheTailsTwoRowsAsOne`), which did not
  end in 60 s: the page latch has no writer preference
  (`docs/spec/page.md` section 6), and the longer walk had been the
  only gap. The cell's readers pause now (`1e426b66a`); a server whose every
  core reads the schema without a pause was not tried.
- KG-562: `BsHistory.AHistoryCutByACrashRecoversEveryAcknowledgedAppend`, a
  `bs-nightly` cell, fails now and then on its own guard, on older builds too.

- The server that reached 13.7 GB (AUDIT_002): no leak was found, and the cause
  is not proven. `repro/h41_kept.py` for 195 s, pool fixed, under `ulimit -v`'s
  equivalent, ended at 55 MB resident and was still rising slowly.

**Not executed:** `bs-nightly` as a whole, sanitizer builds (34-3's lookup
without a latch has no ThreadSanitizer run: the host has no libtsan), fuzzers.

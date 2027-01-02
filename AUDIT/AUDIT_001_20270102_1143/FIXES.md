# AUDIT_001 - what was fixed

Fixed on six branches from `a8d406cad`, merged on `audit-001-integration`; the
code stands at `ffc460aa9`. 39 of the 212 findings, all 21 rated critical or
high among them, and H2, recorded before the audit. Left open: 173 (60 medium,
113 low), three of them quiet-wrong: 12-1 (medium), 07-5 and 23-7 (low).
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

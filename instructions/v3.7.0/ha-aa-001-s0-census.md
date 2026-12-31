# HA-AA-001-S0 - the census: whether redo can stop at a segment's end, whether a restart point needs no record, and whether one core keeps up

Stage S0 of `workorder-ha-aa-001-a-warm-standby.md`, on `wf-ha-aa-001` at
`e28aad680` (`v3.7.8-53-ge28aad680`). No engine code was changed. Tags:
`[source-read]` at `e28aad680` with `path:line`; `[measured]` by the one kept
run, `bench/v3.7.8/results-ha-aa-001-s0-v3.7.8-53-ge28aad680.md`; `[design]`
CLA's, unbuilt; `[reasoned]` follows from the lines cited and was not tested.
`S1`, `R1`, `Q1` are `HA-AA-001-S1`, `-R1`, `-Q1`.

## 0. The answers

| | verdict |
|---|---|
| **H1** redo can stop at a segment's end and resume at the next | **Not refuted; holds with the changes of §1**. No analysis or redo step reads a sealed segment's end as the instance's end. What has to change is what lives for one call only (the tables, the set of torn pages), the assertions' entry pages, and the live log's own end |
| **H2** a restart point can be published with no record appended | **Refuted as written, above one core** (§2): the anchor's fields are not in a `CHECKPOINT_BEGIN`/`END` pair. Neither of the order's two refuting conditions was met - no appended record and no superblock field was found needed - and a point computed from the standby's own state replaces the pair `[design]` |
| **H3** one core's redo keeps up with the primary's log | **Not refuted; indicative only** `[measured]`: in one run, analysis and redo together replayed C02's log 13.0 times as fast as an 8-core primary wrote it, 2.9 times with a pool of 64 MiB (§3). The method is `DEV-ASIS`, whose figures decide nothing (`bench/README.md`), on a drive at about a third of its rested rate |
| **H5**, a first reading only | Undo took 1.4 to 3.9 s for 3 losers and wrote no compensation; why is not known (§4) |

**Q0 (a) stops the order at S0 where H1, H2 or H3 is refuted, and H2 is, as
written.** Whether the restart point of §2.2 stands in its place, and S1
opens, is the operator's (order §4a).

**What S1 meets first, each a wrong answer with no error** `[quiet-wrong]`
`[reasoned]`:

1. A restart point past an `ASSERT_*` record whose entry page was never
   written: the entry is missing at promotion (§1.3).
2. A restart point past the first record of a transaction still undecided:
   analysis never meets it, and what it wrote reads as committed (§2.2).
3. A standby's volume opened as an ordinary server: it undoes, appends under
   the primary's lineage, and is no longer a prefix of the primary's log
   (§2.4).
4. A restart point published without the transaction-id ceiling: a later start
   reads no older id, and a promotion issues ids that rows already carry (§2.2).
5. A loop that tests `stopped_early` for a whole segment: a segment ending in
   zeroes reads as a clean end, and what follows is skipped (§1.2).

## 1. H1: what reads the log's end `[source-read]`

### 1.1 What does not

| step | at a sealed segment's end |
|---|---|
| The scan, `src/wal/log_scanner.cpp:210-213` | a sealed last segment ends at the segment boundary; no torn tail is read |
| Analysis's end check, `src/wal/analysis.cpp:252` | refuses an end *below* the anchor's durable LSN; a standby's end only grows |
| High water, `src/wal/high_water.cpp:35-36` | raises the allocation floor and never lowers it; a second call is harmless |
| Redo's gate, `src/wal/redo.cpp:680` | by page LSN, so a record applied twice is skipped |

### 1.2 What does, or is fixed at the open

- **An unsealed end is damage to a standby** (R1), since an archived segment is
  sealed always (`src/server/wal_archive.cpp:139-140`). `stopped_early` does not
  say so: a tail of zeroes ends the read with it false
  (`src/wal/record.cpp:240-242`). The loop tests the scan's `sealed`, which
  analysis's result does not carry today.
- **One sealed form is recognised only by the segment after it**: a tail
  shorter than a record header gets no PAD
  (`src/wal/stream.cpp:453`, `log_scanner.cpp:177-192`). Read alone, that
  segment looks unsealed. The loop has to accept a zeroed tail of that length.
- **The device's segment list**: a scan stops at the device's `end_segment()`, so
  a device opened once does not see a segment that arrives later.
- **The write-back gate**: `EnsureDurable` refuses a page whose LSN is at or past
  the stream's append point (`src/wal/manager.cpp:463`), which is set at open.
  A page redone from a later segment could not be written back, by eviction or
  for a restart point, until the applied position stands in for it.

### 1.3 What has to be carried

1. **Analysis's tables are locals of one call.** Dirty pages, transactions,
   pending leaves, the highest page and transaction ids
   (`analysis.cpp:46`, `:54`, `:65`, `:120`). Each is a fold forward by
   record, so a carried state continues it. Two additions: a transaction's
   first LSN, which `TxnState` does not hold (`include/kds/wal/analysis.hpp:91`),
   and a pruning rule, since the tables only grow (467,867 commits in S0's run).
2. **The torn pages are too** (`redo.cpp:512`, `:567`), and a page still torn at
   the call's end fails the redo (`:817`). The image that heals it can lie in a
   later segment, so the set is carried, and judged at promotion.
3. **Losers with no undo phase are refused before redo**
   (`src/wal/recovery.cpp:57-60`). Following needs an entry point that applies
   and reports losers without undoing them. The refusal stays for a mount.
4. **Redo writes no assertion page.** It passes `ASSERT_*` over (`redo.cpp:32`,
   `:721`); the page half is assertion recovery's
   (`src/exec/assertion_recover.cpp:332`), which walks from the anchor's redo
   start at the end of a mount. A standby whose restart point moves must apply
   that half as it goes, or hold the point below the records.

Fetch images are off until recovery is done
(`src/server/expeditor.cpp:1682`), and most of what a mount does after redo
appends or writes: delete marks, advisory discard, the var-heap sweep, the
completion checkpoint. All of it is promotion's.

## 2. H2: where the anchor's fields come from `[source-read]`

### 2.1 Why the pair does not carry them

- `CHECKPOINT_END` holds the running core's own redo start. "Recovery reads the
  redo start from the superblock anchor, where a bounded landing's differs from
  this one; no reader consumes this field"
  (`include/kds/wal/payload.hpp:916-919`).
- What is published is the fold over the cores, or the bound of WAL-AI-001
  (`src/server/superblock_checkpoint_anchor.cpp:88-125`). Neither is in the log.
- `CHECKPOINT_BEGIN`'s dirty table is cut to fit (`src/wal/checkpointer.cpp:41-42`),
  and its transactions are one core's.

At one core the pair would do. At eight, a point taken from it can lie past
another core's oldest undecided transaction.

### 2.2 A point that needs no pair `[design]`

The standby has replayed every core's records, so its carried state knows more
than any pair. It writes back every dirty page and syncs, then publishes page 0
in one image:

- **The redo start**, at the lowest of:
  - a record's LSN in the last segment applied, which is kept. Not the applied
    position itself: after a sealed segment that is the next one's boundary,
    which a scan refuses (`log_scanner.cpp:71-81`);
  - the first record scanned that names the oldest transaction not yet decided, a
    `CHECKPOINT_BEGIN`'s list included. `kBootstrapXid` is left out: it never
    logs a commit (`src/server/mount_recovery.cpp:59-62`) and would hold the
    point for ever;
  - the lowest record of a pending leaf;
  - the lowest start, over the assertions, of each one's last whole snapshot run.
    **And** §1.3 item 4's page half is applied as it goes: the snapshot is the
    directory's base and brings back no entry page, and without a base the
    assertion stays unrecovered (`assertion_recover.cpp:317-332`);
  - the record at which the oldest torn page was met.
- **`durable_lsn`**, at the end the scan returned. The segment's boundary is above
  it after a tail with no PAD, and analysis would refuse it (`analysis.cpp:252`).
- **`next_trx_id`**, past the highest id applied. The field exists; a mount raises
  it from the ids its scan meets only (`high_water.cpp:16`,
  `src/server/expeditor.cpp:1449-1451`).

Nothing is appended and no field is added; R5's order (pages before the point)
is the write order. A `CHECKPOINT_END` is then only a clock mark. The cost: the
point is held back by the longest open transaction, which
`txn_lifetime_ceiling_ms` bounds at 60 s of the primary's log, and by the age of
the oldest assertion snapshot. **This list was one term and two conditions short
until the review**; S1's sim cells, and not the list, are what shows it whole.

### 2.3 A page the standby itself tears `[reasoned]`

The primary logs a whole page on the first change after *its own* copy of the
page. The standby writes back at other moments. A power cut in the middle of a
standby's page write can leave a page with no whole image at or above the
standby's restart point. Its next start then refuses, by name (`redo.cpp:817`),
if the range names the page to redo; page 0, a map page, or a page only an
`ASSERT_*` record names is not covered by that refusal. The standby is lost.

| | form | cost |
|---|---|---|
| (a) | accept: the standby is seeded again from a backup | a backup and its replay, after a power cut on the standby. Whether `kill -9` alone can tear a page is not shown; S1 tests it |
| (b) | write each page twice, first to a side file | the standby's write volume doubled; new code on the write path |
| (c) | no moving point: Q5 (c) | the whole log replayed at every standby restart |

CLA proposes (a), stated in the manual, and sim cells for each of the pages
above.

### 2.4 Two effects of using the restore's layout

- **The first anchor published marks a restore complete**
  (`superblock_checkpoint_anchor.cpp:119` and on). A standby may publish only
  past the backup's stop, which §2.1 of the order already asks for.
- **The layout draws the fresh lineage** (`src/server/restore.cpp:57-59`). A
  standby keeps the manifest's, and then nothing in the volume says it is a
  standby: started without `--standby-from`, it would mount, undo and append
  under the primary's lineage. Something durable has to refuse that. CLA
  proposes a marker file beside the data file, written before the first apply
  and removed when promotion's lineage is durable; a superblock flag is the
  other form, and is a version move (Q5 (b)).

## 3. H3: the rate `[measured]`

One run, 8 cores, C02's mix, a 180 s window; the tables are the results file's.
The primary wrote 12.9 MB/s. Analysis and redo together, which a follower does
both of, ran at 167 MB/s with a 1 GiB pool and 36.9 MB/s with 64 MiB.

- Those two are the primary's rates at which a standby would fall behind, had
  they been read on a held device. The probe before the run read 4,382 syncs/s
  where the smoke run's had read 13,386, so this primary may have been slowed;
  an 8 s window of the smoke run wrote 15.6 MB/s.
- Not covered: more than one warehouse, a rested drive, a follower that also
  writes back for its restart points.
- **Most of a restore is not recovery**: 75.5 s of the warm restore's 93.1 s lie
  outside analysis, redo and undo, not broken down. A standby pays the layout
  once, but the completion checkpoint is in there and is promotion's (S4).

Q7 (b), redo over several cores, has no figure asking for it; S4's lag decides.

## 4. H5: a first reading `[measured]`

The three restores met 3 losers, wrote 0 compensations and spent 1.42 s, 1.38 s
and 3.90 s in the undo phase; the smoke run's met 8, wrote 69 and spent 0.71 s to
1.46 s. The time does not follow the compensations. A likely cause, not measured:
the losers' abort records are the first append after a sealed log, which rolls to
a new 64 MiB segment. S3 looks before S4 measures a promotion.

## 5. Q3 priced

| form | bytes an archived seal | what has to change |
|---|---|---|
| (a) the whole file | 64 MiB; at 60 s at most 1,440 seals, 90 GiB (96.6 GB) a day; the order's 92 GiB is an arithmetic error | nothing |
| (b) the bytes to the seal | what was written | every reader that takes a segment's size as 64 MiB: the log device, the restore's layout, B9a's scan, the archiver's comparison of a name already there |
| (c) the whole file, its tail as a hole | what was written, on a filesystem with holes | the archiver zeroes past the seal; with the body pool on, those bytes are an earlier segment's, so they are not zeroes today. An `archive_command` that copies plainly loses the hole |

`[measured]` At C02's rate a segment fills in 5.2 s, so a 60 s age never seals
one there: the 90 GiB is an instance writing little all day. CLA proposes (a):
it changes no reader, and the operator's `archive_command` can compress.

## 6. The open defects of §1.3 item 7

All three files stand and none is fixed: two make a mount refuse, one
(`mc-crash-run-reads-an-aborted-append.md`) reads wrong with its cause not
found. Each bounds a promotion as it bounds a crash mount. S0's crash mount and
three restores met none of them; the driver's 4 consistency checks passed on the
warm restore.

## 7. The perf archive

`db-perf-archive` at `1edfe08`: a text search of `reports/` finds no replay,
recovery or restore rate; one report that matched the search
(`ckdbs-v3.6.23/2026-12-08-c02-kds0027-kds0028/report.md`) was not opened.
C02's shape and settings were taken from its scenario and KDS config files.

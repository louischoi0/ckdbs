# Work order HA-AA-001 - a warm standby: a second instance that replays the primary's archived log without end, and opens on the operator's word

Status: **CLOSED 2026-12-31 (KST), S0 to S5 landed on `dev`** (§7). Opened
2026-12-28 (KST); S1 to S3 opened by the operator 2026-12-31 (KST) (§4a: Q0, and
Q5 as amended after S0 refuted H2 as written). The contract is
`docs/spec/standby.md`. **The standby is a replica
with two options of its own, reads and promotion** (§0.1, `[operator]`,
`raft-marks-2026-12-31.md` §1); this order builds promotion, and reads are
HA-AD's. Written 2026-12-26. New category `HA`, new letters
(`docs/rules/rule-document-ids.md` rules 2.1 and 2.3; the category's row is
added by the commit that adds this file). **It takes over the standby arm
of EJ** (`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md`,
written 2026-11-28, never opened): EJ's H0 and H1, its rules EJ-R4 to
EJ-R6 and its items EJ-Q5 and EJ-Q6 are restated here, and EJ keeps the
feed. CM (`instructions/milestones.md`, `branch-only`, 2026-11-02, "a
physical standby: the one log shipped and replayed without end") has no
order and no branch on `origin`; nothing of it was read.

Written by CLA in a claude.ai session on `ha-aa-001-warm-standby`, a
branch of the session's clone, from `05ee74ad9` (`origin/dev`, one merge
past `v3.7.6`), documents only, on the operator's word of 2026-12-26 (KST),
given in Korean and rendered in `raft-marks-2026-12-26.md` §1. **Nothing
was built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1`, `H1` are `HA-AA-001-S0`, `-R1`, `-Q1` and this order's `H1`.

Tags: `[source-read]` read by CLA at `05ee74ad9` with `path:line`;
`[design]` CLA's proposal, unbuilt; `[assumed]` unverified; `[operator]`
the operator's word; `[quiet-wrong]` a rule whose breach is a wrong answer
with no error.

Related: `docs/spec/backup.md` (B1, B2, B6a, B11 to B14a, §5);
`docs/spec/wal.md` §3, §4.1, §12, §13; `docs/spec/txn.md` §1, §4.1;
`docs/inflight/known-gaps.md` KG-142; `docs/inflight/bugs/`;
`docs/conceptnotes/cn9-dedicated-mirrored-wal-device.md` (the same host's
second device, not this order's).

## 0. What HA-AA-001 is

`[operator]` On 2026-12-26 the operator asked what the engine lacks, in a
production OLTP environment, beside Oracle and PostgreSQL. CLA's answer
put first that nothing stands by: an instance that is lost is served again
only by its own restart or by a restore. The operator then asked for a
milestone on availability.

`[design]` This order builds the least thing that makes the loss of a
host survivable in minutes and not in a restore's length: **a warm
standby**. A second `kds_server`, on another host, is laid out from a
backup, then applies each segment of the primary's log as the archive
delivers it, and serves nothing. When the operator says so it finishes
recovery - undo, a checkpoint, a fresh lineage - and opens as an ordinary
instance. Two figures are the order's product, and its close states both
as measured:

- **what a failover can lose** (the recovery point): today one unsealed
  64 MiB segment with no bound in time (§1.3 item 4); with this order, a
  bound the operator sets in seconds;
- **how long a failover takes** (the recovery time): the promotion's undo
  and checkpoint, where today it is a restore from the backup's start.

It is the first order of a sequence, and the rest are named in Q8 and
written only on the operator's word: the log's tail shipped as it becomes
durable, a commit that waits for the second copy, reads served by a
standby, and what decides and announces a failover.

### 0.1 One replica, two options `[operator]`

Marked 2026-12-31 (KST). The operator proposed that the standby be a **read
replica**, able to answer reads, and that whether it may become the primary
be a separate setting. There is one role, the replica, and no second kind of
server:

| reads | may be promoted | what it is |
|---|---|---|
| on | off | a read replica: queries and reports taken off the primary |
| on | on | the same, and the failover target |
| off | on | the warm standby §2 describes |

`[design]`, CLA's, in what follows:

- **"May be promoted" is an eligibility and not an act.** `PROMOTE` is
  refused by name where it is off. Where it is on, the operator still says
  when (R9); no replica promotes itself.
- **The two options are independent** and each is a boot key; their names and
  defaults are S1's to propose. S1 lays the role out with both.
- **Reads cannot be turned on in this order**: the key is refused by name at
  boot until HA-AD has built what a read needs. R2 holds unchanged until then.
- Where this file says *standby* it means a replica, whichever options it has.

**The sequence** `[operator]`, each its own order, HA-AB and HA-AD not yet
written:

| | order | what it adds |
|---|---|---|
| 1 | **HA-AA-001**, this one | following, the restart point, promotion and its option |
| 2 | **HA-AB** | the log's tail shipped as it becomes durable. Until then a replica is behind by a segment's fill or `wal_seal_interval_s`, and the archive's pass: too far for most reads |
| 3 | **HA-AD** | reads on a replica, and the option that allows them |

What HA-AD has to answer, named here so that S1 to S3 close none of it off
`[design]`:

- **Visibility while the log is applied** `[quiet-wrong]`: §1.3 item 5's
  floor rests on aborted writes undone before serving, which a replica has
  not done. A read there needs a view made from the replay: the transactions
  undecided at the applied LSN, and older versions by the undo records the
  log carries (`kUndoWrite`, `include/kds/wal/record.hpp`). `[assumed]` to be
  enough; not proven.
- **A long read against the replay**: the primary recycles a version the
  replica's reader still needs. The replay waits, or the read is cancelled.
- **DDL replayed under a reader**: its schema, kept parses and plans.
- **The replay's rate with readers beside it**: S0 read 2.9 times the
  primary's with a 64 MiB pool (census §3), before any reader.

## 1. The tree as read `[source-read]`

### 1.1 Nothing stands by

- "An object-storage target, parallel copy, concurrent backups, a logical
  dump and a streaming standby are not built" (`docs/spec/backup.md:308-310`;
  `docs/inflight/known-gaps.md:3749`, KG-142).
- Replication is named as later work only: "the sealed-segment/stream tap
  is the future log-shipping source. No format concession needed now; the
  constraint is only 'never break §4 self-description'"
  (`docs/spec/wal.md:249`), and the transaction's 10 seconds are the input
  of "later the WAL-replication ack timeout" (`docs/spec/txn.md:14-17`).

### 1.2 What a standby can be made of

- **Restore is mount recovery, with no second redo** (B1,
  `docs/spec/backup.md:9-13`): a backup is a start, a stop, a data file and
  the log between; the mount recovers from the start like a crash mount.
- **The archive already ships every sealed segment, in order, never
  skipping one**: the archiver's thread reads the durable LSN and takes
  every segment below the durable LSN's
  (`include/kds/server/wal_archive.hpp:31-38`;
  `src/server/wal_archive.cpp:140`), a failure is retried, and the engine
  refuses writes by name while archiving fails and the log's filesystem
  runs short (B11, B13, `docs/spec/backup.md:209`, `:249`).
- **A restore already reads the archive past the backup's stop**, under
  the backup's lineage, to an LSN, a time or `latest` (B14, B14a,
  `docs/spec/backup.md:259`, `:272`), and can recover and exit without
  serving (`--restore-only`, `src/server/main.cpp:222-224`, `:526`).
- **Every archived name carries the lineage, and a restore draws a fresh
  one** (B12, `docs/spec/backup.md:244`;
  `include/kds/server/restore.hpp:126-135`), so a restored instance never
  writes over the original's history.
- **A `CHECKPOINT_END` carries a wall-clock time** (B14a,
  `docs/spec/backup.md:272`), so a reader of the log can say how old the
  point it has reached is, at the checkpoint cadence's resolution.

### 1.3 What stands between a restore and a standby

1. **Recovery runs once and ends.** Core 0 runs analysis, redo and undo
   over the whole log before any peer is built, then writes a completion
   checkpoint (`docs/spec/wal.md:221-230`;
   `include/kds/server/mount_recovery.hpp:28-30`). The driver takes one
   device and returns one report
   (`include/kds/wal/recovery.hpp:131-133`); nothing carries analysis's
   dirty-page and transaction tables from one call to a later one.
2. **Redo without undo is refused, on purpose**: "redo restores
   uncommitted writes, and a surviving one reads as *committed* on the
   next boot", so a stream with losers and no undo phase fails the mount
   (`include/kds/wal/recovery.hpp:30-38`). A standby between two segments
   is exactly that state, held on purpose.
3. **Undo and the completion checkpoint append to the log**: undo emits
   its compensations "as ordinary logged page mutations"
   (`docs/spec/wal.md` §12 item 3). A copy that undid, or checkpointed,
   would hold records the primary's log does not, at LSNs the primary's
   next segment also uses. So a standby may do neither until it stops
   following, and a standby's restart has no anchor of its own to resume
   from: the only anchor a restore writes is the backup's start (B2, B4,
   `docs/spec/backup.md:15-24`, `:35-37`).
4. **The loss has no bound in time.** A segment reaches the archive only
   sealed, and a segment is sealed by a roll at 64 MiB - "a constant and a
   property of the volume, not a setting" (`docs/spec/wal.md:60`) - or by
   `BACKUP STOP` (`WalStream::AppendAndSeal`,
   `include/kds/wal/stream.hpp:413`; B7, `docs/spec/backup.md:80`).
   `WalStream::Seal` exists (`include/kds/wal/stream.hpp:430`); no boot
   key of `manual/server/server.md` §3 seals a segment at an age, and a
   search of `src/`, `include/`, `docs/spec/` and `manual/` for one found
   none. A primary that writes little keeps its last commits on its own
   host for as long as the segment takes to fill.
5. **Nothing may be read from a copy that is still applying.** Below the
   visibility floor the answer is "committed" with no lookup, "*only*
   because an aborted transaction's page changes are physically undone ...
   before the database is served. That is the load-bearing assumption of
   the whole design" (`docs/spec/txn.md:740-746`). A standby has undone
   nothing.
6. **A promoted standby is a restored instance in what it lacks**: the
   free map is repaired by recovery, every Waystone trail is discarded and
   every Cabin set, statistic and access record starts empty (B6a,
   `docs/spec/backup.md:62-78`). Its first minutes are a cold instance's.
7. **Recovery's open defects are promotion's.** A promotion is recovery's
   undo and nothing else (B1), so
   `docs/inflight/bugs/mount-undo-finds-no-leaf-for-a-row-after-io-faults.md`
   and `mount-undo-refuses-a-stale-page-of-another-class.md` (a refused
   mount) bound what a promoted instance can be trusted with, as they
   bound a crash mount.

### 1.4 What is measured

Nothing, by this order. The perf archive (`db-perf-archive`) was not read
for it: the session reached the archive's index page only. S0 reads it
before it measures anything (`CLAUDE.md`, Working Rules).

## 2. The design, and what it rests on `[design]`

None of it is built, and S0 judges each hypothesis before S1 starts.

### 2.1 The standby

- **Laid out as a restore, and the lineage kept.**
  `kds_server --standby-from <backup_dir> --standby-archive <dir>
  [<data_file>]` lays a backup (or a chain, B17) out as `--restore-from`
  does and recovers to the backup's stop, so B2 holds as it does today.
  It then follows: the layout's fresh lineage is **not** taken, and the
  volume keeps reading `kds-<primary's lineage>-<segment>.log`.
- **The apply loop.** For each next segment number, in order: wait until
  the archive holds the name; check every record of it under the
  segment's key and the volume's identity, as B9a's scan does; redo it;
  advance the applied LSN. A missing segment is waited for, a damaged or
  foreign one stops the loop and is named; none is skipped (R1).
- **A restart point, written without appending.** At a replayed
  checkpoint the standby writes back the pages its redo dirtied and
  publishes page 0's anchor at that checkpoint's redo start, so its own
  restart, or its promotion, replays from there and not from the backup.
  Nothing is appended to its log (§1.3 item 3).
- **It serves no page** in this order; reads are HA-AD's option (§0.1). No
  listener of the instance opens. What an operator reads and says is Q4's.

### 2.2 The bound on what is lost

`wal_seal_interval_s` (a boot key; `0`, the default, off): when the
current segment holds a record and its first record is older than the
interval, core 0's tick seals it, and the archiver takes it as it takes
any sealed segment. The key is refused at boot where no archive is set.
What the archive receives for an early-sealed segment is Q3's.

### 2.3 Promotion

On the operator's word and never unasked, and only where the replica's
option allows it (§0.1): stop following at the end of
the last whole segment applied; draw a fresh lineage **before anything is
appended** (B12); run recovery's undo over the losers the applied log
left, the assertion pass and the completion checkpoint, exactly as a
mount does; discard advisory state (B6a); build the peers and open the
listeners. The reply names the LSN reached, the time of the last
checkpoint mark below it, and every archived segment that was present
and not applied.

**Nothing in the engine stops the old primary.** The fresh lineage keeps
the two logs apart (EJ-R5); it does not keep clients apart. Stopping the
old primary, or cutting it off, before the standby is promoted is the
operator's act, and the manual says so in those words. An old primary
does not rejoin: it is re-seeded from a backup of the new one.

### 2.4 Hypotheses

- **H1. Redo can stop at a segment's end and resume at the next**, with
  analysis's tables carried across and no undo between, and the pages
  then hold a prefix of the primary's log as a crash at that LSN would
  leave them. Refuted if any redo or analysis step reads the log's end as
  the instance's end (the torn-tail rule, the high-water repair, the page
  floor).
- **H2. A restart point can be published with no record appended**: the
  anchor's fields can be taken from a `CHECKPOINT_BEGIN`/`END` pair read
  from the log, once every page dirtied below the pair's redo start is
  written back. Refuted if the anchor's validity rests on a record the
  publishing instance itself appended, or if it needs a superblock field
  (Q5).
- **H3. One core's redo keeps up with the primary's log**: on this host,
  seconds of C02's log applied per second of apply is above 1 with the
  primary at 8 cores. Refuted, the standby falls behind without bound
  under load and the order stops at S0 with that figure.
- **H4. Sealing at an age costs the primary nothing a cell can read** at
  60 s under C02, in throughput and each transaction type's p99.
- **H5. A promotion's length is its undo and its checkpoint**, bounded by
  what `txn_lifetime_ceiling_ms` lets a loser write, and is seconds.

## 3. Rules

- **R1 `[quiet-wrong]`. A standby applies the primary's log and nothing
  else**: segments of the lineage it was laid out under, of the volume's
  identity, in segment order, each checked whole before a record of it is
  applied. A gap is waited for and never passed; a segment of another
  lineage or volume is refused by name.
- **R2 `[quiet-wrong]`. A standby answers no statement that reads a page
  before its promotion completes** (§1.3 item 5). What it answers before
  then is read from memory the apply loop publishes.
- **R3 `[quiet-wrong]`. A promoted instance holds exactly the
  transactions whose commit record lies in the log it applied, each
  whole** (EJ-R4): promotion is recovery's own undo and no second one
  (B1). A difference between a promotion and a crash mount at the same
  LSN is a defect.
- **R4. The fresh lineage is durable before promotion's first append**,
  and after it no segment of the old lineage is applied, whatever the
  archive then holds (EJ-R5).
- **R5. A crash of the standby at any point of the apply loop, of a
  restart point or of a promotion resumes to the same state**: a restart
  point never names a redo start above a page not yet written back, and
  a promotion interrupted after R4's lineage is a crash mount of the new
  lineage.
- **R6. The bound is stated as what it is.** With
  `wal_seal_interval_s = n`, a commit made durable on the primary is in a
  sealed segment within `n` seconds and in the archive one archive pass
  later, while archiving succeeds; while it fails, what bounds the loss
  is B13's refusal and not `n`. Where the archive's bytes are is the
  `archive_command`'s or the filesystem's, and no rule here speaks for
  it.
- **R7. A primary with the key off pays nothing**: no branch on a
  commit's path, no timer armed, no record written
  (`docs/rules/rules.md` §3a's "a switched-off consumer collects
  nothing", applied to a setting).
- **R8. The log's self-description is not broken** (EJ-R6,
  `docs/spec/wal.md:249`): no record kind is added for a standby's sake,
  and a superblock move is made only on the operator's mark (Q5).
- **R9. A failover is the operator's decision.** The engine detects no
  failure of another host and promotes nothing on its own.
- The standing rules, as DT's order lists them. S0's and S4's runs read
  the perf archive first and run under the method the operator names
  (`DEV-FIXED`, `DEV-GATED`, `DEV-ASIS`, `DEV-TMPFS`).

## 4. Items for the operator (HA-AA-001-Q), CLA's proposals

Every item is unmarked.

| | item | options | CLA proposes |
|---|---|---|---|
| Q0 | Is the order opened, and how far? | (a) S0 to S3 in one run, stopping at S0 if H1, H2 or H3 is refuted; (b) S0 only; (c) not opened | (a) |
| Q1 | The category `HA`, and EJ's standby arm moved here | (a) as written: EJ keeps the feed and its header says so; (b) the standby stays EJ's and this order is withdrawn | (a) |
| Q2 | What bounds the loss in this order | (a) a segment sealed at an age, off by default; (b) nothing: the bound waits for the tail's shipping (Q8); (c) the tail's shipping first, in place of this order's S2 | (a) |
| Q3 | What the archive receives for a segment sealed early | (a) the file whole, 64 MiB a seal (at 60 s, about 92 GiB a day while the primary writes); (b) the bytes up to the seal, which a restore and a standby must then read as a whole segment | decided on S0's figure; (a) until then |
| Q4 | What a standby answers before promotion | (a) an `admin` session on the KWP port answering `SHOW STANDBY`, `PROMOTE`, `STOP` and `PING`, every other statement refused by name; (b) no session: status in the server's log, promotion by restarting with `--promote` | (a) |
| Q5 | A standby's restart point | (a) page 0's anchor published from a replayed checkpoint pair, no superblock move if H2 holds as stated; (b) a superblock field for it, a version move marked here; (c) none: a restarted standby replays from the backup's start | (a) |
| Q6 | Promotion where the archive's end is not whole (a gap, a damaged segment) | (a) promote to the end of the last whole segment applied and name what was left; (b) refuse until the operator names an LSN | (a) |
| Q7 | The standby's cores | (a) the apply loop is core 0's alone, as recovery is, and peers are built at promotion; (b) redo spread over cores | (a); (b) only if H3 is refuted |
| Q8 | Which order follows | (a) HA-AB, the log's tail shipped as it becomes durable (EJ's H2 without the wait): the loss from seconds to the network's delay; (b) HA-AC, a commit that waits for the second copy - a new durability class, the operator's to name (EJ-Q6); (c) HA-AD, `READ ONLY` sessions on a standby (§1.3 item 5); (d) HA-AE, what decides a failover, fences the old primary and redirects clients | (a), written on the operator's word |
| Q9 | A single instance's own availability: a torn page 0 or map page refusing the mount, the open defects of §1.3 item 7, the replay range above one core (KG-034) | (a) outside this order, each its own file's; the close names them as what limits a promotion; (b) a second `HA` order written now | (a) |

## 4a. Where the items stand after S0

**Q0 and Q5 are marked by the operator, 2026-12-31 (KST)**, as CLA proposed
them below, with §0.1's replica and its sequence. **Every other item is still
CLA's proposal, unmarked.** S0 was opened and its method chosen by CLA under auto
gate (runner run 1798403517820); the operator turned the auto gate off on
2026-12-28 (KST). `census` is `ha-aa-001-s0-census.md`.

| item | CLA proposes | S0's reading |
|---|---|---|
| **Q0** | **marked** `[operator]`: go on to S1 to S3, with Q5 as amended below | H2 is refuted as written, so (a)'s own words stop here; H1 and H3 are not |
| Q1 | (a) | - |
| Q2 | (a) | - |
| Q3 | (a) the whole file | 90 GiB a day (the order's 92 is an arithmetic error), and only for an instance that writes little; (b) changes four readers (census §5) |
| Q4 | (a) | - |
| **Q5** `[quiet-wrong]` | **marked** `[operator]`: (a) amended: page 0's anchor, computed from the standby's own state and not from a replayed pair, with the transaction-id ceiling in the same image; no new field, no superblock move | the pair does not carry the fields above one core (census §2.1, §2.2) |
| Q6 | (a) | - |
| Q7 | (a) one core, provisional until S4's lag | H3 is not refuted; the figure is indicative (census §3) |
| Q8 | the sequence **marked** `[operator]`: HA-AB, then HA-AD (§0.1). HA-AC and HA-AE keep no place in it | - |
| Q9 | (a) | - |

Two questions the items do not name, both S1's:

- **A page torn by a power cut on the standby itself**: CLA proposes that the
  standby refuses by name and is seeded again (census §2.3 (a)).
- **What stops a standby's volume from being started as an ordinary server**
  `[quiet-wrong]`: CLA proposes a marker file beside the data file (census §2.4).

### Adopted in S1

Each is **CLA's proposal, adopted under auto gate (runner run 1798692757687)**,
and not the operator's mark. Q2, Q3, Q4, Q6 and Q9 are left to the stages that
need them.

| what | adopted |
|---|---|
| Q1 | (a): the standby is this order's |
| Q7 | (a): one thread applies, provisional until S4's lag |
| **A page the standby tears** `[quiet-wrong]` | **Not the census's (a), a smaller loss at no new write**: the restart point is also held at the begin record of the checkpoint run completed before the newest one began, so the log a restart replays holds the page's whole image, by the argument a primary's own landing rests on (`Checkpointer::BoundedAnchorRecord`). A tear of page 0 or of a map page, which no record describes, still refuses by name and is seeded again, as a server's does. A primary whose anchor publish failed leaves a run whose images are not all there; a tear met then refuses by name too |
| What keeps a standby's volume from being served `[quiet-wrong]` | `<data_file>.standby`, durable before the layout writes a byte, `laying-out` and then `following`; `Expeditor::Open` refuses a data file that has one, an unreadable one included. Following is refused without it, or while another process follows |
| **The lineage** (§2.1, R4) | **The layout's fresh lineage is kept in page 0**, and the one followed is the marker's, where §2.1 has the volume keep the primary's. R4's condition then holds from the layout on: no state of the volume can append or archive under the primary's lineage. S3 decides whether a promotion draws another |
| The options (§0.1) | `standby_promotable`, default `on`; `standby_reads`, default `off`, and `on` refused `NotImplemented` by name. Neither acts yet: S3 reads the first, HA-AD the second |
| The command line | `--standby-from <backup_dir> --standby-archive <dir>` lays out and follows; `--standby-archive <dir>` alone follows again. `--restore-data` and `--restore-incremental` apply to the first; every other mode is refused beside them |

### Adopted in S2

Each is **CLA's proposal, adopted under auto gate (runner run 1798698831085)**,
and not the operator's mark. Q4, Q6 and Q9 are left to the stages that need
them.

| what | adopted |
|---|---|
| Q2 | (a): a segment sealed at an age, off by default |
| Q3 | (a): the archive receives the file whole. The seal changes no reader; the order's own price is S0's 90 GiB a day at 60 s, for an instance that commits all day and fills no segment |
| **The age is a commit's and not a record's** (§2.2 says "holds a record") | A seal moves the log to a segment boundary, which the checkpoint cadence reads as log written, and the run that follows writes records. Sealed for those, an instance nobody writes to would seal without end. R6 speaks of commits, and holds |
| **The seal also creates the next segment** | The archive takes what lies below the durable point's segment, so a segment sealed and not left would wait for an append that a quiet primary never makes |
| **Nothing is sealed ahead of the archive** (R6's "within `n` seconds") | While an earlier segment waits, the current one is sealed late: it would arrive no sooner, and an archive that is down would be owed 64 MiB an interval more, filling the log's filesystem toward B13's refusal. **R6 is narrower by this**: where a pass takes longer than `n`, the bound is the passes owed and its own. Two more cases R6 does not name: a statement holding core 0's reactor delays the seal, and a stopped server seals nothing |
| What a mount leaves in the segment | taken as half the interval old, since its age is not known: one segment a restart |
| The method of H4's run | `DEV-GATED`, with an arm at 1 s beside the row's 60 s: at C02 a segment fills in 3 to 5 s, so 60 s never seals one there (census §5) |

### Adopted in S3

Each is **CLA's proposal, adopted under auto gate (runner run 1798702947865)**,
and not the operator's mark. Q9 is left to the stage that needs it.

| what | adopted |
|---|---|
| Q4 | (a): a session on the KWP port with the server's own TLS and SCRAM, answering `SHOW STANDBY`, `PROMOTE`, `STOP` and `PING`. The first three need `admin`; every other statement is refused `Unsupported` with its byte position |
| Q6 | (a): promoted to the end of the last whole segment, and what is left is named with its reason |
| **An archive that cannot be read promotes nothing** (narrower than Q6) `[quiet-wrong]` | An I/O error or a directory that is not there says nothing of where the log ends, and a promotion cannot be taken back: `PROMOTE` is refused and the standby follows on. So is it where a segment listed at the asking has gone since. An archive empty from the start is not told apart from one with nothing left; the manual says so. A gap, a damaged and a foreign segment are the ends Q6 speaks of |
| **What is applied first** | what the archive held when `PROMOTE` was asked, so a primary still archiving cannot hold the promotion off |
| **A promotion draws a lineage of its own** (§2.1's open question) | The layout's has been in page 0 through every restart, so a copy of the standby's files promoted apart would archive under the same name. The draw is in the last restart point's page-0 image, before the first append (R4) |
| **The marker's removal is the promotion** (R3, R5) | Before it a crash leaves a standby, after it a crash mount of an ordinary volume. Undo and the checkpoint are that mount's own |
| **A refused segment halts, and does not end the process** (S1 ended it) | `SHOW STANDBY` has to be able to say why. Asked for again every 10 s, so a whole copy put in its place is taken |
| `PROMOTE`'s reply | sent once the promoted server listens; the session then ends, and the client connects again |
| What a promoted server needs of the machine, its TLS files and its users file | checked when the standby starts, not at the failover |

### Adopted in S4

Each is **CLA's proposal, adopted under auto gate (runner run 1798706495023)**,
and not the operator's mark. Q9 is left to the close.

| what | adopted |
|---|---|
| The method | `DEV-GATED`, as S2's: both servers, the log and the archive on the host's one drive |
| The interval | 5 s. C02 fills a segment in 3 to 5 s, so the interval and the fill both seal there; a second cell without C02 has the interval seal alone |
| **"Answered before the last archived seal"** | answered before the append point was last seen at or below the end of the archive's last whole segment, sampled every 50 ms and asked for before it is read: no commit past the seal is ever owed. Later ones may be there or not, and only as a prefix |
| The multi-core history check on a live server | `tests/bs/history.hpp` over a history its clients recorded, by `tools/history_check.cpp`, which the drill compiles: no build input changes |
| A miss of R6 | reported at the end of the drill and not at the cell: a slow drive misses it with the engine right |

### Adopted in S5

Each is **CLA's proposal, adopted under auto gate (runner run 1798709258348)**,
and not the operator's mark.

| what | adopted |
|---|---|
| Q9 | (a): a single instance's own availability is outside this order. KG-553 names what limits a promotion |
| The method of the overhead A/B | `DEV-GATED`, as S2's and S4's; the opening commit is `12aa20ea7`, from which S1's code was cut, since what `dev` took between S0 and it is other milestones' |

**What S1's rules do not see** `[source-read]`, each to be carried by the
stage named:

- A segment's header carries the volume's identity and no lineage. The
  lineage is read from the file's name alone, so a segment of a restored
  sibling copied under this lineage's name is accepted. S5's document says so.
- The marker is found by the data file's real path: a symlink is followed, a
  hard link or a data file moved without its marker is not. Only a flag in
  page 0 closes that (Q5 (b), a superblock move).
- **S3 promotes only from a replay whose start succeeded** `[quiet-wrong]`: a
  mount's redo passes over the `ASSERT_*` records, so an entry page the
  standby tore, named by those alone, would be served as it is by a mount
  that did not go through the standby's own start first. S3 also removes
  `<wal_dir>/incoming`.
- Pages freed on the primary stay allocated on the standby: a free is not
  logged. They cost space, and `sys.volume_census` counts them after a mount.
- An assertion snapshot that lands between `ASSERT_DROP` and the drop's
  eviction holds the restart point for up to 128 checkpoint runs: log kept,
  no answer changed.

**The method of S2's and S4's runs** was the operator's to name; each ran under
CLA's proposal, above.

## 5. Stages

Tag groups, fixed here: **S0 to S2**, then **S3 to S5**. A superblock
move under Q5 (b) makes the close's tag a `y` raise.

| stage | what | ends in |
|---|---|---|
| **S0** | The census and the premise, no engine code. Read the perf archive. H1 and H2 read against `src/wal/analysis.cpp`, `redo.cpp`, `recovery.cpp`, `high_water.cpp` and the anchor's publish. EJ's H0 run once on this host in `build-release`: a backup, C02's mix with `archive_dir` set, `--restore-from ... --restore-target latest --restore-only`, reporting a segment's fill time, the log's seconds applied a second (H3) and the restore's length. Q3's two forms priced | `ha-aa-001-s0-census.md`; a results file under `bench/<version>/` named by `git describe --tags`; a verdict on H1 to H3; the stop of Q0 |
| **S1** | The apply loop and the restart point (§2.1) behind `--standby-from`, with no session. Sim cells: a standby crashed at every operation of an apply and of a restart point resumes to the pages a crash mount of the primary's log at that LSN holds (R5, H1); a foreign, damaged and missing segment (R1) | the suite and the sim corpus |
| **S2** | `wal_seal_interval_s` (§2.2): the tick's seal, the boot refusals, Q3's form as marked. H4 read at C02 | the suite; a results file |
| **S3** | Promotion (§2.3) and Q4's surface: the lineage before the first append (R4), undo, the checkpoint, the listeners; a promotion crashed at every operation (R5); `SHOW STANDBY`'s fields - the applied LSN, the last mark's time, the segment awaited, segments present and not applied | the suite and the sim corpus |
| **S4** | The drill (`tools/ha_drill.py`, beside `br_drill.py`): a primary under C02 with a seal interval, a standby following, `kill -9` of the primary, `PROMOTE`. Checked: every commit answered before the last archived seal is present (R3, R6), the multi-core history check on the promoted instance, the bound of R6 held. Reported: the loss in seconds and in commits, the promotion's length (H5), the standby's lag over the run | a results file; the two figures of §0 `[measured]` |
| **S5** | The close: `docs/spec/standby.md`, `backup.md` §5 and `wal.md` §13's sentence; `manual/server/standby.md` with the failover procedure and §2.3's warning; `known-gaps.md` (KG-142 narrowed, what S4 did not cover, §1.3 item 7's files named); the overhead A/B on the primary, opening commit against closing commit, with the archive off and on | the operator's word on landing; the tag |

## 6. What HA-AA-001 does not do

- No automatic failover, no failure detector, no election, no witness.
- No fencing of the old primary and no client redirect: a client is
  pointed at the promoted instance by whatever names it today.
- No commit that waits for a second copy: `strict`, `group` and `relaxed`
  promise what they promise now (EJ-Q6).
- No statement served by a standby, `READ ONLY` included: HA-AD's (§0.1).
- No shipping of an unsealed segment's bytes, and no network protocol of
  the engine's own: the archive's transport is the operator's.
- No rejoin or rewind of an old primary, no cascade, no second standby
  proven (nothing forbids two readers of one archive; no cell runs two).
- No multi-primary, no sharding, no logical replication, no change feed
  (EJ's).
- No fix to recovery's open defects (§1.3 item 7), and nothing of CN-9's
  mirrored log device.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-26

On `ha-aa-001-warm-standby` from `05ee74ad9`, on the operator's word. No
stage is opened and no code is written. H1 to H5 are `[design]` until S0
reads and measures them; §2.2's 92 GiB a day is arithmetic (64 MiB a seal,
1,440 seals a day), not a measurement. The category row, the register's
row, the series index's row, the day's raft marks and one sentence in
EJ's status header are in the same commit.

### S0 - the census and the premise, 2026-12-27 and 2026-12-28

On `wf-ha-aa-001` from `e28aad680` (`v3.7.8-53-ge28aad680`), no engine code.

- [refuted] H2 as written; H1 and H3 are not refuted, H3 on an indicative
  figure (census §0; `bench/v3.7.8/results-ha-aa-001-s0-v3.7.8-53-ge28aad680.md`).
- Reviewed by `critics-developer`, 11 findings and 3 cuts, all applied. The
  heaviest: the restart point as first drafted lost the transaction-id ceiling
  and an assertion condition, and named a redo start no scan accepts.
- **Suite: not executed in S0.** No build input changed: `src`, `include`,
  `tests`, `sim`, `contrib`, `cmake`, `scripts` and `CMakeLists.txt` equal
  `777f23c4f`'s, whose full suite read 0 failed of 6,451 (2 skipped, 2
  disabled; TYPE-AB-001-S4). `tools/` gains one driver.
- Overhead not measured; measured at the milestone's close.
- Budget: about 14 of 25 minutes, building included.
- Landed on `dev` 2026-12-31, on the operator's word.

### Marked 2026-12-31 (KST): Q0, Q5, and the replica

Documents only. The operator marked Q0 and Q5 as §4a proposes them, that the
standby is a replica with reads and promotion as separate options, and the
sequence HA-AA-001, HA-AB, HA-AD (§0.1). Nothing was built, no suite was run,
nothing was measured and no `critics-developer` review was made. Not settled:
Q1 to Q4, Q6, Q7 and Q9; the two questions under §4a's table; the options'
names and defaults; an automatic promotion, which stays outside (§6).

### S1 - the apply loop and the restart point, 2026-12-31

On `wf-ha-aa-001` from `12aa20ea7` (`v3.7.11-38-g12aa20ea7`).

- [implemented] Analysis and redo carried from one segment to the next
  (`wal::AnalysisFold`, `wal::RedoPass`; a mount's `Analyze` and `Redo` are
  wrappers over them), `server::StandbyReplay` with its restart point,
  `server::FollowArchive` behind `--standby-from` and `--standby-archive`,
  the marker that keeps the volume from being served, and the two options.
  It appends nothing and opens no port.
- [implemented] The restart point is the lowest of five terms: the last
  applied record, the first record of each undecided transaction, the last
  mention of each pending leaf, each assertion's last whole snapshot, and the
  begin of the checkpoint run completed before the newest one.
- [verified] Three of those terms, the redo of assertion pages and the
  transaction-id ceiling have a control each: with the heal term, the
  transaction term, the assertion term, the redo of assertion pages or the
  ceiling taken out, a cell of its own fails.
  The pending-leaf term and the last applied record have none.
- [verified] The crash cells: a power loss at each of the 54 writes and
  syncs of a pass of five restart points, the next start compared page by
  page with a crash mount's redo of the same log
  (`tests/standby_replay_test.cpp`). Which unsynced writes persist is drawn
  once a point, not enumerated. The uncrashed standby, promoted, is compared
  statement by statement as well. A foreign or damaged segment stops it by
  name and a missing one is waited for. Under
  `--backup` the simulator checks a standby at each seed, crashed twice.
- [verified] End to end, `build-release`, by hand: a 4-core primary under
  C02's mix and an asserted table, a standby laid out from a backup taken
  under that load and killed with `kill -9` 16 times over 15 segments. Put
  beside a restore of the same archive to `latest`, 16 of 16 statements and
  the driver's four checks agree, and the same row is refused by the
  assertion. The marked volume was refused by a server. No figure of it is a
  measurement.
- Reviewed by `critics-developer`. Four fixed: the marker went unseen
  through a symlinked data file `[quiet-wrong]`; a `wal_dir` that is its own
  mount point could apply no segment; a build without TLS did not compile; a
  comment claimed a stop is heard during the layout, and it is heard between
  segments. One cut of three applied. **Rejected**: dropping the pending-leaf
  term, because a peer's completion checkpoint at a mount lists no leaf and a
  promotion then would leak one; and one scan a segment where there are two,
  because `Apply` would then rest on its caller having checked.
- **Suite: green**, Debug, `-LE bs-nightly`: 6,686 passed, 2 skipped, 2
  disabled, 0 failed. `scripts/sim.sh`: 359 runs, 0 failures,
  the multi-core smoke among them.
- Not covered: a sanitizer build, a build without TLS past the one file, a
  standby fed from `ckdbs-sim-mc`. What the rules do not see is in §4a.
- **Overhead not measured; measured at the milestone's close.**
- **Budget: over.** About 70 minutes of building and tests against the 25 of
  a stage (Estimate, the earlier runs not totalled). The first replay cells
  passed with any one rule taken out and were built again, and the
  suite ran twice, the crash cell having first drawn 24 points where the row
  asks for every one. Nothing gated was cut.

### S2 - a segment sealed at an age, 2026-12-31

On `wf-ha-aa-001` from `1436ca885`; S1 was merged into `dev` as `085af4e7e`.

- [implemented] `wal_seal_interval_s` (`wal/seal_age.hpp`,
  `WalStream::SealAndRoll`): core 0's tick seals a segment that has held a
  commit for the interval and creates the next, so the archive takes it. Off by
  default with no tick armed (R7), refused at boot without an archive. The
  contract is `docs/spec/backup.md` B11a; what was adopted is in §4a.
- [verified] One commit on an idle 8-core server, `kill -9`, a restore through
  the archive: the row is there with the key at 2 s and absent with it off.
- [error] The age was counted from the server's start and not from the commit:
  the scheduler runs a copy of a periodic callback, so the state captured in it
  was lost at every tick. The cells written before passed, since a seal that
  comes early still comes; the `wal_append_lsn` of an idle server showed it.
  The state is a member now, and a cell fails if a seal comes early.
- [verified] Two rules have a control each: judged by any record instead of a
  commit, an idle instance keeps sealing and its cell fails; with the archive's
  gate out, an archive that is down is owed a segment an interval and its cell
  fails.
- [measured] H4 not refuted, `DEV-GATED`: C02 reads 4,997 tps at 60 s against
  4,809 off, 3 cells each that spread 17 to 22 %, and 60 s sealed nothing there. At
  1 s, 30 seals in 55 s, 2,960 tps, 38 % less
  (`bench/v3.7.11/results-ha-aa-001-s2-v3.7.11-40-g42a54ce75.md`).
- Reviewed by `critics-developer`: no defect of correctness found, one comment
  fixed. It did not see the error above. Taken: the mount's segment starts at
  half its age, so its next body is built off the latch (and an optional is
  gone); R6's narrower cases stated in B11a and §4a. Its cut of a repeated
  rationale applied. A second review, of what changed
  after the first, found no defect in the code; its corrections to the manual's
  stop procedure and to the results file are applied. **Carried to S3**: a
  comment at `Scheduler::SubmitEvery` that it runs a copy of the callback, left
  out here because it is a build input and the suite had run.
- **Suite: green** at `42a54ce75`, Debug, `-LE bs-nightly`: 6,699 passed, 2 skipped,
  2 disabled, 0 failed. `scripts/sim.sh`: 359 runs, 0 failures, the multi-core
  smoke among them. No build input changed after it.
- Not covered: a seal inside `ckdbs-sim` (the simulator runs no tick), a
  sanitizer build, an archive on another device.
- **For S5's procedure**: a stopped server seals nothing, so a planned switch
  follows `manual/server/backup-restore.md` section 4's steps before the stop.
- **Overhead not measured; measured at the milestone's close.**
- **Budget: over.** About 29 minutes of measuring and about 20 of building
  and tests (Estimate) against the 25 of a stage; the milestone's 80 were
  spent by S1. Part of it is the driver's error, which cost one cell.

### S3 - promotion and its surface, 2026-12-31

On `wf-ha-aa-001` from `d742e159c`. S2 was merged into `dev` as `4a2c4652a`.
**The tag of the group S0 to S2, `v3.7.12` on `d742e159c`, is owed**: the
runner's gate refused it, and it exists nowhere.

- [implemented] `PROMOTE`, and the session that takes it (`server/standby.hpp`,
  `server/standby_endpoint.hpp`): what the archive held is applied, the last
  restart point carries a lineage of its own, the marker goes, and the same
  process mounts the volume and listens. `SHOW STANDBY` answers the row's
  fields. What was adopted is in §4a. The contract's document is S5's.
- [verified] R5: a promotion cut at every operation of its last restart point
  and of the mount after it gives a crash mount's answers, with an undecided
  transaction of 300 rows for the mount to undo. At first no cut left a torn
  page, since that mount had nearly nothing to undo; the rows are there for
  that, and the torn pages healed. The simulator crashes two such operations a
  standby under `--backup`.
- [verified] End to end, `build-release`, by hand: a 4-core primary killed with
  `kill -9` under C02's mix and an asserted table, its standby promoted. It
  answers 16 statements as a restore of the same archive to `latest` does, the
  assertion's refusal among them. Killed at 20 random points of a promotion,
  11 volumes were a standby still and 9 a server's, and every one came to
  those answers. No figure of it is a measurement.
- [error] A segment refused once could never be fetched again, because the copy
  refused stayed in `incoming`: a standby halted at a damaged segment healed
  only by a restart. A cell found it.
- [verified] Controls: with the lineage not drawn, an unreadable segment taken
  for the log's end, the marker removed first, or a vanished archive allowed,
  a cell fails for each. Two of the four had no cell that failed until it was
  written.
- Reviewed by `critics-developer`. Fixed: a client was served in the clear on a
  `tls = on` port where OpenSSL could not allocate its channel; a local `EINVAL`
  read as the log's end and promoted short `[quiet-wrong]`; an archive whose
  mount dropped after the asking did the same `[quiet-wrong]`; a gap was left
  without its reason; what a client leaves unread had no bound. Two of its cuts
  applied. **Rejected**: a lineage setter followed by the ordinary point,
  because the lineage and the point have to be one image of page 0, which one
  call states; and running sums in the simulator's operation counts, no simpler.
  The review was of the tree before the last three of those fixes.
- **Suite: green**, Debug, `-LE bs-nightly`: 6,713 passed, 2 skipped, 2
  disabled, 0 failed. `scripts/sim.sh`: 359 runs, 0 failures, the multi-core
  smoke among them. No build input changed after it.
- Not covered: a sanitizer build; a whole build without TLS (the sources
  changed passed a syntax check without it, before the review's fixes); a cell
  over TLS (a live run by hand was its only exercise). An archive directory
  empty from the start reads as one with nothing left (§4a).
- **For S4**: the promoted mount scans again from the restart point, up to two
  of the primary's checkpoint runs of log, and that is part of H5's length.
- **For S5**: the manual's procedure has the operator stop the old primary, and
  compare `next_segment` with the archive, before `PROMOTE`.
- **Overhead not measured; measured at the milestone's close.**
- **Budget: over.** About 35 minutes of building and tests (Estimate) against
  the 25 of a stage; the milestone's 80 were spent by S1. Nothing gated was cut.

### S4 - the drill, 2026-12-31

On `wf-ha-aa-001` from `2d08a172e`; S3 was merged into `dev` as `e9a0ee3e8`.

- [implemented] `tools/ha_drill.py` and `tools/history_check.cpp`: a primary
  under C02, a ledger and a list-append history, a standby following, `kill -9`,
  `PROMOTE`, and the row's checks. No engine code changed.
- [measured] §0's two figures, at a 5 s interval, `DEV-GATED`, three cells: **a
  failover lost the last 2.4 s of commits under C02 twice and 3.4 s without it**,
  and at the worst instant would have lost 7.4 s; **`PROMOTE` took 4.6 and 5.1 s
  under C02, 0.7 s without**, and 6.8 s in an earlier run
  (`bench/v3.7.11/results-ha-aa-001-s4-v3.7.11-42-g2d08a172e.md`).
- [verified] R3 and R6 in every cell: no owed commit missing, the promoted state
  a prefix of the log, 0 anomalies in 36,007 transactions, C02's four checks. The
  killed primary, mounted again, has every commit it answered. Controls: the
  same answers with one row or one element taken out are refused.
- [refuted] H5 as to what a promotion is made of: undo was 0.12 and 0.99 s of
  it. The mount scans again from the restart point (1.3 and 1.5 s), the last
  restart point is written (0.8 and 1.7 s), and an ask waits for the segment in
  hand (up to 1.7 s). It holds that a promotion is seconds.
- [verified] The standby's lag, p50 4.4 s and at most 8.0 s under C02, of which
  applying a segment is 1.1 to 3.0 s where one arrives each 3 to 5 s. Q7 (a), one
  thread, stands on this host.
- [error] R6 was missed in trials run back to back, a copy begun 3.9 s after its
  seal. In rested cells it did not come back: the archive was on the log's drive.
- Reviewed by `critics-developer`, before the cells above. It found the drill
  could pass a wrong promotion: it took the log's end from the standby's own word;
  it did not read C02's verdicts, since that driver exits 0 whatever they are; a
  halted standby ended a thread in silence; R6 judged only what had arrived. All
  fixed, with its stronger check against the primary's lists and three of its five
  cuts. **Rejected**: sharing the gate loop with S2's driver, which would change a
  recorded run's tool; and dropping the promotion's own lines, which the results
  file cites.
- **Suite: not run again in S4.** No build input changed since `2d08a172e`,
  whose suite read 6,713 passed, 2 skipped, 2 disabled, 0 failed (S3).
- Not covered: two hosts, a network between them, an archive on another device or
  over `archive_command`, TLS, a promotion with the archive cut off. The cells are
  too few for a spread.
- **For S5**: the manual states the bound as the interval, a look of up to 1 s and
  the copy, and not as the interval alone.
- **Proposed, not built**: a promotion that goes on from the replay's own tables
  in place of a second scan. It would save the 1.3 to 2.9 s read here; its price is
  a second way into undo beside the mount's, which R3 has as the only one.
- **Overhead not measured; measured at the milestone's close.**
- **Budget: over.** About 22 minutes of measuring and 11 of trials (Estimate)
  against the 25 of a stage; the milestone's 80 were spent by S1.

### S5 - the close, 2026-12-31

On `wf-ha-aa-001` from `4b2862cb0`; S4 was merged into `dev` as `b943fb9ad`. No
engine code.

- [implemented] `docs/spec/standby.md`, the contract; `manual/server/standby.md`,
  the procedures; `backup.md` §5, `wal.md` §13, KG-142 narrowed and KG-553 added.
  `tools/ckdbs_cli.py` takes `--timeout`: it gave up after 5 s, and a promotion
  takes up to 6.8 s.
- [measured] The overhead, `DEV-GATED`, C02, two cells an arm: archive off 6,785
  tps at `12aa20ea7` and 6,845 at the close (+0.9 %); on, 5,195 and 4,996 (-3.8 %),
  p50 the same and p99 within the cells' spread. **Not settled**: one binary's
  cells lie 17 to 32 % apart, and no cause of a loss is in the code read
  (`bench/v3.7.11/results-ha-aa-001-s5-v3.7.11-43-g4b2862cb0.md`).
- [verified] The manual's switchover and its failover, run as written, the
  segments copied off a dead primary's disk among them.
- Reviewed by `critics-developer`, the documents against the code: no defect of the
  engine. The failover procedure as first drafted could promote short: its
  comparison passed on a short, missing or damaged file, and it left out the newest
  segment of a dead primary, which can be sealed. It also left `--standby-archive`
  in the promoted server's unit, where the next restart is refused. All its findings
  are applied, the three cuts among them; none was rejected.
- **Suite: not run again in S5.** No build input changed since `2d08a172e`, whose
  suite read 6,713 passed, 2 skipped, 2 disabled, 0 failed (S3), and `scripts/sim.sh`
  359 runs, 0 failures. One comment of `kds.conf.sample` changed.
- Budget: about 25 minutes of measuring and 3 of building and checks (Estimate); the
  milestone's 80 were spent by S1.
- What is left: KG-553, and the overhead with the archive on. HA-AB is next on the
  operator's word (§0.1).

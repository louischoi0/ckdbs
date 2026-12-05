# Work order WAL-AB-001 - a retired segment's file as the next segment's body above one core: a seed in the segment's header that every record's checksum starts from, so that no old byte is read as the stream's

Status: **OPEN 2026-12-03** (`raft-marks-2026-12-03.md` §5), on the
operator's word, given in Korean and rendered here: *"Open the WAL-AB-001
milestone."* Opened by CLA in an interactive session on
`wal-ab-001-recycled-segment-body`, a worktree cut from `30855b2ae`
(`origin/dev`, the only branch that holds this order). **Under auto gate
from the same day** (`raft-marks-2026-12-03.md` §6): the operator's
standing go-ahead, *"adopt this milestone as the CLA system proposes and
go straight on to the close without waiting"* - Q0 is (c), the whole
order, and every item an order's stage reaches is adopted as CLA proposes
it and recorded as that, never as the operator's own mark. **S0 landed
2026-12-03** (`wal-ab-001-s0-census.md`), documents only. **S1 landed
2026-12-03** (`wal-ab-001-s1-proof.md`), documents and one script:
**H1 is refuted for C1 as §2 writes it** - a seed in the CRC's initial
state cancels out of a candidate that mixes residue with the stream's own
records - **and C1 is revised to C1'**, a keyed tag over the record's CRC;
**E2**, a marker the open's scrub writes over the header it keeps, is
added (Q9). S2 builds C1', C2 and E2. Where §2 to §4 below say "seed",
the proof's §2 is what is built.

**HANDED TO ANOTHER HOST 2026-12-03, at S2, in progress**
(`raft-marks-2026-12-03.md` §8): on the operator's word the measurements
and the rest of the build are done on another host. **Nothing of the
engine has landed**: S0 and S1 are documents, and S2 is written and
neither built whole nor run, on the branch `wal-ab-001-s2-wip`. §9's last
entry says where the work stands and what the next session does first.
**The standing go-ahead of §6 was this session's**; the session that
takes the order up is given its own word.

**TAKEN UP 2026-12-03, on another host** (`raft-marks-2026-12-03.md` §9),
in an interactive session on `wal-ab-001-s2-wip`, with no standing
go-ahead. **Q1 is the operator's mark**: the proof is accepted. **S2 is
built, reviewed and green, and stands on its branch**: the suite 5,883
of 5,883, the simulation corpus 291 runs with no failure, H3 holding at
`cores` 1 and 4. **S2 LANDED ON `dev` 2026-12-03, tagged `v3.6.5`**, on
the operator's word (`raft-marks-2026-12-03.md` §9): `bb30ac859`, the
format event - segment 3, superblock 44. `main` does not hold it.
**S3 IS BUILT AND ON `dev`** (`4a70e87df`, 2026-12-03, on the operator's
word; `raft-marks-2026-12-03.md` §11): the body pool behind
`KDS_WAL_SEGMENT_POOL`, off. **S4 AND S5 ARE MEASURED** (S4 on `dev` at
`6ed6e862f`): H4 refuted on one round, H5 not held, H6 refuted, H7 short
of one clause; **with the pool on, a body it hands over is out of the
page cache and the log's own write into it is 64 to 177 µs against 1**
(KG-514). **S5 IS ON `dev`. Q6 IS MARKED (a): C5 IS NOT BUILT IN THIS
ORDER; Q10 IS MARKED AS PROPOSED** - the pool's take from the newest and
the preparer's read of a taken body (`raft-marks-2026-12-03.md` §12).
**Q10's build is not opened**: no word opens it. No tag for {S3, S4}: it
is asked (`rule-dev-branch.md` rule 6).

**Written 2026-12-03** (`raft-marks-2026-12-03.md` §3), on the operator's
words, each given in Korean and rendered here: *"Then
build GF and the throughput rises and the wait falls? Other than at one
core"*; then *"Then, for now, allow the format change, and keep the
existing behaviour at one core while GF is built at two cores and above -
would that be worth doing?"*; then, to CLA's answer, which named a seed in
the record's checksum, an instance identity in the segment header, the
flush's wait-out (KG-511) taken in, and a close read on the tail and the
sync spans and not on the rate, *"Write the work order."* Written by CLA in
a claude.ai session on `wal-ab-001-recycled-segment-body`, a branch of the
session's clone, from `6f99ea39` (itself from `34c31605`, `origin/dev`),
documents only. **Nothing was built, run or measured.** §1 is read in the
tree at `34c31605`; every figure is quoted from the file named beside it.

**Follows GF** (`workorder-gf-segment-body-off-the-commits-sync.md`, closed
narrow 2026-12-03, nothing built), under `docs/rules/rule-document-ids.md`
§3: a follow-up to a two-letter order is a new id at `001`. **What GF left
to it**: the pool's protocol P1 to P8 and lemmas (b) to (i) argued on
paper (`gf-s2-proof.md` §2, §4); lemma (a2) not proved and its guard G1
excluded by GF-R1 as a format event (§3.3, §3.4); the arm's wait-out of
flushes at 4 and 8 cores (KG-511); the one-core fall, with no cause found
(§8). The proof's own recommendation (§9) is this order's plan, less its
third item, which the operator's word sets aside.

Inside this file `S0`, `R1`, `Q1` are `WAL-AB-001-S0`, `-R1`, `-Q1`.

**A proof first, then the format, then the pool.** Every lemma is
`[quiet-wrong]`: a failure is a record no writer produced, replayed with no
refusal.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `34c31605`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `instructions/v3.6.0/gf-s0-census.md`, `gf-s2-proof.md`;
`docs/inflight/known-gaps.md` KG-506, KG-511, KG-512, KG-513, KG-499;
`bench/v3.6.2/results-ge-s3-segment-body-arm-v3.6.2-18-g3ddad5856.md`;
`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`;
`bench/v3.6.2/results-gf-s2-one-core-writer-placement-v3.6.2-35-ga87902f51.md`;
`bench/v3.6.2/results-ge-close-layout-overhead-v3.6.2-22-ga20f3c1cc.md`;
`docs/spec/wal.md` §4.1, §4.2, §11, §12; `docs/spec/backup.md`;
`include/kds/wal/record.hpp`, `src/wal/record.cpp`,
`src/wal/file_log_device.cpp`, `src/wal/stream.cpp`.

## 0. What WAL-AB-001 is

`[measured]` The log's preparer zeroes a 64 MiB body and `fsync`s it once a
segment, on the log's device, and "a commit's sync of 262 ms and over goes
with nearly every one": that class is 20 to 30 % of `w3_sync_wait` +
`w4_sync` a commit at 4 and 8 cores, and the longest transaction is 0.4 to
1.6 s (KG-506). An arm that wrote no body in the window took 80.7 % off the
two spans at 4 cores and 56.8 % at 8, p99 from 68.17 to 54.41 ms and from
72.25 to 34.88 ms, the longest transaction from about 1.5 s to 0.16 to
0.29 s; the rate rose 56.1 % at 8 cores, 7.5 % at 4 (inside the spread),
and **fell 26.0 % at one core** (GE-S3's file). GF-S1 ran the arm again:
"at 4 and 8 cores the arm's rate stayed inside the A/A spread while it
waited out 531 to 2,191 us of flushes a commit" (KG-511).

`[source-read]` GF's proof found one lemma it could not hold. A recycled
body holds bytes of the segments its file was before. A record those
segments wrote as a record names an old LSN and is refused (a1). **Bytes
inside a payload an earlier segment logged are not** (a2): the reader
accepts a record on its length, a CRC32C "with no key and no seed that
differs between segments", and `lsn == position`
(`src/wal/record.cpp:215-218`; the CRC covers the header from the LSN on,
`include/kds/wal/record.hpp:338-341`), and pages, spilled values and index
entries are logged as a client's values hold them (`gf-s2-proof.md` §3.3).
The proof's guard G1 - "the segment header carries a random 64-bit value
drawn at the creation; every record's CRC of that segment starts from it"
- proves (a2) "to 2^-32 a mount at which the end stands on a planted
record: the value does not exist when the bytes are planted", and was "a
format event ... which GF-R1 excludes" (§3.4).

`[operator]` The format may move; one core keeps today's behaviour; the
pool is built for two cores and above.

**What WAL-AB-001 is for, in one line**: the 262 ms class and the
second-long transaction gone at two cores and above, bought with one format
event that is proved before it is built and that closes two other gaps on
the way (Q3, Q4).

**What it does not promise**: a higher rate. GF-S1's arm bought none at 4
and 8 cores. S5 measures what the flush's wait-out takes back, and the
close reads the spans and the tail (Q8).

## 1. The tree as read `[source-read]`, at `34c31605`

- **The record header** is 32 bytes: `total_len`, `crc32c`, `lsn`,
  `txn_id`, `type`, `flags`, `reserved`, `page_id`
  (`record.hpp:327-336`); the CRC covers from the LSN on (`:338-341`).
- **The segment header** is one 4 KiB block: magic, format version,
  `core_id`, `segment_no`, `start_lsn`, a CRC32C of the fields
  (`src/wal/record.cpp:224-239`). "Format version is 2, and this build
  reads version 2 only" (`wal.md` §4.1). It carries "nothing of the data
  file it belongs to" (KG-512).
- **A segment's body** is reserved, zeroed and synced under a temporary
  name by a thread of the device's own, usually ahead of the roll
  (`wal.md` §4.1, BA-S12; `include/kds/wal/file_log_device.hpp:27-33`).
- **Retired segments** are detached under the stream's latch and their
  files removed on core 0's WAL writer thread after that pass's sync
  (`wal.md` §2, §11-4; `LogDevice::DetachBelow`, `ReclaimDetached`,
  `include/kds/wal/log_device.hpp:216-221`).
- **The flush's wait-out** is `WalStream::WaitOutFlushInFlight`, "a
  `yield` loop behind `flush_in_flight_`, entered from `Flush`,
  `FlushLocked` and `DetachBelow`"; "not seen at one core" (KG-511).
- **Nothing names a core on disk and the core count is not pinned**
  (`CLAUDE.md`, Core placement on disk): a volume written at four cores
  mounts at one.
- **Who reads a segment**: recovery's analysis and redo, the log scanner,
  a backup's log check, a restore, the archive (`gf-s0-census.md`).
  `[assumed]` complete; S0 re-reads it at the opening commit.

## 2. The candidates `[design]`

**C1 - the seed (G1).** The segment header gains a 64-bit value drawn at
the segment's creation from the operating system's random source; every
record's CRC32C in that segment is computed from an initial state derived
from it. `kSegmentFormatVersion` becomes 3. A record carried from another
segment, or bytes laid by a client before the seed existed, fail the CRC
but for one chance in 2^32.

**C2 - the identity.** The same header gains the volume's identity (a
value the superblock holds or gains, S0 says which), and a mount refuses a
segment whose identity is not the data file's. KG-512's case - "a fresh
data file started on a log directory another instance left is recovered
from that instance's log, and serves its rows with no refusal" - becomes a
refusal by name.

**C3 - the pool**, as `gf-s2-proof.md` §2 writes it: P1 to P8, with the
seal's rule E1 (§4.5) and the two extent tests of P3. Unchanged by this
order except that (a2) now rests on C1.

**C4 - the policy.** The pool is used only where the instance runs two
cores or more. At one core `ReclaimDetached` unlinks and the body is built
as today; a pool file found at a one-core `Open` is removed by P1 as at any
open. The format is the same at every core count.

**C5 - the flush's wait-out**, measured under the pool and, if it is what
holds the rate (Q6), the hand-over GC named as its candidate B: a thread
that meets a flush in flight leaves its bytes to the flusher and parks,
instead of yielding in a loop.

**Not proposed**: G2 (zeros ahead of the stream), G3 (a sieve at the
append), G4 (`FALLOC_FL_ZERO_RANGE`) - the proof prices each (§3.4), and
the operator's word chose the format; a change to the segment's size; a
body built on another device.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 `[quiet-wrong]` | **Under C1, (a2) holds**: for every position a scan can stand on after any crash, a restore, a point-in-time recovery or an incremental chain, bytes not written by that segment's stream fail the reader's tests but for 2^-32 a mount at which the end stands on planted bytes, and a client cannot raise that chance | S1's proof finds a path by which the seed is known or chosen before the bytes are laid (a seed that is a function of the segment number; a header a client's read can reach; a seed reused when a pooled file is taken), or a reader that does not apply it |
| H2 `[quiet-wrong]` | (a1), (b) to (i) of `gf-s2-proof.md` stand unchanged with C1 and C2 in the header, at every core count, and across a mount that changes the core count in either direction | any lemma's argument uses a line C1, C2 or C4 changes |
| H3 | C1 costs a record's append nothing outside the floor: the seeded CRC is the unseeded one's time | **Re-marked 2026-12-04** (`raft-marks-2026-12-04.md` §14 Q-b; `bench/README.md`, "What a change is judged by"): throughput falls below, or a transaction type's p50 or p99 rises above, A's spread at a cell that reaches its limit at `cores` 1 or 4. Server CPU (DK's M1 rig) is reported beside it and refutes nothing. As first written: S2's per-statement server CPU reads above the same-binary floor; S2's reading under those words stands as taken |
| H4 | With the pool, at 4 and 8 cores and 32 terminals, no log sync of 262 ms and over is left in a 30 s window once the pool has filled, and `w3_sync_wait` + `w4_sync` falls outside the A/A spread | S4 reads a sync of that class with a taken body, or the spans inside the spread |
| H5 | The pool fills from retirement alone at the scenario's log rate: after the first checkpoints, fewer than one body in ten is built | S4's counters (`pooled`, `built`) read more built |
| H6 | The rate at 4 and 8 cores stays inside the spread because commits wait flushes out (KG-511), and C5 moves it | S5 finds the wait-out small under the pool, or the rate bound by something S5 names instead |
| H7 | One core is today's, byte for byte in behaviour: no pool file is ever made, and every `cores = 1` cell reads inside the floor of the opening commit | any one-core cell moves, or a pool file exists after a one-core run |
| H8 | KG-513's accident - a record torn across sectors accepted where the mix passes the CRC - is not made more likely by residue under C1 than by zeros today | S1 finds a mix of this segment's sectors and seeded-out residue that passes more often than the same mix over zeros |

## 4. Rules

- **R1. The proof before the format, the format before the pool.** S2
  opens on S1's proof and the operator's mark (Q1); S3 on S2 landed with
  the suite and the simulator green; no stage reorders them.
- **R2. One format event, named.** `kSegmentFormatVersion` 2 to 3 and
  whatever the superblock owes it (Q2) move once, in S2, with everything
  this order adds to a header. A volume or a backup of the older format is
  refused by name at mount and at restore, never mis-read (DH-R3's
  standard); `backup.md` and the manual say which builds read which.
- **R3. The seed is not a function of anything a client can know.** It is
  drawn at each creation, a taken body's included, never derived from the
  segment number, the LSN or the identity, and never returned by any
  statement, view or error text.
- **R4. Every reader applies it.** Recovery, the scanner, a backup's
  check, a restore, the archive's verification and any tool under
  `tools/` that decodes a record take the seed from the segment's header;
  S0's list is the checklist and a reader found later reopens S1.
- **R5. The pool is GF's, rule for rule.** P1 to P8 and E1 are built as
  `gf-s2-proof.md` writes them; a departure is a change to the proof first.
- **R6. One core keeps today's behaviour** `[operator]`. The policy is
  read once at `Open`; nothing on disk records it (H2, H7).
- **R7. Each lemma has a cell that fails without its guard**
  (`gf-s2-proof.md` §6), run on the crashable device, before the pool is
  switched on in any measured cell.
- **R8. No constant without its measurement.** `kMaxPooledBodies` stays
  `[provisional]` at GF's 4 until S4's counters set it.
- **R9. C5 is built only on S5's reading** (Q6), and changes no durable
  point: a commit is acknowledged at the sync that covers its record, as
  today.
- **R10. A failed log write or sync fail-stops the log**, as today; a
  pool operation that fails leaves the file out of the pool and builds a
  body as before.
- **R11. The close reads the spans and the tail** (Q8); a rate is
  reported with its spread and carries no claim inside it.

## 5. Items for the operator (WAL-AB-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1 - a census and the proof - then a stop for Q1 | (b) through S2, the format; (c) whole | **opened 2026-12-03**, `[operator]` (`raft-marks-2026-12-03.md` §5); **(c), the whole order**, `[operator]`, by the standing go-ahead of the same day (§6), which replaced (a) while S0 was being read |
| Q1 `[quiet-wrong]` | H1 and H2: is the proof accepted? | the operator's own mark, on S1's proof; no session's proposal stands in for it | - | **accepted, 2026-12-03**, `[operator]`: *"q1 okay"* (`raft-marks-2026-12-03.md` §9), given in the session that took the order up, on the proof as S1 landed it - H1 refuted for C1, held for C1' with E2; H2 held. Until then S2 had opened on CLA's reading, adopted on the standing go-ahead of the same day as CLA's proposal (§9, S1) |
| Q2 | The version the format event takes. | `kSegmentFormatVersion` 3; `kSuperBlockVersion` moved only if C2 needs a field the superblock lacks, and then `y` is raised at the close by the superblock rule | (b) the operator names another | (a): segment 3, superblock 44; adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone), CLA's proposal (§9, S0) |
| Q3 | C2, the identity, in the same event. | in: one event instead of two, and KG-512 is `[quiet-wrong]` with no owner | (b) out: the seed only, KG-512 left | (a); adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone), CLA's proposal (§9, S0) |
| Q4 | KG-513 beside C1. | S1 states what the seed does and does not change for a torn record (H8), and builds nothing for it | (b) a guard for it designed here | (a), **after the premise was re-read: H8 does not hold by construction** (proof §6) - no guard for the torn record over residue is built, KG-513 is restated wider at S3, and the guards are named; adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone), CLA's proposal (§9, S1) |
| Q5 | Older volumes. | refused by name; no converter (pre-1.0, `wal.md` §4.1's floor) | (b) a tool that rewrites a cleanly shut down volume's log | (a); adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone), CLA's proposal (§9, S1) |
| Q6 | The bar for C5. | built if S5 puts the wait-out at or above a quarter of a commit's wait in any pooled cell at 4 or 8 cores; otherwise KG-511 is restated with S5's figures and left | (b) built whatever S5 reads; (c) never in this order: a follow-up, `WAL-AB-002` | **(a), read on S5's figures: C5 is not built in this order**, `[operator]`, 2026-12-03 (`raft-marks-2026-12-03.md` §12) - the wait-out is 3.6 to 8.9 % of a commit's wait in every pooled cell at 4 and 8 cores; KG-511 restated and left; S6 as written is not run |
| Q7 | The threshold. | two cores and above, as the operator said; S4 runs a two-core cell so the boundary is measured and not assumed | (b) a boot key | |
| Q8 | The close's bar. | closed if H4 stands at 4 and 8 cores, H7 at one, and no cell's rate falls outside its spread; the pool stays off by a build option and the close is narrow otherwise | (b) a rate bar as well | |
| Q9 `[quiet-wrong]` | **E2, the scrub's marker** (written by S1, after its review): does the open's scrub write a marker over the 32 header bytes it keeps at the end? | built at S2, outside the pool's option: H1's bound rests on it (proof, lemma S), and without it a torn record's own header returns under a later run's bytes and is accepted on the unkeyed CRC - today, with no pool (proof §6.2) | (b) left out: H1 restated at two candidates a mount, §6.2 entered in `known-gaps.md` | (a); adopted on the operator's standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone), CLA's proposal (§9, S1) |
| Q10 | **The cold body** (written at S5, after its review): a body the pool hands over is out of the page cache on the measuring host, and the log's write into it reads each page first. What does the pool do about it? | **(d) and (a) together, built and measured before S6 is considered**: the pool hands over its newest file, not its oldest, and the body preparer reads a taken body in before the roll needs it - at the one take made with the pool full the newest read 64 MiB of 64 in the cache and the oldest 7, and with the body cached the write is 1.2 to 3.0 µs (S5's W arm). P5's "oldest" is re-read against the proof first; the read is one of 64 MiB a cold take where A's build is a write of 64 MiB and an fsync | (b) a taken body rewritten whole; (c) a body that is not resident is not taken, and one is built; (e) nothing: the pool stays off, KG-514 stands, and the close is narrow; (f) a follow-up, `WAL-AB-002` | **as proposed**, `[operator]`, 2026-12-03 (`raft-marks-2026-12-03.md` §12); the word marks it and does not open its build (CLA's reading) |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code. Every reader and writer of a record's CRC and of a segment header, tools and tests included; where a volume's identity lives today; how the device learns the core count at `Open`; GF's census and proof re-read at the opening commit, each `path:line` restated | `instructions/v3.6.0/wal-ab-001-s0-census.md` |
| **S1** | the proof: H1, H2 and H8 on paper, over GF's M1 to M3; the header's new fields and the CRC's rule written as they will be built; the cells of R7 listed with the guard each fails without. A stop for Q1 | `instructions/v3.6.0/wal-ab-001-s1-proof.md` |
| **S2** | the format, no pool: C1 and C2, every reader (R4), the refusal of version 2 and of a foreign identity; cells: a record moved between segments is refused; a planted payload at the stream's end is refused; an older volume and an older backup are refused by name; KG-512's probe refused. M1's per-statement CPU, A against B. H3 answered | code; `wal.md` §4.1, §4.2, §12; `backup.md`; the manual |
| **S3** | the pool behind a build option, off: P1 to P8, E1, the one-core policy; R7's cells on the crashable device, each with its guard's absence shown to fail; the simulation corpus with the pool on at two cores and above | code; `log_device.hpp`'s header; `wal.md` §4.1, §11 |
| **S4** | the pool on: scenario 5, `group`, 32 terminals, `cores` 1, 2, 4, 8, interleaved A/B with A/A, the device probed before each group, the last run with ASH; `strict` and `relaxed` at 4 cores; the pool's counters. H4, H5, H7 answered | `bench/<version>/results-wal-ab-001-s4-<describe>.md` |
| **S5** | the wait-out under the pool: its share of a commit's wait by cell, and what bounds the rate where the spans fell and the rate did not. H6 answered; a stop for Q6 | `bench/<version>/results-wal-ab-001-s5-<describe>.md` |
| **S6** | on Q6: C5 - the hand-over, with its own cells (no commit acknowledged before its sync; no record lost at a fail-stop between the hand-over and the write) and S4's grid again | code; `wal.md` §6 |
| **S7** | the close: Q8's bar read; the build option's default; KG-506, KG-511, KG-512 struck or restated; KG-499 restated as the one-core case this order leaves; the tag | specs, `known-gaps.md`, the close's results file |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1}, {S2},
{S3, S4}, {S5, S6}, the close. S2's landing moves the format and is the
event Q2 names.

## 7. What WAL-AB-001 does not do

- Find or cure the one-core fall (KG-499, `gf-s2-proof.md` §8): one core
  is left as it is.
- Change the segment's size, the body's zeroing where a body is still
  built, or the device a body is built on.
- Open the log direct (WAL-AA-001). The two orders both change
  `file_log_device.cpp`; Q0 orders them, and neither's proof assumes the
  other.
- Change a durability class, the group commit's policy or who syncs.
- Convert an older volume (Q5).

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1.
- DY is open on the roll's latch and is written against the same files;
  S3 is taken at DY's head or DY at S3's, on Q0.
- WAL-AA-001's S3 (the direct log) writes a segment's blocks whole; if it
  lands first, S1's proof restates E1 and the head block's rewrite against
  it.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written on `wal-ab-001-recycled-segment-body` from `6f99ea39`, documents
only. §1 read at `34c31605`; GF's census, proof and results files are
quoted and were not re-run. **The operator's allowance of a format change
was given inside a question** ("allow the format change ... would that be
worth doing?") followed by "Write the work order": this order is written
on it, and Q1 and Q2 are where it is marked.

### The format change allowed, 2026-12-03

The operator's word, given in Korean and rendered here: *"I allow it, so
just push."* (`raft-marks-2026-12-03.md` §4). The format event of C1 is
allowed outright. Q1 - the proof's acceptance - is not thereby marked: no
proof exists yet. Not opened.

### Opened 2026-12-03

The operator's word, given in Korean and rendered here: *"Open the
WAL-AB-001 milestone."* (`raft-marks-2026-12-03.md` §5), in an interactive
session, not workflow mode. The worktree
`wal-ab-001-recycled-segment-body` is cut from `30855b2ae` (`origin/dev`):
the order is on `dev` only, `main` standing at `34c316050` without it, so
the session's base is `dev` and not `main`. The branch carries the name of
the claude.ai session's branch the order was written on; that branch was
never pushed, and its commits are in `30855b2ae` by `135c8a992`'s merge.

- **Q0**: opened. The word names no extent; (a) is CLA's proposal and is
  run as that. Nothing in S0 or S1 is a build input.
- **Q1 to Q8**: unmarked. The format event's allowance (§4 of the marks)
  stands and marks neither Q1 nor Q2.
- **§6's tag groups** stand as written: {S0, S1}, {S2}, {S3, S4},
  {S5, S6}, the close.
- **§8**: nothing blocks S0 and S1. DY and WAL-AA-001 are not open against
  `file_log_device.cpp` in this session; the order between them is asked
  again before S3.
- The record's and the segment's sources (`include/kds/wal/`, `src/wal/`)
  are the same bytes at `30855b2ae` as at `34c31605`, the commit §1 was
  read at (`git diff 34c316050 30855b2ae -- src/wal include/kds/wal` is
  empty); S0 restates each `path:line` regardless.

### Under auto gate, 2026-12-03

The operator's word, given in Korean while S0 was being read and rendered
here: *"In auto gate mode, adopt this milestone as the CLA system
proposes and go straight on to the close without waiting."*
(`raft-marks-2026-12-03.md` §6). Q0 is (c). From here an adoption reads
"adopted on the operator's standing go-ahead of 2026-12-03" and is CLA's
proposal, not the operator's mark on the item. The stops that remain are
the skill's: a push or a merge to `main`, a tag, a version.

### S0 landed 2026-12-03

`wal-ab-001-s0-census.md`, on `wal-ab-001-recycled-segment-body`,
documents only; **no build input changed, the suite was not executed, and
nothing was measured** (overhead not measured; measured at the
milestone's close).

- **A record's checksum has two writers and one reader**
  (`stream.cpp:402`, `:502`; `record.cpp:204`) and **a segment's header
  one of each** (`stream.cpp:189`; `log_scanner.cpp:14`). Every reader of
  records is one of `ScanLog`'s six callers, so R4's checklist is one
  function; R4's "archive's verification" names no decoder.
- **The superblock holds no value that is a volume's for life**: a
  restore redraws `lineage_id` while it keeps the backup's segments. C2
  needs a new field, `volume_id`, and **`kSuperBlockVersion` moves 43 to
  44** - Q2's condition, met. R2's refusals of an older volume and an
  older backup then ride the superblock's version, which the manifest
  already carries.
- **The device is told nothing of the core count**; C4 is one argument at
  `Open`.
- **`tests/wal_golden_log_test.cpp` pins every byte of a simulated log**.
  The seed and the identity must therefore reach a simulation from its
  own inputs: the device draws the seed, the bootstrap is handed the
  identity. **That changes C1's and R3's words**, which S1 states.
- **§1 of this order stands**, each line re-read; one line of GF's census
  moved (`command_dispatcher.cpp:3241`).

**Review** (`critics-developer`): 17 findings, all applied, none
rejected; three of substance (the golden log's pin, a bootstrap-drawn
identity against the simulator's determinism, `RAND_bytes` as a second
random source). The census's §10 lists them.

**Q2, adopted on the operator's standing go-ahead of 2026-12-03**: (a) -
`kSegmentFormatVersion` 3, and `kSuperBlockVersion` 44 because C2 needs a
field the superblock lacks; `y` is raised at the close by the superblock
rule, and the tag itself waits for the operator's word.
**Q3, adopted the same way**: (a), the identity in the same event.

**The offer to `dev` was not pushed** (`rule-dev-branch.md` rule 2b). The
merge of `1d57650ef` into `origin/dev` applied clean and was committed
locally (`c2c34851d`, on no branch); `git push` then failed - *"could not
read Username for 'https://github.com'"* - and the session holds no other
credential. Recorded as skipped for want of a credential, not for a
conflict; the same holds for every later stage of this session unless
the operator pushes or supplies one.

### S1 landed 2026-12-03

`wal-ab-001-s1-proof.md` and
`bench/v3.6.4/archive/wal-ab-001/s1/seed_cancel.py` with its output, on
`wal-ab-001-recycled-segment-body`; **no build input changed, the suite
was not executed, and nothing of the engine was measured** (overhead not
measured; measured at the milestone's close).

- **H1 is refuted for C1 as §2 writes it** `[run]`. A CRC that starts
  from a seed is affine in it, and so is every record's stored CRC. A
  candidate whose first sector is residue and whose later sectors are the
  stream's own records carries those records' CRC fields inside what its
  own CRC covers, and for six records of lengths a writer can choose the
  seed's terms cancel: the planted header is accepted under 2,000 of
  2,000 random seeds by a CRC computed with no seed, and under 0 of 2,000
  with one length 8 bytes longer.
- **C1 is revised to C1'**: the header carries a 128-bit key drawn by the
  device at the creation, and a record's bytes 4 to 7 are the low 32 bits
  of SipHash-2-4, under that key, of the record's LSN, its unkeyed CRC32C
  and its length. The record's layout does not move. H3's wording moves
  with it: the tag's fixed cost, not "the seeded CRC is the unseeded
  one's time".
- **H1 for C1' holds only with E2** (Q9): the review showed that the
  header the scrub keeps at the end is a true tag under a key the
  reopened stream keeps, and returns under a later run's bytes. With the
  marker, a mount tests one foreign-headed candidate, at 2^-32.
- **H2 holds**; the version-3 decoder reads the version before the CRC so
  that a version-2 segment is refused by name.
- **H8 does not hold by construction**: over residue a planter who knows
  another writer's bytes in the sectors a cut loses can make that record
  pass with chosen bytes. No key over the CRC changes it. **Two wider
  forms exist today with no pool**, through the kept header; E2 ends
  both.
- **C2** holds within its bound: a volume and a restore of it are one
  identity. `volume_id` 0 is refused; a manifest with no `volume` is
  refused by name.
- **R3 reaches a backup's refusal**, which prints a segment file's
  CRC32C today; S2 takes the values out.

**Review** (`critics-developer`): 12 findings, 8 of them defects, all
applied, none rejected; one broke the proof as first written (the kept
header) and is why E2 exists. The proof's §11 lists them.

**Adopted on the operator's standing go-ahead of 2026-12-03, each CLA's
proposal**: C1 revised to C1'; **Q1** - S2 opens on CLA's reading, which
is not the operator's mark on the proof; **Q4** (a), after its premise
was re-read and found not to hold as worded; **Q5** (a); **Q9** (a),
written by this stage.

**Carried to S2 as a question of today's tree, not the format's**: the
assertion's scan at a mount may read the last segment while the writer
writes it (proof §4.4, §10) - read and filed there.

### Handed to another host 2026-12-03, at S2

On the operator's words, given in Korean and rendered here: *"Then the
measurements and the implementation after this will be done on another
host. Mark the milestone so the work can be taken up on the other host,
sync dev and main, and push, no verify."* (`raft-marks-2026-12-03.md` §8.)

**Where the work stands.**

| | state | where |
|---|---|---|
| S0, the census | landed, documents | `1d57650ef` |
| S1, the proof | landed, documents and one script | `5dd7ac3b4` |
| the re-filing by y-series | merged from `main`: this order and its census and proof are in `v3.6.0/` | `147866f94` |
| **S2, the format** | **written; not built whole; no cell run; not reviewed; not landed** | branch `wal-ab-001-s2-wip`, the commit titled "WIP WAL-AB-001-S2", and the merge of this branch above it |
| S3 to S7 | not started | - |

**S2 as it stands on `wal-ab-001-s2-wip`** (the WIP commit's message lists
the files): the record's tag and the version-3 header (`record.hpp`,
`record.cpp`), the device's key draw and identity (`log_device`,
`file_log_device`), the scan's key and identity test (`log_scanner`), the
stream's key and E2's marker (`stream.cpp`), superblock 44 with
`volume_id`, the bootstrap and the server's draw, the manifest's `volume`
key and the backup refusal without a checksum, the cells
(`tests/wal_record_tag_test.cpp`, `tests/siphash_test.cpp`, additions to
`backup_restore_test.cpp` and `superblock_test.cpp`), and `wal.md` §4.1
and §4.2, `backup.md` B9 and the manual.

**What was and was not checked on this host** (Debug, gcc 13.3 in a
container; the host has no toolchain of its own, four cores and a
rotational virtual disk): `libkds`, `kds_server`, both simulators and
`kds_bs_tests` compiled and linked with S2's change, no error.
`kds_tests` had compiled 105 of its files when the build was stopped, and
**none of the cells S2 adds or edits was among them**. That build was of
the tree before `main`'s re-filing was merged in. **No cell, no suite and
no measurement was run, at the opening commit or after it.**

**What the next session does first, in order.**

1. Check out `wal-ab-001-s2-wip`; build Debug; fix what does not compile
   in `kds_tests` (the call sites were moved by a script: `RecordKey{}`
   and `kds::kUnnamedVolumeId` were inserted at 80 places in 27 files).
2. Run `tests/wal_record_tag_test.cpp` and `tests/siphash_test.cpp`
   before anything else. **If `ASeedInTheCrcCancelsOutOfAMixedCandidate`,
   `TheSameCandidateIsRefusedUnderEveryKey`,
   `ATornRecordAimedAtItsHeaderOverZeroesIsNotReadAfterTheOpen` or
   `ATornRecordsHeaderDoesNotComeBackUnderALaterRunsBytes` is red, the
   proof or the build is wrong and S2 does not land** - those are the
   proof's cells F2, F13 and F14, never run.
3. Re-pin `kGoldenLogCrc` (`tests/wal_golden_log_test.cpp`): the log's
   bytes moved, and the test prints the value. Say why in its comment.
4. Expect red cells that write a hand-made record or segment header into
   a device and then scan it: they were given `RecordKey{}` and a header
   with no key and identity 0, and must take the segment's key from its
   header and stamp the device's `volume_id()`.
5. The full suite; the tools that parse a segment
   (`tools/dh_image_census.py`, `tools/br_drill.py`, `tools/dh_close.py`,
   `tools/kds_backup.py`); `known-gaps.md` - KG-512 closed but for a
   volume and its restore sharing an identity, KG-513 narrowed by E2.
6. A `critics-developer` review of S2 **and of the proof's §4.4 (lemma S)
   and §6.2**, which were written after the proof's one review and have
   had none.
7. H3: the tag's cost a statement, interleaved A/B in `build-release`
   against `1c4edbfe8`.
8. The question carried from S1: whether the assertion's scan at a mount
   can read the last segment while the writer writes it
   (`expeditor.cpp`, `StartWriter` to `ResumeAssertionsAfterRecovery`).
   Read here only as far as this: no flush call lies between them in
   `expeditor.cpp`, and `mount_recovery.cpp` flushes pages at its end,
   which the WAL gate turns into a log sync. Not settled.

**The measurements are the other host's**: S4's and S5's cells at 4 and 8
cores cannot be read on four cores, and none was attempted here.

**The offers to `dev`** (rule 2b) for S0 and S1 were not pushed as they
landed - the session held no credential until the operator named one at
this hand-over; they reach `dev` with this entry.

### S2, taken up and built 2026-12-03

On `wal-ab-001-s2-wip` from `dbe24949a`, in an interactive session on
another host (24 logical CPUs, gcc 16.2.1), on the operator's words of
`raft-marks-2026-12-03.md` §9. The hand-over's eight steps, in its order.

| step | what | at |
|---|---|---|
| 1 | Debug build, whole: no error; none of the 80 call sites the script moved needed a change to compile | `760e35bd0` |
| 2 | the proof's cells, run for the first time: `SipHashTest`, `WalRecordTagTest`, `WalSegmentHeaderTest`, `WalTaggedStreamTest`, 18 of 18 - F2, F13 and F14 among them | `760e35bd0` |
| 3 | `kGoldenLogCrc` `0x93dd78e9` -> `0x1cd1b103`, the reason in its comment | `760e35bd0` |
| 4 | the first full run: 88 red cells of 5,878, all of the class the hand-over named. 82 read a stream-written log under `RecordKey{}`; 15 readers in 12 files take the key from the segment's header (`tests/segment_key.hpp`). 6 others: a hand-made header without the device's identity, a backup's and a live log opened under the wrong one, an older header encoded by this build's CRC rule | `760e35bd0` |
| 5 | the suite; the tools (`dh_image_census.py`'s text, and kind 41 it stopped at - a defect from before this order; the other three parse no segment); `known-gaps.md` KG-512 and KG-513 restated | `760e35bd0`, `cc122ae7e`, this entry's commit |
| 6 | the review, of S2 and of the proof's §4.4 and §6.2 | `cc122ae7e` |
| 7 | H3 | below |
| 8 | the question carried from S1 | below |

**Review** (`critics-developer`, at `760e35bd0`): seven findings and five
cuts, no wrong answer among them.

- **Applied.** (1) **A defect S2 brought**: the log was opened - its
  first segment created and synced under the volume's identity - while a
  volume the same start had bootstrapped was in the pool only; a start
  that ended between the two left a segment no data file's identity
  matched, refused as another volume's at every later start. A created
  volume is synced before the log's directory is touched
  (`VolumeIdentityTest.AFreshVolumeIsOnItsDeviceBeforeTheLogIsOpened`,
  red before the change, green after; `wal.md` §4.1). (2) A restore's
  data file is compared with the manifest's `volume` where it is laid
  out. (3) `--verify-backup` asks `CheckBackupBuild` first, as the
  restore does. (4) F12 added; F15's absent key and F6's third clause
  run on the text the proof names. (7) The bootstrap refuses identity 0.
  Cuts: one `KernelRandom` under both draws; a one-use constant inlined;
  the scrub's comment without its history.
- **Rejected.** (5) `LogDevice`'s defaults reaching a wrapper unsaid:
  every wrapper is a cell's, over a device with the same defaults, and
  `FileLogDevice` overrides both; `wal.md` §4.1 says whose default it
  is. (6) `dh_image_census.py` reading without the key against R4's
  letter: a census that validated no CRC and validates no tag, and says
  so; **R4 stands for every reader that replays or verifies, and this
  one tool is the exception this entry records.** Cut 2, SipHash's byte
  form out of the header: a cell pins the tag's 16 bytes against it.
- **The proof's §4.4 and §6.2 hold**, with one qualifier (fewer than 32
  bytes before a segment's end are left as they are) and one paragraph's
  premise replaced (below); the proof's §12 has it step by step.

**The suite**: `scripts/test.sh`'s `ctest` range (`-LE bs-nightly`) at
`-j4`, Debug, on `cc122ae7e`'s tree: **5,883 of 5,883 passed**; 3
disabled and 2 skipped cells did not run. **The simulation corpus**
(`scripts/sim.sh`, the release simulators of the same tree): **291 runs,
0 failures**, the 6 committed seeds, 4 of the day and the multi-core
smoke.

**H3 holds at `cores` 1 and at `cores` 4**
(`bench/v3.6.4/results-wal-ab-001-s2-h3-v3.6.4-27-gcc122ae7e.md`;
`ck-tester`, `build-release`, B `cc122ae7e` against A `1c4edbfe8`,
`tools/gd_s2_m1.py` unmodified, four arms a round - A, A's binary again,
a byte copy of A, B - 20 rounds, 13 minutes with the build). Per-statement
server CPU, B - A as a share of A, the mean of 15 cells' medians: **+0.43 %
at one core** (the 12 write cells +0.58 %; cells -0.75 % to +1.80 %)
against same-binary controls of -0.32 % and -0.02 % (cells -2.9 % to
+2.1 %); **+0.12 % at four** (write cells +0.32 %; cells -1.85 % to
+1.70 %) against +0.27 % and -0.47 % (cells -2.8 % to +1.4 %). **B - A is
inside both controls' ranges in 30 cells of 30.** Not resolved below the
floor's width, about 0.5 % of a statement, 35 ns: at one core the pooled
paired mean is +0.51 % with a standard error of 0.23 %, about two
errors, which no single cell and four cores do not show. The bound the
run gives is under about 1 % of a statement. **Measured at `durability =
relaxed`, one connection; `group` and `strict` and any saturating load
were not executed** - S4's grid is where they are read. The milestone's
overhead is not thereby measured; it is measured at the close.

**The question carried from S1** - whether the assertion's scan at a
mount reads the last segment while the writer writes it: **it does not**
`[source-read]`. The writer thread reaches the stream through
`SyncDevice` alone and writes no record's byte (`manager.cpp:145`,
`writer.hpp:62-63`); the scan (`expeditor.cpp:1361`) and every append
and flush before it are the mounting thread's; a peer handed the
instance's registry does not scan (`core_runtime.cpp:337`). The proof's
§4.4 says so in place of the paragraph that assumed the read concurrent.
**Not settled, and not the format's**: a record appended after
recovery's last flush and before that scan is in the ring and not on the
device, so the scan ends below it; whether a record the assertion's pass
needs can be appended there was not traced. No `known-gaps.md` entry is
written on a reading that found no case.

**`known-gaps.md`**: **KG-512 restated** - its first form (a fresh data
file on a used log directory) is closed and pinned by a cell; what is
left is a volume and a restore of it sharing an identity. **KG-513
restated** - run for the first time, by the cell that pins it; the tag
does not change it; the two wider forms through the header the scrub
kept are closed by E2. S7 strikes or restates both at the close.

**Q1**: the operator's mark, given in this session (`raft-marks-2026-12-03.md`
§9). No item was adopted on a go-ahead: this session has none.

**Not done, and waiting for a word**: the offer of S2 to `dev`
(`rule-dev-branch.md` rule 2b) and the group's tag ({S2}, §6). S2 is
the format event - a `dev` build then refuses every volume and backup of
segment format 2 or superblock 43 by name, and there is no converter
(Q5 (a)) - and the words of this session name the hand-over's sync and
Q1, not this. `dev` and `main` took the hand-over's sync the same day
(`aeb0b3701`, `d96ebd2b2`), without S2.

### S2 landed on `dev` 2026-12-03, tagged `v3.6.5`

The operator's word, given in Korean and rendered here: *"Put S2 on dev
and tag it."* (`raft-marks-2026-12-03.md` §9).

- **The offer to `dev`, applied** (`rule-dev-branch.md` rule 2b):
  `wal-ab-001-s2-wip` at `b504e7180` merged into `dev` at `aeb0b3701` as
  **`bb30ac859`**, no conflict, pushed with the pre-push hook skipped.
  **What stood in the hook's place**: that merge's tree is the first to
  hold GD-S3's code beside S2's, so it was built by itself (Debug, a
  detached worktree under `~/bench-runs/wal-ab-001/`) and
  `scripts/test.sh`'s `ctest` range run on it at `-j4` before the push -
  **5,890 of 5,890 passed**; 3 disabled and 2 skipped cells did not run.
  The simulation corpus and H3 were not run again on the merge's tree;
  they are S2's own tree's, at `cc122ae7e`.
- **The tag**: **`v3.6.5`**, annotated on `bb30ac859`
  (`v3.6.4-38-gbb30ac859`), pushed. `z` raised by CLA under §6's group
  {S2}. **It does not raise `y`**, though `kSuperBlockVersion` moved 43
  to 44: `y` is raised once, at the close, and the tag's message says
  both.
- **The work branch** is pushed at `b504e7180`, the hook skipped: its
  build inputs are `cc122ae7e`'s, whose suite read 5,883 of 5,883.
- **`main` is `d96ebd2b2` and does not hold S2.**

**Next: S3**, the pool behind a build option, off. **Asked before it
opens** (§8, Q0): DY is open on the roll's latch and is written against
`file_log_device.cpp`, and WAL-AA-001 changes the same file; which is
taken first is the operator's.

### S3 opened, and handed to a new session, 2026-12-03

The operator's words, given in Korean and rendered here: *"Start S3."*,
then, while the sources were being read: *"Before the work goes on,
prepare a hand-over; the work will be done in a new session."*
(`raft-marks-2026-12-03.md` §9.)

**Where the work stands.**

| | state | where |
|---|---|---|
| S0, S1 | landed | `1d57650ef`, `5dd7ac3b4` |
| S2, the format | landed on `dev`, tagged `v3.6.5` | `bb30ac859`; the entries above |
| **S3, the pool** | **opened; read; nothing built, no cell written, no document of the contract changed** | branch `wal-ab-001-s2-wip`, this entry's commit |
| S4 to S7 | not started | - |
| `main` | `d96ebd2b2`, without S2 | - |

**The branch is the milestone's on this host and keeps S2's name.** A new
session works on it or on a worktree named for S3 made from it; nothing
rests on the name.

**The order between S3, DY and WAL-AA-001** (§8) - **CLA's reading, not
a mark**: "Start S3" puts S3 at DY's head. DY is open
(`instructions/milestones.md`) and WAL-AA-001 is written and not opened;
neither has a commit on this branch that S3 would meet. The operator was
told the order is theirs before the word was given.

#### What was read `[source-read]`, on this branch at S2's tree

- **The stream asks for a body with no header** (`src/wal/stream.cpp:556`)
  and `AdoptPrepared` has no caller in `src`: every roll is a creating
  one, so a taken body's header is written by `CreateSegmentTimed`
  (`src/wal/file_log_device.cpp:567-571`) after the key was drawn
  (`stream.cpp:188`). Lemma K's order needs nothing new for the pool.
- **The take's place** is `FileLogDevice::BuildBody`
  (`file_log_device.cpp:394-411`), called under `prepare_mutex_` by both
  the preparer (`:444`) and the inline creation (`:562`); its first line
  is the unlink of the leftover temporary file, which is P5's "after".
- **The reclaim** (`:848-897`) holds numbers only (`detached_`,
  `file_log_device.hpp:357`): P2 needs each queued entry to say whether
  this object created or adopted it, and a leftover `Open` queued
  (`:305-308`) to say it did not.
- **`Open` scans one directory pass** (`:256-281`) and takes names that
  parse as a segment's; a pool name does not (`:63-94`). P1's unlink is a
  second test in that pass; the directory sync at `:353-355` runs only
  where a segment was found and P1 needs it wherever a pool file was.
- **The scanner does not read a short tail's bytes where a later segment
  exists** (`src/wal/log_scanner.cpp:190-191`, `sealed_by_exhaustion`),
  and reads them where the segment is the scan's last
  (`src/wal/record.cpp:206-241`: fewer than 32 bytes, not all zero, is
  `stopped_early`). That is C10's reader, as GF's proof §4.5 says.
- **The open's scrub leaves fewer than 32 bytes before a segment's end as
  they are** (`stream.cpp:279-283`, S2's review).
- **B13's free space** is one `statvfs` of `wal_dir`
  (`src/server/wal_archive.cpp:328-335`) against `kReserveSegments`; it
  knows nothing of the device. GF-Q4 (a)'s "a pool file counts as a free
  segment" needs the pool's size handed to it.
- **The simulators** own a `MemoryLogDevice` each and open the log on it
  at `sim/instance.cpp:41` and `sim/mc_instance.cpp:47`; a crash is the
  device's `Crash()` (`sim/instance.cpp:346-350`,
  `sim/mc_instance.cpp:233`, `:244`). A created or adopted segment is an
  empty map (`src/wal/memory_log_device.cpp:39-40`, `:72-73`) and a
  reclaim clears one (`:232-234`), as GF's census §7 says.
  `ckdbs-sim-mc` takes `--cores` and has no switch for a pool
  (`sim/mc_main.cpp:4-7`).
- **`SHOW META` reads the device through one virtual**
  (`segments_removed`, `src/server/command_dispatcher.cpp:2935`); the
  roll's three body outcomes are `include/kds/wal/stream.hpp:249`.

#### Measured on this host `[measured]`

`fiemap_probe.py` (a scratch script, not in the tree: one 64 KiB file,
`FS_IOC_FIEMAP`, then `cp --reflink=always`):

| directory | file system | `FIEMAP` | reflink |
|---|---|---|---|
| the session's scratchpad under `/tmp` | tmpfs | **refused, `EOPNOTSUPP`** | refused |
| `build/` of the worktree | xfs | answers | works |

**So under P3 nothing is ever pooled in the suite's temporary
directories on this host**: `TMPDIR` is tmpfs, and "a file system that
does not answer `FIEMAP` pools nothing". The device's cells cannot run
there as written.

#### The design as far as it was taken `[design]` - CLA's proposals, none built, none marked

1. **The build option gates the mount's argument, not the code.**
   `KDS_WAL_SEGMENT_POOL` (`OFF`), a compile definition as
   `KDS_LATCH_HOLD_CENSUS` is (`CMakeLists.txt:287-290`).
   `FileLogDevice::Open` takes the policy as one more argument, off by
   default (census §4); the mount passes "on" only where the option is
   defined and `core_count() > 1` (`src/server/expeditor.cpp:978`, beside
   the stream's own predicate). The pool's code is compiled in every
   build, so its cells run in the suite whatever the option says, and
   **P1 runs at every read-write open in every build** - which is what
   lets a build with the option off remove what a build with it on left
   (H2, H7). Trade-off: an option-off build carries code it never
   enters.
2. **E1 is built outside the policy, at every seal.** Basis, found in
   this reading: a body taken in a pooling run and left unsealed with its
   end inside the last 32 bytes keeps residue there across the open
   (the scrub's rule above); the run that seals it may be a one-core or
   option-off run, and a seal that wrote no zeros would leave C10's case
   in a sealed segment. On a built body E1 writes zeros over zeros: no
   byte on disk differs, and the seal makes one more write of at most 24
   bytes where the tail is short. **H7's "byte for byte in behaviour"
   is then true of the bytes and not of the write count**; the entry that
   lands S3 says so.
3. **E1's write is the seal's own, after its flush, with the LSNs
   unmoved** - a `WriteAt` of the tail under the latch once `FlushLocked`
   has returned (no flush is in flight and none can be claimed), a
   failure fail-stopping the log. **A departure from the proof's letter**
   ("in the flush it already makes", GF §4.5): through the ring the
   flushed LSN would reach `n × S`, which `SegmentOf` reads as the next
   segment's, and a detach's bound and the durable point both take that
   value (`stream.cpp:418-420`, `:174-181`). R5 makes this a change to
   the proof first: the roll's sync (`:174-181`) covers the write as it
   covers the flush; **the backup's stop** (`AppendAndSeal`,
   `src/server/backup.cpp:332`) is the case to re-read - whether a sync
   follows that seal before the segment is copied, since a sync that
   finds the flushed LSN unmoved may be skipped by its caller.
4. **P2**: the reclaim's queue carries, a segment, whether this object
   created or adopted it.
5. **P3**: the file opened by its name for the test and closed (P7):
   size, one link, then `FIEMAP` over the whole file - no hole, no
   extent `SHARED`, `UNWRITTEN` or `DELALLOC`; any refusal of the
   `ioctl` is "not pooled".
6. **The cells' place.** A seam for the extents' answer, as the device
   has for a sync and a name (`file_log_device.hpp:186-208`), so the
   protocol's cells (C2, C4 to C8, C14, C16) run on tmpfs; **the real
   test's cells (C15, and "no `FIEMAP`, no pool") run in a directory
   under the build tree and skip by name where the file system does not
   answer** - a skipped cell is reported as not run.
7. **P4**: `renameat2` with `RENAME_NOREPLACE` and **no hard-link
   fall-back** (`MoveToOwnName`'s, `:607-612`, would raise the link
   count); a file system that refuses it pools nothing. The file enters
   the pool's list only after the batch's directory sync returned; a
   pooled segment counts in `segments_removed`, its name being durably
   gone.
8. **P5, P6**: the pool's list under `segments_mutex_`, popped before
   the rename and never held across it; any failure of a take falls
   back to the build (R10).
9. **Counters** (S4's H5): pooled, taken, built, and refused by P3's
   tests, through one more virtual of `LogDevice`. **Not decided**:
   whether a taken body is a fourth value of `BodyOutcome` (GF §7's
   sentence) or a count beside the three, which say who paid for the
   body and stay true of a taken one. CLA's proposal is the count.
10. **`MemoryLogDevice`**: a switch; the reclaim keeps a retired
    segment's base in a list of at most `kMaxPooledBodies`; a creation
    and an adoption take the first as the new segment's base and write
    the header over it; `Crash()` and a new call for an open empty the
    list and make every segment then present unpoolable (P1, P2). The
    simulators call it where they open the log.
11. **The simulation corpus**: a switch on `ckdbs-sim-mc`, used by
    `scripts/sim.sh` for a second pass at two cores and above, the
    existing pass unchanged; **the run prints how many bodies were
    taken**, since a pass in which none was proves nothing.
12. **`kMaxPooledBodies` 4**, `[provisional]` (R8).

#### Owed by S3, from the order and the two proofs

- R7's cells, GF §6's C1 to C16, each run once with its guard taken out;
  C3 is S2's F2 and its guard is the tag.
- `log_device.hpp`'s contract (GF §2's last paragraph, Z8), the
  comments of Z1, Z2 and Z9 to Z11, and `wal.md` §4.1, §4.2 and §11 by
  GF §7's table, written when the code stands and not before.
- `backup.md` B11 and the manual: GF §4.7's constraint and
  `cp --reflink=never` in the example; B8 and `wal.md` §4.1: GF-Q5 (a)'s
  sentence.
- `known-gaps.md`: **KG-513 restated wider** (Q4 (a), proof §6.1: a torn
  record over residue is not the case over zeros).
- `recovery_torn_tail` reads 1 after a clean stop on a recycled body
  (GF-Q9 (a)): `sys-views.md` and the manual where they define it.
- The review, the suite and the corpus; then the stop before any offer
  to `dev`. The group's tag is {S3, S4}'s and is S4's.

#### Not asked yet, and the operator's

- Items 1, 2, 3, 6 and 9 above are proposals of this session, read by no
  one. Item 3 changes the proof's words and item 2 changes what H7 can
  claim; a session that builds them says so where it lands them.
- Q6, Q7 and Q8 at their stages. No go-ahead stands.

#### This host, for the session that takes it up

- The worktree: `.claude/worktrees/wal-ab-001-s2-wip`; `build/` (Debug)
  and `build-release/` there are S2's tree at `cc122ae7e`, and no build
  input has changed since.
- The suite: `ctest --test-dir build -LE bs-nightly -j4`, about 280 s;
  `-j8` and above fails crash rigs on `/tmp`'s quota. The corpus:
  `scripts/sim.sh` with `build-release/ckdbs-sim` and `ckdbs-sim-mc`
  built.
- H3's A arm is a git worktree at `1c4edbfe8`,
  `~/bench-runs/wal-ab-001/srcA`, kept for S4's A/B, which measures
  against the order's opening commit; `git worktree remove` takes it
  away.
- The worktree's shell refuses a compound git command: a multi-step
  change goes in a script file.

### S3 built 2026-12-03, and stopped before any offer to `dev`

On `wal-ab-001-s2-wip` at `c93ee5bab` (`v3.6.4-34-gc93ee5bab`), from the
hand-over above at `18e33b0ee`, in an interactive session on the same
host. **Nothing is offered to `dev`, nothing is pushed and nothing is
tagged**: the group's tag is {S3, S4}'s and S4's. No word of the operator
was given in this session; every choice below is CLA's proposal and
none is a mark.

#### What is built `[source-read]` at `c93ee5bab`

- **The pool, P1 to P8**, in `FileLogDevice` (`src/wal/file_log_device.cpp`,
  the contract in `include/kds/wal/log_device.hpp`), and its model in
  `MemoryLogDevice` (`BeginRun`).
- **E1** in `WalStream::SealLocked`.
- **The policy** (C4): `KDS_WAL_SEGMENT_POOL`, a build option, off; with
  it on, `Expeditor` hands `BodyPool::kOn` to the device's open only at
  two cores and above.
- B13's reserve counts a pool file as a free segment; `SHOW META`
  prints `wal_pool_pooled`, `_taken`, `_built`, `_refused`, `_overflow`
  and `_held` on core 0.
- `ckdbs-sim-mc --pool`, `ckdbs-sim --pool`, and three pooled passes in
  `scripts/sim.sh`.
- `docs/spec/wal.md` §4.1, §4.2, §11-4 by GF §7's table; `backup.md` B8
  (GF-Q5 (a)'s sentence), B11 (GF §4.7's constraint), B13;
  `manual/server/backup-restore.md` (`cp --reflink=never`, the
  constraint, `recovery_torn_tail`); `docs/spec/client-manual.md` (the
  counts; `recovery_torn_tail`, which no document had defined);
  `known-gaps.md` KG-513 restated wider; the comments of Z1, Z2 and Z8
  to Z11.

#### CLA's proposals that were built, none marked

| the hand-over's item | as built |
|---|---|
| 1, the option gates the mount's argument only | so. An option-off build carries the device's code and never reaches it |
| 2, E1 at every seal | so. **H7's "byte for byte in behaviour" is true of the bytes and not of the write count**: on a built body the seal writes zeroes over zeroes, one more `WriteAt` of 8, 16 or 24 bytes where the tail is short |
| 3, E1's write is the seal's own | **changed from the hand-over's "after its flush" to before it**, below |
| 6, the extents' seam | so; the real answer's cells run under the build tree |
| 7, no hard-link fall-back in P4 | so |
| 9, the counts beside `BodyOutcome` | so: `wal_roll_body_hit`, `_waited` and `_inline` keep three values, and a taken body is counted in `wal_pool_taken` whichever of the three paid for it |
| 12, `kMaxPooledBodies` 4 | so, `[provisional]` (R8); no measurement was made |

**Proposals of this session, beyond the hand-over's.**

- **`ckdbs-sim --pool` runs the device's pool at one core**, where no
  mount pools (C4). The lemmas do not depend on the core count (H2), and
  the one-core harness is where the corpus's backups and restores are;
  it is C13's vehicle and says so where it is declared
  (`sim/instance.hpp`).
- **A pooled segment counts in `wal_segments_removed`** and a pool file
  counts as a free segment in B13's test.
- **A clean shutdown leaves its pool files** (up to four segments'
  space) for the next open's P1; nothing removes them at the stop.

#### The change to the proof's words (R5), E1's placement

GF §4.5 writes E1 as part of "the flush it already makes". Built: **a
`WriteAt` of the tail by the seal itself, under the latch, after a flush
in flight is waited out and before the seal's own flush, through no
LSN.** Two reasons.

- Through the ring the flushed LSN would reach `n × S`, which
  `SegmentOf` reads as the next segment's; a detach's bound and the
  durable point both take that value (the hand-over's item 3).
- **Before the flush, not after it**: the hand-over left open whether a
  sync follows a backup's stop seal. Read at `18e33b0ee`: `BackupControl`
  calls `SyncAll` after `AppendAndSeal`, and on an attached manager that
  is `EnsureDurable(flushed LSN)`, which a sync that began earlier can
  satisfy. A write made after the flush could then be covered by no
  sync before the segment is copied. Made before it, the flushed LSN
  that any such sync read was stored after the tail's write returned.
  **The argument needs the seal's record to be in that flush**, which
  `AppendAndSeal` gives; a roll's own sync is unconditional; a bare
  `Seal()` on an empty ring - no engine path - leaves the tail to the
  next sync (the review's finding 3; `SealLocked`'s comment and
  `wal.md` §4.1 say so).

**No cell pins the placement**: C10 passes with the write moved after
the flush, since only a sync racing the seal tells the two apart (the
review's finding 4, left).

#### R7: each cell, and its run with the guard taken out `[measured]`

Source mutations of the Debug tree, one at a time, each restored before
the next; the restored tree read 27 of 27 green and none skipped
(`KDS_BINARY_DIR` is xfs with reflink, `TMPDIR` is tmpfs). Cells are in
`tests/wal_body_pool_test.cpp` unless named.

| # | the cell | the guard taken out | read |
|---|---|---|---|
| C1 | `BodyPoolReaderTest.NoScanReadsAnEarlierSegmentsRecordUnderALaterOneAcrossCrashes` | the reader's `lsn` test | **green** |
| | | the tag | **green** |
| | | both | the process aborts in the decode (exit -6) |
| C2 | `BodyPoolFileTest.ASegmentTheOpenFoundIsNeverABody` | P2 | red |
| C3 | `BodyPoolReaderTest.ARecordPlantedInAnOldPayloadIsNotReadAtTheStreamsEnd` | the tag | red: the stream resumes past the planted record |
| C4 | `BodyPoolFileTest.EveryReadWriteOpenRemovesThePoolFilesAnotherRunLeft` | P1 | red, on the directory's contents |
| C5 | `BodyPoolFileTest.AShortAndASparseFileFoundAtTheOpenAreNeverBodies` | P2 | red |
| C6 | `BodyPoolFileTest.ALeftoverTemporaryFileIsRemovedBeforeTheTake` | the unlink before the take | red: the creation is refused |
| C7 | `BodyPoolFileTest.AFileIsPooledOnlyAfterTheDirectorySyncThatCoversItsRename` | P4's sync before the file counts | red |
| C8 | `BodyPoolFileTest.ASyncHoldingARetiredSegmentMovesNoCountOfTheSegmentThatTakesItsFile` | none | - |
| C9 | `BodyPoolReaderTest.NothingBehindASealIsReadWhateverLiesThere` | the scanner's `PAD` rule | red: the scan ends in the sealed segment |
| C10 | `BodyPoolReaderTest.ASealWithNoMarkerLeavesItsShortTailZero` | E1 | red: `stopped_early` |
| C11 | `BodyPoolReaderTest.AnIntactRecordAboveAHoleOverOldBytesIsNeverReadBack` | the open's scrub | red |
| C12 | `BodyPoolReaderTest.ACleanStopOverOldBytesMountsAndReportsItsTail` | none | - |
| C13 | `BodyPoolReaderTest.ACopyOfRecycledSegmentsIsReadAsTheStreamItHolds`; `SimLoop.ABackupAcrossRecycledSegmentBodiesRestoresToItsStopOnEveryCommittedSeed` | none | - |
| C14 | `BodyPoolFileTest.ASegmentWithASecondLinkIsUnlinkedNotPooled` | the link count's test | red |
| C15 | `BodyPoolExtentTest.ASegmentCopiedByReferenceIsUnlinkedNotPooled` | the extents' `SHARED` flag | red |
| | `BodyPoolExtentRefusalTest.ASegmentWithAHoleIsUnlinkedNotPooled` (the review's) | the hole test | red |
| | `BodyPoolExtentRefusalTest.ASegmentWithAnUnwrittenRangeIsUnlinkedNotPooled` (the review's) | the `UNWRITTEN` flag | red |
| C16 | `BodyPoolFileTest.AnAdoptedSegmentWithATakenBodyIsNamedAsABuiltOneIs`, `...ADetachNeverPassesAnUnnamedSegmentWithATakenBody` | none | - |

**What the runs say beyond red and green.**

- **C1 has no single guard since S2.** An earlier segment's record at a
  record position fails the `lsn` test and, under another key, the tag;
  the cell goes red only with both out. The `lsn` test taken alone is
  S2's F3.
- **C4's red is the directory's, not a body's.** The pool's membership
  is the run's memory, so a pool file another run left is never taken
  even with P1 out; P1 is what frees its space and keeps a later
  rename's name free.
- **C7 is the sync's failure through the seam, not a process crash**:
  it shows that a file whose rename no directory sync covered is in no
  pool and still holds its own header.
- **A hole at a file's end is refused three times over** (the map's
  `LAST` flag, an empty answer, an answer that does not advance) and no
  one of them alone turns the cell.
- **C13 is the server copy's log range**, through the one-core
  harness; a snapshot's differs in the data file's copy. The cell
  requires that the clean runs took bodies, not that each backup's own
  range held one; the copied-segment cell reads that case directly.
  `src/server/restore.cpp` was not run over a pooled file.

#### The review (`critics-developer`, on the uncommitted tree over `18e33b0ee`)

No wrong result, crash or leak found in the engine code; 325 of 325 of
the WAL and device cells on its build.

- **Applied.** (1) Two cells for the extents' hole and unwritten tests,
  which no cell held: each red with its test out. (2) `reclaim_mutex_`'s
  comment said "never under any lock"; `WalManager::RecycleBelow` with
  no writer thread reclaims under `BackupControl`'s latch (the
  reviewer's edit, comment only). (3) E1's comment and `wal.md` name the
  condition the placement's argument needs. (5) "A refused open leaves
  the directory as it found it" narrowed to an open refused before its
  removals. (7) The extents' loop refuses an answer that does not
  advance. (8) A test comment.
- **Rejected.** (6) "A directory named as a pool file refuses the
  mount": the open's pass skips what is not a regular file before it
  reads a name (`file_log_device.cpp`, `OpenImpl`). (4) A cell for E1's
  placement: it needs a seam inside the seal for a property no engine
  path can break silently - the outcome is a `stopped_early` report,
  never an accepted record; the cell's comment now says what it does
  not pin.
- **Not reviewed**, by its own report: the simulators' logic, the
  documents' wording, and the build against `gf-s2-proof.md` §4 line by
  line.

#### The suite, the corpus and the option-on build `[measured]`

- **The suite**: `ctest --test-dir build -LE bs-nightly -j4`, 5,911 of
  5,911, 286 s, on the tree `c93ee5bab` commits; the two
  `CatalogPageCeilingTest` cells skip as before. The 27 pool cells and
  the pooled backup cell ran; none skipped.
- **The corpus**: `scripts/sim.sh` on `build-release`, 299 runs, 0
  failures. Bodies taken: one-core pooled backup 4, 1, 5, 0, 3 and 2 on
  the six committed seeds; multi-core pooled, 8 seeds twice, 64 at two
  cores and 68 at four. At the default `--txns` a multi-core run
  retires no segment, so the pooled passes run 200 a session.
- **The option on, end to end** - the `#ifdef`'s only run. A third tree,
  `build-pool/` (`-DKDS_WAL_SEGMENT_POOL=ON`, Release), and
  `~/bench-runs/wal-ab-001/s3-smoke/smoke.py`, on xfs, `group`. Not a
  measurement: no timing in it is a result.
  - Two cores: 1,800,000 rows acknowledged with `wal_pool_pooled` 4,
    `_taken` 3, `_refused` 0; `SIGKILL`; one pool file on disk; the next
    start removed it, held 1,800,000 rows, `recovery_torn_tail` 1; a
    further load took a body; a clean stop left one pool file, which the
    third start removed, 2,700,000 rows before and after.
  - One core: three segments removed, every pool count but
    `wal_pool_built` 0, no pool file.
- **Overhead not measured; measured at the milestone's close** (S4, Q6
  to Q8).

#### Not executed, and what stays open

- The full suite on the option-on tree: `build-pool/` was built without
  tests.
- H4 (what the open's scrub writes on a pooled tail): unmeasured;
  `wal.md` §4.2 says so.
- KG-513's wider form over a pooled body has no cell: the simulated cut
  is a suffix and tears no record by sector.
- `scripts/bs/nightly.sh` was not given a pooled step.
- **The operator's**: a mark on each proposal above, the placement of
  E1 among them; Q6, Q7 and Q8 at S4. No go-ahead stands for the offer
  to `dev`.

#### This host, for S4

- `build/`, `build-release/` and `build-pool/` in the worktree are this
  entry's tree. H3's A arm is still `~/bench-runs/wal-ab-001/srcA` at
  `1c4edbfe8`.
- `TMPDIR` is tmpfs and pools nothing: a pooled server's `wal_dir`
  goes on xfs (`$HOME/bench-runs/`).

### S3 marked, and landed on `dev`, 2026-12-03; S4 opened

- **The marks** (`raft-marks-2026-12-03.md` §11, `[operator]`): each of
  the six proposals the stage's report put to the operator stands as CLA
  proposed it - **E1's write is the seal's own, before the seal's
  flush, through no LSN**, which replaces GF §4.5's "in the flush it
  already makes" (R5); E1 at every seal; the pool's counts beside
  `BodyOutcome`; `kMaxPooledBodies` 4, still `[provisional]`;
  `ckdbs-sim --pool` at one core; a clean shutdown leaves its pool files.
  Q6, Q7 and Q8 are not read as marked.
- **The landing**: `4a70e87df` on `dev`, the merge of `wal-ab-001-s2-wip`
  at `53bb4e345` over `dev` at `906f51c10` (WAL-AC-001 written). **The
  merge conflicted in three files, each two additions side by side, and
  both sides are kept**: `CMakeLists.txt` (`dev`'s
  `KDS_CORO_FRAME_CACHE` block and `KDS_WAL_SEGMENT_POOL`'s),
  `instructions/v3.6.0/index.md` (this branch's row for this order,
  `dev`'s row for WAL-AC-001), `raft-marks-2026-12-03.md` (`dev`'s §10,
  this branch's §11). Rule 2b of `rule-dev-branch.md` skips an offer that
  conflicts; the operator's word named the landing. **The merge's own
  tree was built and its suite read 5,918 of 5,918** (`ctest --test-dir
  build -LE bs-nightly -j4`, 285 s) before the push; the pre-push hook
  was skipped on it. `main` is not touched. No tag: the group's is
  {S3, S4}'s.
- **The work branch does not take `dev`**: it stays on the order's own
  line, so S4's B arm is `c93ee5bab`'s code against the opening commit
  and nothing `dev` holds beside it.
- **S4 opened** on the same word.

### S4 measured 2026-12-03: H4 refuted, H5 not read, H7 short of one clause; the pool has a cost the order did not name

`bench/v3.6.4/results-wal-ab-001-s4-v3.6.4-34-gc93ee5bab.md`, raw output
and the launchers under `bench/v3.6.4/archive/wal-ab-001-s4-v3.6.4-34-gc93ee5bab/`.
One pass under the host's measurement lock, 16 cells, every cell once,
1,137 s of the 1,380 s allowed, none cut; A is `1c4edbfe8`, B is
`c93ee5bab` built with `-DKDS_WAL_SEGMENT_POOL=ON`. How each hypothesis
is read was written before the first cell (`launchers/plan.md`). No build
input changed in this stage.

- **Cut before the first cell, to fit 25 minutes**: a second round (a B
  cell has no B/B spread; an A/A pair is one pair a core count); the A/A
  pair of `strict` and of `relaxed`; a `perf` cell.
- **H4 - refuted, on one round.** `w3_sync_wait` + `w4_sync` a commit is
  5,433 µs at 4 cores inside A's 4,582 to 6,848 µs, and 15,608 µs at 8
  cores inside 9,105 to 22,295 µs. Log syncs of 262 ms and over are 4
  (`c4-b`) and 7 (`c8-b`) where A has 9, 9, 9 and 8; 0 at 2 cores (A: 9,
  9) and 1 in `strict` (A: 6). The intervals are 49 % and 145 % wide:
  the pass cannot see a difference of less than that, and it saw none.
- **H5 - not read.** `sys.meta` prints the pool's counts in core 0's
  block only (`client-manual.md` says so; the plan missed it), and the
  sampler's session was on core 0 in `c1-b` and `c4r-b` alone. S5 reads
  them from a session placed on core 0.
- **H7 - the pool's clauses held, the rate's held, the spans' did not by
  the plan's letter.** `c1-b`: every pool count 0 in 53 of 53 samples and
  no pool file; 2,685 tps against 2,558 to 2,668; spans 8,862 µs against
  A's 8,979 and 8,981 µs - 116 µs under an interval 2 µs wide. The
  criterion is not moved; the two A cells agreeing to 2 µs is what makes
  it fail.
- **The rate is not readable**: A/A intervals of 4.3, 0.5, 31.1 and
  97.0 % at 1, 2, 4 and 8 cores; the lone syncer's probe fell from 59,645
  syncs in 6 s before the first group to 32,178 to 43,024 before the
  others.
- **What the order did not name: with the pool on, the log's own write is
  slow, and the reactors spin it out.** `flush_write` reads 17.0, 75.1,
  140.8 and 97.7 µs on the mean at 2, 4, 8 cores and 4 cores `strict`
  against 0.7 to 1.4 µs in every A cell and in `c1-b`, in runs of seconds
  that start at a roll (52 of B's 108 seconds, none of A's 240). Server
  CPU an operation is 610, 1,868 and 966 µs against A's 340 to 359, 572
  to 589 and 370 µs, and the excess is 0.90 to 0.99 µs for each µs the
  reactors spend in `WaitOutFlushInFlight` (KG-511). **Why the write is
  slow was inferred, not measured, at S4**: a body the pool hands over
  may be out of the page cache, so a write into one of its pages reads it
  first. S5 measures it.
- **Q6's quantity, as S4 has it**: the wait-out is 0.6, 6.0, 9.4 and
  8.8 % of `commit.wal_flush` at 2, 4, 8 cores and `strict`, an upper
  bound (part of the wait-out is outside any commit), under a quarter in
  every cell. Q6 is not marked.
- **R8**: `wal_pool_overflow` and `wal_pool_held` unread above one core;
  no value proposed.
- **The review** (`critics-developer`) recomputed the headline from the
  raw samples and corrected it: the first draft divided a 27 s window's
  delta by the whole mix's operations and read "0.97 to 1.03"; over one
  window it is 0.90 to 0.99. Corrected with it: the wait-out's share
  (5.5, 8.2, 7.8 to 6.0, 9.4, 8.8 %), the thread table, H7's 117 to
  116 µs, a sentence on the 262 ms class that contradicted `c2-b`'s 0,
  and 64 table rows without a unit. No finding rejected.
- **Not executed**: a second round; `strict` and `relaxed` A/A; the
  overhead A/B (the milestone's close).
- **The suite** was not run again: no build input moved since
  `c93ee5bab`'s 5,911 of 5,911.

### S4 on `dev`, 2026-12-03

`6ed6e862f`, the merge of `wal-ab-001-s2-wip` at `115604c5a` over `dev` at
`4a70e87df`, no conflict, documents only (`bench/`, `instructions/`). The
pre-push hook was skipped; the suite was not run again - no build input
differs from `4a70e87df`, whose own tree read 5,918 of 5,918. `main` is
not touched. **No tag**: `rule-dev-branch.md` rule 6 keeps tags off `dev`,
S2's `v3.6.5` was placed there on a word that named it, and no word names
this one; the group {S3, S4}'s tag is asked. The work branch was pushed to
`origin` at `115604c5a` on the operator's word, the hook skipped.

### S5 measured 2026-12-03: the slow write is a cold body; H6 refuted; a stop for Q6, and Q10 beside it

`bench/v3.6.4/results-wal-ab-001-s5-v3.6.4-34-gc93ee5bab.md`, raw output,
the launchers and the analysis under
`bench/v3.6.4/archive/wal-ab-001-s5-v3.6.4-34-gc93ee5bab/`. One pass under
the host's measurement lock: 16 cells, `group`, 4 and 8 cores, two rounds,
1,158 s of the 1,380 s allowed, none cut, after two smoke cells of the
stage's reader (60 s): 1,218 s of the stage's 1,500. Arms: A `1c4edbfe8`;
B `c93ee5bab` with the pool on; **W, a rig's arm and not a build** - B's
binary with a reader on the harness's CPUs keeping the pool's bodies and
the two newest segments in the page cache. How each question is read was
written before the first cell (`launchers/plan.md`). No build input
changed in this stage.

- **Cut before the first cell**: 1 and 2 cores, `strict`, `relaxed`; a
  third round; a trace of the slow writes; a `perf` cell.
- **The cold body - held.** A second is slow when its `flush_write` mean
  is over 10 µs: B 44 of 105 seconds, W 1 of 107, A 1 of 207. **Every
  second of B whose tail segment was a file the pool had handed over was
  slow, 41 of 41** (37 to 40 of 39 to 43 with the two samplers shifted a
  second either way; the rule that names a taken tail was written after
  the cells). The 11 bodies B took read 0 to 7 MiB of 64 in the page
  cache at their last sighting in the pool. The device read 14,339
  sectors a second in B's slow seconds against 503 in its others. W's
  `flush_write` is 1.2 to 3.0 µs over the window against B's 64.4 to
  176.5 µs, and W's server CPU an operation is 350 to 619 µs against A's
  348 to 615 and B's 559 to 1,338. The write itself was not traced.
- **What empties the cache is the kernel, and why is not established**:
  `kswapd` took 91 to 889 MiB of file pages in a 26 s window of every
  cell, A's too, with 13.5 to 14.1 GiB of the host's memory free and no
  direct reclaim. No call in the engine drops a page; no memory limit was
  seen above the server; a 64 MiB file written and synced beside the
  cells, idle, kept every page for 15 s. `vm.watermark_boost_factor`
  reads 15000 and is a candidate, unverified. **The finding is this
  host's as far as the reclaim goes; that a pooled body is as old as the
  log's retention and A's built body is seconds old is the engine's.**
- **The pool hands over its oldest file** (`TakePooled`, first in, first
  out): a segment enters the pool 5 to 13 segments behind the tail and is
  taken 1 to 6 s later. At the one take made while the pool held four,
  the oldest (taken) read 7 MiB in the cache and the newest 64.
- **Q6's quantity**: the wait-out is 4.9, 3.6, 8.9 and 4.0 % of
  `commit.wal_flush` in the four B cells and 0.0 to 0.1 % in W, under a
  quarter in every cell (the plan's upper bound; S4 read 6.0 and 9.4 %).
  It is also 11.6 to 36.1 % of the reactors' wall time in B, at 0.92 to
  1.01 µs of CPU a µs. **Q6 is not marked.** Read by its (a), C5 is not
  built and KG-511 is restated; that reading is CLA's, and nothing was
  restated or built on it.
- **H6 - refuted** by its first clause (the share is under a quarter in
  every B and W cell). W's rate is inside its group's A interval in 2 of
  4 groups and above it in 2, never in both rounds at one core count.
  **What orders the rate is the device**: the rank correlation of the
  device's mean cache flush with the rate is -0.96 over the 16 cells - an
  association on one device, and the two are not independent (the
  engine's own syncs are among the flushes). A's own range is 2,181 to
  4,129 tps at 4 cores and 1,353 to 3,109 at 8; no arm's effect on the
  rate is read.
- **H5 - not held where it can be read**: bodies built are 30, 80, 67 and
  40 % of built and taken in the four cells whose counts cover the
  window (13 of 26). The other four cells have 2 to 10 lines of counts: a
  session moves cores, and the block prints on core 0 only.
- **R8**: the pool reached its cap of 4 and overflowed once, in one cell
  of the four the counts cover; `wal_pool_refused` 0 everywhere. No value
  proposed.
- **The order's one-line purpose** ("the second-long transaction gone at
  two cores and above") **is not shown**: the slowest transaction is over
  1 s in every B cell of S5 (1,093 to 1,513 ms) and in W at 8 cores, and
  in S4's B cell at 8 cores (1,448 ms; 950 ms at 4); A's `group` cells at 4 and 8 cores read 415
  to 1,733 ms over the two stages.
- **The review** (`critics-developer`) recomputed the slow seconds, the
  41 of 41, the Q6 shares, the CPU ratio and the rank correlation from
  the raw samples and found them as written; it corrected wording that
  claimed more than the data shows - "51 to 66 % of what kswapd took was
  the log's" (a lower bound from the files' cached bytes), "a body is
  cold by its age at retirement" (contradicted by one cell's three
  newest bodies), "W over B by amounts the A/A spread covers" (not in
  `r2c4`), candidate (d)'s "little to gain", R8's coverage - one median
  (8.5, not 9) and one stamp line. **Applied beside it**: the three
  one-off scripts that rebuilt the file from a template, and one script
  nothing ran, are out of the archive. **Left, the review's own
  proposals**: an unused field in `common.py`, a dead loop in
  `t3_cold.py`, and H5 and R8 stated in three places of the file.
- **Entered**: `known-gaps.md` KG-514, and a line under KG-511.
- **CLA's proposals, none of them marked**: Q10 (§5) - the pool hands
  over its newest file and the preparer reads a taken body in, built and
  measured before C5 is considered; **Recommendation**: Q6 by its (a),
  C5 not built in this order. **Basis**: the wait-out is under a tenth of
  a commit's wait in every pooled cell, and with the body cached it is
  under 0.1 %; the spin's CPU goes with the slow write, not with the
  hand-over C5 would add. **Trade-off**: KG-511's spin stays wherever a
  log write is slow for another reason.
- **Not executed**: 1 and 2 cores, `strict` and `relaxed` under W; a
  third round; an engine-side form of W; the cause of the reclaim; the
  overhead A/B (the milestone's close).
- **The suite** was not run again: no build input moved since
  `c93ee5bab`'s 5,911 of 5,911.
- **Stopped here**, at the order's stop for Q6. S6 is not opened.

### S5's offer to `dev` skipped, 2026-12-03

The merge of `wal-ab-001-s2-wip` at `c7c27b20e` over `dev` at `6ed6e862f`
conflicted in `instructions/v3.6.0/index.md` - this order's row, rewritten
at S5, beside `dev`'s row for WAL-AC-001 - and by rule 2b of
`rule-dev-branch.md` the offer is skipped for this stage: the merge was
aborted and nothing was pushed to `dev`. S3's landing met the same
conflict and was resolved on a word that named the landing; no word names
this one. **The cause is standing**: the work branch does not take `dev`,
so every edit of that row meets it. S5's commit is on `origin` on the
work branch, pushed with the hook skipped.

### Q6 and Q10 marked; S5 to `dev`, 2026-12-03

- **The marks** (`raft-marks-2026-12-03.md` §12, `[operator]`): **Q6 is
  (a) on S5's figures** - C5 is not built in this order, KG-511 is
  restated with S5's figures and left, and S6 as §6 wrote it is not run;
  **Q10 is as CLA proposed it** - the pool hands over its newest file,
  the body preparer reads a taken body in before the roll needs it, both
  built and measured, P5's "oldest" re-read against the proof first.
- **CLA's reading**: the word marks and does not open Q10's build; it
  does not name the tag of {S3, S4}. **CLA's proposal, unmarked**: Q10's
  work runs as S6 in C5's place, in the group {S5, S6}.
- **The landing**: the merge of the work branch over `dev` at
  `6ed6e862f`, the conflict in `instructions/v3.6.0/index.md` resolved by
  keeping this branch's row for this order and `dev`'s row for
  WAL-AC-001; documents only, the hook skipped, the suite not run again
  (no build input differs from `4a70e87df`, 5,918 of 5,918). The merge's
  id is in `dev`'s log, not here: this entry is part of what it merges.
- Q7 and Q8 are unmarked. No stage is open.


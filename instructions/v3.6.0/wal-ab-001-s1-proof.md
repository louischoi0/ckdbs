# WAL-AB-001-S1 - the proof: a seed in the CRC's initial state does not hold (a2) - it cancels out of a candidate that mixes residue with the stream's own records - and a keyed tag over the record's CRC does, to 2^-32 a mount, once the open's scrub leaves no header at the end it found

Written by CLA on worktree `wal-ab-001-recycled-segment-body` from
`1d57650ef` (`v3.6.4-18-g1d57650ef`), in an interactive session under the
operator's standing go-ahead of 2026-12-03 (`raft-marks-2026-12-03.md`
§6). Documents and one script
(`bench/v3.6.4/archive/wal-ab-001/s1/seed_cancel.py`, its output beside
it); **no build input changed and no engine code was built or run**. The
order is `workorder-wal-ab-001-recycled-segment-body.md`; the census is
`wal-ab-001-s0-census.md`; GF's proof is `gf-s2-proof.md`, whose model
(M1 to M3), protocol (P1 to P8, E1), lemmas ((a) to (i)) and cells (C1 to
C16) are used here by those names. "GF's C3" is a cell of that file; "C1"
alone is this order's candidate.

Tags as the order's. A line number is `[source-read]` at `1d57650ef`.
`[run]` marks what the script ran. **A lemma here is an argument from the
lines and assumptions it names; none has a cell yet** (§8).

**The result in six lines.**

1. **H1 is refuted for C1 as the order writes it** `[run]`. A CRC that
   starts from a seed is affine in the seed, and each record's stored CRC
   is too. A candidate whose first sector is residue and whose later
   sectors are the stream's own records carries those records' CRC fields
   inside what its own CRC covers, and for record lengths a writer can
   choose the seed's contributions cancel: the planted header is accepted
   under **2,000 of 2,000 random seeds**, by a CRC the planter computed
   with no seed (§3).
2. **C1 is revised to a keyed tag, C1'** `[design]`: the segment's header
   carries a 128-bit key drawn at the creation, and a record's bytes 4 to
   7 are the low 32 bits of SipHash-2-4, under that key, of the record's
   LSN, its unkeyed CRC32C and its length. The record's layout and size do
   not move (§2).
3. **H1 holds for C1' with one change more, E2** (§2.5): the open's
   scrub writes a marker over the record header it keeps at the end
   today. Under two assumptions more than GF's model (M4, the key's
   source; M5, SipHash-2-4 as a pseudorandom function) and three lemmas
   read from the tree (K, the key is drawn after the residue is fixed; L,
   what of a key or a tag leaves the engine; S, no header that stood at an
   end is on the device after the open's sync): **a candidate whose
   header the segment's stream did not write at that position is accepted
   with probability at most 2^-32, and a mount tests one such candidate**
   - H1's figure, 2^-32 a mount (§4). **Without E2 the review broke it**
   (§6.2, §11).
4. **H2 holds**: (a1) and (b) to (i) stand with C1', C2 and C4 in place,
   at every core count and across a mount that changes it (§5).
5. **H8 does not hold as worded** (§6). By accident a torn record's mix
   passes as often over residue as over zeros. By construction it can be
   made to pass today, by the record's own writer, with zeros in the lost
   sectors; over residue it can be made to pass **with bytes the planter
   chose, and for another writer's record if the planter knows that
   record's bytes in the lost sectors**. No seed and no key over the CRC
   changes that; KG-513 is restated wider. Q4 (a) is kept - nothing is
   built for that case - and its guards are named. **The review found two
   wider forms of it that exist today with no pool**, both through the
   header the scrub keeps; E2 ends both (§6.2).
6. **C2 holds what it claims and no more**: a segment of another volume
   is refused at every scan, and a volume and a restore of it are one
   identity (§7).

**What S2 opens on** (Q1, `[quiet-wrong]`): CLA's reading that H1 and H2
hold for C1', adopted on the operator's standing go-ahead and **not the
operator's mark on this proof** (§9).

## 1. The model

GF's M1 (a write: after a power cut, any subset of an unsynced write's
device sectors, each whole, and "a sector not kept holds what was durable
there before"), M2 (a name) and M3 (an extent), unchanged. Added:

- **M4, the key's source** `[assumed]`. `getrandom(2)` returns bytes that
  are uniform and independent of every byte the process and its clients
  produced before the call, and of every later call's. The host's kernel
  was not read.
- **M5, the tag's function** `[assumed]`. SipHash-2-4 with a uniform
  128-bit key is a pseudorandom function: to a party that does not hold
  the key, its outputs on distinct inputs are indistinguishable from
  independent uniform values. This is the function's published design
  claim; nothing here re-derives it.
- **T, the planter** `[design]`. A client of the wire protocol, any
  number of sessions, any role - with roles off, as they are by default,
  that includes `BACKUP`. A restore is the server's command line
  (`main.cpp:51-54`), not a statement, and outside T. It chooses every byte of every
  value it writes and so, to the extent GF's proof §3.3 assumes, bytes of
  logged pages and values. It reads replies and `sys` views. **It does not read
  the files of `wal_dir`, a backup or the archive, nor the process's
  memory; it does not choose when the power is cut.** The proof grants it
  more than that last clause: every lemma below holds for any subset of
  sectors M1 allows, as if the planter chose the subset - with no
  knowledge of a key, which a power cut has none of. A party that
  reads the log's files holds every key and is outside T - it can also
  write them.

**The words.** A *candidate* at position `p` of segment `n` is the bytes a
scan's cursor stands on there: a length at `p`, a tag at `p + 4`, and what
the length says follows. It is **own-headed** if bytes `p` to `p + 7` on
the device are the ones segment `n`'s stream wrote there for a record it
appended at `p`, and **foreign-headed** otherwise - residue, zeros, or the
stream's bytes for something else. Records are 8-aligned and a device
sector is a multiple of 8 bytes, so bytes `p` to `p + 7` lie in one
sector and are kept or lost together.

## 2. C1' and C2 as they will be built `[design]`

### 2.1 The segment's header, version 3

| offset | field | |
|---|---|---|
| 0 | `magic` (8) | unchanged |
| 8 | `format_version` (4) | **3** |
| 12 | `core_id` (4) | unchanged |
| 16 | `segment_no` (8) | unchanged |
| 24 | `start_lsn` (8) | unchanged |
| 32 | `crc32c` (4) | over bytes 0 to 31 **and 36 to 63** |
| 36 | `reserved` (4) | 0 |
| 40 | `record_key` (16) | two 64-bit words, drawn at the segment's creation (C1') |
| 56 | `volume_id` (8) | the superblock's (C2) |

Bytes 64 to 4095 stay zero. `kSegmentFormatVersion` and
`kMinReadableSegmentFormatVersion` are both 3: a version-2 segment is
refused `Corruption` by name where a log is read with no superblock in
front of it (`record.cpp:263-273`). **The decoder reads the version
before it tests the CRC**, which today it does after
(`record.cpp:252-257`): a version-2 header's CRC covers bytes 0 to 31
alone and would fail version 3's rule as "header crc mismatch", not by
name. A header whose version field is below 3 is tested by the rule of
bytes 0 to 31 and then refused by its version; one at 3 by the wider
rule; any other value is refused as today.

### 2.2 The record's tag

The record's header keeps its 32 bytes and its offsets
(`record.hpp:327-336`). Bytes 4 to 7, today `crc32c`, become **`tag`**:

    crc = CRC32C(bytes 8 .. total_len)                      -- as today, no key
    tag = low 32 bits of SipHash-2-4(record_key,
              lsn (8 bytes) || crc (4 bytes) || total_len (4 bytes))

all little-endian by the explicit store helpers (invariant 6). The reader
recomputes both and compares the tag; its other tests - the length's
bounds and `lsn == position` - stand (`record.cpp:140-144`, `:215`).
`total_len` enters the tag, so the length is no longer "outside its own
protection" (`record.hpp:338-341`).

**Why the CRC stays**: it is what covers the record's bytes, at the
hardware's speed; the tag covers 16 bytes whatever the record's size, so
C1' costs a record a fixed ten SipHash rounds and no pass over its
payload. H3 is S2's to measure, and its wording moves: "the seeded CRC is
the unseeded one's time" becomes "the tag's fixed cost is inside the
floor".

### 2.3 Who draws the key, and who hands over the identity

- **The device draws the key** (census §5): `LogDevice` gains one call
  that returns 16 bytes. `FileLogDevice` takes them from `getrandom`; a
  failed or short read refuses the creation, and a creating roll that is
  refused fail-stops the log as any failed creation does
  (`stream.cpp:197-199`). `MemoryLogDevice` takes them from a generator
  fixed at its construction and never reseeded - a simulated crash acts
  on the same object (`memory_log_device.cpp:271`) - so a simulated log
  is a function of the simulation's inputs and the golden log, whose CRC
  covers the header blocks, pins it
  (`tests/wal_golden_log_test.cpp:220-266`).
- **The stream** asks for a key in `StartSegment`, before it encodes the
  header (`stream.cpp:183-189`), keeps it for every `EncodeRecord` until
  the next `StartSegment`, and at an open takes the last segment's key
  from the header its tail scan read (`stream.cpp:213-232`).
- **`ScanLog`** takes each segment's key from the header it validates and
  hands it to that segment's `RecordReader` (`log_scanner.cpp:120-144`).
  No caller of `ScanLog` passes a key, so none can pass a wrong one (R4).
- **The identity is bound to the device at its open**: `FileLogDevice`'s
  `Open` and `OpenReadOnly` take the expected `volume_id`, the device
  reports it, the stream stamps it into each header it encodes and
  `ValidateSegmentHeader` refuses a header that carries another
  (`log_scanner.cpp:20-24` is where `core_id` is compared today). The
  mount passes the superblock's; a backup's verification and a restore's
  target scan pass the manifest's, which gains the key `volume`, optional
  to the parser so that an older manifest still parses and is refused by
  its superblock's version (census §3). A manifest of this version with
  no `volume` is refused by name; **an absent key is never read as 0**.
  **Equality only**: no value means "any".
- **The superblock** gains `volume_id` past its last field, version 44.
  `BootstrapDatabase` is handed the value by its caller - the server
  draws it from `getrandom`, never 0; the simulator and the cells pass a
  fixed non-zero one. **A version-44 superblock whose `volume_id` is 0 is
  refused at its decode**: 0 is no identity, and nothing mounts one.

### 2.4 The changes to the order's words

- **C1 becomes C1'** (§3): "every record's CRC32C in that segment is
  computed from an initial state derived from it" is replaced by §2.2. The
  operator's allowance is of a format event for the seed
  (`raft-marks-2026-12-03.md` §4); C1' is the same event - one header
  field, one rule for bytes 4 to 7 - with the rule changed because the
  one written does not prove what it was written for.
- **R3** is `FileLogDevice`'s: the key it draws is a function of nothing
  a client can know, and no statement, view or error text returns a key,
  a tag or a header's bytes. `MemoryLogDevice`'s keys are known by
  design; it is a test double and its header says so.
- **R4**'s checklist is `ScanLog` (census §2); its "archive's
  verification" names no decoder.
- **H3** as §2.2 restates it.
- **R3 reaches one text more** (§4.2): a backup's verification refuses a
  file whose checksum differs by naming the file and its sizes, **without
  either checksum's value** (`backup_manifest.cpp:359-364` prints both
  today).

### 2.5 E2 - the scrub leaves a marker, not a header `[design]`

Added by this stage, after its review (§11). Today the open's scrub
zeroes what lies past the end it found and **keeps the 32 bytes at the
end**, so that the scans after it still read a torn tail as torn
(`stream.cpp:241-244`). Under E2, when those 32 bytes are not all zero,
the scrub writes over them **a marker: a `total_len` of 1 and 28 zero
bytes** - not zero, so every later scan still stops early there and
`recovery_torn_tail` reads what it reads today, and refused by the
length's test before any tag or CRC is looked at (`record.cpp:140-144`),
whatever the key. The open's sync makes it durable before the first
append, which overwrites it (`stream.cpp:85-96`). E1, GF's, is the same
kind of write at a seal; E2 is at an open.

It is built at S2 with the format and is not behind the pool's option:
what it closes exists today (§6.2).

## 3. H1 for C1 as written: refuted `[run]`

### 3.1 The reason

`Crc32cExtend(s, B)` is affine over GF(2) in the pair (`s`, `B`): with
`U` the register's step over one zero byte, it is `U^|B|(s)` plus a term
in `B` alone plus a constant. A record `R_i` that the stream writes under
a seed whose state is `s` therefore stores `c_i = U^(L_i)(s) + f(R_i)`,
`L_i` its covered length.

Take a candidate at `e` whose first sector was lost and holds residue,
and whose later sectors were kept and hold the stream's records `R_1`
(less its first sector), `R_2`, ..., `R_k`. The residue's header claims
one record spanning all of them. What that candidate's CRC covers
contains `c_2 ... c_k` as data, so its own CRC depends on `s` through

    U^(e_0) + U^(e_2) + ... + U^(e_k)

where `e_0` is the candidate's covered length and `e_i = 2 len_i +
(len_(i+1) + ... + len_k) - 12`. `R_1`'s own CRC field is in the lost
sector. When that sum is the zero map, **the candidate's CRC is the same
for every seed**, and a planter who knows the kept bytes computes it with
no seed. The sum has `k` terms; the generator has the factor `x + 1`, so
`k` must be even, and for six records there is a solution in about one
choice of lengths in 2^31.

### 3.2 The run

`bench/v3.6.4/archive/wal-ab-001/s1/seed_cancel.py`, output
`seed_cancel.out.txt`; 2026-12-03, Python, a table-driven CRC32C checked
against the standard vector, records laid out as `record.hpp:327-341`
lays them. No engine code is involved.

| | |
|---|---|
| the search | meet in the middle over six lengths, each a multiple of 8 between 40 and 8,216 bytes; 0.2 s |
| the lengths found | 2,544, 40, 5,520, 3,288, 2,496 and 1,312 bytes; the candidate's `total_len` 15,200 |
| the planted sector | 512 bytes: a header (`total_len`, a CRC, `lsn = e`, kind 10) and filler, **computed as if the seed's state were 0** |
| accepted, lengths as found | **2,000 of 2,000** random seeds |
| accepted, control (the second length 8 bytes longer) | **0 of 2,000** |

### 3.3 What it takes, and why it is still a refutation

The planter must lay the sector's bytes at the offset `e` of a file that
becomes segment `n` (GF's proof §3.3, steps 1 to 3, `[assumed]` there and
here), know every kept byte of the six records - its own statements'
records on an otherwise quiet instance, engine-written fields included -
and the power must be cut with exactly that sector lost. Each is hard and
none is a matter of the seed: **nothing in it is a probability over the
seed**, which is what H1 claims and what G1 was priced at in GF's proof
§3.4 ("to 2^-32 a mount"). That row's "the value does not exist when the
bytes are planted" is true and is not enough: the value does not need to
be known where it cancels.

What is replayed is a record of the planter's kind over the kept bytes:
with kind 10, a page image of any page, its 8,192 bytes taken from the
payloads of the planter's own records.

**GF's proof did not find this** because its (a2) considers residue alone
at the stream's end and its (a3) a mix that keeps the record's first
sector. The case here is the third: the first sector lost, later ones
kept.

## 4. H1 for C1': holds

### 4.1 Lemma K - the key is drawn after the residue is fixed

**Claim.** Every byte of residue in segment `n`'s body was written to its
file before `record_key(n)` was drawn.

**Proof.** A pool file's bytes are those of segments `m` of this run that
were detached (P2, P3; lemma (b)). A detach takes only segments below the
last (`stream.cpp:378`), so when `StartSegment(n)` runs - the last
segment then being `n - 1` - every pooled or poolable `m` is at most
`n - 2`. Segment `m`'s last write is its seal's flush, which its roll
makes before `StartSegment(m + 1)` (`stream.cpp:480-486`, `:288-294`),
and nothing writes a segment below the last after that (`WriteAt` is the
stream's flush at its append point; GF's proof §4.3). The pool writes no
byte of a pooled file and keeps no descriptor of it (P7); the take is a
rename (P5). The key is drawn inside `StartSegment(n)` (§2.3), after
`StartSegment(n - 1)` returned. A body built ahead
(`file_log_device.cpp:398-445`) or taken ahead holds the same bytes
earlier still; the stream's ask is headerless (`stream.cpp:515`), so no
header and no key exists before the creating roll. ∎

By M4 the key is then uniform and independent of the residue.

### 4.2 Lemma L - what of a key or a tag leaves the engine `[source-read]`

**Claim.** After S2, no reply, view or log line is a function of a key
or a tag, but for one bit a tested candidate (the mount's verdict).

- A key is written to the first block of its segment's file and held in
  the stream and, for the length of a scan, in `ScanLog`. A tag is
  written to the log and compared by `RecordReader`. Neither is copied
  into a page, a reply, a `sys` view or a log line: `DecodeRecord`'s
  refusals are fixed strings (`record.cpp:137`, `:143`, `:150`),
  `DecodeSegmentHeader`'s name at most a version (`:243-272`),
  `ValidateSegmentHeader`'s name `core_id`, `segment_no` and `start_lsn`
  (`log_scanner.cpp:21-30`), and **S2 extends that last one to say that
  the identity differs, never to print either value** (R3).
- No `sys` view reads a segment's bytes (GF census §2.2, carried).
- **One statement reads and writes files under a path a client names**:
  `BACKUP COPY TO '<dir>' [INCREMENTAL FROM '<parent>']`
  (`command_dispatcher.cpp:2429-2580`). It returns no byte of a file -
  **but one refusal returns a function of them today**: a backup file
  whose checksum differs from its manifest's is refused with both
  CRC32C values in the text (`backup_manifest.cpp:359-364`, reached from
  `backup_chain.cpp:119`), for a log segment as for any file, and a whole
  file's CRC32C is affine in every key and tag the file holds. It takes a
  backup file that differs from its manifest, which a client that writes
  no file does not make; the claim does not rest on that. **S2 takes
  both values out of the text** (§2.4), and the cell that pins R3 covers
  it (F10).
- **A mount is an oracle of one bit a candidate**: after it, the planter
  can see whether rows it did not write exist. A refused candidate rules
  out one value of 2^32 for one input of the function, which M5 makes
  worth nothing for another input. §4.4 counts it.
- **A backup and the archive carry headers and tags**; a party that
  reads them is outside T (§1). They hold sealed segments - a backup's
  stop seals the segment it ends in (`backup.cpp:332`) - with one
  exception that matters: after a restore to a point inside a segment,
  the restored volume goes on appending in that segment **under a key
  the backup or the archive holds**. To T that changes nothing; to a
  reader of the archive it is a key in use.

### 4.3 Lemma F - a foreign-headed candidate

**Claim.** Fix a mount and a position `p` of segment `n`. If the
candidate at `p` is foreign-headed, it is accepted with probability at
most 2^-32, over the key, whatever the planter did and whichever sectors
were lost.

**Proof.** The reader accepts only if the four bytes at `p + 4` equal the
low 32 bits of `SipHash(key, (lsn, crc, len))`, where `len` is the length
at `p`, `lsn` the eight bytes at `p + 8` and `crc` the CRC32C of what
`len` covers (§2.2). Call that input `I`.

*The input is new.* The stream evaluates the function under `key(n)` once
for each record it appends in segment `n`, on that record's own `(lsn,
crc, len)` with `lsn` its position. The reader accepts only where `lsn =
p` (`record.cpp:215`), so if `I` is an input the stream evaluated, it is
the input of a record the stream appended at `p`, say `R` - there can be
more than one, where a crash cut one off and a later run appended
another at the same place; lemma S, below, is about the earlier one -
with `R`'s length and CRC. The length at `p`
then equals `R`'s, and the tag required is `R`'s tag. But the candidate
is foreign-headed: bytes `p` to `p + 7` are not the ones the stream wrote
for `R`. They agree with them in the first four (the length), so they
differ in the tag, and the candidate is refused. So an accepted
foreign-headed candidate has an input the stream never evaluated under
`key(n)`.

*The tag is not the stream's.* The four bytes at `p + 4` are residue,
zeros, or bytes the stream wrote as something other than a tag for `p` -
payload or another field. Residue was fixed before the key was drawn
(lemma K). Zeros are fixed. Payload and header fields the stream wrote
are functions of the planter's statements and the engine's state, and by
lemma L the planter chose its statements with no information on the key;
the one field of a record that is a function of the key is a tag, and a
tag of a record at `q != p` sits at `q + 4`, which is `p + 4` only if `q
= p`. So the four bytes are independent of the function's value at the
new input `I`.

By M5 that value is uniform to the planter, and equals the four bytes
with probability 2^-32. `I` itself may depend on the key - the bytes the
CRC covers can contain other records' tags, which is the dependence §3
exploited - and it does not matter: under M5 the value at one input says
nothing of the value at another. ∎

### 4.4 Lemma S and the count: one foreign-headed candidate a mount

**Lemma S.** After an open's sync returns, the durable bytes from the end
`e` it found to the segment's end are a marker or zeros at `e` and zeros
above it: **no header that stood at or above `e` before the open is on
the device, then or later.** *Where fewer than 32 bytes lie between `e`
and the segment's end the scrub writes nothing and they stay as they
are (added at S2's review): no candidate fits in fewer than a header's
bytes, so none is a header.*

**Proof.** The open's scan ends at `e` in an unsealed last segment and
hands the bytes past it to the scrub (`stream.cpp:213-232`). The scrub
writes the marker over the 32 bytes at `e` unless they are zero (E2) and
zeros over every block above that holds a non-zero byte
(`stream.cpp:253-282`); `Open` syncs before it returns and so before the
first append (`stream.cpp:85-96`). After that sync a sector at or above
`e` holds, durably, the marker, zeros, or what this run's stream wrote
there later; by M1 a lost write returns it to one of the first two.
Nothing else writes the last segment (GF's proof §4.3). ∎

So the header of a record that an earlier run wrote at `e` and a crash
tore - whose tag is a true tag under the segment's key, which the
reopened stream keeps - cannot stand under a later run's bytes. §6.2 is
what happens without that.

**The count.** *In one mount, the scans together test one foreign-headed
candidate whose bytes are not the marker, and the chance that a mount
accepts any foreign-headed candidate is at most 2^-32.*

**Proof.** A scan starts at a record's boundary: the anchor's redo start,
a backup's start, an assertion's base, or a segment's first record
(readers R1 to R7; census §2). It moves from an accepted candidate at `p`
to `p + len`. While every candidate it accepts is own-headed and whole,
`len` is the stream's and the cursor stays on boundaries the stream made.
So the first candidate that is not such a record is met at the first
boundary where one is missing: **the same position `e` for every scan
that reads the same bytes below it**. If that candidate is refused the
scan ends there; nothing past it is tested (a `PAD` and a short tail end
a segment before any residue is decoded: `log_scanner.cpp:147-153`;
fewer than 32 bytes decode as nothing, `record.cpp:136-138`).

The first scan of a mount is the stream's open, and it alone reads at
`e` the bytes the crash left: one candidate, at most 2^-32 if it is
foreign-headed (lemma F). Before any other scan runs, the open has
scrubbed and synced (lemma S), so analysis, redo and the assertion's
scan find at `e` the marker, which no key accepts, or - once recovery
has appended - this run's own record. **No scan of a mount reads while
another thread writes the segment's bytes** (re-read at S2, lines as S2
lands them): the assertion's scan (`expeditor.cpp:1361`) runs after
recovery's undo has appended and with the writer thread started
(`:1031`), but that thread reaches the stream only through `SyncDevice`
(`manager.cpp:145`; `writer.hpp:62-63`) and writes no record's byte;
every append and every flush between the open and that scan is the
mounting thread's own, as the scan is, and a peer core handed the
instance's registry does not scan (`core_runtime.cpp:337`). So at `e`
such a scan finds the marker, or a record this run flushed whole: no
third foreign-headed candidate. *As S1 wrote it this paragraph took the
read to be concurrent and rested on an unstated premise - that a read
beside a write sees the eight bytes at `e` all old or all new; a mix of a
new `total_len` over the marker's zero tag would be a foreign-headed
candidate at 2^-32. The premise is not needed on this path. It is
`[assumed]`, and needed, for any scan a later stage runs beside a
writer; a cell's fixture with a registry of its own is the one such
reader today and is no mount.*

A restore's scans read segments a backup or the archive copied whole.
Those are sealed (§4.2), so a scan of them ends on a `PAD`, or on the
restore's own cut, from which on `CutLogAt` has written zeros
(`restore.cpp:95-121`); the restored volume's first open then runs as
any open does. ∎

**If one is accepted** the scan goes on, and each further candidate is a
new input: by M5 it passes with probability 2^-32 again, given the
first. The mount's bound is on the first - none past it is tested unless
it passes.

**Across mounts.** After an open's sync the last segment holds no
residue above `e` (lemma S). So a segment's residue is exposed at the
opens that find it as the last segment before one of them completes its
sync: one, unless the server crashes inside the open, and then one a
crash. **A clean shutdown is such a mount too**, since nothing seals the
last segment (GF census §9). Over `N` mounts whose end stands on a
foreign header the chance is at most `N x 2^-32`: 1,000 of them, about
one in four million.

**Without E2** the kept 32 bytes are read by the later scans over zeros
- a second candidate, which a planter can design the bytes for - and
come back under later runs' bytes at every crash that loses their
sector: two candidates a mount and no bound on the mounts, for a
foreign header; and for the stream's own earlier header, §6.2.

### 4.5 What F does not cover

**An own-headed candidate whose later bytes are not the stream's** - the
record's first sector kept, a later one lost. Its tag is the stream's own
and passes whenever the CRC of the mixed bytes equals the record's. That
is (a3), §6. **And the stream's own earlier record at `p`, whole, above a
hole** - a lost run's record that a power cut kept while it lost a block
below it. It is own-headed under the same key, and is what `wal.md` §4.2
calls the hole and the open's scrub answers, today and under C1' alike
(`stream.cpp:236-244`): lemma S's zeros above `e`.

### 4.6 The paths the order named, and the ones this stage added

| path | reading |
|---|---|
| a key that is a function of the segment number, the LSN or the identity | none: `getrandom`, per creation (§2.3); R3 |
| a header a client's read can reach | lemma L |
| a key reused when a pooled file is taken | the key is drawn in `StartSegment`, not kept with a body; a taken body's first block is overwritten whole by the new header before the name (`record.cpp:229`; P6; `file_log_device.cpp:552-559`) |
| a reader that does not apply it | every reader is `ScanLog`, which takes the key from the header (§2.3; census §2) |
| the key cancelling out of a mixed candidate (§3) | lemma F: the tag at a new input, M5 |
| a tag the stream wrote for one record standing as another's | lemma F, "the input is new": the reader's `lsn` test pins the position |
| the key of an earlier use of the same file | a different draw (M4); and a record that segment wrote names another LSN, (a1) |
| the same key after a restore's cut | `CutLogAt` writes zeros from the cut to the segment's end and syncs (`restore.cpp:95-121`); the stream then appends over zeros under the segment's own key, as after any open |
| a mount's verdict as an oracle | §4.2, §4.4 |
| a header at the end, kept by the scrub, under a later run's bytes | lemma S (E2) |
| a backup's refusal that prints a segment's checksum | taken out of the text (§2.4, §4.2) |
| a scan that reads while the writer writes | §4.4: the marker or an own header |
| the simulator's keys | known by design; R3 is `FileLogDevice`'s (§2.4) |
| a failed draw | the creation is refused, the log fail-stops (§2.3; R10) |

## 5. H2 - (a1) and (b) to (i) with C1', C2 and C4 in the header

Each of GF's arguments is re-read for a line C1', C2 or C4 changes. The
lines that change are `record.cpp` (the codec), `record.hpp`,
`log_scanner.cpp:10-33` and `:120-144`, `stream.cpp:183-199` and
`:213-232`, and `FileLogDevice::Open`'s arguments (census §7, H2).

| lemma | what its argument uses of those lines | stands? |
|---|---|---|
| (a1) | step 2, the `lsn` test (`record.cpp:215`), unchanged. Step 3, "`EncodeSegmentHeader` zeroes all 4096 bytes before it writes the fields" (`record.cpp:229`): **kept as a rule of the version-3 encoder** - the block is zeroed first, then 64 bytes are written - and pinned by a cell. An old record now also fails the tag, under another key; the lemma does not need it | yes |
| (b) | P1 at `Open`, P2, P3; nothing of the codec. **C4**: the pool's argument is read once at `Open` and kept in the object; **P1 runs at every read-write open whatever it says**, so a pool file never crosses an open at any core count. A mount at one core after a run at four: P1 removes the pool's files and `ReclaimDetached` unlinks. A mount at four after a run at one: the pool is empty at the open and fills only from segments this run creates (P2). Nothing on disk records the policy (R6) | yes |
| (c) | names only | yes |
| (d) | names, the directory's sync, the descriptors' counts; no header field. The header that overwrites a taken body's first block is version 3's; P6 is unchanged | yes |
| (e) | the reader's clean end (`record.cpp:191-202`, unchanged: 32 zero bytes, or all that is left) and E1. A tail of residue now fails on the tag where it failed on the CRC; `stopped_early` is set as GF's proof §4.5 says, and `recovery_torn_tail` reads 1 after a clean stop on a recycled body. GF-Q9 (a) with E1 is carried (§9). **E2** changes what the scans after the open read at the end - a marker in place of the header - and not what they report: a non-zero header that does not decode | yes |
| (f) | whole-file copies and a whole-file CRC; no decoder. A backup's verification and a restore's scan now also compare the identity, which the backup's own segments carry | yes, given §4 |
| (g), (h) | the link count and the extents; nothing of the codec | yes |
| (i) | `named_end_`, the table; nothing of the codec. DY-S2's adoption, unlanded, compares a prepared header byte for byte (`file_log_device.cpp:453-455`): with a key in the header, a header prepared ahead would fix the key before the creating roll, **which lemma K forbids** - recorded for DY as a constraint: a body is prepared headerless, or the key is drawn when the header is prepared and lemma K is re-argued for that moment | yes on this tree |

**Across a change of the core count**: the format is one format (§2.1);
the stream's key and the identity do not depend on a count; C4's argument
is the only thing a count decides, and (b) covers both directions.

## 6. H8 - a torn record over residue

### 6.1 The case the order names

A record `R` of the stream at `p`, its first sector kept - so the
candidate is own-headed, with `R`'s length, tag and LSN - and one or
more later sectors lost. The device holds `R'`: `R` with the lost
sectors' bytes replaced by what was durable there before. The reader
accepts `R'` exactly when `CRC32C(R') = CRC32C(R)`, since the tag's input
is then `R`'s own. The CRC has no key, so with `D` the bytes `R` held in
the lost sectors and `X` the bytes that are there instead, **`R'` passes
exactly when `D + X` is in a fixed, public set** (the CRC's kernel at
those offsets), a fraction 2^-32 of all values.

| | zeros before (today) | residue before (the pool) |
|---|---|---|
| by accident | 2^-32 | 2^-32 |
| by the record's own writer | chooses `D` in the set: a record replayed with zeros where it wrote `D` | chooses `X = D +` a member of the set: a record replayed with `X` where it wrote `D` |
| by a planter against another writer's record | not in this case: `X` is zero and `D` is not the planter's (**but see §6.2**) | **possible if the planter knows `D`**: it lays `X = D +` a member of the set before the record exists |

- **By accident, H8 holds**: the same odds.
- **By construction, H8 does not hold as worded** ("not made more likely
  by residue ... than by zeros"): over residue a planter who can predict
  a record's bytes in the sectors a cut loses can make that record pass
  with bytes of the planter's choosing. The prediction must be exact in
  the lost sectors, at the offset the record will have, and the cut must
  lose those sectors and keep the first.
- **C1' changes none of it**, and no key over the CRC can: the first
  sector carries the stream's own tag, and the test that is left is the
  unkeyed CRC's. GF's proof §3.3 said so of a seed ("a CRC's collisions
  between two inputs of one length do not depend on its seed").

**Constraint**: under the pool, the bytes a power cut leaves in a lost
sector of the unsynced tail are an earlier segment's, not zeros /
**Effect**: KG-513's accident keeps its odds, and KG-513's construction
gains a second author - a client other than the record's writer, given
exact knowledge of the record's bytes. `[quiet-wrong]`, as KG-513 is.

### 6.2 What the review found: the header the scrub keeps `[source-read]`

Two forms that exist at `1d57650ef` **with no pool**, read from the
lines named and not run. In both the stream's own header stands over
bytes that are not "what was durable before".

1. **In one mount.** The open's scan refuses a torn `R` at `e`. The
   scrub keeps `R`'s 32 header bytes and writes zeros over the rest of
   it (`stream.cpp:241-244`, `:253-282`). Analysis and redo then test
   `R`'s header over zeros, which passes when `R`'s CRC equals the CRC
   of its header's tail and zeros - a value `R`'s writer can aim its
   payload at. Redo would then replay a record that the stream, resumed
   at `e`, writes over.
2. **Across two mounts.** After that scrub and its sync, the reopened
   stream appends at `e` under the segment's own key - recovery's
   records first, among them undo's, which carry before-images that are
   a client's values. A second cut before those are synced that loses
   `e`'s sector puts `R`'s old header back (M1), and keeps what it keeps
   of the new bytes. The candidate is `R`'s true tag over zeros and the
   new run's bytes; it passes exactly when their unkeyed CRC equals
   `R`'s, and whoever chose 32 bits of a kept sector and knows `R`
   decides that. **Certain, not 2^-32, and `R` can be another writer's.**
   C1' does not touch it: the tag is a true one.

**E2 ends both** (lemma S): after the open's sync the header is not on
the device. Neither is in `known-gaps.md` today; S2, which builds E2,
records what it closed in KG-513's entry.

### 6.3 The guards for what is left

- **For H8 as worded** - a torn record over residue no likelier to pass
  than over zeros - the guards are GF's G2, G4 and G5, which put zeros
  back in residue's place (`gf-s2-proof.md` §3.4): the cost the pool
  exists to avoid.
- **For KG-513 itself**, over zeros and residue alike: a digest of the
  record's bytes whose collisions depend on the key - a polynomial hash
  at a secret point in place of the CRC, or SipHash over the whole
  record - a per-byte cost on every record, a measurement, and a second
  rule for bytes 4 to 7. **It is the one finding here that argues for
  folding more into this order's format event**, and it is set down as
  that: Q4 (b), not taken.

## 7. C2 - what the identity proves

- **A segment of another volume is refused at every scan**: the header's
  `volume_id` is compared in `ValidateSegmentHeader`, which every scan
  runs for every segment before it reads a record of it (§2.3). KG-512's
  case - a fresh data file on a directory another instance left - draws
  a fresh `volume_id`, finds segments from 0 (`expeditor.cpp:958-960`),
  and the stream's open refuses the last segment's header: the mount
  stops before recovery reads a record. Two volumes share an id with
  probability 2^-64 (M4).
- **It also answers GE-S3's refusal at its cause** (GF census §6): a pool
  file that crossed instances would carry the other volume's header - and
  under P1 none crosses an open at all.
- **What it does not tell apart**: a volume and a restore of it, which
  share the id by design (census §3). A restore lays out onto an empty
  directory (`restore.cpp:531-536`), so the engine never puts the two on
  one log; an operator who does is not refused.
- **Equality only** (§2.3): no value matches every header. An identity
  of 0 is refused where a superblock is decoded, and a manifest with no
  `volume` is refused by name, never compared as 0.

## 8. R7's cells, each with the guard whose absence fails it

Unwritten. GF's cells C1 to C16 (its §6) are carried for the pool, S3's;
C3 there - "a well-formed record for `n × S + o` planted inside an old
payload ... today's code replays it" - **now has a guard to take out, the
tag**. S2's cells are the format's:

| # | for | the cell | the guard taken out |
|---|---|---|---|
| F1 | lemma F | a record encoded under one key, read under another: refused, the scan ends there | the tag's comparison |
| F2 | lemma F, §3 | **§3's construction on the engine's own codec**: six records of §3.2's lengths under a key, the first sector replaced by a planted header whose bytes 4 to 7 are computed with no key - refused under every key tried. With the tag replaced by the seeded CRC of C1, accepted under every seed | the tag (C1' against C1) |
| F3 | (a1) | a record moved whole from one segment to the same offset of another: refused twice over, by `lsn` and by the tag | each test in turn |
| F4 | §2.1 | the header's CRC covers the key and the identity: one bit of either flipped, the header is refused | the wider coverage |
| F5 | (a1) step 3 | a version-3 header encoded over a block of ones leaves bytes 64 to 4095 zero | the encoder's zeroing |
| F6 | R2, §2.1 | a version-2 segment is refused **by its version, not as a CRC mismatch**; a version-43 superblock is refused by name; a backup whose manifest says 43 is refused by name | the decoder's order |
| F7 | C2 | KG-512's probe: a fresh data file on a used log directory does not mount, and names the cause | the identity's comparison |
| F8 | C2 | a restore keeps `volume_id` across `MarkRestoreOwedOn` and mounts on the backup's segments | - |
| F9 | §2.3 | two simulated runs of one seed write the same log; `kGoldenLogCrc` re-pinned | - |
| F10 | R3, lemma L | no refusal's text carries a key, a tag or an identity's value; **a backup file that differs from its manifest is refused with no checksum's value** | - |
| F11 | §2.3 | a device that cannot draw a key refuses the creation and the log stops | - |
| F12 | H8 | a torn record's mix that keeps the first sector and lies in the CRC's kernel is accepted, over zeros and over residue alike: **the cell pins KG-513 as it stands**, and fails the day a guard for it lands | - |
| F13 | lemma S, §6.2 (1) | a record whose CRC equals that of its header's tail over zeros, torn at the end: after the open, **no later scan accepts it**, and the 32 bytes at the end are the marker | E2 |
| F14 | lemma S, §6.2 (2) | on the crashable device: a torn record at the end, an open, appends, a second cut that loses the end's sector and keeps a later one whose bytes are chosen for the old record's CRC - **the mount ends at the marker**. With the marker left out, the old record is replayed over the new bytes | E2 |
| F15 | §2.3 | a version-44 superblock with `volume_id` 0 is refused; a manifest of this version with no `volume` is refused by name | - |

## 9. The readings, and the items this stage adopts

**CLA's reading, not a mark.**

| | reading | rests on |
|---|---|---|
| H1, for C1 as written | **refuted** | §3, `[run]` |
| H1, for C1' with E2 | holds, at 2^-32 a mount | §4; M1, M4, M5; lemmas K, L, F, S |
| H1, for C1' without E2 | does not hold: two candidates a mount, and a kept header returns | §4.4, §6.2 |
| H2 | holds | §5 |
| H8 | holds by accident; **does not hold by construction**; two wider forms exist today and E2 ends them | §6 |
| C2 | holds within its bound | §7 |

"Holds" is "argued on paper from the lines and assumptions named": each
is still `[quiet-wrong]` and none has a cell.

**Adopted on the operator's standing go-ahead of 2026-12-03** - each
CLA's proposal, recorded as that:

- **C1 revised to C1'** (§2.4). The premise of the order's C1 was re-read
  against a run and does not hold; the revised candidate is what S2
  builds.
- **Q1, `[quiet-wrong]`**: S2 opens on this file's reading of H1 and H2
  for C1'. **This is not the operator's mark on the proof.** The order
  wrote Q1 as "the operator's own mark ... no session's proposal stands
  in for it"; the standing go-ahead, given after it, says to go on
  without waiting, and the reading is CLA's alone until the operator
  reads it. A different reading by the operator reopens S2.
- **Q4**: (a), kept after §6 - no guard for §6.1's case is built; it is
  restated wider in `known-gaps.md` when the pool is built (S3), and the
  guards are named in §6.3.
- **Q9, `[quiet-wrong]`, new with this stage** (written into the order's
  table): the scrub's marker, E2. (a) built at S2, outside the pool's
  option - the proposal, because lemma S is what H1's bound rests on and
  §6.2's two forms exist today; (b) left out, with H1 restated at two
  candidates a mount and §6.2 entered in `known-gaps.md`.
- **Q5**: (a), no converter; an older volume and an older backup are
  refused by name (F6).
- **GF's items for the pool, carried as its proof §5 left them** and
  built at S3: GF-Q3 (a) as P1 and P2; GF-Q4 (a), `kMaxPooledBodies` 4,
  `[provisional]` (R8); GF-Q5 (a); GF-Q9 (a) with E1; GF-Q10 (a) and (c)
  with their constraint.

## 10. Not done here

- No lemma has a cell; §8's are S2's and S3's. F2 is the one that turns
  §3's run into a statement about the engine's codec.
- M4 and M5 are assumptions. SipHash-2-4's standing as a pseudorandom
  function is its designers' claim and the literature's; this file
  re-derives none of it, and a 32-bit tag is all the record's header has
  room for.
- GF's proof §3.3 steps 1 to 3 - that a client can lay chosen bytes at a
  chosen offset of the log through SQL - stay `[assumed]`. §3 and §6
  assume them; §4 does not need them false.
- The cost of the tag is not measured (H3, S2).
- §6.3's keyed digest is named, not designed.
- **§6.2's two forms were read, not run**; F13 and F14 are what run them.
- **A scan that reads a segment while the writer writes it** (§4.4): that
  the assertion's scan at a mount can do so is the review's reading of
  the mount's order and was not confirmed here, nor what a torn read of
  an own-headed record would cost it. It is today's tree's question, not
  the format's; S2 reads it and files what it finds. **Read at S2: it
  cannot, on a mount** - the writer thread syncs and writes no record's
  byte, and the scan and every write before it are one thread's (§4.4,
  as corrected). Not read: a record appended after recovery's last flush
  and before that scan is in the ring and not on the device, so the scan
  ends below it; whether any record the assertion's pass needs can be
  appended there is the order's stage log's to carry.
- The host's kernel was not read (M1 to M4).

## 11. The review

`critics-developer`, on the first draft at `1d57650ef`; twelve findings.
It checked §3's algebra and the script (the planted sector uses no seed),
lemma K, §5 and every citation, and found no defect in those. Applied:

| # | finding | what changed |
|---|---|---|
| 1 | **broke lemma F's premise**: the header the scrub keeps is a true tag under a key the reopened stream keeps, and comes back under a later run's bytes | E2 and lemma S (§2.5, §4.4); §6.2; cells F13, F14; Q9 |
| 2 | "no third candidate" was wrong: a scan can read while the writer writes | §4.4, answered by the marker; the own-headed side recorded in §10 |
| 3 | a version-2 header fails version 3's CRC before its version is read, so it is not refused by name | §2.1: the version is read first; F6 |
| 4 | lemma L: `BACKUP` reads paths a client names, and one refusal prints a segment file's CRC32C | §1 (T), §2.4, §4.2; F10 |
| 5 | "a planted run passes or fails together" is false under M5 | §4.4 |
| 6 | H8's "today" column understated; the cheapest guard for H8 as worded is zeros, not a keyed digest | §6.1's table, §6.2, §6.3 |
| 7 | the count across mounts | §4.4 |
| 8 | an absent manifest `volume` must not read as 0; 0 refused; the generator never reseeded | §2.3, §7; F15 |

Rejected: none.


## 12. S2's review of §4.4 and §6.2 (2026-12-03)

§4.4's lemma S and its count, and §6.2, were written after §11's review
and had none. S2's review (`critics-developer`, on `wal-ab-001-s2-wip`
at `760e35bd0`) read both against the code as built, and ran three
probes of its own on the scrub beside the stage's cells.

| | reading | what moved |
|---|---|---|
| lemma S, each step | holds as built: the scan hands an unsealed last segment's tail to the scrub; the marker unless the 32 bytes are zero, zeros above; the open's sync before the first append; nothing else writes the last segment | the qualifier for fewer than 32 bytes before the segment's end (§4.4), which the proof did not state; `wal.md` §4.2 states it |
| the count | holds: the open's is the first scan of a mount; earlier segments end on a `PAD` or by exhaustion | "a scan that reads while the writer writes" rested on an unstated premise about a read beside a write; replaced by the mount's order as read (§4.4, §10) |
| the restore's paragraph | holds | "below which" was wrong: `CutLogAt` zeroes from the cut on |
| §6.2, form 1 | holds; F13 runs it, and is red with the marker left out | - |
| §6.2, form 2 | holds under M1; F14 runs it, and is red with the marker left out | F14's second cut is a write of the kept sector and a sync, not a second power cut on the device: the same bytes under M1, and said here |

Probes, each passed: an end 24 bytes before the segment's end with
non-zero bytes there (left as they are, nothing read); a marker left by
an earlier open, then three opens with nothing appended (the marker
stands, the first append replaces it); a zero header at the end with
non-zero bytes above (no marker, the bytes zeroed).

**§8's cells, as S2 lands them**: F1 to F11, F13 and F14 as the hand-over
left them; **F12 added** (`ATornRecordWhoseMixLiesInTheCrcsKernelIsStillAccepted`);
**F15's absent key** now run on a manifest whose text has no `volume`
line, where it was run only on `volume 0`; **F6's third clause** now run
on a manifest of the superblock before this one, where it was run only
on 32.

The line numbers of §4.4 and §6.2 are `1d57650ef`'s, the commit this
proof was read at, except where a paragraph says it was re-read at S2.

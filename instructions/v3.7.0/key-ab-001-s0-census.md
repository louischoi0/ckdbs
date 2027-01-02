# KEY-AB-001-S0 - the census: who reads an id's width, whether id order is key order, and which tables a btree will refuse

Stage S0 of `workorder-key-ab-001-a-bounded-key-in-52-bits.md`, on
`wf-key-ab-001` at `fa8c027ae` (`v3.7.11-49-gfa8c027ae`). No engine code was
changed and no server was run. Tags: `[source-read]` at `fa8c027ae` with
`path:line`; `[measured]` by the kept model
`bench/v3.7.11/archive/key-ab-001-s0/encoding_proof.py`, its output beside it
(answers only, no timing); `[design]` CLA's, unbuilt. `S1`, `R1`, `Q1` are
`KEY-AB-001-S1`, `-R1`, `-Q1`. `dispatcher` is
`src/server/command_dispatcher.cpp`, `compiler` `src/exec/step_compiler.cpp`,
`vm` `src/exec/step_vm.cpp`.

## 0. The answers

| | verdict |
|---|---|
| **H3** id order is key order, one key one id | **Not refuted**, on a model of R2's encoding, not on the engine (§2) `[measured]`. S2's differential against a heap is the engine's test |
| **H4** no reader drops an id's top four bits | **Refuted as the tree stands: a fifth place, which §1.1 of the order does not name** (§1.1). An `IN` list served by a secondary index packs 16 bits below the key; an id at or above 2^48 found that way is answered `Corruption`. An error, not a wrong row. S1 mends it, and H4 is asked again of S1's cells |
| **R4** breaks | 16 `CREATE TABLE`s in 7 test files, F2's vector suite, the simulator's keyed relation and its cell, 4 tools' tables, 1 manual example (§4) |
| **Q8** | A chain can pass 4,095 steps. (a) still holds, with two guards (§5) |
| **Q9** | (a). The steps a user takes are in §6; **a child that holds a parent's `keyidentity` needs its values rewritten where the parent's key form changes** |

**S2 visits these first, each `[quiet-wrong]`:**

1. **R6 rests on R3.** "This constant is outside the bound, so no row" is
   true only while no stored row is outside it. One write path that skips
   the bound makes a read lose that row with no error (§3.1).
2. **The bound is judged by each execution's value, never by a mark kept
   from an earlier one.** A template's kept `UPDATE` puts new values in a
   compiled `WHERE`; a kept "no row" would answer `UPDATED 0` for a row that
   is there (§3.2).

## 1. H4: every reader and writer of an id `[source-read]`

### 1.1 What does not follow `kKeystoneIdBits`

| place | at 52 bits | S1's change `[design]` |
|---|---|---|
| **An index step's key set**, `vm:1679-1684`, `:1744`; `kKeySetLeafBits = 16`, `include/kds/exec/step_chain.hpp:713` (**not in §1.1**) | `key << 16` holds 48 bits. A guard answers `Corruption` for a larger key, so a sound row reads as a damaged volume | 12 bits below the key, `64 - kKeystoneIdBits`, a leaf past them packed as the last one. The leaf only says which value to test first and a false one falls through to the whole list (`include/kds/exec/chain_frame.hpp:182-190`), so no answer moves. The list's own cap stays at 65,536 values (`compiler:1353`): a cap of 4,096 would turn a longer list into a walk |
| A trail's packed key, `include/kds/exec/trail_replay.hpp:128` | does not compile | 12 bits for the step, §5 |
| `kMaxTupleKey`, `src/exec/kept_chain.cpp:15` | a named `SELECT` by an id at or above 2^48 keeps no chain and is compiled each time: slower, the same answer | `kMaxKeystoneId` |
| `kHashedKeyIssuedBase`, `include/kds/catalog/rows.hpp:98` | F2's | goes with F2 in S3. Until then it may stay at 2^47: homes and issued ids stay apart |
| `Keystone::Encode`'s `reserved`, `src/storage/keystone.cpp:17` | a value above 15 is shifted out unseen | refused, as an id that does not fit is. Every caller in `src/` passes 0. `tests/keystone_test.cpp:24` asserts the type is as wide as the field and stops compiling at 4 bits |
| `kEmbeddedKeyMaxBits = 48`, `include/kds/catalog/schema.hpp:132` | a 52-bit key is refused, or by S3 sent to a heap | `kKeystoneIdBits` |

### 1.2 What was checked and holds

| place | why |
|---|---|
| An index union's branch, 3 bits below the key, `vm:2175-2179`; its write twin, `dispatcher:16047` | 55 bits of 64; both test `kMaxKeystoneId` |
| `EndsRun`, `src/storage/btree/btree.cpp:852` | twice a 52-bit gap is 53 bits |
| A Bound Cabin's entry, `src/storage/cabin_bound_page.cpp:80`, `:98` | the one codec, `flags` included |
| An index entry's key, `src/storage/index/index_page.cpp:53`, `:74`; a separator, `btree_page.cpp:132`; `min_key`, `heap_page.cpp:56` and `src/wal/payload.cpp:77`, `:115` | eight whole bytes, or tested against the constant |
| An undo record's key, a WAL row's, a lock's unit and a fence, a Cabin's entry, a trail's entry | `uint64_t`, no mask and no pack. An index-key unit is a hash and overlaps no fence (`include/kds/txn/lock_table.hpp:409`) |
| An id as a client's `int64`, or in a language whose numbers are doubles | 2^52 is below 2^53 |
| The simulator's page check, `sim/integrity.cpp:273` | the one codec; `reserved` is now 4 bits |

No site was found that narrows an id to 32 bits, and none that reads
`flags` off the word but the Bound Cabin's.

### 1.3 The 48s that are not the id's

A transaction id (`kMaxTrxId`, `kMaxTxnId`, `reclaim_skip_ids`, ASH's
record), a heap's rowid and its cache (`include/kds/storage/heap/rowid.hpp`),
an undo pointer (`src/txn/undo_page.cpp:121`), the signal tables' hash
(`src/stats/optimizer_signals.cpp:144`). They stay.

**Text that names 48 bits or 2^48 as the id's**: the messages at
`src/exec/embedded_key.cpp:60`, `catalog.cpp:1397`, `vm:1682`, `:2177` and
`dispatcher:16048`, each to be made from the constant; the comments beside
them; and in documents `README.md` (3 lines), `CLAUDE.md` (4),
`docs/spec/heap-and-tuple.md`, `keystoneid-invariant.md`, `rules.md`,
`foreign-keys.md`, `parser-v2.md`, `index.md`, `cabin.md`, `assertion.md`,
`aggregate.md`, `client-manual.md`, `manual/sql/sql.md` and
`manual/server/server.md`. **Tests that pin the number**, S1's to move: nine
files spell it in decimal (`key_set`, `template`, `keystone_budget`,
`locking_read`, `ordered_walk`, `keyed_write`, `sorted_leaf_named_keys`,
`step_compile`, `supplied_key`), and `keystone_width_test.cpp:41` and
`keystone_test.cpp:24`, `:49` pin the widths.

**One behaviour changes with the width alone**: a key that fills 48 bits no
longer fills the id, so its largest combination becomes a key like any other.
`(2147483647, 32767)` on `(int32, int16)`, refused today, is stored. The
cells that pin the refusal move to a 52-bit key: `embedded_key_test.cpp:140`,
`btree_primary_key_test.cpp:578`; `ordered_walk_test.cpp:876` leaves that key
out and may put it in.

### 1.4 The catalog: eight columns and their bits

- **`Schema` is asserted to be its vector and 8 bytes**
  (`schema.hpp:413`): a `uint16_t`, four positions, a count and the form.
  Eight positions make 12 bytes, so it grows by 8 and every `TableAccess`
  field after it moves. That is no test, load or branch (R7), and H1 reads
  it at the close; KG-062 records what a moved layout alone has read.
- **The bits need no room there** `[design]`: `SysColumnRow` has one byte of
  padding in memory, after `flags` (`rows.hpp:278`). On disk, positions and
  bits go in `sys.tables`' row together, 8 and 8 bytes, so one row says the
  whole key and one check refuses it (R2). The 64 retired bytes hold both,
  and no row changes size.
- **Not in `sys.columns.len`.** `SameDescriptor` compares `len` whole, so two
  columns bounded differently would stop matching: a join by the key would
  walk, with no message (`compiler`, TYPE-AB-001-S0's finding of the same
  comparison).
- `sys.indexes`' row grows by 8 bytes, `kMaxIndexKeyColumns` 4 to 8. Every
  reader sizes by the constant; no array of a literal 4 holds key columns.
  Eight strings encode to 264 bytes at most, under the entry's 4,072.
- **A position above 255 does not embed** (`schema.cpp:80`): such a key is
  hashed today and R4 would refuse it under a text about bits. S3 gives it
  its own.

## 2. H3: id order is key order `[measured]`

The argument. A bounded column's code is its value, 0 to 2^n - 1; an
unbounded one's is its type's sign-flipped bytes. Each is one-to-one and
rises with its value inside its field, so the fields laid end to end, first
column highest, compare as the columns do, left to right. Adding 1 keeps
both properties. Codes run to 2^52 - 1, so exactly one key, every field all
ones in a key that fills 52 bits, would need id 2^52 and is refused.

The model, which is R2 and R6 written out and not the engine's code:

| check | read |
|---|---|
| every shape of 1 to 8 columns over 1 to 10 bits, every key of each | 1,012 shapes, 688,298 keys: ids 1, 2, 3 in key order, the last key alone unnamed |
| 3,200 random shapes to 52 bits, typed and bounded columns mixed, edge values | 160,416 keys in order, 84,444 at or above 2^48; the only refusals are 1,082 full-width top keys |
| R3: every key with a value up to 2 past a bound | 6,416 keys, none given an id |
| R6: a prefix and a range against a filter over every row, 18 shapes, bounded and signed columns, the id filled and with 2 bits spare | 72,492 reads equal; 6,138 find rows, 3,350 of them cut to the bound |

Not in the model: one-sided and strict ranges, `!=`, `NOT IN`, a join. S2's
differential has them.

**What `n` may be** `[design]`, R2 leaving it open: from 1 to the type's own
count of non-negative bits, 7, 15, 31, and for `int64` and `uint64` 52. A
larger `n` promises values the column cannot hold, so it is refused by name.
`bool` and `date` take no `BITS`: R2 says an integer column.

## 3. The bound's readers and writers `[source-read]`

### 3.1 R3: one door

`CommandDispatcher::EmbeddedRowId` (`dispatcher:15810`) is where a row's key
becomes an id, and every path that places a row reaches it: `InsertOneRow`
(`:12576`) for `VALUES`, `ON CONFLICT`'s insert arm, a template and a load;
the conflict's own lookup (`:12130`), which leaves the refusal to the insert;
and a key `UPDATE` (`:19169`), whose new row then goes through `InsertOneRow`
again. `DO UPDATE` cannot assign the key (`:18902`), and `ALTER COLUMN TYPE`
and `DROP COLUMN` refuse a key column (`:8130`, `:8254`), so "a type
conversion" in R3 has no case. Redo and a rollback place an id already made.

So the bound belongs in the encoder, `EmbeddedKeyId`
(`src/exec/embedded_key.cpp:47`), and the door adds the column and **the
value's own byte**: today an encoder refusal carries the first key column's
(`dispatcher:15833`), which R3 does not allow.

**The encoder is not ready for a bounded `int64`**: `CodeOf` has a buffer for
a 4-byte payload (`embedded_key.cpp:31`) and returns the sign-flipped code.
A bounded column takes its value as the code and does not pass through the
index key's encoding. And `EmbeddedKeyId` reads an empty window as "the
largest value of every column" (`:57`): with bounds a window is empty for
another reason too, so R3's refusal is made before the window is asked.

### 3.2 R6: one answer the window cannot give today

`EmbeddedKeyWindowOf` refuses a value it cannot encode, and
`EmbeddedKeyWindowOnStep` (`compiler:1642`) returns the same nothing for "no
key can match" and for "not this shape". Its callers then walk, or refuse:

| caller | a constant outside the bound today would give |
|---|---|
| the read ladder, `compiler:5102` | a walk of the relation, the right answer |
| an `OR`'s branch, `:2194` | the whole union declined |
| `WriteKeyOf`, `:3739`, and `WriteEmbeddedWindowOf`, `:3768` | a write's walk |
| a join's probe, `vm:754-768` | nothing, without a walk: already R6's answer |

**`WriteKeyOf` is also asked a question of shape**, "does this `WHERE` pin the
key whole", and answers it by the value. With a constant outside the bound:

| asked by | today's rule gives |
|---|---|
| `KeyUpdateNamesOneRow`, `compiler:3746`: a statement, a template's registration (`dispatcher:22774`), `CREATE PLAN` (`:23098`) | `NotImplemented`, "names exactly one row" |
| `NamesOneRow`, `dispatcher:4143`, a template statement that carries values forward | refused |
| `PinIsMet`, `dispatcher:18724`, asked before the empty test (`:19095`, `:19101`) | `PLAN STRICT`'s refusal |
| a template's derived plan, `dispatcher:22812` | no `TUPLE_KEY` plan is stored |

R6 allows no refusal, so S2 asks these a question of their own: every key
column pinned by `=`, whatever the value.

**How a block is found empty** `[design]`. `EmptyBy` (`compiler:3670`) is
asked at each execution, of that execution's literals, and opens nothing; it
has no schema. A comparison therefore carries its column's bits - one byte,
which `StepPredicate`'s padding holds (`step_chain.hpp:534`) - and `EmptyBy`
judges the literal: an equality outside, a low end above, a high end below.
`!=` and `NOT IN` are not judged. A range that straddles a bound is cut
inside `EmbeddedKeyWindowOf`. **Discarded: a `never` mark set where a literal
is coerced** `[quiet-wrong]`: `KeptWrite::Where` (`src/exec/kept_write.cpp:127`)
rewrites an `int64` literal in the kept step and coerces nothing, so the mark
would be the first call's. No embedded key has an `int64` today, and `BITS`
makes the first. A kept `SELECT` chain is not concerned: it declines any
relation whose key form is not the issued one (`kept_chain.cpp:150`).

A join's two sides may be bounded differently. `SameDescriptor` reads type
and `len`, so they still match, and the probe answers nothing for the values
only one side holds.

## 4. What R4 refuses in the tree

Found by reading every `CREATE TABLE` text in the tracked tree with a script
and by a search for `PRIMARY KEY`; **a statement assembled at run time from
parts can be missed**, and S3's suite is what finds it.

| where | key | S3 `[design]` |
|---|---|---|
| `tests/btree_primary_key_test.cpp:131`, `:679`, `:779` | `(varchar(40), int64)` | F2's own cells: removed or moved to `HEAP` |
| the same file, `:749`, `:750`, `:756` | `(int32, int32)`, `char(4)`, a key past position 255 | become refusal cells |
| `tests/hashed_key_test.cpp`, whole | F2's vectors | removed with F2 |
| `tests/added_types_test.cpp:446`, `:861`, `:1669` | `uuid`, `float64`, `bytea`, each run on both kinds | the btree arm a refusal |
| `tests/alter_column_test.cpp:333` | `(varchar, int64)` | `HEAP` |
| `tests/index_purge_driver_test.cpp:402` | `(varchar(40), int64)`, no clause | `HEAP`, or a secondary index in place of the key's: S3 reads which the cell is about |
| `tests/template_test.cpp:2637`, `:2651`, `:3057` | `uuid`, `bytea`, `varchar(16)` | `HEAP` |
| `tests/kwp_session_test.cpp:1384` | `(int32, int32)`, meant to embed and does not | `BITS`, which makes it what its comment says |
| `tests/el_token_recipe_rig_test.cpp:73`, `docs/spec/client-manual.md:383` | `char(16)`, no clause | `HEAP`; **a recipe users were given** (Q3) |
| `sim/workload.cpp:731`, `tests/sim_loop_test.cpp:1234` | `(int32, int64)`, a heap or a btree by the seed | `id BITS`, so the simulator's btree half covers an embedded key |
| `tools/dr_close.py:172`, `:176`, `eb_close.py:148`, `fm_s0.py:377` | wide | closed milestones' drivers: left as they are, each a record of its own version |

`tests/added_types_test.cpp:1133`, `:1135` are refused already. Nothing under
`contrib/` or `scripts/` declares such a key: `scripts/bs/difftest.py:238` is
PostgreSQL's DDL.

## 5. Q8: the step id in 12 bits `[source-read]`

The premise "no chain can pass 4,095 steps" is false: a frame is up to 16 MiB
(`include/kds/wire/kwp.hpp:59`), and a statement's relations and `EXISTS`
blocks are not counted against any cap (nesting is, at 4). (a) holds anyway,
because a trail is advisory: a step with no entry is a descent. It takes two
guards: a chain holding a step id past 4,095 records nothing, whole, since a
partial trail cannot be told from a complete one
(`include/kds/exec/trail_collector.hpp`); and `Build` and `Find` pass over
such an id. Trails are renewed empty at each mount, so no older entry is met.

The recorder already narrows a step id to 16 bits unchecked (`vm:3992`), so a
chain past 65,535 steps records under the wrong step today; the same guard
closes it.

## 6. Q9: what a user does `[design]`

There is no migration and no dump tool. With the build that wrote the volume:

1. Take down each relation's declaration (`sys.columns`, `sys.indexes`), and
   the assertions, transitions, views, templates, plans, functions'
   extensions and users.
2. Read every relation out through a client, parents before children, with
   `keyidentity` where the key is hidden.
3. Start the new build on a new data file and WAL directory. A backup of the
   old volume restores only under the old build: keep that build with it.
4. Create the relations. A btree's wide key gets `BITS` or `HEAP`.
5. Load, field 0 naming `keyidentity`. A relation whose key is one `int64`
   keeps its ids, and so does a key embedded today with no `BITS`, the code
   being the same. **A heap with a hidden key keeps them only if the load
   names them, ascending**: a key below its mark is refused
   (`src/catalog/catalog.cpp:3290`), and one left out is issued anew. A
   btree's hashed key moved to such a heap keeps its ids the same way.
6. **A key given `BITS` has other ids.** A foreign key stores the parent's
   id, so each child's column is rewritten from the parent's new ids. An old
   value may name another parent, or none, `[quiet-wrong]`: the foreign
   key's check catches only the second. Step 5's heap loaded without its ids
   is the same case.
7. Create the rest and take a new backup.

S4 writes this in the manual. The steps were not run.

## 7. What S0 did not do

- H1, H2 and H5 are the close's.
- The width S1 gives the hot path (§1.4) is not measured.

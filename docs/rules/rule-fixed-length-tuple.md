# Fixed-Length Tuples & the Var-Heap — Technical Specification

**Status:** **Official specification.** Rationale is retained inline — every decision here carries its *why*, and this file is its own argument record. Markers: `[CONFIRMED]`, `[PROPOSED]`, `[OPEN]`. Consistent with `docs/rules/rules.md`, `docs/spec/heap-and-tuple.md` (§3.1a, §7.1), `docs/spec/wal.md`, `docs/spec/txn.md`, `docs/spec/types.md`, and `docs/spec/waystone-concpets.md`.

## 0. Decision Record `[CONFIRMED]`

| # | Decision | Choice |
|---|---|---|
| V0 | The rule | **Every tuple is fixed-length.** Variable-width types occupy fixed-size tagged cells; oversize values live out of line in the **var-heap** |
| V1 | Inline width | **One quantity, `kds.inline_cell_width`**: an instance constant pinned at bootstrap is the default, and `varchar(N)` declares the same quantity for one column (§4). No second threshold and no second name for it. **A `vector(N)`'s cell width is chosen by its place** - `IN ROW` the value's own bytes, otherwise the narrowest cell - and is still the one quantity that decides where a value goes (`types.md` §2g) |
| V2 | Var-heap shape | **Immutable per version**: updates write a new value and swap the pointer; var-heap bytes are never rewritten or moved in place |
| V3 | Var-heap durability | **Logged, headered, checksummed** — an ordinary authoritative page class (`kVarHeap`), not an advisory one |
| V4 | Prefix-inline for spilled values | **No** (§9) |
| V5 | Schema evolution | **No statement changes a cell's width in place**: a row's size is its relation's constant (§2), so it would rewrite every row. The instance constant cannot change on an existing file (**`Unsupported`**); a column's width is **`NotImplemented`**, a relation rewrite nobody has built (`alter.md` AL1). `ALTER … TYPE` moves no width (`alter.md` AL12) |

## 1. Background & Rationale

Every Waystone entry and every Cabin hint is a recorded `(page_id, slot, epoch)`, so tuple mobility is first-order: a variable-length row that grows on UPDATE can be forced to move (Postgres's broken HOT chains, InnoDB's row migration), and in KDS would also burn trail entries through epoch churn. Fixed length removes that at the root: **an UPDATE can never migrate a tuple**, and with the immutable `min_key` a tuple's address is stable until a leaf division or compaction moves it. Secondary gains: a division is cell-`memcpy` with exact fill-factor math, slot addressing is arithmetic, and the row codec reads static offsets.

The cost, accepted knowingly: variable-length management is **relocated, not eliminated** — into the var-heap (§5), which V2 makes immovable — and fixed cells pad short values. On target OLTP schemas (short, uniform strings) a sane inline width keeps the common case inline.

## 2. The Rule (normative)

- A relation's tuple layout is a sequence of fixed-size cells at offsets computable from the schema alone. Row size is a per-relation constant; in-page slot addressing is arithmetic.
- Fixed-width types (integers, bool, dates, timestamps, decimals, `uuid`, `float64`, `interval`, `char(N)`, the Keystone word, the MVCC header) occupy their natural widths.
- Every variable-width type (`TEXT`/`VARCHAR`, `BYTEA`), and `vector(N)`, occupies exactly **one tagged cell** (§3), regardless of the value stored. Its width is `kds.inline_cell_width` — the instance's, or **the column's own** when it was declared `varchar(N)` or `bytea(N)` (§4), or the one its place gives a `vector(N)`.
- No code path may produce a tuple whose size differs from its relation's constant. This is asserted in the row codec, not policed by convention.
- **Reserved column slots are part of the constant** (`alter.md` AL11, BW): `CREATE TABLE ... SPARE n` lays `n` 16-byte slots after the declared columns, fixed at `CREATE`, and `ALTER TABLE ... ADD COLUMN` places a column of at most 16 bytes in one, so an added or dropped column never changes the row size. A cell's span is its column's width (`RowLayout::cell_ends`), never the gap to the next offset.

## 3. The Tagged Cell `[CONFIRMED format; widths PROPOSED]`

Cell width `W = kds.inline_cell_width`, a **per-column** number with an instance default (§4). Layout (memcpy codec, `static_assert`ed, LE — rules.md §2/§5):

| Tag (`u8` at offset 0) | Layout after tag | Meaning |
|---|---|---|
| `kNull` | zeros | SQL NULL; wire NULL convention maps 1:1 |
| `kInline` | `len u16`, then `len` bytes, zero padding | value fits: `len ≤ W − 3` |
| `kSpilled` | `len u32`, `varheap_ptr u64` (`page_id u32 · slot u16 · reserved u16`) | bytes live in the var-heap |

- The inline capacity is therefore `W − 3`; the spill decision is a pure function of value length **and of that column's `W`** — no heuristics, no per-row variance. Two `varchar` columns in one row may have different `W` and therefore different spill points; neither can vary row to row.
- An UPDATE that crosses the boundary in either direction changes the cell's *tag*, never the tuple's size.
- Rationale for a tag byte over sentinels: NULL, empty string, and spilled must be distinguishable without reading the var-heap, and the tag is where future cell kinds (V4 revisit) land without a format bump.

## 4. The Instance Default and the Column Override `[CONFIRMED semantics; default PROPOSED]`

`kds.inline_cell_width` is configuration-referenced but **instance-pinned**: read from configuration once at bootstrap, written into the superblock, and validated at every startup — a running configuration that disagrees with the superblock refuses to start (`InvalidArgument`, naming both values). It cannot be hot-changed; on-disk tuple layout depends on it, so changing it for existing data is a rebuild, which is `Unsupported` (V5).

It is the *default* a `varchar` column takes, and `varchar(N)` overrides it for that column:

- `N` **is** that column's `kds.inline_cell_width`. Same unit (cell bytes, tag and length included), same capacity formula `N − 3`, same three tags, same spill path. **There is no second threshold and no second name for one** — a review that finds a `max_inline_char_size` or any equivalent has found a defect.
- `N` is validated by `storage::CheckInlineCellWidth` and nothing else, so the bounds are the instance setting's: `[16, 4096]`. `varchar(8)` is therefore refused — the narrowest cell must still hold a 13-byte spilled descriptor (§3). That wart is accepted rather than patched with a second validator.
- `N` is **not a length cap**. A value longer than `N − 3` spills; it is not refused. The only length refusal is the cap on one value (1 MiB, §8b).
- A bare `varchar` stores `len = 0` in `sys.columns` and reads at the instance width. 0 has always meant the instance width, so a file written before the override existed mounts byte-identical; `varchar(64)` under a 64-byte instance and a bare `varchar` are the same column in every byte but that one.
- The width rides in `SysColumnRow::len`, the field that also carries a decimal's `(p, s)` and `char`'s width (`docs/spec/types.md` §4a), so it costs no catalog format change.

**V5 holds on its true reason.** `ALTER … TYPE varchar(M)` over a `varchar` is refused because changing a cell's width rewrites every row of the relation (§2's constant) — not because no per-column width exists to widen. A column of another type converts to `varchar(16)` or `bytea(16)`, whose cell a reserved slot holds. The row codec never reads the instance width per cell: it derives every cell's span from `RowLayout::offsets` (`CellOf`/`MutableCellOf`), so a per-column width threads through nothing below `RowLayout::ColumnWidth`.

**A `vector(N)` names a dimension and not a width** (`docs/spec/types.md` §2g, §4a). Its cell is `max(16, 4N + 3)` bytes `IN ROW`, so its value is always inline, and 16 otherwise, so a value of four dimensions or more always spills. The instance width is never asked. `RowLayout::ColumnWidth` reads the place from `SysColumnRow::len`, never from N `[quiet-wrong]`.

Default: **64 bytes** `[PROPOSED]` — chosen so common OLTP strings (codes, names, references) never touch the var-heap; the counter-cost is 64 B per *undeclared* string column per row, which a declared width is the way to avoid. The default's value is §9's; the *semantics* above are confirmed regardless of the number.

## 5. The Var-Heap `[CONFIRMED]`

The out-of-line value store. Its design goal is to be **boring**: the mobility problem was removed from the heap and must not reappear here.

- **Immutable per version (V2).** Writing a spilled value appends `{len, bytes}` to a var-heap page and returns its pointer. Values are never rewritten and never moved. Consequences, which are the rationale: MVCC correctness is free — an old-version reader follows the old pointer to bytes that cannot have changed; pointers need no epoch, no validation, no forwarding; the var-heap is **relayout-exempt by construction** (nothing that moves tuples touches `kVarHeap` pages, `docs/spec/heap-and-tuple.md` §7.1); reclamation is not new machinery but a rider on purge. Versions of one tuple share a value an UPDATE does not assign (BN-R3 of `instructions/v3.0.0/workorder-bn-opt-read-update-path.md`, `docs/spec/heap-and-tuple.md` §3.4), so a value may be released only once the newest version naming it is reclaimed. The accepted cost: churn-heavy string updates consume space until purge catches up, making purge cadence a sizing input.
- **Logged and headered (V3).** `kVarHeap` is a headered page class: common header, `page_lsn`, CRC32C, full WAL participation via a `VARHEAP_APPEND` record. Stated because the reflex runs the other way: waystone/trail pages are advisory, but a var-heap value is **authoritative data** — losing one loses a committed value, not a hint. The advisory rules do not apply and must not be pattern-matched onto this class.
- Write ordering on the update path: `UNDO_WRITE{kVarHeapAppend}` (the append's own rollback) → `VARHEAP_APPEND` (new value; `VARHEAP_REFILL` where it fills a released slot and `VARHEAP_REPLACE` where it is written over a superseded value, `docs/spec/heap-and-tuple.md` §3.4c, §3.4d) → heap cell overwrite (`HEAP_OVERWRITE`, old cell image into undo) — all in the same transaction, replayed by the ordinary winner/loser machinery. The undo record comes first because redo alone must never resurrect an append the undo phase has no record to release. A crash between the append and the tuple write leaves no orphan: the append is a link in the transaction's own chain, so recovery's undo phase reaches it like any other loser write. No special recovery logic exists for the var-heap, which is what makes that possible rather than what it costs.

## 6. Interactions with Confirmed Design

- **min_key pages:** strengthened — tuple addresses change only under a deliberate leaf division or compaction.
- **MVCC (`trx_id` + `undo_ptr`):** unchanged; the undo record's old-cell image is fixed-size like everything else, and under V2 it is just the old tag+bytes-or-pointer.
- **Trails/Waystone:** pure beneficiary — fewer epoch bumps, higher validated-hit rates; no format impact.
- **Parser/DDL:** `varchar(N)` and `char(N)` are the only width syntax (`docs/spec/types.md` §2b); `ALTER … TYPE` changes neither (V5). `TEXT` stays as-is.
- **Wire protocol:** invisible, and must remain so: `TEXT` on the wire is length-prefixed bytes regardless of inline/spilled storage.
- **Row codec/executor:** static-offset reads; only `kSpilled` branches to a var-heap fetch (one extra page touch, by design confined to oversize values).

## 7. Required Amendments (gate)

All landed. The rule's other homes: `docs/spec/heap-and-tuple.md` §3.3–§3.4 (tuple layout and the var-heap), `docs/spec/wal.md` §5.2 (`VARHEAP_APPEND` and the §5 ordering), `docs/spec/page.md` §5a (`kVarHeap`, relayout-exempt), the superblock's pinned `inline_cell_width` and its startup validation (`include/kds/server/superblock.hpp`, `src/bootstrap/bootstrap.cpp`), the row codec (`src/exec/row_codec.cpp`), and `docs/spec/client-manual.md`.

## 8. Testing Requirements

1. **Cell codec:** round-trips for all three tags; boundary at `len = W − 3` and `W − 2`; zero-padding verified (no stale bytes leak between versions).
2. **The property that names the feature:** a randomized UPDATE workload (values oscillating across the spill boundary) never changes any tuple's `(page_id, slot)` — instrumented, zero moves.
3. **MVCC over spills:** old-version readers resolve old pointers correctly while newer versions exist; purge reclaims exactly the dead values (oracle count).
4. **Crash matrix:** injected crashes between `VARHEAP_APPEND` and the cell overwrite, and during purge reclamation — recovery via ordinary replay; unreferenced values swept; replaying twice is a no-op.
5. **Config pinning:** superblock/configuration mismatch refuses startup with both values named; fresh bootstrap honors the configured width.
6. **Invisibility:** wire-level golden sessions produce byte-identical results for inline vs spilled storage of the same logical value.
7. **Advisory family unaffected:** the standing Waystone-off/dropped-trails equivalence suite passes over spilled-value workloads.
8. **A value longer than one page:** round trips on both sides of every chunk edge and at the cap, one byte past it refused with nothing written; a crash at every record of an insert, an update and a retire of one leaves it whole or gone; a chain that is short, long or cyclic is `Corruption`.

## 8a. Implementation status — the rule in code

Invariant 13 holds in code: a relation's row size is a schema constant, tuple addresses are stable across UPDATE, and the width is instance-pinned with a per-column override.

| Piece | Where |
|---|---|
| Superblock pin + startup validation (§4) | `include/kds/server/superblock.hpp` (`inline_cell_width` in the body), `src/bootstrap/bootstrap.cpp` |
| The cell format (§3) | `include/kds/storage/tagged_cell.hpp` |
| The row constant (§2) | `catalog::RowLayout` in `include/kds/catalog/schema.hpp` |
| Static-offset codec | `src/exec/row_codec.cpp` |
| Tests §8.1, §8.2, §8.5, §8.6 | `tests/tagged_cell_test.cpp`, `tests/row_layout_test.cpp`, `tests/fixed_length_tuple_test.cpp`, `tests/bootstrap_test.cpp` |

## 8b. Implementation status — the var-heap in code

A value too long to inline spills, and storage is invisible above the codec.

| Piece | Where |
|---|---|
| `VARHEAP_APPEND` | `RecordType::kVarHeapAppend = 16` (`include/kds/wal/record.hpp`), its payload in `include/kds/wal/payload.hpp`, `docs/spec/wal.md` §5.2 |
| `kVarHeap` | `PageType::kVarHeap = 10` (`include/kds/base/common.hpp`), the page format in `include/kds/storage/varheap.hpp`, `docs/spec/page.md` §5a |
| The spill path | `storage::EncodeSpilledCell` + `varheap::ChainAppend`, driven from `EncodeRow`'s `VarHeapSink` |
| The chain root | `sys.tables.varheap_page_id` |
| The fetch path | `varheap::SpillWalk` via `exec::ResolveSpills` |
| Tests §8.3 | `tests/varheap_test.cpp`, `tests/fixed_length_tuple_test.cpp`; a long value: `tests/long_value_test.cpp`, `ckdbs-sim --long-values` |

Five rules the implementation carries:

- **Per-relation chain, root fixed at `CREATE TABLE`.** `varheap_page_id` is allocated eagerly for any schema that can spill and is `kInvalidPageId` otherwise, so a relation of plain integers costs no var-heap page. Eager because a lazily allocated root would be a fact changing *without DDL*, which `catalog_cache.hpp`'s rule says may not be cached — and this one is cached on every `TableAccess`. Chain growth edits the tail's link, never the root, so the root stays DDL-immutable. A per-relation chain rather than one instance-wide chain: per-relation locality, and `DROP TABLE` reclaims one chain rather than sweeping a shared one.
- **Decode does not resolve; it reports.** `DecodeRowInto` records a spilled cell as a *pending* spill and the caller fetches afterwards through `ResolveSpills` — `parser-v2.md` I15's rule R1, no page-frame span live across a nested fetch, which the step VM's `PageSpanGuard` exists to catch. A row with nothing spilled pays nothing for the split.
- **The tail is held as the tail.** `varheap::ChainAppend` walks the chain shared, takes the page whose link it read invalid exclusive, and reads that link again under the hold: a page another core grew the chain past in between is not the tail, and the walk continues from its link. Only the page whose link is still invalid under the exclusive hold is appended into or linked from, so two cores growing one chain at once never write two links on one page - a second link would leak the first grower's page, reachable from no walk and never appended into or freed again. The heap chain's rule, BB-R7 (`docs/spec/heap-and-tuple.md`), on the var-heap. **The walk starts at the chain's last known tail since BN-R8** (`heap-and-tuple.md` §3.4), and the re-check is the same from wherever it starts.
- **`VARHEAP_APPEND` precedes the `HEAP_INSERT` that points at it.** A replay must never reach a cell whose pointer resolves to nothing, whereas a value with no tuple is merely unreferenced. No var-heap-specific recovery logic exists (§5).
- **A slot holds at most one page, 8144 bytes; a longer value is a chain of chunks** (TYPE-AA-001-S5), below.

**A value longer than one page.** Each chunk is an ordinary var-heap value: 8 bytes of link - the next chunk's pointer, little-endian, page `0xFFFFFFFF` at the end - then up to 8,136 bytes of the value, every chunk but the last full. The cell is §3's `kSpilled` cell with the whole length and the first chunk's pointer, and **the length alone says which form a value is in**: past 8,144 it is a chain. A value of 8,144 bytes or fewer is stored bare, byte for byte as before chains. **The cap is 1 MiB** (129 chunks, `varheap::kMaxSpilledSize`), refused `OutOfRange` before the row writes a byte.

- **The last chunk is written first**, so each is written once with its link in it and none is touched again (invariant 14).
- **Each chunk has its own undo record and its own `VARHEAP_APPEND`**, as each spilled value has: a rollback and a loser's undo release it by its own record, and redo knows nothing of chains. No record kind and no superblock version is new. **A build that predates chains refuses one `Corruption`** at the read, naming both lengths, never a short value.
- **A reader and a releaser walk the chain through one walk**, `varheap::SpillWalk`: every part's size checked against the cell's length, the end where the length says it is, a cycle check on the links, no page held across two parts.
- **What holds a cell releases the whole value** (`txn::ReleaseVarHeapValue`: a retire, `PURGE DROPPED COLUMNS`), first chunk to last. A crash or a failure part-way leaks the chunks not reached.
- **`[quiet-wrong]` A relation the mount sweeps holds no chain**: the sweep releases every slot no cell names (`varheap_sweep.hpp`), and no cell names a chunk past the first. The encoder refuses one there, and the sweep refuses to run over one.
- **The row's no-refuse window grows by the value's chunks** (`docs/spec/eviction.md` §3.3).

`float64` is 8 fixed bytes and `interval` 16 (`docs/spec/types.md` §2d, §2e).
**`bytea` is a tagged cell** (§2f there): what this file says of a `varchar`
column - its cell, `(N)`, the spill, the chain and the cap - it says of a
`bytea` one. **A `vector(N)` is one too**, its width §4's: its values are all of one length, 4N bytes, and past 2,036
dimensions each is a chain.

## 9. Open Items — do not assume

The decisions here are unrecorded in this file: the value of the `kds.inline_cell_width` default (64 `[PROPOSED]`); whether the 1 MiB cap on one value (§8b) should move - a frame is at most 16 MiB, and a `bytea` literal is two characters a byte; V4's revisit (prefix-inline only if string-equality steps become a measured cost); and the purge-cadence sizing metric for var-heap headroom.

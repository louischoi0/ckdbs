# 16-catalog-rest-base-ext

On `audit-whole-engine` at `08b0c1efe` (v3.7.12). Everything is [source-read];
nothing was built or run.

## Coverage

Read in full, every line of the slice:

- `contrib/bucket/extension.cpp`
- `include/kds/base/`: cold_box, common, contention, cpu_pause, crash_point, current_core, cycle_guard, fail_stop, file_descriptor, float64, function_ref, injected_failure, int128, interval, kernel_random, latch, little_endian, log, siphash, statistics_scope, status, uuid
- `src/base/{crash_point,fail_stop,log}.cpp`
- `include/kds/bootstrap/bootstrap.hpp`, `src/bootstrap/bootstrap.cpp`
- `include/kds/catalog/`: catalog_cache, foreign_key, instance_words, keystone_budget, oid, rows, schema, sys_object_registry, well_known
- `src/catalog/`: catalog_cache, foreign_key, keystone_budget, oid, row_layout, rows, schema, sys_object_registry
- `include/kds/ext/{extension,registry}.hpp`, `src/ext/registry.cpp`

Not read in the slice: none. Outside it, only the parts a check needed:
`catalog.cpp`, `expeditor.cpp`, `device_page_store.cpp`, `step_compiler.cpp`,
`command_dispatcher.cpp`, `extension_catalog.cpp` (whole), `tcp_server.cpp`.

## Findings

### 16-1. An existing volume whose free-map page reads as zeros is taken for a fresh one, and its superblock and catalog roots are overwritten before any identity check runs

Lens: risk
Severity: high
Confidence: high for the path; the trigger is an outside fault, not an engine crash
Where: `src/bootstrap/bootstrap.cpp:24`, `:98`, `:112`; `src/storage/device_page_store.cpp:186`, `:400`, `:1971`, `:1631-1633`; `src/server/expeditor.cpp:1148`, `:1196-1198`, `:1215`
Scenario: page 1 (region 0's free map, bytes 8192 to 16383) of a real volume reads as zeros: a lost write, a hole left by a partial or sparse copy, a zeroed block. Then, at the next start:
1. `DevicePageStore::Open` reads all-zero as "never created" and installs an empty region 0. A torn map page refuses the mount; a zero one does not.
2. `store.Get(kSuperBlockPageId)` answers `NotFound` from the map's clear bit. Page 0, which is intact, is never read.
3. `BootstrapDatabase` takes the fresh path. `CreateAt(0)` claims a clear bit without asking the device ("a clear bit is a free page and the device says nothing about it"), and `Catalog::Bootstrap` re-creates every fixed catalog root.
4. `store_->Sync()` makes that durable. Only after it does `FileLogDevice::Open` compare the volume identity with the log's segments and refuse.

The refusal arrives after the superblock, the anchor and the catalog roots are gone. If `wal_dir` is empty or was moved, nothing refuses and the server opens an empty database. The comment at `bootstrap.cpp:37-40` states the opposite intent ("Refuse to guess").
Checked: no allocation floor is raised and nothing reads page 0 between `Open` and `Get(0)` (`RefuseStandbyVolume` looks for a marker file only). `page.md` §10 mentions the all-zero reading of the free map as intended and names no guard. Not found in `known-gaps.md`, `bugs/` or `docs/pending/`. An engine crash does not cause it once the first start's sync has completed. The same reading applies to a later region (`LoadRegionIfPresent`, `:186`): its live pages become `NotFound`, and after a clean shutdown the cursor can hand out their ids; that half was not traced to the end.
Proposal: in the region-0 creation arm, or in `BootstrapDatabase` before `CreateAt`, read page 0 from the device and refuse `Corruption` naming page 1 when it is not all zero. For region r >= 1, refuse when a higher region exists. Trade-off: one page read on a fresh start only. A first start cut between page 0's write and page 1's re-bootstraps by itself today; it would be refused instead, unless the check also accepts a superblock whose anchor was never published.

### 16-2. `DROP EXTENSION` does not see templates, so it succeeds under a registered template that calls the extension

Lens: risk
Severity: medium
Confidence: high for the omission; medium for the consequence
Where: `src/exec/extension_catalog.cpp:185-220` (`kSources`), `src/server/command_dispatcher.cpp:4106`; refusal text at `extension_catalog.cpp:119`
Scenario: `CREATE EXTENSION bucket`; a `CREATE TEMPLATE` whose body holds `... WHERE bucket.thousand(v) = 1`; `DROP EXTENSION bucket` succeeds. Later `CALL`s compile the statement again and are refused `Unsupported: extension 'bucket' is not created`, while the template's state is still derived as sound, because `template.md` §5 derives `invalid` only from an unreadable row or a missing relation or view. A refusal, never a wrong answer.
Checked: the scanned sources are views, `sys.plans`, `sys.cabin_exprs`, `sys.assertions` and `sys.transitions`; `kSysTemplatesTable` is absent. `extension.md` §5 lists the same five, so spec and code agree and the gap is in the contract. `template.md` §7 says each call compiles again. No test registers a template over an extension call, and admission of one was not executed. A statement whose compiled form §6 of `template.md` keeps may behave differently; not traced.
Proposal: add `{kSysTemplatesTable, "template"}` to `kSources` and the template to `extension.md` §5. Trade-off: a `DROP EXTENSION` that succeeds today is refused until the template is dropped.

### 16-3. The "allocation declined" branches of the statistics code cannot run in the server, so an advisory counter's failed allocation aborts it

Lens: risk (and dead branches)
Severity: low
Confidence: high that the handler is installed; medium on the library behaviour, which is from the C++ standard and was not run here
Where: `src/base/fail_stop.cpp:18`, installed at `src/server/main.cpp:524`; `include/kds/stats/counter_table.hpp:145`, `src/stats/access_stats.cpp:56`, `src/stats/optimizer_signals.cpp:185-187`, `src/stats/plan_stats.cpp:707`, `src/sched/wait_state.cpp:83`
Scenario: nothrow `operator new` calls the installed new-handler before it returns null, and this handler aborts. Under memory pressure the first use of a statistics table stops the server, where the code is written to go without the statistic.
Checked: each site has a null branch. `rules.md` and `sched.md` describe the fail-stop and not this exception to it; no record found.
Proposal: either delete the null branches and state that statistics allocations fail-stop too, or allocate them by a path that skips the handler (`mmap`, or `malloc` with placement). Trade-off: the first is less code; the second keeps the server up in a state where the next ordinary allocation aborts anyway.

### 16-4. The server log has no size bound and no reopen, and its lost lines are counted where nothing reads the count

Lens: risk
Severity: low
Confidence: high
Where: `src/base/log.cpp:111-114`, `:129-135`, `:159-163`; `include/kds/base/log.hpp:158-166`; callers `src/server/command_dispatcher.cpp:21975`, `src/server/tcp_server.cpp:603-608`, `:629-633`
Scenario: (a) the file is opened once; after an external rename the server keeps writing to the renamed file until a restart. (b) Each line is one synchronous `write()` on the reactor. At the default `info` level a lock refusal writes one line per refused statement, and an unauthenticated peer writes one per failed TLS handshake or pre-auth overflow, with no rate limit. (c) On a full disk every line is dropped and counted in `write_failures()`, which only `tests/log_test.cpp` reads, though its comment says the count is exposed.
Checked: no `SIGHUP`, reopen or rotation code found by grep. Cost is per refusal or per connection, never per successful statement.
Proposal: show `write_failures` in `sys.meta`; reopen the file on `SIGHUP`; limit repeated lines per component. Trade-off: one more signal to handle, and suppressed lines need a count of their own.

### 16-5. Every fallible call carries a `std::string` in its result, success included

Lens: perf
Severity: low (size of the effect unmeasured)
Confidence: high for the layout; low for the gain
Where: `include/kds/base/status.hpp:343-344` (`code_`, `message_`), `:381-382` (`StatusOr`: a `Status` and an `optional<T>`)
Scenario: each OK `Status` and `StatusOr<T>` constructs, moves and destroys an empty `std::string`, and is returned through memory. Paid per fallible call, so per page fetch and per row on reads, the 45-weight path. The tree already works around it in one place: `TryKeystoneIdOfPayload` exists because "a Status holds a std::string" (`include/kds/storage/keystone.hpp`).
Checked: both classes read whole; no recorded measurement or proposal found.
Proposal: one pointer, null for OK, to a heap-held code and message. Trade-off: an allocation on each refusal, including the frequent internal `NotResident` and `NotFound` answers, which would need static instances; the whole tree recompiles. Measure a prototype first.

### 16-6. The instance's schema word may share a cache line with fields that writes change

Lens: scaling
Severity: low
Confidence: medium; the layout is by arithmetic, not compiled
Where: `include/kds/server/expeditor.hpp:1163` (`instance_words_`), `:1173` (`assertions_`); read at `src/catalog/catalog.cpp:1153`
Scenario: `InstanceWords` is 40 bytes with no `alignas`, between other members. Every core loads `schema_word` at each statement head. If the start of `assertions_` falls in the same 64 bytes, each asserted write that changes the registry's map headers invalidates the line on every core. Paid per statement on workloads with assertions; nothing otherwise.
Checked: neither the struct nor the member has an alignment. H27, H35 and H57 concern neighbouring words, not this one.
Proposal: `alignas(64)` on `InstanceWords`. Trade-off: up to 88 bytes, once per instance.

### 16-7. The registry's contract check admits a module whose declared types are unknown

Lens: risk
Severity: low
Confidence: high for what is unchecked
Where: `src/ext/registry.cpp:23-52`, `:119-126`
Scenario: a module declares an unknown `result_type_val`, or a `cover` on a function that is not of one argument. It is listed as valid, where the other authoring errors are named when the registry is built. The `cover` is then ignored in silence (`src/exec/step_compiler.cpp:2918` takes it only at one argument), so that half costs speed and not a result. What an unknown type value does at compile was not traced.
Checked: name, arity bound, null `evaluate` and duplicates are checked; types and `cover` are not. `extension.md` §4a documents a module's wrong result as the supplier's responsibility, so only the mechanical half is a gap. The one module in the tree (`bucket`) is correct.
Proposal: check that each type value is a known type and that `cover` comes with arity 1. Trade-off: none beyond a few lines at start.

### 16-8. Small dead weight in the slice

Lens: dead
Severity: low
Confidence: high
Where: `include/kds/base/crash_point.hpp` with `src/base/crash_point.cpp`; `include/kds/base/log.hpp:150`, `:161`; `include/kds/catalog/rows.hpp:1084`, `:1089`
Scenario: no failure.
- The crash-point facility (151 lines) is linked and has no engine call site; only `tests/crash_point_test.cpp` uses it. Its header says it is kept for the next protocol point.
- `Logger::set_min_level` and `lines_written` are called only by `tests/log_test.cpp`.
- `kCabinStatusBuilding` and `kCabinStatusDemoted` are written by nothing; `src/server/sys_views.cpp:1073` still renders them.

Checked: grep over `src include tests sim`.
Proposal: delete the two statuses with their rendering; the two logger members are test seams and can stay. Move the crash-point pair to the test library or delete it. Trade-off: a later phased Cabin build would add its status again.

## Recorded and still open

- G39, G53 (`docs/pending/whole-engine-audit-second-run-twelve-slices.md:778`, `:954`; `docs/pending/well-known-name-refusal-in-create-namespace.md`): `SysObjectRegistry` is filled only by `Catalog::Bootstrap`, so `CREATE NAMESPACE` refuses a well-known name only on a fresh volume's first run.
- KG-391: names truncated on old volumes; new names are refused by `CheckNameFits`.

## Checked and sound

- Row codecs: exact size on every decode; index key and covered counts, view chunk length and the dropped-column flags are bounded.
- `RowLayout::Build`: overflow is refused before the addition; slot and null-bit arithmetic agree with the codec.
- Keystone budget: capacity, remaining and exhaustion agree with `AllocateRowId`'s `id > kMaxKeystoneId` at 52 bits.
- Catalog cache: a bump racing a fill ends in a drop at the next head; pinned generations outlive their holders; suspended statements hold a pin.
- Latches: acquisition order, try-form rollback and waiter counts; the spin is bounded and then parks, so an oversubscribed host pays at most the bound.
- `Float64Order`, `AdmitFloat64` (-0 stored as 0, NaN and infinities refused), `UuidOrder`, `Int128`, `Interval`, SipHash and the cycle guard.
- Bootstrap on an existing volume: never re-runs the catalog bootstrap; an undecodable page 0 and another cell width are refused.
- A kill during the first start's sync, before the free map is written, re-bootstraps at the next start.
- `bucket`: floor division and its `cover` agree for negative values.

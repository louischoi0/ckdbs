# EU-S1 G1: P3-K saves 0.4 to 0.8 µs of a point select's 2.3 to 5.8 µs of server CPU (10 % to 19 % by shape), outside the A/B floor, and moves no write

| | |
|---|---|
| Executed | 2026-11-29, 09:24 to 09:36 UTC (27 cells, 09:24:05 to 09:36:07) |
| Branch / commit | `worktree-plan-cache-exploration-workorder` at `ee7ccc80f` (`v3.5.1-131-gee7ccc80f`), tree clean at the start of the stage. The binaries were built by the caller from a `git archive` of `9ae4dd8c7` plus the uncommitted spike below; HEAD is one documentation commit past it (`ee7ccc80f`; no `src/` or `include/` change after `9dd49c0ff`) |
| NEW | `kds_new`, sha256 `270eabb4d36f28aa46fbd12bef052cf271ffde407f6d89a1232be95e35409d7b`, source binary `/home/ukjin/bench-runs/eu-s1/build/kds_server` mtime 2026-11-29 04:22:20 -0500 (after HEAD's 04:20:19 commit time), release, **with the uncommitted P3-K spike** (`archive/.../spike/key_chain_cache.hpp`, `eu_s1_patch.py`; EU-R4: never committed). Env `KDS_EU_NO_CACHE=1` switches the cache off while the Recorder wrapper still runs (the arm **NEW-off**); `KDS_EU_DEBUG` was not set |
| OLD | `kds_old`, sha256 `bd48468120aaada35be93b5726311235976c7902540b01557b6478b562cbf413`, source `/home/ukjin/bench-runs/core-scaling/bin/kds_server` mtime 2026-11-29 00:47:45 -0500 (after the last `src`/`include` commit `9dd49c0ff`, 23:26 -0500). The caller states its engine sources equal the worktree's except the spike; **not verified here**. Its binary is not the same build as NEW's: two different builds of one engine, so the NEW-off arm (same binary as NEW) is the cleaner baseline for the cache's own effect |
| Harness | `eqbench` sha256 `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`, seed 1, `--kds-durability group`; commands in `archive/.../driver/` and `bench/docs/README.md`. All three binaries were copied to `/home/ukjin/bench-runs/eu-s1/bin/` before the first cell and every server started from the copy |
| Device | data files and WAL under `/home/ukjin/bench-runs/eu-s1/runs/<cell>/data`, `/dev/mapper/fedora-root`, xfs (`df -T`), not tmpfs |
| Build / config | release; `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`, `cores` 1 or 4; fresh server and data dir per cell |
| Host | Intel Core Ultra 7 270K Plus, 24 CPUs, hybrid. Server `taskset` 0-1 (cores 1) and 0-3 (cores 4), harness on 16-23. Quiet gate: no `cc1plus`, `cmake`, `ninja`, `ctest`, `kds_tests`, `cargo` process at any cell's start or end (`host.txt` per cell), no gate hold; load average 0.5 to 2.4 |
| Design | arms interleaved OLD, NEW, NEW-off within each repetition, three repetitions per cell; cells s5 `--set warehouses=2 --set terminals=4 --set seconds=30` at cores 1 and 4, and s1 `--set bars=10080` at cores 1. Equal work: s5 is a 30 s fixed-time cell, so its call counts differ by arm (the table gives per-call figures only); s1 is a fixed-op driver |
| Time | 12 minutes of the 20-minute stage budget, no gate hold |
| Archive | `bench/v3.5.1/archive/eu-s1-p3k-v3.5.1-131-gee7ccc80f/`: per run `out.json`, `stats.txt` (`sys.statement_stats`: kind, calls, compile_us, cpu_us, total_us, shape_text), `host.txt`, `kds.conf`, `rc`, `stderr`; `driver/` (scripts, `analyze.py`, binary hashes), `spike/`, `analysis.md` (every table) |

**Reading rules.** Per-call figures are `sum(cpu_us) / sum(calls)` (or `compile_us`) over the `sys.statement_stats` rows of a class, `sys.*` rows excluded, whole run including each driver's load phase (the load's inserts, not selects). Each cell shows the median of three runs with [min-max]. Point selects are the shapes `SELECT ... FROM <table> WHERE <key> = <n>` on `s5_warehouses`, `s5_districts`, `s5_customers`, `s5_items`, `s5_stock`, `s5_orders` (the `o_key` lookup; the `o_c_key ... ORDER BY` shape is not one). In s1 the two shapes are `SELECT * FROM s1_daily_bars WHERE id = n` (472 calls a run, of which 200 are the `read-bar-lookup` phase) and the three-relation `b.close, s.ticker, e.code ... JOIN ... WHERE b.id = n` (472 calls, 200 in `read-join-point`). The floor is the three OLD runs' spread, `(max - min) / median`.

## 1. What the run says

1. **P3-K saves 0.37 to 0.80 µs of server CPU a point select, 9.9 % to 19.1 % of OLD's, in every shape and at both core counts, with every NEW run below every OLD run.** Pooled over the six s5 point shapes it is 16.4 % at cores 1 (2.924 to 2.446 µs) and 14.5 % at cores 4 (4.377 to 3.741 µs); over every s5 SELECT 10.4 % and 10.3 %. EU-Q2's 5 % bar is passed by every point shape, the smallest being `s5_orders` at cores 4 (9.9 %), against floors of 0.2 % to 4.9 %. The saving is **net of the cache's own lookup and fill**, because NEW's `cpu_us` includes them.
2. **The saving is the compile.** `compile_us` a call falls 30 % to 45 % (point selects 1.159 to 0.711 µs at cores 1, 1.457 to 0.875 at 4); the CPU falls by about as many microseconds (0.48 and 0.64 µs). The residual `compile_us` of 0.7 to 0.9 µs is what the cut does not reach: dispatch, fingerprint, borrow, bind and materialisation (EU-S0 premise §8 listed them as 0.3 to 0.5 µs; the rest is the lookup and the rebind).
3. **The control holds.** UPDATE, INSERT and DELETE `cpu_us` a call, NEW against OLD: s5 cores 1 -0.7 %, -0.4 %, +1.1 %; cores 4 -0.2 %, +0.4 %, -0.1 %; s1 INSERT -0.1 %. Run-to-run spreads of the writes are 0.5 % to 3.3 %, so none of these is a finding. (One NEW DELETE run at cores 4 reads 4.798 µs against 4.422 to 4.482 in the other two; one run, inside what the OLD arm shows elsewhere.)
4. **The wrapper costs a little and the build difference more.** NEW-off against OLD (the Recorder wrapper present, the cache off, one build against another): point-select `compile_us` +3.3 % at cores 1 and +4.2 % at 4 (about 0.04 to 0.06 µs, outside the 1.9 % and 0.5 % floors), `cpu_us` +1.2 % and +1.8 % (inside the cores-1 floor of 2.3 %, outside the cores-4 floor of 0.7 %). The s1 scan-dominated `SELECT all` (98.8 µs a call, which the cache cannot serve) reads +1.6 % NEW and +1.4 % NEW-off against OLD, floor 0.6 %: **a difference between the two binaries that the cache does not cause**, not attributable here to the wrapper or to the build. Against NEW-off, the cache's own effect on point selects is **17.4 % at cores 1 (2.961 to 2.446 µs) and 16.0 % at cores 4 (4.456 to 3.741 µs)**.
5. **The client's p50 does not show it.** s1's `read-bar-lookup` p50 is 16.2 µs OLD (13.3 to 20.2) and 18.0 NEW (12.6 to 18.4); `read-join-point` 20.1 (15.0 to 21.6) and 20.3 (19.6 to 20.9). A 0.4 to 0.9 µs server saving is 2 % to 4 % of a 20 µs round trip whose own spread is 5 to 7 µs, and 200 ops a phase do not resolve it. On the client line (EU-S0's line (b)) G1 is **not resolved**; on the server's CPU line (EU-Q1 (a), EU-Q2) it is.
6. **s5 throughput is inside the floor.** new orders a minute at cores 1 (OLD, NEW, NEW-off): 44,646, 48,689, 51,832 medians, but the first repetition of every arm is low (37,058, 34,740, 37,140) and the other two near 52,000 (the host's state in the first two minutes, not an arm): the spread is 15,000 to 17,000 a minute (35 %), far above what a 10 % cut of the select CPU could show. At cores 4 the three arms are 63,086, 65,653 and 62,133 (spreads 1,700, 1,700 and 12,300): NEW is +4.1 % over OLD with a floor of 2.8 %, but NEW-off, which has no cache, spans -12 % to +8 %. **No throughput claim is made.**

## 2. Server CPU and compile a call

Median of three [min-max], µs a call; the change columns are NEW and NEW-off against OLD. Full tables (every class, every cell) are in `archive/.../analysis.md`.

| cell | class (calls in OLD run 1) | metric | OLD | NEW | NEW-off | NEW vs OLD | NEW-off vs OLD | OLD spread |
|---|---|---|---|---|---|---|---|---|
| s5 cores 1 | SELECT all (561,640) | cpu | 3.666 [3.658-3.724] | 3.286 [3.269-3.362] | 3.713 [3.705-3.821] | -10.4 % | +1.3 % | 1.8 % |
| s5 cores 1 | SELECT all | compile | 1.220 | 0.850 | 1.257 | -30.4 % | +3.0 % | 1.8 % |
| s5 cores 1 | 6 point selects (516,506) | cpu | 2.924 [2.906-2.974] | 2.446 [2.442-2.526] | 2.961 [2.951-3.061] | **-16.4 %** | +1.2 % | 2.3 % |
| s5 cores 1 | 6 point selects | compile | 1.159 [1.150-1.172] | 0.711 [0.710-0.726] | 1.196 [1.191-1.216] | -38.6 % | +3.3 % | 1.9 % |
| s5 cores 1 | `s5_warehouses` (37,519) | cpu | 2.669 | 2.284 | 2.666 | -14.4 % | -0.1 % | 4.9 % |
| s5 cores 1 | `s5_districts` (39,521) | cpu | 2.679 | 2.246 | 2.701 | -16.2 % | +0.8 % | 2.9 % |
| s5 cores 1 | `s5_customers` (39,484) | cpu | 3.185 | 2.577 | 3.193 | -19.1 % | +0.2 % | 3.3 % |
| s5 cores 1 | `s5_items` (190,343) | cpu | 2.993 | 2.479 | 3.055 | -17.2 % | +2.1 % | 2.4 % |
| s5 cores 1 | `s5_stock` (190,150) | cpu | 2.914 | 2.460 | 2.942 | -15.6 % | +1.0 % | 1.7 % |
| s5 cores 1 | `s5_orders` (19,489) | cpu | 2.820 | 2.451 | 2.851 | -13.1 % | +1.1 % | 0.4 % |
| s5 cores 1 | UPDATE (323,036) | cpu | 5.724 [5.673-5.859] | 5.683 | 5.643 | -0.7 % | -1.4 % | 3.3 % |
| s5 cores 1 | INSERT (542,383) | cpu | 3.820 [3.708-3.820] | 3.804 | 3.824 | -0.4 % | +0.1 % | 3.0 % |
| s5 cores 1 | DELETE (19,660) | cpu | 3.186 | 3.223 | 3.208 | +1.1 % | +0.7 % | 0.5 % |
| s5 cores 4 | SELECT all (930,536) | cpu | 5.469 [5.469-5.479] | 4.907 [4.871-4.953] | 5.525 [5.444-5.544] | -10.3 % | +1.0 % | 0.2 % |
| s5 cores 4 | SELECT all | compile | 1.503 | 0.997 | 1.563 | -33.7 % | +4.0 % | 0.5 % |
| s5 cores 4 | 6 point selects (858,927) | cpu | 4.377 [4.370-4.402] | 3.741 [3.722-3.774] | 4.456 [4.347-4.467] | **-14.5 %** | +1.8 % | 0.7 % |
| s5 cores 4 | 6 point selects | compile | 1.457 [1.455-1.462] | 0.875 [0.870-0.878] | 1.518 [1.503-1.522] | -39.9 % | +4.2 % | 0.5 % |
| s5 cores 4 | `s5_warehouses` (62,222) | cpu | 5.782 | 4.987 | 5.996 | -13.8 % | +3.7 % | 1.6 % |
| s5 cores 4 | `s5_districts` (65,360) | cpu | 4.110 | 3.442 | 4.155 | -16.3 % | +1.1 % | 1.5 % |
| s5 cores 4 | `s5_customers` (65,318) | cpu | 4.491 | 3.691 | 4.569 | -17.8 % | +1.7 % | 0.6 % |
| s5 cores 4 | `s5_items` (317,680) | cpu | 4.178 | 3.483 | 4.183 | -16.6 % | +0.1 % | 0.8 % |
| s5 cores 4 | `s5_stock` (317,341) | cpu | 4.402 | 3.843 | 4.395 | -12.7 % | -0.2 % | 0.8 % |
| s5 cores 4 | `s5_orders` (31,006) | cpu | 3.895 | 3.508 | 3.871 | -9.9 % | -0.6 % | 2.0 % |
| s5 cores 4 | UPDATE (533,531) | cpu | 9.357 | 9.339 | 9.402 | -0.2 % | +0.5 % | 0.7 % |
| s5 cores 4 | INSERT (706,955) | cpu | 5.965 | 5.988 | 5.945 | +0.4 % | -0.3 % | 2.4 % |
| s5 cores 4 | DELETE (31,214) | cpu | 4.486 | 4.482 | 4.426 | -0.1 % | -1.3 % | 1.0 % |
| s1 cores 1 | SELECT all (4,035) | cpu | 98.844 [98.348-98.972] | 100.416 [100.122-100.454] | 100.216 | +1.6 % | +1.4 % | 0.6 % |
| s1 cores 1 | `read-bar-lookup` shape (472) | cpu | 2.390 [2.356-2.532] | 1.998 [1.983-2.015] | 2.451 [2.434-2.769] | **-16.4 %** | +2.6 % | 7.4 % |
| s1 cores 1 | `read-bar-lookup` shape | compile | 0.858 | 0.530 | 0.909 | -38.3 % | +5.9 % | 4.0 % |
| s1 cores 1 | `read-join-point` shape (472) | cpu | 4.138 [4.106-4.998] | 3.242 [3.040-3.422] | 4.271 [4.254-4.318] | **-21.7 %** | +3.2 % | 21.6 % |
| s1 cores 1 | `read-join-point` shape | compile | 1.847 | 0.822 | 1.953 | -55.5 % | +5.7 % | 19.5 % |
| s1 cores 1 | INSERT (29,958) | cpu | 3.870 | 3.866 | 3.850 | -0.1 % | -0.5 % | 4.3 % |

s1 has no UPDATE or DELETE statement over 0 calls in its stats; INSERT `compile_us` is NULL in `sys.statement_stats` for every cell, so no compile figure exists for it. The `read-join-point` floor is one OLD outlier (4.998 µs in repetition 1; the other two read 4.106 and 4.138): the saving 3.040 to 3.422 against 4.106 to 4.998 separates every NEW run from every OLD run but its share (21.7 %) is no larger than the floor (21.6 %) taken as a spread, so read it as **a saving of about 0.7 to 1.1 µs on a 472-call sample, resolved by ranges and not by the floor's own measure**. The `read-bar-lookup` saving (0.39 µs, floor 7.4 %) is likewise resolved by range (NEW 1.983 to 2.015, OLD 2.356 to 2.532).

## 3. EU-Q2, G1

| test (EU-Q2 (a), §6 G1) | reading |
|---|---|
| saving ≥ 5 % of server CPU a call on at least one kind's shape, net of the cut's own lookup | **met**: SELECT, every point shape 9.9 % to 19.1 % (s5), 16.4 % and 21.7 % (s1); pooled all-SELECT 10.3 % to 10.4 % in s5 |
| outside the A/B floor | **met** for s5 (every shape, both core counts, NEW all below OLD all; floors 0.2 % to 4.9 %); met by range for s1, whose 472-call shapes have floors of 7.4 % and 21.6 % |
| net of invalidation loads | **not measured**: no DDL, `ANALYZE`, plan change or schema-version move ran inside a cell, so the cache's refill after an invalidation was not exercised; the figure above is the steady state of a prepared statement run thousands of times |
| hit rate | **not measured** (`KDS_EU_DEBUG` was not set, by the order); inferred only by the compile fall (0.45 of 1.16 µs) |
| UPDATE, INSERT, DELETE do not move | held (§1 point 3) |
| every eqbench check passes | **135 of 135 checks over 27 runs, 0 failed** (s5: warehouse-ytd, district-next-order, order-line-count, stock-ytd, customer-balance; s1: cross-section-matches-generated, verify, read-shapes-rows, row-counts, no-refusals); every run `rc 0` |
| suite green on the spike | **not executed here** (a G1 element the order lists; the caller's equality harness and suite are not part of this stage) |

## 4. What the run teaches

- **EU-S0's share was the right order of magnitude and a cache that skips `exec::Compile` collects most of it.** S0 put `exec::Compile` at 0.75 µs of s5's 3.8 µs point select (19.5 % to 21.3 % with the timers' error taken out); this run, on different binaries with no timers, reads 0.48 µs of 2.92 µs (16.4 %), 0.64 µs of 4.38 µs at cores 4. The remainder is the key rebind, the cache lookup and the validation on the hit path.
- **The saving does not grow with cores.** At cores 4 the CPU a point select costs is 1.5x that at cores 1 (4.38 against 2.92 µs), as S0 found; the saving rises only from 0.48 to 0.64 µs, so as a share it falls from 16.4 % to 14.5 %. A compile that is not what scales at four cores (EU-S0 §7) is a cut that cannot fix the four-core cost.
- **A scan or aggregate SELECT is untouched** (s1 `SELECT all` +1.6 %, NEW-off +1.4 %): the cut is for point reads, which is where S0 put the share.
- **The wrapper (Recorder) costs 0.04 to 0.06 µs of compile a call** on a statement the cache does not serve (NEW-off against OLD, +3.3 % to +5.9 % of `compile_us`); what a merged form pays is a design question for the implementation stage, not for this one.

## 5. What was cut and what is not known

- **Hit rate, invalidation behaviour and the suite on the spike** (§3).
- **The row-count sweep (rule 9) was not run**: the quantity is a per-call fixed cost of a statement that resolves by key. s1 ran at `bars = 10080` and s5 at `warehouses = 2` only; the 200 and 1K sizes were not measured.
- **No PostgreSQL floor** (rule 4: the floor is not the question of this stage); **no waits decomposition** (rule 3): this is a CPU decomposition, and the client's wait is the round trip; the baseline is the OLD arm of this run, and EU-S0's premise file (`bench/v3.5.1/results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md`) is the nearest earlier figure on a different binary.
- **Three repetitions, one fixed seed**: the floors are three-run spreads, so a floor of 0.2 % is not trustworthy as a lower bound, only as a lower bound of what three runs showed. s1 shapes carry 472 calls a run.
- **OLD's source equality to the worktree is the caller's statement**, not verified (EU-S0 states the same).
- **Throughput** (§1 point 6): the first repetition of every s5 cores-1 arm ran about 25 % low; the cause was not examined (the host's load average was 0.5 to 2.4 throughout, and no build process ran).
- **s1 phase p50s** are at 100 to 200 ops a phase on a 13 to 21 µs path; they do not resolve a sub-microsecond saving (§1 point 5). The `qps-*` phases are in `archive/.../analysis.md`, with ranges that overlap between arms.
- **`cores = 4` for s1 and the other scenarios (s0, s2, s3, s4)** were not run; the order named three cells.

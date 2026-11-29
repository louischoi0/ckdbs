# ET close: a writing commit's sync visits one segment, and the 5-segment payment commit falls from 467 us to 232 us (p50)

**One line.** At `6378a20c6` (`v3.5.1-102-g6378a20c6`) a strict commit's sync
is one `fdatasync` where the opening binary issued one per live segment:
**strace counts 5.00 `fdatasync` a sync on OLD and 1.00 on NEW** at 5 live
segments (payment 9,987 calls in 1,998 syncs against 1,999 in 2,000), and
NEW's own counters read `wal_sync_segments` 5.0 a sync and
`wal_sync_synced` 1.00 a sync. Scenario 5's `payment` commit, alone, one
terminal, **falls from p50 467.1 us to 232.4 us** (p0 433.7 to 217.7 us, p25
454.6 to 229.6 us), and **every one of 7 NEW rounds' p50 is below every one of
7 OLD rounds'** (NEW 230 to 388 us, OLD 461 to 479 us). PostgreSQL
18.7's `payment` in the same window reads p50 242.6 us: **KDS / PostgreSQL
1.04x on p50, from 0.52x**. The 1-live-segment control does not move
(payment p50 243.0 to 237.7 us, spreads of 11 % and 13 %). **The engine's
`commit.wal_flush` mean is the figure this host cannot resolve** (spread of
7 NEW rounds 272 %, one round at 777 us, a disturbance that also lifted that
round's p50 to 388 us): ET-Q2's bar is met on the counts, the percentiles and the
control, and **not met on the letter "the counter's mean falls by more than the larger
spread"**; the section "ET-Q2's bar" says why and what it rests on.

Measured by `ck-tester` in worktree `et-sync-only-what-was-written`. No engine
code changed; the test suite was not executed here (S1's entry in the work
order carries 5460/5460 at `c27773c0c`, engine code identical to this commit's).

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-29, 03:54 to 04:19 UTC, 60 runs: 54 scenario 5 runs (50 KDS, 4 PostgreSQL) and 6 insert-cell runs, 25 minutes, no build |
| Branch, commit | `worktree-et-sync-only-what-was-written`, closing commit `6378a20c6` = `v3.5.1-102-g6378a20c6` (confirmed by `git describe --tags`); tree clean at the start of the stage (this file and its archive are the only additions); opening commit `7a4b1a50a` (`v3.5.1-97-g7a4b1a50a`) |
| NEW binary | `kds_new`, Release `kds_server` built at `6378a20c6` (engine code identical to `c27773c0c`), run from `~/bench-runs/et/bin/`; `sha256` `99b20fc1f670c05b500a5ce26e96496f7b98110dd104e115b383a62430654e1e`; source mtime 2026-11-29 03:51:31 UTC, after the commit's 03:50:55 UTC, so the binary is at HEAD |
| OLD binary | `kds_old`, Release `kds_server` built at `7a4b1a50a`, the commit ET opened from; `sha256` `6df912e560e6544478d635a81fc744861e4b20865ee38dba0e45c3fbd167c1f6`; mtime 03:30:05 UTC, after that commit's 01:27:56 UTC. The same binary as ET-S0's |
| Harness | `eqbench` copy, `sha256` `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50` (EQ's, ET-S0's); scenario 5, seed 1, `terminals=1`, `alone=2000`, `seconds=5` (60 for the mix cell); `eg_s0_premise.py` at the tree's `tools/` for the insert cell. Drivers and analysis are in the archive |
| KDS configuration | `cores = 1`, `buffer_pool_frames = 65536`, `durability` as the row says, a fresh server and data file a run. **Non-default key, where the row says so: `checkpoint_interval_ms`** (`600000`: the cadence never runs inside the run, so the live count the load leaves, 5, is held; `200`: the cadence recycles within the load, so the payment window is at 1 live segment). Server on CPUs 0 to 7 (`taskset`), harness on 8 to 23 |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`), data file and WAL under `~/bench-runs/et/s2/runs/`, never tmpfs |
| PostgreSQL | 18.7 (Debian 18.7-1.pgdg13+5), `docker.io/library/postgres:18` at its defaults, a fresh container a run, its cgroup pinned to CPUs 0 to 7, port 15434, interleaved with the KDS rounds (one run a round). Another project's PostgreSQL 17, SQL Server, Oracle and a `kds_server` run on this host throughout |
| Build type | Release, both arms |
| Ports | 15795 (scenario 5 runs), 15796 (insert cell), 15434 (PostgreSQL), each chosen; none the default |
| Host load, per run | `host` files in the archive: 1-minute load 0.64 to 2.65, sampled CPU busy at most 3.2 % over 3 s before each run, no build or test process, **gate wait 0 in all 60**. The host is swapping (7.6 GB of swap in use, 8 % iowait at one look): the noise below is other tenants' |
| Order | Each round runs OLD and NEW as a pair, the first of the pair alternating by round (odd rounds OLD first); PostgreSQL once a round between pairs (main matrix). The 5-live and 1-live strict cells ran 7 rounds, the rest 3, the mix and the insert cell see below |
| Verification | Every return code 0; **scenario 5's consistency checks passed and `transactions_failed` was 0 in all 54 scenario 5 runs** (`chk.py` in the archive). The insert cell's 500 inserts a cell returned no error |
| Rule | spread = (max - min) / median over the rounds' figure; a difference smaller than the larger of the two arms' spreads is inside the noise and is not a finding. Rate = 1,000,000 / mean latency (derived; one terminal is serial), or 1,000,000 / p50 where the row says so. Percentiles are the median over rounds of each round's |
| Time | Runs 25 minutes; the strace pair and the PostgreSQL mix 4 minutes of that. Building was done before. Inside the one-hour budget |

## The finding: the sync's breadth is gone, and with it the cost of a recent load

A strict commit used to `fdatasync` every live segment; the log holds 5 of them
right after a load, so a `payment` paid for one real flush and four no-ops.
Now it syncs the segments written since their last sync. The counts say so
before any time does:

| window (strict, 5 live segments held) | arm | commits | syncs | `fdatasync` calls (strace) | `fdatasync` a sync | `wal_sync_segments` a sync | `wal_sync_synced` a sync |
|---|---|---|---|---|---|---|---|
| `payment`, alone | OLD | 2,000 | 1,998 | 9,987 | **5.00** | not in this binary | not in this binary |
| | NEW | 2,000 | 2,000 | 1,999 | **1.00** | 5.0 (median of 7 rounds) | **1.00** |
| `new-order`, alone | OLD | 2,000 | 1,983 | 9,918 | 5.00 | - | - |
| | NEW | 2,000 | 1,983 | 1,984 | 1.00 | 5.0 | 1.00 |
| `delivery`, alone | OLD | 2,000 | 551 | 2,755 | 5.00 | - | - |
| | NEW | 2,000 | 549 | 549 | 1.00 | - | - |
| mix, 60 s (live 3 to 4) | NEW | 72,256 syncs | - | - | - | 2.46 | 1.00 |

The strace rows are one traced run a arm (`T-strace-old`, `T-strace-new` in
the archive, `strace -f --seccomp-bpf -e trace=fdatasync,fsync`, calls
counted between the META snapshots that bound each window); `fsync` is 1
in each window (not examined). A sync is
counted by `wal_syncs` in `SHOW META`. NEW's two counters are the new core 0
`SHOW META` keys, read as deltas between snapshots taken at every phase
boundary of every run. `new-order` and `delivery` sync 1,983 and 549 times
because 17 business rollbacks and the 1,451 deliveries with nothing to
deliver write no commit record (as in ET-S0). The mix's 2.46 segments a sync
is the live count wandering between 3 and 4 over the run as the cadence
recycles, `synced` still 1.00: **one `fdatasync` a writing sync whatever
the live count**.

### The commit's time at 5 live segments (strict, held, 7 rounds)

The wait the sync was is the whole of what moved: payment's commit wait is
408 us of OLD's 546 us mean and 240 us of NEW's 372 us, everything else flat.

| cell | arm | p0 | p25 | p50 | p95 | p99 | mean | rate, from mean (derived) | rate, from p50 (derived) | `commit.wal_flush` a commit, median (range) | spread of mean, of p50 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `payment`, 2,000 a round | OLD | 433.7 us | 454.6 us | 467.1 us | 669.3 us | 2,467.5 us | 545.5 us | 1,833 /s | 2,141 /s | 408.3 us (341.6 to 527.7) | 40 %, 4 % |
| | **NEW** | **217.7 us** | **229.6 us** | **232.4 us** | **308.5 us** | 3,600.9 us | 371.9 us | **2,689 /s** | **4,303 /s** | **240.1 us** (124.6 to 776.9) | 224 %, 68 % |
| | PostgreSQL | 226.9 us | 237.5 us | 242.6 us | 524.5 us | 4,077.3 us | 434.7 us | 2,301 /s | 4,122 /s | - | 29 %, 2 % (3 rounds) |
| `new-order`, 2,000 a round | OLD | 411.5 us | 898.1 us | 1,080.4 us | 1,895.0 us | 3,398.5 us | 1,249.6 us | 800 /s | 926 /s | 527.7 us (359.9 to 799.0) | 37 %, 4 % |
| | **NEW** | 414.3 us | **677.6 us** | **848.0 us** | **1,382.5 us** | 3,590.7 us | 1,290.8 us | 775 /s | **1,179 /s** | 551.3 us (143.8 to 1,684.0) | 120 %, 12 % |
| | PostgreSQL | 416.2 us | 691.0 us | 854.1 us | 1,155.2 us | 11,441.5 us | 1,079.8 us | 926 /s | 1,171 /s | - | 22 %, 1 % (3 rounds) |

Deltas, NEW against OLD: `payment` p0 -216.0 us, p25 -225.0 us, **p50 -234.7
us (-50 %)**, p95 -360.8 us; `new-order` p25 -220.5 us, **p50 -232.4 us (-22
%)**, p95 -512.5 us. The p0 of `new-order` does not move (411.5 to 414.3 us):
its fastest operations are probably the business-rollback path, which
books no sync (unverified).
**What is resolved and what is not.** p0, p25 and p50 of both kinds fall by
about 220 to 235 us, against round-to-round spreads of 4 % (OLD) and 12 %
(NEW) at most for `new-order` and 4 % (OLD) for `payment`; each NEW p50 of
the 7 rounds sits below each OLD p50 (payment: NEW 246, 230, **388**, 232, 231,
230, 246 us against OLD 461 to 479 us; new-order: NEW 822 to 925 us against
OLD 1,058 to 1,098 us), a separation that one round in 3,432 orderings would
produce by chance. **Not resolved**: the means (a NEW round at 777 us, 1,684
us, 1,461 us of wal_flush inflates the NEW spread to 272 % and 279 %), the
`new-order` counter (551.3 against 527.7 us: the percentiles say it fell by
232 us at p50 and the counter's mean says it did not, and **the
disagreement is unexplained**; the three NEW rounds at 1,684, 1,461 and 560 us
are the ones whose p95 or p99 holds a 10 to 17 ms stall, and whether a
stall that long lands in NEW's one remaining `fdatasync` more often is
unverified) and every p99 (11 to 17 ms stalls appear at random in
both arms, per round p99 `[786, 3547, 2470, 2468, 2432, 2345, 11216]` OLD,
`[11037, 2217, 13528, 395, 3601, 402, 11021]` NEW for `payment`).

### The wait, by type

The breakdown is `eqbench`'s per-operation split from the engine's own
accounting (median of 7 rounds, us a commit; the remainder is the mean less the
medians of the parts and so carries the client and socket round trip):

| `payment`, 5 live | mean | durability/commit (`commit.wal_flush`, fsync) | write statement (execution) | parse and plan | formatting at the client | lock | disk read | remainder: round trip and unattributed |
|---|---|---|---|---|---|---|---|---|
| OLD | 545.5 us | 408.3 us (75 %) | 21.3 us | 7.2 us | 0.3 us | 0.0 us | 0.0 us | 108.4 us |
| NEW | 371.9 us | 240.1 us (65 %) | 20.2 us | 6.8 us | 0.3 us | 0.0 us | 0.0 us | 104.5 us |

The only component that moved is the commit; execution, parse, and the
round trip are inside 1 us to 4 us of each other. Read, lock and conflict
waits are 0 in both: one terminal. Under strict a payment's sync is its
whole commit wait; at the p50 NEW's payment is 232 us of which the round
trip and statements are about 150 to 160 us, which leaves about 70 to 80 us
of one `fdatasync` (estimate: p0 less the other components, basis the table
above, confidence low). Server CPU a payment: 69.6 us OLD, 64.0 us NEW (five
fewer system calls a commit).

## ET-Q2's bar

| part of the bar | result | evidence |
|---|---|---|
| `synced` a commit is 1.00 where `segments` is 5 | **met** | `wal_sync_synced` 1.00 a sync with `wal_sync_segments` 5.0 a sync in every NEW round of every 5-live cell (`payment`, `new-order`, group included); strace 1.00 against OLD's 5.00 `fdatasync` a sync |
| at 5 live, strict, `payment` and `new-order`: `commit.wal_flush` a commit falls by more than the larger spread | **met on percentiles and counts; not met on the counter's mean as written** | `payment`: counter median 408.3 to 240.1 us (-168.2 us, -41 %) against a NEW max-min spread of 272 % (without the one 776.9 us round the NEW range is 124.6 to 308.1 us, 76 %); 6 of 7 NEW rounds are below OLD's minimum of 341.6 us. `new-order`: the counter does not move (527.7 to 551.3 us, spreads 83 % and 279 %); its p25 and p50 fall 220 to 232 us. The percentiles carry what the counter cannot on this host |
| the same cells at 1 live segment do not move | **met** | `payment` p0 / p25 / p50: 219.7 / 234.3 / 243.0 us OLD, 222.5 / 231.4 / 237.7 us NEW (+1.3 %, -1.2 %, -2.2 %), p50 spreads 11 % and 13 %; `new-order` p25 / p50: 691.6 / 872.5 us OLD, 692.1 / 869.2 us NEW (+0.1 %, -0.4 %), spreads 3 % and 7 % |
| PostgreSQL in the same window for the ratio | measured | below |

**The same cells at 1 live segment** (`checkpoint_interval_ms = 200`, strict,
7 rounds; payment's window is at 1 live segment in every round of both arms,
`new-order`'s begins at 2 and ends at 1):

| cell | arm | p0 | p25 | p50 | p95 | p99 | mean | rate, from mean (derived) | `commit.wal_flush` a commit, median (range) | segments a sync, `synced` a sync | spread of mean, of p50 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `payment`, 1 live | OLD | 219.7 us | 234.3 us | 243.0 us | 1,046.2 us | 4,350.8 us | 514.2 us | 1,945 /s | 359.8 us (124.0 to 497.8) | - | 78 %, 11 % |
| | NEW | 222.5 us | 231.4 us | 237.7 us | 607.5 us | 2,560.4 us | 359.1 us | 2,785 /s | 224.5 us (122.3 to 397.1) | 1.00, 1.00 | 91 %, 13 % |
| `new-order`, 2 to 1 live | OLD | 417.0 us | 691.6 us | 872.5 us | 1,815.8 us | 12,175.4 us | 1,380.3 us | 724 /s | 632.2 us (234.5 to 772.5) | - | 42 %, 3 % |
| | NEW | 409.7 us | 692.1 us | 869.2 us | 1,885.3 us | 4,175.1 us | 1,102.9 us | 907 /s | 382.2 us (225.8 to 818.6) | 1.12, 1.00 | 59 %, 7 % |

The counter's median differs between arms here too (359.8 against 224.5 us),
inside spreads of 104 % and 122 %, which is what the same counter did at 5 live
and is **not a finding**: at 1 live segment the sync visited one segment before
and visits one now, and p0, p25 and p50 are identical to 2 %. The 1-live state
is also the floor the 5-live NEW cell reaches: **NEW's 5-live payment p50, 232.4 us, is
the 1-live OLD's 243.0 us**. That is the claim of the order, that the breadth
was the whole of the live count's price.

**The live count a default server leaves is not repeatable**, which is why
the cells above hold it: with `checkpoint_interval_ms` at its default, 3 rounds
of `payment` read OLD p50 478 / 346 / 344 us with live counts 5 to 1, 5 to 3 and
3 to 3 in the window, NEW 263 / 230 / 231 us with 3 to 3, 5 to 5 and 5 to 5; NEW's
`segments` a sync read 5.0 median there. OLD's price follows the count; NEW's
does not (`results-et-s0-premise-v3.5.1-97-g7a4b1a50a.md` reported the same
dependence on one OLD run).

## `group` durability (ET-Q4)

`group`'s sync is the writer thread's, the same `SyncTimed`, and the
cut reaches it: 3 rounds each, the default cadence (`C`, live count 5 at the start of every window and 3 at the
end of one) and the cadence held off (`C5`, 5 live throughout).

| cell | arm | p0 | p25 | p50 | p95 | p99 | mean | rate, from mean (derived) | `commit.wal_flush` a commit, median (range) | spread of mean, of p50 |
|---|---|---|---|---|---|---|---|---|---|---|
| `payment`, group, default cadence | OLD | 428.7 us | 455.7 us | 469.6 us | 690.9 us | 1,756.3 us | 531.6 us | 1,881 /s | 386.7 us (376 to 528) | 35 %, 5 % |
| | **NEW** | 221.2 us | 228.9 us | 232.6 us | 332.9 us | 2,275.5 us | 306.4 us | **3,264 /s** | **178.9 us** (144 to 188) | 17 %, 2 % |
| `payment`, group, held at 5 | OLD | 428.0 us | 460.4 us | 485.9 us | 872.4 us | 13,571.8 us | 801.8 us | 1,247 /s | 616.6 us (401.5 to 656.4) | 35 %, 6 % |
| | NEW | 221.5 us | 229.1 us | 232.5 us | 1,042.9 us | 2,329.0 us | 333.3 us | 3,001 /s | 208.9 us (161.4 to 749.5) | 230 %, 68 % |
| `new-order`, group, default cadence | OLD | 417.8 us | 892.2 us | 1,062.3 us | 1,443.5 us | 3,043.0 us | 1,190.5 us | 840 /s | 478.0 us (366 to 621) | 23 %, 2 % |
| | **NEW** | 409.0 us | 677.6 us | 844.2 us | 1,147.5 us | 3,001.4 us | 933.3 us | **1,071 /s** | 241.0 us (141 to 318) | 20 %, 2 % |
| `new-order`, group, held at 5 | OLD | 418.3 us | 902.7 us | 1,088.3 us | 1,914.9 us | 14,461.4 us | 1,493.6 us | 670 /s | 751.8 us (677.4 to 1,017.7) | 25 %, 3 % |
| | NEW | 404.6 us | 678.7 us | 855.4 us | 1,885.4 us | 5,285.6 us | 1,046.4 us | 956 /s | 340.8 us (326.7 to 1,249.0) | 93 %, 6 % |

`group` gains the same cut: `payment` p50 -237.0 us (-50 %) and `new-order`
p50 -218.1 us (-21 %) on the default cadence, with spreads of 2 % to 5 % at p50;
the counter's median falls 207.8 us (54 %) on `payment`, outside the larger spread
(39 %, `payment` default cadence). On `new-order` the counter falls 237.0 us (50 %), **inside**
the larger spread (74 %): the letter is not met there either, the p50 says the
same as at `strict`. The 1-live control was not run at `group` (cut). A group
commit with one client still waits for the writer's sync, which is why its
commit wait is no cheaper than strict's and now also no dearer: the two
rungs' payment p50 are 232.6 us and 232.4 us.

## The 60-second mix (strict, 5 live at its start, one pair)

One pair, so no spread of its own: the noise floor to read it against is
the payment and new-order rounds above (24 % to 122 % on means, 4 % to 13 % on
p50). The mix's 60 s is a fixed time, not fixed work (NEW completes more
operations), the one place this document does not hold work equal, and
is why the table gives counts.

| run | operations | new-orders committed | rate (derived from ops / 60 s) | p0 | p25 | p50 | p95 | p99 | mean | `commit.wal_flush` an operation |
|---|---|---|---|---|---|---|---|---|---|---|
| OLD | 65,834 | 29,295 | 1,097 /s | 64.1 us | 295.3 us | 575.1 us | 1,501.6 us | 11,312.0 us | 911.2 us | 460.8 us |
| **NEW** | 78,964 | 35,152 | **1,316 /s** | 65.5 us | 237.4 us | 511.0 us | 1,412.7 us | 10,807.2 us | 759.7 us | 316.9 us |
| PostgreSQL | 89,981 | 40,085 | 1,500 /s | 79.5 us | 246.2 us | 515.2 us | 1,514.8 us | 2,422.4 us | 666.7 us | - |

KDS / PostgreSQL rate: 0.73x OLD, **0.88x NEW** (EQ's close reported the same 0.88x in a different window; one pair
each side, so the two are not a comparison). By kind, medians: `payment` p50 304.9 us OLD, 239.4 us NEW,
246.4 us PostgreSQL; `new-order` 927.6, 852.0, 844.1 us; `delivery` 1,449.3,
1,394.0, 1,559.7 us; `order-status` 80.0, 79.5, 102.9 us. The mix's
`delivery` and the three read kinds are unchanged inside the pair, and the
two writing kinds that sync every commit fall to PostgreSQL's figures; what
is left behind PostgreSQL in the mix is its p99 (10.8 ms against 2.4 ms),
which this pair does not explain (KDS's `order-status` and `stock-level` p50
are ahead of PostgreSQL's in the mix: 79.5 against 102.9 us, 135.2 against
312.4 us) (the p99 is the same 10 to 14 ms stall seen in both arms'
`payment` rounds; not examined).

## EG-S0's insert cell, at one and two live segments

One client's autocommit one-row insert (`tools/eg_s0_premise.py`, 500 inserts
a cell, strict, 3 rounds, OLD and NEW alternating): `idle` is a fresh server
(1 live), `after-load` is at once after a 90,000-row load rolled the log (2
live), `recycled` is after the checkpoint removed the old segment (1 live).

| state (live segments) | arm | p0 | p25 | p50 | p95 | p99 | mean, median of 3 | rate, from mean (derived) | spread of mean | server CPU an insert |
|---|---|---|---|---|---|---|---|---|---|---|
| idle (1) | OLD | 133.1 us | 150.1 us | 166.7 us | 247.3 us | 10,492.6 us | 301.5 us (301.5, 320.9, 149.1) | 3,317 /s | 57 % | 23.7 us |
| | NEW | 129.9 us | 134.0 us | 136.1 us | 174.7 us | 329.6 us | 148.6 us (148.6, 153.0, 140.5) | 6,729 /s | 8 % | 14.3 us |
| **after-load (2)** | OLD | 183.5 us | 212.7 us | 228.1 us | 443.0 us | 10,843.5 us | 427.7 us (431.7, 427.7, 209.9) | 2,338 /s | 52 % | 24.8 us |
| | **NEW** | 130.3 us | 133.9 us | **138.2 us** | 165.7 us | 236.6 us | **143.3 us** (143.7, 141.4, 143.3) | **6,978 /s** | 2 % | 11.3 us |
| recycled (1) | OLD | 135.8 us | 140.7 us | 149.9 us | 218.1 us | 410.5 us | 159.1 us (165.7, 159.1, 157.0) | 6,285 /s | 5 % | 16.2 us |
| | NEW | 135.5 us | 140.9 us | 148.0 us | 243.7 us | 393.0 us | 161.2 us (155.8, 410.3, 161.2) | 6,203 /s | 158 % | 13.3 us |

The 2-live insert, OLD's 65 to 70 us dearer state of EG-S0, **is NEW's idle
cost**: p50 228.1 us OLD against 138.2 us NEW (-39 %), and NEW's p50 at 2 live
(138.2 us) is within 2.1 us of NEW's idle p50 at 1 live (136.1 us). The 1-live control is
the `recycled` row, where the arms agree (p0 / p25 / p50 135.8 / 140.7 / 149.9 us
OLD, 135.5 / 140.9 / 148.0 us NEW; the one NEW 410.3 us mean is one disturbed
round, its p50 194.1 us). **OLD's `idle` row cannot serve as a control**: 2 of
its 3 rounds ran hot (means 301.5 and 320.9 us, p99 10 ms, the host's other
tenants) and the third, 149.1 us against NEW's 140.5 us, is one round; on
it, p50 136.3 us against NEW's 132.7 us is not a resolvable delta. One sync an
insert in every cell (500 syncs in 500 inserts); log bytes an insert 815.5,
864.5 and 808.7 in both arms. PostgreSQL's insert was not measured in this
window (EG-S0's 143.8 us was another window; cut).

## ET-R4: the point cells' floor

`bench/README.md` names no "standard point cells" (EQ's close recorded the same, and the
work order's ET-R4 does not name them either), so ET-R4 is read on the cells
that touch the log's every write and the engine's point paths: scenario 5's
`order-status` (a point read by key, a `READ WRITE` transaction that
writes nothing), `stock-level` and `delivery`, and the one-row insert above.
**Every strict and group run measured each of them**, so each row pools
17 strict runs a arm (A, A5 and B: 5 live, 5 live held, 1 live; 2,000 operations
each).

| cell | arm | p0 | p25 | p50 | p95 | p99 | mean | rate, from mean (derived) | spread of mean | server CPU an op |
|---|---|---|---|---|---|---|---|---|---|---|
| `order-status` (point read) | OLD | 57.6 us | 61.9 us | 63.0 us | 69.1 us | 93.3 us | 64.4 us | 15,536 /s | 7 % | 30.5 us |
| | NEW | 57.9 us | 61.9 us | 62.8 us | 66.4 us | 91.4 us | 64.9 us | 15,417 /s | 9 % | 30.8 us |
| `stock-level` | OLD | 95.7 us | 105.6 us | 108.5 us | 118.0 us | 142.5 us | 110.4 us | 9,060 /s | 7 % | 83.6 us |
| | NEW | 96.8 us | 105.7 us | 108.1 us | 117.4 us | 129.1 us | 109.8 us | 9,110 /s | 8 % | 83.1 us |
| `delivery` | OLD | 165.1 us | 175.7 us | 178.0 us | 1,380.2 us | 2,530.5 us | 506.3 us | 1,975 /s | 35 % | 216.8 us |
| | NEW | 168.5 us | 176.5 us | 178.7 us | 1,243.8 us | 2,422.8 us | 481.3 us | 2,078 /s | 54 % | 220.3 us |

NEW sits inside the floor in every row: `order-status` p50 -0.2 us, mean +0.5
us (+0.8 %) against spreads of 7 % and 9 %; `stock-level` mean -0.6 us;
`delivery` p0 / p25 / p50 +3.4 / +0.8 / +0.7 us against run-to-run ranges of
162.1 to 175.0 us at p0. The same holds at `group` (6 runs a arm: `order-status`
p50 63.6 us OLD, 62.5 us NEW). **No cell is resolvably slower.** The overhead
ET-R4 states (one atomic increment a `WriteAt`, one load a live segment a
sync) is not separable from this floor and is bounded by it: at most the
spread of the means, 7 % to 9 % on the point reads, and the point read does
not sync. The three write cells where the cut does act all fell. The
insert's 1-live cells agree (`recycled`, above). What was not run: a
write cell at 200, 1K and 10K rows.

## What this teaches about the engine

1. **The sync's breadth was the whole of the live count's price, and it is
   gone.** At 5 live segments NEW's `payment` p50 (232.4 us) is the 1-live OLD
   p50 (243.0 us), and NEW at 2 live equals NEW at 1 live (insert, 138.2 against
   136.1 us). EQ-S2's attribution, "breadth, not count and not a wait", and EG-S0's
   2-live premium both predicted this and are confirmed by the percentiles and the counts: the commit costs the same at 1,
   2 and 5 live segments.
2. **A strict commit with one client is now at PostgreSQL's cost.** Payment
   p50 232.4 us against PostgreSQL 242.6 us (1.04x, from 0.52x), `new-order`
   848.0 against 854.1 us (1.01x, from 0.79x), the mix 0.88x (one pair, from
   0.73x on the same window's OLD). What is left behind PostgreSQL in this
   window is the mean's tail (the 10 to 17 ms stalls in either arm, p99), not the sync.
3. **The engine's own wait counter is the weakest instrument on this host.**
   `commit.wal_flush` a commit is a mean over 2,000 flushes, and a few 10 ms
   stalls move it by 100 to 500 us; it was the figure ET-R6 chose, and at
   7 rounds its spread (124 to 777 us in one arm) is wider than the 168 us
   it moved. The percentiles of the operation's latency, and the counts
   (`synced` a sync, strace), carry the result. A later close that needs the
   counter should sample its per-flush distribution, which the engine does not
   expose here (`sys.wait_histogram` was not read).
4. **No open decision of `CLAUDE.md` acquires data here**; DY-Q2's narrowed
   sync is delivered by ET and the roll's latch is untouched (ET-R5).

## What was cut or not done

| item | reason |
|---|---|
| four-terminal and saturation cells (rule 4b) | time. One terminal is the cell ET-Q2 names; nothing here approached a limit of the log (the sync is one `fdatasync` now). What bounds the 232 us p50 is the round trip and one flush: statements and the round trip are 150 to 160 us of it. The multi-terminal group-commit case was not re-measured |
| `group` 1-live control | the 5-live group cells and the strict 1-live control were run; the group 1-live cell was not |
| the 1-live `new-order` cell | the window starts at 2 live and ends at 1 (`checkpoint_interval_ms = 200`); a clean 1-live `new-order` window was not reached |
| PostgreSQL at 1 live, at `group`, the insert cell and its breakdown | PostgreSQL has no live-segment count; its payment and new-order ran 3 rounds at the defaults, its profile pass (breakdown) and the insert cell were not run in this window |
| rows of 200, 1K and 10K (rule 9) | the commit's flush is a fixed cost of the log's state, as ET-S0 and EQ-S2 state; the load is 2 warehouses, 10,000 items, 1,000 customers a district, and the two writing cells ran on that one size |
| `strace` per-call durations | ET-R6: strace is for counts only; only counts are quoted |
| the 60 s mix | one pair, one PostgreSQL run; no spread; read the direction only |
| the test suite | not executed here; the work order carries 5460/5460 at `c27773c0c` |
| a run of the strace pair hung at its end | the `strace -f` parent was signalled and the server kept running; the server was killed by hand after the harness's checks had passed; the counts are read from the strace and `run.json` written by the harness before that step |

Archive: `bench/v3.5.1/archive/et-close-v3.5.1-102-g6378a20c6/` (per-run
`s5.json`, `run.json` with the META snapshots and the segment poll,
`eq.stderr`, `host` files, `eg.json`, the gzipped strace of each traced run,
the binaries' hashes and mtimes, the drivers and the analysis scripts).
Driver documentation is the work order's (`tools/eqbench/README.md`,
`tools/eg_s0_premise.py`'s docstring); this file does not re-explain them.

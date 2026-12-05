# notes-commit-path (area: commit path) — running notes
Source root: /home/ukjin/workspaces/ckdbs/.claude/worktrees/c02-engine-research (v3.6.12, 90716c791)

## Protocol (source-read)
- Commit(kGroup): append TXN_COMMIT, ++pending_group_commits_ (src/wal/manager.cpp:629-666). No sync here.
- Drain: post-task hook each reactor iteration; DrainOnce (manager.cpp:736-836): pending>0 and attached (cores 1-7) -> RequestSyncNow (806);
  core 0 owner with wake registry -> RequestSyncNow too unless inline_while_fast_ (one-core only) (807-808).
- RequestSyncNowMaybeTried (manager.cpp:271-300): stream_->Flush() (pwrite of whole staged ring, all cores' bytes) then writer_->RequestSync(flushed_lsn).
- WalWriter::Pass (src/wal/writer.cpp:99-175): waits on work_; target = requested_ at pass start (119); sync_(target) (146) ; publish durable_=target (154-159); done_.notify_all; KickDurableWaiters (172).
  ONE sync in flight; no gather delay; snapshot rule: publishes only target read before the fdatasync.
- SyncDevice (src/wal/stream.cpp:117-157): sync_mutex_ gate, device_->SyncTimed; NoteSync(publishing, called, now) -> span's sync begin = `called` (BEFORE the gate wait).
- FileLogDevice::WriteAt = buffered pwrite (file_log_device.cpp:651-685), no O_DIRECT/O_DSYNC; SyncTimed = fdatasync on each segment written since last sync (729-817).
- Roll: under stream latch: seal flush + SyncDevice + CreateSegment (stream.cpp:165-181, 326-335).

## Measured (collect.json end-start, rollup core=None) rep1 / rep2 / rep3 / set-aside
- commits booked 1,774,019 / 1,794,793 / 1,748,327 / 1,527,384
- w3 mean us 1774.6 / 1675.7 / 1849.2 / 2511.2 ; w4 965.0 / 932.8 / 1031.1 / 1396.5 ; w5 121.9/123.7/119.1/125.1 ; w1 14.4/14.2/13.9/12.1 ; w2 2.4/2.4/3.1/24.3
- device_sync (instance-wide, one row): count 1,522,497 / 1,556,247 / 1,488,031 / 1,113,200 ; mean us 317.3 / 305.4 / 329.7 / 473.6 ; total s 483.1/475.3/490.6/527.2
- device_sync_beside_data: 54,484 (1819 us) / 55,789 (1661) / 51,195 (1998) / 40,780 (2792); total s 99.1/92.7/102.3/113.8
- data_sync: 14,071 (6.78 ms) / 14,941 (5.92) / 13,495 (7.33) / 11,005 (9.84)
- syncs_waited 1/2/3: rep1 477,059 / 1,246,546 / 50,106 (27%/70%/3%)
- commits per device sync: 1.165 / 1.153 / 1.175 / 1.372
- OS disk rep1: writes 4,751,528; write_ms 15,528,903 (3.27 ms/write); io_ms 475,991 (79.3% busy); weighted 15.9M ms -> avg queue 26.5

## Findings round 2 (scripts in scratchpad/commit/*.py)
- [measured] per-second tps (driver.json series.tps_1s) rep1: mean 3150, p10 1208, p50 3162, p90 4937, max 5735; autocorr peaks lag 15-20 (0.5), 35 (0.66), 50 (0.66): period ~17.5 s.
- [measured] seconds by class, 3 kept reps: fast (>=4000 tps) 30.8% of time, mean 4764 tps, 46.6% of tx; mid 35.1% (3186); slow (<2500) 34.1% (1649 tps, 17.9% of tx). All-fast would be x1.51.
- [measured] roll lines as samples of the sync gate (892 rolls in 3 reps): gate wait mean 2.43 ms; P(>4ms)=17%, P(>8ms)=12.4%; in fast seconds mean 642 us (P>8ms 1%), slow seconds mean 8.8 ms (P>4ms 52%).
  roll's own seal sync p50 69-113 us (lone-syncer-like); waited sync p50 223 us.
  share of gate-wait sum by length: <8ms ~28%, 8-16 ms 38-47%, >=16 ms ~25-35%.
- [measured] checkpoints (engine.log run lines): 120 per window, wall sum 112.8 s (18.8%), 39 short (mean 345 ms, 437 MB/s) vs 81 long (mean 1226 ms, 119 MB/s); log_park sum 67.5 s, data_park 12.5 s.
  regression tps = 3604 - 2416 * ck_fraction. Inside a checkpoint window: 14.9% of rolls, 51.3% of gate-wait sum, mean gate wait 8.4 ms vs 1.4 ms outside.
- [source-read] checkpoint step: 64 pages written by data-sync writer thread, then target_.RequestSync() each step (src/wal/checkpointer.cpp:633-656); data file sync is fsync (src/storage/file_page_device.cpp:291), buffered writes (no O_DIRECT). data_sync 14,071 in window = 117 per run, mean 6.78 ms, 95 s total.
- [measured] device bytes rep1: 66.7 GB (111 MB/s) = log 20.0 GB + body zero-fill 298*64MiB=20.0 GB + checkpoint 2.337M pages*8KiB=19.1 GB + ~7.5 GB other. 35.1 KB device write per commit. images: pool_fetch_images 2.00M, 7.83 GB.
- [measured] 4-rep comparison (elastic.py): device sync mean 317/305/330 -> 474 us (+49%), commit wait 2.88/2.75/3.02 -> 4.07 ms (+41%), w34/sync-mean ratio 8.6/8.5/8.7/8.3 (constant), cycle 5.23 -> 6.12 ms (+0.89), commit wait/term +1.18 ms, lock wait/term -0.22 ms. NOPM -14.6%.
  warehouse lock wait per Payment did NOT rise (2.52 -> 2.15 ms; us/wait 552 -> 538): the hot row lock is not held across the durability wait.
- Prior: KG-498 (two syncs), KG-506 (body build, GE-S3 arm -57..-81% spans; GF nothing built; WAL-AB-001 pool behind KDS_WAL_SEGMENT_POOL off; WAL-AB-004 line ended by operator Q1(c)), KG-507 (10 ms mode), KG-508 (own device not measured; log-alone arm -35% at 8 cores), KG-511 (flush wait-out spin), WAL-AD-001 (30 s interval -83..85% image bytes; Q4 keep 5000 by CLA under auto gate).

## Round 3 - Q4 PostgreSQL (PGS-0004 r1), final
- [measured] case.json rep1: NOPM 95,970; NewOrder p50 1.057 / p90 1.94 / mean 1.58 ms; Payment p50 4.82, mean 8.57 ms.
- [measured] WAL syncs 1,801,801 in 600 s, sync_ms 406,462 -> 225.6 us a sync; write commits 1,960,495 -> 1.09 commits a sync.
- [measured] sampled waits: IO:WalSync 403.7 s + LWLock:WALWrite 475.0 s = 878.7 s -> 448 us a write commit (2.0x its mean sync; KDS 8.6x).
- [measured] checkpoints: 35 in window, all by WAL volume (max_wal_size 1 GB), gap mean 18.2 s, write phase mean 16.1 s (596 of 600 s inside one), 1,303 fsyncs, sync 5.1 s total; "33 recycled, 0 added" segments.
- [measured] device: 51.0 GB, 0.53 ms/write, avg queue 4.3, util 66 % (KDS 66.7 GB, 3.27 ms, 26.5, 79 %). WAL 8.8 KB/tx.
- [measured] PG tps_1s is also two-state (deciles 475..2684 | 3838..5139), autocorrelation period 30-35 s, flat against checkpoint age -> a slow state exists under PG too; cause not determined.
- [source-read] KDS releases locks before the durability park: src/txn/manager.cpp:362 (Release in FinishCommitBody), park at src/server/command_dispatcher.cpp:1397.
- Reading: the protocol is not the gap (both ~1.1-1.2 commits a sync); the sync-length distribution is. Levers = checkpoint shape (paced, one data sync), cadence, no body zero-fill, log direct write-through.

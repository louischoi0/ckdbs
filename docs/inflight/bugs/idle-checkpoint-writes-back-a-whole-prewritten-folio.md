# An idle checkpoint's 40-byte log append writes back a whole 1 MiB page-cache folio

**The wrong behaviour.** On an idle instance the cadence checkpoint runs every
5 s, writes nothing but its own begin and end records (40 B each, 80 B of
LSN), syncs the log after each, and republishes the anchor (one 8 KiB
`pwrite` at offset 0 of the data file, then `fsync`). That is about 8.3 KB
handed to the kernel per run. The kernel charges the process **2,105,344 B
per run** (1 MiB x 2 + 8 KiB), because each 40 B buffered `pwrite` lands in a
page-cache folio of 1 MiB and the `fdatasync` that follows writes the whole
dirty folio back.

The folio size comes from `Prewrite` (`src/wal/file_log_device.cpp`), which
zero-fills a new segment in `kChunk = 1 << 20` byte `pwrite`s. The page cache
keeps the segment body in folios of the write size that built it, so every
later small append into that region dirties - and syncs - 1 MiB. The
comment beside `kChunk` ("small enough not to be a resident buffer anyone
notices") is true of the user buffer and does not cover this.

The engine's own write volume is not the cause: the LSN advances 80 B per
idle run, segments roll at the rate of real records, and the data file does
not grow. The cost is device write volume (SSD endurance), not space.

**Verified** on two deployed servers, read from the outside (no engine code
was changed or built for this report), 2026-12-08 05:20-06:00 UTC, host
kernel `7.3.8-300.fc45.x86_64`, xfs on NVMe:

| Instance | Build | `write_bytes` | Engine work over the same hour |
|---|---|---|---|
| firestrike's instance (`cores = 1`, 1 writer, a tick every 30 s) | `v3.4.17-0-gfba5529f` | 532 KB/s (about 1.9 GB/h) | 720 checkpoint runs, about 750 pages, about 5.6 MB of log |
| milestone-runner store (`durability = group`) | `v3.5.2-0-g4af2dd09c` | 421 KB/s (about 1.5 GB/h) | 720 runs, 707 of them with 80 B of log only; 149 pages; 10.3 MB of log |

- `write_bytes` was sampled once a second: it rises by exactly 2,105,344 B at
  each checkpoint and by nothing between them.
- `strace -f` over 11 s and 36 s: per run, two 40 B `pwrite`s to the live
  segment each followed by `fdatasync`, one 8 KiB `pwrite` at offset 0 of the
  data file with `fsync`, and two `kdb.log` lines. No other write call.
  All of it is charged to the reactor thread.
- The files are opened `O_RDWR | O_CLOEXEC` (no `O_DIRECT`).
- `kdb.log` of the v3.4.17 instance shows the run count, pages and log growth
  steady from 2026-11-27 to 2026-12-08: the engine's behaviour did not change.
  The write volume rose at a reboot onto kernel 7.3.8 (from 7.3.6) at
  2026-12-08 04:57 UTC. That 7.3.6 did not show it is **inferred**, not
  measured: the device's whole-host average over a quiet 6 h window on 7.3.6
  (2026-12-06 18:00-24:00 UTC) was 571 KB/s, below the two instances' sum now.
- The same `Prewrite` is unchanged on `origin/main` at `88fb59d9d`
  (`v3.6.24`), read, not run. It entered at `c44074678` (2026-08-07), so
  every tag from `v1.0.0` carries it.

**Smallest reproduction** (no engine needed; Python on the same xfs, kernel
7.3.8). Build a 64 MiB file with `write`s of size C, `fsync` it, then time
`write_bytes` across a 40 B `pwrite` at offset 29 MiB followed by
`fdatasync`, four times:

| C (build write size) | `write_bytes` per 40 B `pwrite` + `fdatasync` |
|---|---|
| 4 KiB | 4,096 |
| 64 KiB | 65,536 |
| 2 MiB | 2,097,152 |

A file prewritten, then dropped from the cache (`POSIX_FADV_DONTNEED`) and
read back sequentially gave 4,096: reads did not rebuild large folios here.
A copy made by `cp` on xfs (a reflink) gave 4,096 and is not a reproduction.

**What it costs.** No answer and no durability: every byte written is one
the engine asked to make durable. The cost is device write volume - about
36-46 GB a day per idle instance by `write_bytes` - which scales with the
checkpoint count, not with the data. `write_bytes` counts bytes dirtied; how
much of it reached the device was **not isolated** (the host's other writers
were not separable without per-cgroup I/O accounting, which is off for the
user slice). A block-layer trace of one instance would settle it.

**Fix: known in outline, unscheduled, no work order.** Candidates, none
decided:

1. After `Prewrite`'s `fsync`, `posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED)`
   so the zeroed body leaves the cache and appends rebuild it in small
   folios. Costs a read of each 4 KiB page on its first append - KG-514's
   cost (`known-gaps.md`), which the segment pool already pays where it
   hands over a body out of the cache.
2. Prewrite in 4 KiB `pwrite`s (16,384 calls a segment instead of 64).
   Keeps the extent conversion off the commit path, as the comment above
   `Prewrite` requires; whether the kernel still forms large folios from
   adjacent small writes was not tested.
3. Skip an idle cadence run: no dirty page and nothing appended since the
   last anchor means no begin/end records, no syncs and no anchor write.
   Removes the cost on idle instances only; a loaded instance still pays
   1 MiB per small sync (inferred from the mechanism, not measured).

An operator-side mitigation that needs no build: `POSIX_FADV_DONTNEED` on
the live segment and on a prewritten `*.log.tmp` from another process.
Not applied on either instance as of this report.

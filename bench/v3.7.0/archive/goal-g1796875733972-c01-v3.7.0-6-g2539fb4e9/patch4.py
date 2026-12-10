import sys
def sub(path, old, new):
    s=open(path).read()
    if s.count(old)!=1: sys.exit(f"BAD in {path}: {old[:60]!r} x{s.count(old)}")
    open(path,'w').write(s.replace(old,new))
sub('docs/spec/wal.md','''## 7. (reserved)
''','''### 6a. The direct log write (`wal_log_write`)

`wal_log_write` is `buffered` (the default) or `direct`; it changes how log bytes reach the device and nothing else - no record, answer, LSN or durability point differs (`wal/file_log_device.hpp`, `SetDirectWrite`).

- **`buffered`**: a flush is a `pwrite` into the page cache and a sync is an `fdatasync` of each segment written since its last sync. The sync's cache flush waits for everything the drive holds unwritten, the data file's writes included.
- **`direct`**: a flush copies its bytes into the segment's **staged run** in memory and writes nothing. A sync writes the run's whole 4 KiB blocks through a second descriptor opened `O_DIRECT | O_DSYNC` and returns once the write is durable; into a body whose extents are all written (§4.1: built or pooled) the kernel sends one forced-unit-access write and no cache flush. **One path writes a segment's file**: no buffered write and direct write meet on a block.
  1. A byte is durable only when a sync covering it returned OK, as before; the durable LSN is published by the same code.
  2. The run keeps its last, partial block, so every sync rewrites the frontier's block whole, as the page cache did; past the run's end that block is written as zeroes, which is the end of the log to a scan (§4.2).
  3. A write that does not touch the run (a segment's first, the open's torn marker and scrub) first writes the run out, then starts a run whose edge blocks are read from the file, so what it does not cover stays.
  4. A read through the device writes the staged run out first: `ReadAt` sees every byte a `WriteAt` returned OK for.
  5. A failed write fails its sync and every later sync of that segment; the stream fail-stops as for a failed `fdatasync` (§6 step 5).
  6. A filesystem that refuses the direct descriptor or its write gets the staged bytes by `pwrite` + `fdatasync` at the sync. `SHOW META` counts both: `wal_direct_writes`, `wal_direct_write_bytes`, `wal_direct_fallbacks`.
  7. A taken pool body is not read whole before it is offered (§4.1): no log write goes through the page cache.
- **What `direct` gives up**: bytes flushed and not yet synced are in the process's memory, not the page cache, so a killed process loses them where `buffered` lost them only with the machine. No answered commit is among them; a `relaxed` commit inside its loss window is. A clean close writes them out.
- **What it does not decide**: the data file's syncs still flush the drive's cache (`checkpoint_backlog`, §11), and a cache flush in flight delays a forced write behind it.

## 7. (reserved)
''')
sub('manual/server/server.md','''| `wal_sync_gap_us` | `800` |''','''| `wal_log_write` | `buffered` | How log bytes reach the device. `buffered` writes them through the page cache and makes them durable by `fdatasync`, whose cache flush also waits for the data file's writes the drive holds. `direct` keeps flushed bytes in memory and has each log sync write them as whole 4 KiB blocks with `O_DIRECT | O_DSYNC` - on a drive that honours forced-unit-access writes, one write and no cache flush. Durability and every answer are the same. With `direct`, bytes flushed and not yet synced are lost by a killed process (no answered commit is among them; a `relaxed` commit inside its loss window is), and a filesystem without direct I/O is written by `pwrite` + `fdatasync` at the sync (`wal_direct_fallbacks` in `SHOW META`). `buffered` or `direct`. |
| `wal_sync_gap_us` | `800` |''')
sub('kds.conf.sample','''wal_sync_gap_us = 800
''','''wal_sync_gap_us = 800

# How log bytes reach the device (docs/spec/wal.md section 6a). `buffered`
# writes them through the page cache and syncs by fdatasync, whose cache
# flush also waits for the data file's writes the drive holds. `direct`
# keeps flushed bytes in memory and has each log sync write them as whole
# 4 KiB blocks with O_DIRECT | O_DSYNC: on a drive that honours forced
# writes, one write and no cache flush. Durability is the same; with
# `direct` a killed process loses the bytes no sync covered (never an
# answered commit).
wal_log_write = buffered
''')
sub('include/kds/wal/file_log_device.hpp','''// O_DIRECT is not enabled, as for FilePageDevice: it is bound up with the
// open I/O backend decision (wal.md section 2) and would impose alignment
// requirements on the ring buffer that nothing satisfies.''','''// O_DIRECT is not enabled by default, as for FilePageDevice: it is bound up
// with the open I/O backend decision (wal.md section 2). `SetDirectWrite`
// (the setting `wal_log_write = direct`) writes the log direct from a staged
// run of its own, so the ring's buffers need no alignment.''')
print('ok')

# GF-S1: the pass and its reading rules, written before any cell ran

Written on `wf-gf` at `8a5b2fb88` (`v3.6.2-33-g8a5b2fb88`), after the two builds and the smoke
start and before `s1_run.sh` was launched. CLA's, `[design]`.

## Binaries

- **A**: `bin-a`, `kds_server` at `8a5b2fb88` (the stage's base; its build inputs do not differ
  from `a20f3c1cc`), GC's recipe (Release, frame pointers).
- **S**: `bin-s`, the spike branch `gf-s1-spikes` at `36c60e45c` (`spikes.diff` against A; never
  merged, GF-R9): GE-S3's arm (`arm.diff`), the "-w" switch and P, each off unless its
  environment variable is set. `arm` = S with `KDS_GE_BODY_POOL_DIR`; `aw` = S with
  `KDS_GF_NO_INLINE_SYNC`; `armw` = S with both; `p` = S with `KDS_GF_PACE=datasync`.
- **P's form is `fdatasync` after each 1 MiB**; the `sync_file_range` form is built into S and
  is cut from the pass (one P cell a shape is what the minutes hold). Basis for the choice: in
  GE-S2's `syncbench` the `fdatasync` form left the closing `fsync` nothing to write (188 µs
  against 5.6 ms) and bounds what any cache flush finds behind it at one chunk.

## The pass (one, in this order; 22 cells of about 56 s; a time gate cuts from the end)

| group | cells, in order |
|---|---|
| c1 (1 core, `group`) | `c1-a1` A, `c1-arm`, `c1-aw`, `c1-armw`, `c1-a2` A, `c1-p` |
| c4 (4 cores, `group`) | `c4-a1` A, `c4-arm`, `c4-p`, `c4-a2` A |
| c8 (8 cores, `group`) | `c8-a1` A, `c8-arm`, `c8-p`, `c8-a2` A |
| c4s (4 cores, `strict`) | `c4s-a1` A, `c4s-arm`, `c4s-a2` A, `c4s-p` |
| c4r (4 cores, `relaxed`) | `c4r-a1` A, `c4r-arm`, `c4r-a2` A, `c4r-p` |

Every cell is run once and is its own last run: each collects its waits through ASH
(`ash_interval_ms = 100`, in every cell alike).

## Reading rules

"The two spans" are `w3_sync_wait` + `w4_sync` a commit. **A cell's A/A spread** is
(max - min) / min over its two A runs of this pass, for the figure named. Two runs give a weak
spread; GE-S3's and GE-S2's runs of the same shape are quoted beside it and counted in nothing
(another binary, another pass).

- **H1** (one core). The arm's fall is 1 - rate(`c1-arm`) / min(rate A).
  - **Refuted** if rate(`c1-armw`) < min(rate A) × (1 - spread): the order's rule.
  - **Standing** if rate(`c1-arm`) < min(rate A) × (1 - spread) and rate(`c1-armw`) is not.
  - **Not determined** if the arm's fall does not appear (rate(`c1-arm`) is not under
    min(rate A) by more than the spread): there is no fall to explain in this pass.
  - `c1-aw` against A says what the writer's sync costs or gives with the bodies still built;
    a cell whose `contention_syncs_inline` is not 0 under "-w" is void.
- **H2** (`strict`, `relaxed`, 4 cores). **Refuted** if the arm's rate or its commit p99 lies
  outside [min A × (1 - spread), max A × (1 + spread)] of that cell's two A runs, for either
  durability; **standing** if neither does in both cells; a cell cut is not determined.
- **H3** (P against the arm). Fall(X) = 1 - spans(X) / mean(spans A) in the group. **Refuted**
  if fall(P) >= fall(arm) / 2 at `c4` and at `c8`; **standing** if fall(P) < fall(arm) / 2 at
  both; otherwise not determined. A fall of the arm's that is itself inside the A/A spread of
  the spans makes its cell not determined.
- **GF-Q1's bar**, read and not marked: the spans fall by a third at 4 and 8 cores beyond the
  spread; no `strict` or `relaxed` cell moved (H2's test, for the form read); the one-core rate
  not under min(rate A) by more than the spread.
- **GF-Q4**: the steps of `wal_segments_removed` between 1 Hz samples in the window, a cell.
- A cell with failed transactions other than scenario 5's own conflicts, a failed check, a
  server that did not return alive, or (for `arm`, `armw`) a body built in its window is named
  and read apart.

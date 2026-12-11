# instructions/v3.7.0 - the v3.7 series' operator input

The orders and marks of the v3.7 series, the tag `v3.7.0` and the commits after it, placed by
`instructions/README.md`'s rules. Opened 2026-12-11 by the commit that wrote WAL-AF-004.

| document | what it is |
|---|---|
| `workorder-wal-af-004-the-steps-share-of-the-spread.md` | **WAL-AF-004 - a run's steps held to four fifths of the spread, not half: the snapshot's pages at a lower rate beside the log.** **WRITTEN 2026-12-11, not opened** (`raft-marks-2026-12-11.md` §1), on `wal-af-004-steps-share-of-the-spread` from `caaa47202`, documents only. Follows WAL-AF-001, whose S3 gave the steps half of the spread when the publish wrote every dirty page and whose S4 cut the publish without moving the half. At the perf archive's C01 (`2f1d00d`, `DBC01-KDS-v3.7.0-AA`) a run's snapshot is the stock table almost whole, its steps do not hold their line and commits inside a run are booked at about a quarter of the rate outside. The order moves the steps' share to 80 (the operator's value) and reads C01 and C02; C02 is not to be harmed. Every item unmarked |
| `raft-marks-2026-12-11.md` | The operator's words of 2026-12-11: **WAL-AF-004 written and pushed to `dev`** (§1) - the steps' share of the spread at 80, C02 not to be harmed; the branch and the directory are CLA's readings |

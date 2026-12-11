# Raft marks - 2026-12-12

The operator's words of 2026-12-12 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. WAL-AH-001 written

| | |
|---|---|
| **Words** | In a claude.ai session, given in Korean and rendered here. The operator asked how `max_wal_size` is set for KDS (08:44 KST); CLA answered that no such setting exists and a cadence run is asked for by the clock alone, the idle test being the one place the log's volume is read, against a segment. The operator asked how PostgreSQL manages its period (08:45) and whether it checks a threshold on one segment (08:46); CLA answered that it counts the segments since the last checkpoint against a number derived from `max_wal_size`. At 08:49 (KST): *"Then let KDS set a max wal size too, and let the checkpoint threshold be set as n % of this accumulated amount. Not the segment. Keep the default at 1 GB. And the period and the threshold must look at this wal size, not at a single segment's size. Write this milestone."* |
| **Mark** | `[operator]` **A milestone for `max_wal_size` is written.** The order is `WAL-AH-001` (`workorder-wal-ah-001-max-wal-size.md`): the id, its hypotheses, rules, items and stages are CLA's, and every item is unmarked. **The setting, its default of 1 GB, a threshold stated as a percent of the size, and that neither the period nor a threshold is read against a segment are the operator's** |
| **CLA's reading** | `[design]` (i) "The period ... must look at this wal size" is read as: a run is asked for when the log accumulated reaches the threshold, the clock's period kept as the other condition (Q3 (a)); (ii) "the threshold" beside it is read as the idle test's `checkpoint_skip_log_percent`, restated against the size (Q5); (iii) no value was given for n: Q4 proposes 50, provisional; (iv) new letters `AH` at `001`, a new piece of work by `docs/rules/rule-document-ids.md` rule 3, filed in `v3.7.0/` by `instructions/README.md` rule 5. All four are the operator's to change |
| **Does not settle** | whether the order is opened (Q0); the unit (Q1); what "accumulated" is measured from, the newest or the oldest mark (Q2); n and the idle percent (Q4, Q5); the line of a run asked for by volume (Q6); where the amount is read (Q8); the method and the budget (Q10); a push, a tag or a version |
| **Not done** | nothing built, run or measured; the suite not executed; no review. The order's `[computed]` figures came from a script that was not kept |
| **Recorded at** | this file; the order; `index.md`; `milestones.md` |

## 2. WAL-AH-001: the default 4 GB and the percent 25; pushed to `dev`

| | |
|---|---|
| **Words** | In the same session, after CLA reported the order as written and named its unmarked items (the size's default 1 GB by §1, n proposed at 50). At 08:54 (KST): *"Keep the default at 4 GB and set 25 %. Push to dev."* |
| **Mark** | `[operator]` **`max_wal_size` defaults to 4 GB and the checkpoint threshold to 25 % of it** (1 GiB of log): WAL-AH-001-Q4 is marked, and §1's default of 1 GB is superseded. **The order is pushed to `dev`** |
| **CLA's reading** | `[design]` The 25 is read as the checkpoint threshold's percent (Q4), not the idle test's (Q5). The order's §1.3 and Q5 are restated for the new size: 20 % of 4 GiB is 819.2 MiB, above a period's log at the archive's C01 and C02, so Q5's proposal moved to a percent of the threshold's bytes |
| **Does not settle** | Q0, Q1, Q2, Q3, Q5 to Q10; the setting's name for the percent; a push to `main`, a tag or a version |
| **Not done** | nothing built, run or measured; the suite not executed (documents only); no review |
| **Recorded at** | this file; the order (Status, §0, §1.3, §3 R8, §4, §6, §8); `index.md`; `milestones.md` |

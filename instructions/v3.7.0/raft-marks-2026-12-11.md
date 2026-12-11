# Raft marks - 2026-12-11

The operator's words of 2026-12-11 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. WAL-AF-004 written and pushed to `dev`

| | |
|---|---|
| **Words** | In a claude.ai session, given in Korean and rendered here. On 2026-12-10 the operator had asked why ckdbs is far behind PostgreSQL at the perf archive's C01 and said: *"C01's performance has to be improved without harming C02's."* CLA read the archive's C01 and C02 cases (`louischoi0/df-perf-archive` at `2f1d00d`) and reported that a cadence run's page writes hold commits to about a quarter of their rate at C01. At 08:58 (KST) on 2026-12-11 the operator asked: *"Why does KDS halve the spread for the write section? What does the other half do?"* CLA answered from WAL-AF-001-Q5 and the code that the half was set when the publish wrote every dirty page, and named a larger share for the steps as a candidate. At 09:00 (KST): *"Write a milestone for the plan that puts the write section's share at 80 of the spread, then push."* |
| **Mark** | `[operator]` **A milestone for the steps' share of the spread at 80 is written and pushed.** The order is `WAL-AF-004` (`workorder-wal-af-004-the-steps-share-of-the-spread.md`), a follow-up to WAL-AF-001: the id, its hypotheses, rules, items and stages are CLA's, and every item is unmarked. **The value 80 is the operator's** (Q2 (a)); **that C02 is not to be harmed is the operator's** (H2's bar is CLA's) |
| **CLA's reading** | `[design]` (i) "Push" names no branch: pushed to `dev`, which `docs/rules/rule-dev-branch.md` rule 2 leaves free; `main` is untouched. (ii) The order is filed in `v3.7.0/`, a directory this commit opens, by `instructions/README.md` rule 5 (a new order is written in the current series' directory; the highest tag is `v3.7.0`). Both are the operator's to change |
| **Does not settle** | whether the order is opened (Q0); a constant or a setting (Q1); the base arm, the method and the budget of its measurements (Q3, Q4); a push to `main`, a tag or a version |
| **Not done** | nothing built, run or measured; the suite not executed; no review. The order's `[computed]` figures came from a script that was not kept |
| **Recorded at** | this file; the order; `index.md`; `instructions/README.md`; `milestones.md` |

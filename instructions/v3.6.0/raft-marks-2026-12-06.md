# Raft marks - 2026-12-06

The operator's words of 2026-12-06 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. TXN-AB-001 amended to the current tree and pushed to `dev`; not opened

| | |
|---|---|
| **Words** | In a claude.ai session, at 14:45 (KST), 05:45 UTC, after CLA's report of SCHED-AA-001's close, CLA's proposal of what to take up next (TXN-AA-003's close, SCHED-AA-002, TXN-AB-001) and, on the operator's ask, CLA's explanation of HOT-1 from TXN-AB-001's order: *"Fix the work order that is up now to fit the current version, then push it"* (given in Korean, rendered here) |
| **Mark** | **TXN-AB-001's order is amended to the tree as it stands and pushed to `dev`** `[operator]`. It is not opened: the words ask for the order to be brought up to date, not for a run, and no item of it is marked |
| **CLA's reading and what CLA did** | `[design]` "The work order" is read as TXN-AB-001's, the order the operator's preceding question was about; "the current version" as `origin/dev` at `2a03a6851` (`v3.6.17-14-g2a03a6851`, equal to `origin/main`). Every code and spec citation re-read there and its line restated; one citation corrected (C2's reset, `++run->next`); SCHED-AA-001-S4's `call_yields_to_durable_commit` written in as §0a, R8 (off in every arm this order compares), a line of S0's census and a line of §6. Documents only; nothing built, run or measured; no `critics-developer` review and no suite |
| **Does not settle** | whether the order is opened and how far (TXN-AB-001-Q0); the head claim (Q1, the operator's own mark only); which side of HOT-6 is restated (Q2); the statements a head claim covers (Q3); the close's method (Q4). If another order was meant, this section and the amendment are the operator's to strike |
| **Recorded at** | this file; `workorder-txn-ab-001-call-claims-its-keyed-rows-at-its-head.md` (status, §0a, R8, §8 "Amended"); `index.md`; `milestones.md` |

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

## 2. The six settings built on 2026-12-05 and 2026-12-06 default on; pushed to `dev` with the suite not run

| | |
|---|---|
| **Words** | In the same claude.ai session, at 18:33 (KST), 09:33 UTC, after CLA's report of the last 24 hours and CLA's answer to why the emptied-leaf settings default off: *"Make every newly added item on by default"* (given in Korean, rendered here). Asked by CLA which settings, what the two numeric keys take and how it lands, the operator chose: all six; CLA proposes the two values; push to `dev` without the suite |
| **Mark** | `[operator]` **`pass_emptied_leaves` on, `unlink_emptied_leaves` on, `call_yields_to_durable_commit` on, `lock_wake` `first`, `latch_spin_us` 20, `reclaim_skip_ids` 64** are the defaults. This replaces BTREE-AB-001-R4, SCHED-AA-001-Q4 and SCHED-AA-002-Q4 (a) (the key off), TXN-AA-001-R1 and its Q5, and TXN-AA-003-Q1 (a)'s default of 0 |
| **CLA's values** | `[design]` 20 us is TXN-AA-001 §8a M1's first bound; 64 is the top of TXN-AA-003's estimated 16 to 64 (its H1's refuter is read at G = 64). Neither is measured |
| **What CLA did and did not do** | On `defaults-on` from `801dae785` (`v3.6.17-29-g801dae785`): `Expeditor::Config`'s six initializers, the three cells of `tests/config_file_test.cpp` that pinned the earlier ones, `kds.conf.sample`, `manual/server/server.md`, `CLAUDE.md`'s cross-core row, `heap-and-tuple.md` §4.1e, `protocol.md` §10, `sched.md` §3, `template.md` §4, `txn.md` §4.1 and §5, `rules.md` §3, KG-532. **Not built, not compiled, the suite not executed, no `critics-developer` review, no measurement**; the push hook skipped on the operator's choice |
| **Does not settle** | the orders' closes as recorded (their stage logs are history and are not rewritten); the cells that pin the earlier defaults through a default `Config`, unread; KG-529 to KG-531 under the default wake; BTREE-AB-001-Q5 (a'), still flagged; any C02 reading of the six together |
| **Recorded at** | this file; `docs/inflight/known-gaps.md` KG-532; `index.md` |

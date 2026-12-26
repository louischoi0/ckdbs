# Raft marks - 2026-12-26

The operator's words of 2026-12-26 (KST), recorded in English. Sections are
appended as words arrive.

## 1. HA-AA-001 written: a milestone on availability

| | |
|---|---|
| **Words** | In a claude.ai session, given in Korean and rendered here. The operator asked what the engine lacks, in a production OLTP environment, beside Oracle and PostgreSQL. CLA answered from `README.md`, the manuals, `known-gaps.md` and `docs/inflight/bugs/` at `b5fa2b3e`, by reading only, and put first that there is no standby, replication or failover (KG-142). Then: *"Write a milestone on availability."* |
| **Mark** | `[operator]` A work order on availability is written. Nothing else is marked: no item of the order, no opening, no push |
| **CLA's reading** | `[design]` (i) "availability" is read as a second copy of the instance that can take over, and its first order as the least such thing: a warm standby replaying the archived log, promoted by the operator (`workorder-ha-aa-001-a-warm-standby.md`); (ii) a new category `HA`, letters `AA` (`docs/rules/rule-document-ids.md` §4); (iii) the standby arm of EJ, written 2026-11-28 and never opened, moves to this order and EJ keeps the feed (HA-AA-001-Q1); (iv) a single instance's own availability - mount refusals, recovery's open defects - is left outside (HA-AA-001-Q9); (v) one order is written and its successors only named (HA-AA-001-Q8). Each is the operator's to change |
| **Does not settle** | HA-AA-001-Q0 to Q9; whether the order is opened; a push to `dev`; which successor is written next |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; the perf archive not read (the session reached its index page only) |
| **Recorded at** | this file; the order; `instructions/milestones.md`; `index.md`; `docs/rules/rule-document-ids.md` §4; EJ's status header |

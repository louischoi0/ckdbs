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

## 2. TYPE-AA-001 and TYPE-AB-001 written: column types extended, both readings

| | |
|---|---|
| **Words** | In the same claude.ai session, given in Korean and rendered here: *"Write a milestone on extending column types."* CLA asked two questions on a card. Which is meant - types that cannot be declared today, a declared column's type changed, or both as separate milestones: the operator chose **both, each a milestone**. Which types, of four offered: the operator chose **all four** - `float64`; `uuid`; `interval` and timestamp arithmetic; `bytea` and a value past 8 KB |
| **Mark** | `[operator]` Two work orders are written, one a reading. **`float64` is in scope**, which reverses TY1's "`FLOAT64` is out" (`docs/spec/types.md:14`) as scope; the card told the operator that it is a refused type whose inclusion reverses a decision. Nothing else is marked: no item of either order, no opening, no push |
| **CLA's reading** | `[design]` (i) a new category `TYPE` holds both orders, `AA` and `AB` (`docs/rules/rule-document-ids.md` §4); (ii) the operator's choice of `float64` settles that the type is added and settles none of its behaviour - non-finite values, `SUM`, the spelling (TYPE-AA-001-Q2 to Q5); (iii) the four types are one order of seven stages, each type landing alone; (iv) a column's type changed is read as the changes that move no row - a catalog-only change and a conversion through a spare slot - and a relation rewrite is left refused (TYPE-AB-001-Q10); (v) the two orders do not wait for each other. Each is the operator's to change |
| **Does not settle** | TYPE-AA-001-Q0 to Q13; TYPE-AB-001-Q0 to Q10, among them which code refuses a row-rewriting change, on which `alter.md`, `rule-fixed-length-tuple.md` V5 and the manual disagree (TYPE-AB-001-Q7); a push to `dev` |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; `types.md` and `alter.md` not amended - TY1 still reads "`FLOAT64` is out" until TYPE-AA-001 lands a stage |
| **Recorded at** | this file; the two orders; `instructions/milestones.md`; `index.md`; `docs/rules/rule-document-ids.md` §4 |

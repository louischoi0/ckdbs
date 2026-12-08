# Raft marks - 2026-12-09

The operator's words of 2026-12-09 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. TMPL-AA-001 opened, and its items adopted on the operator's standing go-ahead

| | |
|---|---|
| **Words** | In a Claude Code session, at 21:38 (KST) on 2026-12-08, 12:38 UTC: the operator invoked `/go-ahead-achieving-milestone TMPL-AA-001 at 2am kst`, whose standing word is *"go ahead until achieving milestone, I will follow CLA proposal if decision needed, keep going in this session."* The session scheduled the start for 02:00 (KST) on 2026-12-09, and the work began at 02:01 (KST) |
| **Mark** | `[operator]` **TMPL-AA-001 is opened**: the invocation names it. Every item below is **adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone)**, CLA's proposal, not the operator's own per-item mark |
| **Adopted** | **Q0 (a), then on**: S0 first, as proposed; the proposal's reason - Q1 to Q4 are grammar and each the operator's - is met by the standing word, under which Q1 to Q4 are adopted at S0's end, so the order runs through the close. **Q1 (a)** the native grammar's `ORDER BY <tuple key> [ASC] LIMIT <n> FOR UPDATE` over a btree's key window, `LIMIT 1` a carrying source (`tmpl-aa-001-s0-census.md` §3.1). **Q2 (a)** optional carriage, `INTO ... OPTIONAL` (census §3.2). **Q3 (a) with its operands integers** (census §3.3): integer arithmetic over literals, holes and names, folded to a literal before any reader - the decimal and date arithmetic of a `SET` value is not taken up, nothing in Delivery needing it; recorded as a narrowing of (a), not another option. **Q4 (a)** `UPDATE ... RETURNING SUM(<integer column>) INTO` (census §3.4). **Q5 (a)** the body written ten times (census §3.5). **Q6 (a)** and **Q7 (b)** as proposed, Q6's method asked at the close as the order says, under this word CLA's proposal at that point |
| **`[quiet-wrong]` rules** | R1 and R2 are the order's rules, not items, and stand as written; the census's forms are designed under them (§3.2 for R2, §3.4 for R1) |
| **Does not settle** | a push to `main`, a tag or a version; the perf archive's tree (R6); whether mode `mixed` takes Delivery as a `CALL` (Q7 (b) leaves it unchanged) |
| **Recorded at** | this file; the order's header, items table and stage log; `tmpl-aa-001-s0-census.md`; `index.md`; `milestones.md` |

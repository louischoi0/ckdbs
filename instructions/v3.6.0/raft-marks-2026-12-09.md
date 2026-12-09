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

## 2. TMPL-AA-001's close: Q6's method, adopted on the same word

| | |
|---|---|
| **Words** | None new: the standing word of §1 |
| **Mark** | **Q6's method is CLA's proposal, adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone)**, not the operator's own mark, as PLAN-AA-001's `DEV-ASIS` was (`raft-marks-2026-12-08.md`) |
| **Adopted** | **The close's overhead A/B under `DEV-TMPFS`**: `61a0993ec` against the closing commit, `build-release`, both arms in one window, the archive's C01 and C02 in its existing mode `templates mixed`. The change is on the CPU path - every compared value's parse (S3) and the locking read's walk (S1) - and never on the device's; a log on tmpfs leaves the engine's own cost as the limit, where a parse cost would show, and holds the device out of both arms. **H3 and H4 are not measured at this close**: they need the archive driver's whole-Delivery mode, which R6 makes the archive's own commit after S5 (`tmpl-aa-001-archive-handover.md`); the archive's tree is the operator's (§1's "does not settle") |
| **Does not settle** | the archive's commit and H3/H4's reading; a push to `main`, a tag or a version |
| **Recorded at** | this file; the order's stage log |


## 3. TMPL-AB-001 written and pushed to `dev`

| | |
|---|---|
| **Words** | In a claude.ai session, at 11:13 (KST) on 2026-12-09, given in Korean and rendered here. CLA had explained the templated transaction as the tree stands. The operator quoted two sentences of that reply's "not built" list (`template.md` §7) and asked: *"Are GB-S4 and the following not reflected because the work has not yet been started? - There is no compiled body (KG-483, KG-490): a body's point read pays a compile cost that a statement prepared by name does not. - `RETURNING ... INTO` reads the row again by key after the write: it descends to the same key once more."* CLA answered that both are unbuilt, the first GB-S4's and the second split between GB-S4 and GB-S5 (GB §5.4 item 3). The operator then: *"Write a milestone that covers this, then push to dev."* At 11:16 (KST), while the order was being written: *"Include the following as well"*, followed by five rows of CLA's table of what GB-S0 measured and nobody has built - the call's head (`ParseTemplateCall`, two binds), 7.6 to 9.4 %, unassigned; the `RETURNING` list (the front end repeated and the re-descent), 4.3 to 9.0 %, GB-S4; the keyed update's compile, 1.7 to 4.8 %, GB-S4; `INSERT ... VALUES`' compile, 1.0 to 4.0 %, GB-S4; the re-descent of the update of the same key after a `FOR UPDATE` read, 2.0 % (0.42 us), GB-S5 |
| **Mark** | `[operator]` **A milestone covering the two gaps is written and pushed to `dev`.** The order is `TMPL-AB-001` (`workorder-tmpl-ab-001-a-body-kept-compiled.md`): the id, its hypotheses, rules and stages are CLA's, and every item is unmarked but one: **Q4 (a) - the call's head is in the order - is the operator's own mark**, by the second word; the five rows are the order's §0.1 |
| **Does not settle** | whether the order is opened (Q0); **whether GB-S4 and GB-S5 are carried out under it or stay GB's (Q1)** - GB's stages are unchanged and its header carries one sentence pointing to the order; the consumer set (Q2); GB-Q13, carried as Q3; a push to `main`, a tag or a version |
| **Not done** | nothing built, run or measured; the suite not executed; no review; the perf archive not read (the session's clone of `louischoi0/df-perf-archive` was refused for want of credentials) |
| **Recorded at** | this file; the order; GB's header; `index.md`; `milestones.md` |

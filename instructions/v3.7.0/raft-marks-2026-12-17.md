# Raft marks - 2026-12-17

The operator's words of 2026-12-16 and 2026-12-17 (KST), recorded in
English. Sections are appended as words arrive; an order's own stage log may
carry earlier marks of the same day.

## 1. PLAN-AB-001 written

| | |
|---|---|
| **Words** | In a Claude Code session, given in Korean and rendered here. First: *"I want to add constant pruning in the where condition. For example, `where :a is null and C1, C2 ...`: calling `a is null` C0, if `:a` is a constant it is always True, so it becomes `where True and C1, C2 ...` and is pruned."* Then: *"The purpose is that C0 causes no full scan and no needless filter."* CLA answered with a reading of the source and a probe, and asked whether to build or to write the order first: *"Write it as a milestone order first."* |
| **Mark** | `[operator]` **A milestone for pruning a constant condition from a `WHERE` is written, and its purpose is that the condition causes no full scan and no needless filter.** The order is `PLAN-AB-001` (`workorder-plan-ab-001-constant-null-tests-folded.md`): the id, its hypotheses, rules, items and stages are CLA's, and every item is unmarked |
| **CLA's reading** | `[design]` (i) `:a IS NULL` is TRUE only where `:a` is NULL; a bound value makes it FALSE, and both are folded; (ii) the `OR` form, `(:a IS NULL OR col = :a)`, is included, since it is where the full scan was measured; (iii) the order covers null tests of a constant only, and `<value> <op> <value>` is left to a follow-up. All three are the operator's to change |
| **Does not settle** | whether the order is opened (Q0); the amendment of `parser-v2.md` §5's rule that no written conjunct is dropped (Q1); Q2 to Q8; a commit's push, a tag or a version |
| **Not done** | nothing built; the suite not executed; no review |
| **Recorded at** | this file; the order; `index.md`; `milestones.md` |

## 2. PLAN-AC-001 written

| | |
|---|---|
| **Words** | In a Claude Code session, given in Korean and rendered here. The operator asked whether further features like PLAN-AB-001's would be worth adding; CLA listed six with a probe's figures, of which 2 an answer known empty, 3 `NOT` and `OR` put in order, 4 an `OR`'s common condition drawn out. Then: *"Write 2, 3 and 4 together as a milestone order."* |
| **Mark** | `[operator]` **The three are written as one milestone.** The order is `PLAN-AC-001` (`workorder-plan-ac-001-a-where-normalised.md`): the id, its hypotheses, rules, items and stages are CLA's, and every item is unmarked |
| **CLA's reading** | `[design]` (i) new letters, not `PLAN-AB-002`: it continues no work PLAN-AB-001 left open, though its S2 stands on that order's S1; (ii) the stages run negation, emptiness, common conjunct, by the risk each carries and not by the list's order. Both are the operator's to change |
| **Does not settle** | whether and when it is opened (Q0); the amendment of `parser-v2.md` §5's rule (Q1, beside `PLAN-AB-001-Q1`); Q2 to Q8; the other three features of the list; a push, a tag or a version |
| **Not done** | nothing built; the suite not executed; no review |
| **Recorded at** | this file; the order; `index.md`; `milestones.md` |

## 3. PLAN-AD-001 written

| | |
|---|---|
| **Words** | In the same session, given in Korean and rendered here. Of the six features CLA had listed (§2), the operator asked how Oracle and PostgreSQL do the fifth, an `OR` across columns by several indexes. CLA described `BitmapOr` and the `OR` expansion from what it knows, unchecked, and recommended PostgreSQL's way with tuple keys collected, made distinct and sorted in place of a bitmap. Then: *"Write number 5 as a milestone order too, according to the recommendation."* |
| **Mark** | `[operator]` **The milestone is written, and its method is the tuple key union**, not the expansion into a `UNION ALL`. The order is `PLAN-AD-001` (`workorder-plan-ad-001-an-or-served-by-several-indexes.md`): the id, its hypotheses, rules, items and stages are CLA's, and every item is unmarked |
| **CLA's reading** | `[design]` (i) "the recommendation" is read as the method, and not as its place in the queue, which Q0 asks; (ii) the bound CLA named as the method's price is read as a cap at the run, since IX9 admits no estimate at the compile. Both are the operator's to change |
| **Does not settle** | whether and when it is opened (Q0); Q1 to Q8, the cap's value among them; a push, a tag or a version |
| **Not done** | nothing built; the suite not executed; no review |
| **Recorded at** | this file; the order; `index.md`; `milestones.md` |

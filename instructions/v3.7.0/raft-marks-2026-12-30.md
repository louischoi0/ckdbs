# Raft marks - 2026-12-30

The operator's words of 2026-12-30 (KST), recorded in English. Sections are
appended as words arrive.

## 1. A vector type and vector search: the scope, and five items marked

| | |
|---|---|
| **Context** | In a claude.ai session. The operator asked for a first plan of a vector type and vector search. CLA read the tree at `909ea42e2` and wrote a plan outside it, with nine items: an exact search over rows a condition has narrowed, first; an approximate index only behind a measurement. CLA named what stood against it: `README.md` principle 6 calls vector search not a good fit, no consumer was confirmed, a distance in an `ORDER BY` holds every row, and KG-117 leaves an assigned value's space until `DROP TABLE`. The operator asked about KG-117 and Q7, and changed Q2 and Q3 |
| **Words** | Given in Korean and rendered here: *"A first draft of a plan for a vector type and vector search"*; *"Q2: should it not be a mix, var-heap or in the record, by the dimension?"*; *"The cap on the dimension is 4096"*; *"Explain KG-117"*; *"Explain Q7"*; then, to CLA's four questions (Q2 as amended, KG-117 a milestone of its own and first, Q7 (a), and Q1 with its consumer), *"1, yes. 2, yes. 3, yes. 4, a"*; *"Q7: what about having two vector types, and applying (a) or (b) by the type?"*; then *"Then settle Q7 on (a), and complete it from writing the preliminary milestone to writing the main one."* |
| **Mark** | `[operator]` The plan's items: **Q1 (a)** - in scope as a conditioned search over vectors that belong to OLTP rows, and no wider; **Q2 (c)** - in the row or in the var-heap by the dimension, the declaration able to say otherwise, the boundary 128 until measured; **Q3** - the cap is 4,096; **Q4 (b)** - KG-117 a milestone of its own, ahead of the type; **Q7 (a)** `[quiet-wrong]` - a distance is the same bits on every CPU, and there is one vector type |
| **CLA's reading** | `[design]` (i) "4, a" answers Q1's scope; the first consumer it was asked with is **not named** and stays open; (ii) the 128 is CLA's provisional figure, accepted with Q2 and held to a measurement; (iii) two types by Q7 were asked about and not taken: the stored bytes would be the same, and CLA measured no speed that (a) gives up at 32 lanes on one x86-64 host |
| **Corrected in the session** | `[design]` (i) CLA first proposed KG-117's cure inside the type's order; releasing a value gives no byte back while no page is used again, so it is two builds and an order of its own; (ii) CLA first described (a) as 16 lanes; 32 read faster; (iii) the figures shown before the last word were of a fused kernel; the order's are not fused, which read no slower beyond some 8 ns on AVX-512 and gives the same bits down to the scalar (TYPE-AC-001 §1.4) |
| **Does not settle** | the plan's Q5, Q6, Q8 and Q9; the first consumer; the top-N by distance and its order; any approximate index |
| **Not done** | nothing built; the suite not executed; no `critics-developer` review |
| **Recorded at** | this file; TYPE-AC-001 §0 (M1 to M5); VHEAP-AA-001 §0 |

## 2. VHEAP-AA-001 and TYPE-AC-001 written, and pushed to `dev`

| | |
|---|---|
| **Context** | After §1's four answers, and again after Q7's last question, CLA asked whether to write two orders - KG-117's, ahead, and `TYPE-AC-001` - and push them to `dev` |
| **Words** | The last of §1's: *"Then settle Q7 on (a), and complete it from writing the preliminary milestone to writing the main one."* |
| **Mark** | `[operator]` **VHEAP-AA-001 and TYPE-AC-001 are written**, in that order. Nothing else is marked: no opening, and no item of either order beyond §1's |
| **CLA's reading** | `[design]` (i) the word answers the question it followed, so it covers the push to `dev`; (ii) "the main one" is TYPE-AC-001, the order the question named; **the search's own order (a top-N by distance) is not written** and is the next word's; (iii) a new category, `VHEAP`, since none covers a value's lifetime outside its row; (iv) KG-117 leaves FC-S2 and FC-Q2, FC keeping its other 36 entries; the FC order and the coverage map say so |
| **Does not settle** | VHEAP-AA-001-Q0 to Q8; TYPE-AC-001-Q0 to Q10; either order's opening |
| **Not done** | nothing built; the suite not executed; no `critics-developer` review; pushed with `--no-verify`: `docs/`, `instructions/` and `bench/` only, no build input, the hook skipped and no suite run; `main` is untouched |
| **Recorded at** | this file; the two orders; `docs/rules/rule-document-ids.md` §4; `instructions/milestones.md`; `index.md`; `instructions/v3.5.0/workorder-fc-space-given-back.md`; `instructions/v3.5.0/known-gaps-coverage.md`; `docs/inflight/known-gaps.md` KG-117 |

## 3. PLAN-AF-001 written, TYPE-AC-001 amended, and both pushed to `dev`

| | |
|---|---|
| **Context** | After §2's push CLA reported the two orders, listed four matters to confirm - VHEAP-AA-001-Q2 and Q3, TYPE-AC-001-Q3, the first consumer - and asked one question: whether to write the exact search, PLAN-AF-001, next and push it to `dev` |
| **Words** | Given in Korean and rendered here: *"Yes."* |
| **Mark** | `[operator]` **PLAN-AF-001 is written** and pushed to `dev`. Nothing else is marked: no opening and no item |
| **CLA's reading** | `[design]` (i) the word answers the question and **not** the four matters listed before it, which stay open: two of them are `[quiet-wrong]` or bear on lost space, and none was asked as a yes or no; (ii) the amendment of TYPE-AC-001 corrects what CLA had written and marks nothing; it is pushed with the order that found it |
| **Corrected** | `[design]` CLA had told the operator that a search keeps every row in memory until this order. It also holds its core until it ends, and reads cold vectors on the reactor: the query layer's walk takes no yield. And a distance to a constant is refused in an `UPDATE`'s or a `DELETE`'s `WHERE` until this order, where TYPE-AC-001 had said a native `WHERE` takes it |
| **Does not settle** | PLAN-AF-001-Q0 to Q9; the four matters above |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; pushed with `--no-verify`: `instructions/` only, no build input, the hook skipped and no suite run; `main` is untouched |
| **Recorded at** | this file; the two orders; `instructions/milestones.md`; `index.md` |

## 4. No first consumer: a vector is a column like any other; five items marked

| | |
|---|---|
| **Context** | CLA put five items with its proposals and asked for a yes to all of them, and asked what the first consumer is: which work searches how many candidates in what time. The operator asked what a first consumer means and said what a vector is. CLA explained the term, read the answer as "no named consumer, a general column type", said what that changes - no p99 bar, figures in the manual instead, an approximate index judged by the operator and not by a threshold, no exception where another column's rule answers - restated the five items and asked whether to record all of it, amend the orders and push to `dev` |
| **Words** | Given in Korean and rendered here: *"What does a first consumer mean? It is just a surface a client can use, like any other column."*; then *"Yes."* |
| **Mark** | `[operator]` **TYPE-AC-001-M6**: a vector is a column a client uses as any other, and no workload is its consumer; PLAN-AF-001-Q7 is answered by it. **VHEAP-AA-001-Q2 (a)** `[quiet-wrong]` - release and reuse both wait for the grace; **VHEAP-AA-001-Q3 (a)** - what was owed at a stop is leaked and counted; **TYPE-AC-001-Q3 (a)** `[quiet-wrong]` - the cosine distance of a zero vector refuses the statement; **TYPE-AC-001-Q8 (a)** - a search by distance is the query layer's until PLAN-AF-001, its memory and its hold on the core stated; **PLAN-AF-001-Q3 (a)** `[quiet-wrong]` - a NULL vector sorts as any NULL, first under `inner_product(...) DESC`, and the manual says so. The commit and the push to `dev` |
| **CLA's reading** | `[design]` (i) M6 bounds nothing M1 opened: the scope stays a conditioned search over OLTP rows' vectors, and M6 says who may use it; (ii) **the guideline that no structure is built without a confirmed consumer is met by the operator's word for the type and the exact search, and is not thereby met for an approximate index**, which stays its own decision |
| **Does not settle** | every other item of the three orders; any opening |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; pushed with `--no-verify`: `instructions/` only, no build input, the hook skipped and no suite run; `main` is untouched |
| **Recorded at** | this file; the three orders; `instructions/milestones.md`; `index.md` |

## 5. PLAN-AG-001 written: an index step that reads what the statement needs

| | |
|---|---|
| **Context** | In a claude.ai session. The operator asked which further read paths could be offered. CLA read the tree at `e945e5c71` and answered with seven - a cap with a fall to the walk, a skip scan, a walk that stops, an index read by group, two indexes intersected, a join's keys gathered, pages passed over by kept bounds - and one change that is no option, a key column tested on the entry; it recommended the order: the entry's test, the cap, the skip scan, the walk that stops |
| **Words** | Given in Korean and rendered here: *"Under the concept that as many read and write paths as possible are offered as plan options and an AI agent optimizes by combining these options (on statistics or on domain knowledge), what further read paths would be worth offering? For example skip_scan, bitmap and so on"*; then *"Write the milestone"*; then, of the sentence on an index over `(a, b, c)` whose `c` is not tested on the entry, *"What is this saying?"*, which CLA answered with an example and the probe's figures; then, to CLA's question whether to push the commit to `dev` with the hook skipped, *"Yes."* |
| **Mark** | `[operator]` **PLAN-AG-001 is written**, and pushed to `dev`. The concept of the first words is recorded as the operator's (the order's §0). Nothing else is marked: no opening and no item |
| **CLA's reading** | `[design]` (i) "the milestone" is the four changes CLA had recommended starting with, in one order, since all four are one step of the executor; the other paths are named in its §7 and are not written; (ii) the question on the entry's test is a question and marks nothing |
| **Corrected** | `[design]` CLA had put the walk that stops last, as an option that might change which rows a `LIMIT` returns. Over an index pinned whole it changes neither the rows nor their order, and PLAN-AE-001-S1 (on `wf-plan-ae-001`, not on `dev`) had already read what its absence costs: 4,754 against 17 µs. It is now S1, and no option |
| **Does not settle** | PLAN-AG-001-Q0 to Q11; the five paths of its §7 |
| **Not done** | nothing built in the engine; the suite not executed; no `critics-developer` review; one probe, on no named method; pushed with `--no-verify`: `instructions/` and `bench/` only, no build input, the hook skipped and no suite run; `main` is untouched |
| **Recorded at** | this file; the order; `bench/v3.7.9/archive/plan-ag-001/`; `instructions/milestones.md`; `index.md` |

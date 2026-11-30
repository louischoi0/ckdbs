# A join over a name dropped after its statement's head reads two catalogs

Found by EX-S2's review and run on `wf-ex` over `ce82d7090`
(`v3.5.3-47-gacbb5b13b` plus EX's commits), 2026-11-30. `[quiet-wrong]`:
a row is answered that no serial order of the statements gives, with no
error. Known-gaps entry: KG-072. Not fixed.

## What happens

Core 1 holds `t` in its catalog cache. Its next statement passes its head
(the schema word read, no DDL open). Before the statement resolves its
names, core 0 runs, each autocommit:

```
DROP TABLE t
CREATE TABLE t (id int64, v int64)
INSERT INTO t VALUES (1, 20)
UPDATE u SET w = 200 WHERE id = 1      -- u held (1, 100)
```

Core 1's statement is `SELECT t.v, u.w FROM t JOIN u ON u.id = t.id WHERE
t.id = 1`. It answers `t.v,u.w\n10,200`: the dropped `t`'s row beside
`u`'s row as written after the drop. Before the drop the answer is
`10,100`; after it, `20,200`.

## Why

- The head reads the open-DDL count and revalidates; a DDL that opens and
  closes after the head leaves both of `ViewFor`'s readings zero
  (`src/server/command_dispatcher.cpp:10507`), so the fast path serves the
  cached oid of the dropped relation and the statement binds it through
  its own memo.
- The statement's view is minted later, by `SnapshotFor` (`:16259`), so
  after everything core 0 committed. It reads `u` as of after the drop.
- A write in the same position is refused: `BorrowChain` asks
  `Catalog::MemoIsCurrent` at a transaction's first intention on a
  relation (`:16560`). A read's borrow asks nothing of the kind.

## The cell

`CatalogNameRigTest.DISABLED_AJoinOverADroppedNameAndARelationWrittenAfterTheDropAnswersNoMixedRow`
(`tests/catalog_name_rig_test.cpp`), red; run with
`--gtest_also_run_disabled_tests`. The one-relation read
(`...AReadWhoseNameWasDroppedAndCreatedAgainAfterItsHeadAnswersAsBeforeTheDrop`)
pins `v\n10`, which a cure will move to `v\n20` or a refusal.

## Cures, none built (CLA's, `[design]`)

1. **A read's borrow asks what a write's first intention asks**: a
   statement whose memo is no longer the instance's at its bind is refused
   `TxnConflict`, retryable. A refusal where there was a wrong answer
   (EX-R3). Cost: any move of the schema word between a statement's head
   and its bind refuses a read - a root a level grows over moves it
   (`word_moves_root`) - so the rate has to be counted first, and the
   dispatcher's re-run of a statement that wrote nothing would have to
   take this refusal.
2. **`ViewFor` takes the fast path only while `Catalog::MemoIsCurrent()`
   holds** (KG-072's "full close"): the name resolves under a view. It
   went red on `InRunReclaimTest.ABindPastAGateDefectIsRefusedByTheRootCheck`,
   which binds through a stale memo on purpose.
3. **The view minted at the head**, before the schema word is read: the
   statement then reads everything as of before the drop. It moves every
   autocommit read's snapshot earlier, which is a contract question.

Whether `ddl-transactional.md` §5a's "not isolated" is meant to admit this
answer is the operator's reading; the text as it stands promises a reader
whose memo predates the drop stays correct, and says nothing of its view.

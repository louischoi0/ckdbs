# VHEAP-AA-001-S6 - the proof: a superseded value's slot given to the next value unreleased

Stage S6 of `workorder-vheap-aa-001-superseded-values-given-back.md`, on
`wf-vheap-aa-001` from `ece31d027`. It adds to `vheap-aa-001-s1-proof.md` ("S1")
and `vheap-aa-001-s5-proof.md` ("S5"). OW, RL, SB, L, G0 and R are S1's, SF and Z
S5's; HD is this file's. A rule is `[design]`; what is said of the code is
`[source-read]`.

## 1. Why

`[measured]` The close's A/B read a red cell: one core, 200-byte values assigned
at random, 4.2 % less throughput than the opening commit and a p99 of 467 µs
against 136. The fill cost what the growth it replaced had. The release did not:
a record and a second visit to the page for each value, 330 ns, every session
waiting out a step of 1,200 of them. A release whose slot is filled a moment later
buys nothing, so it is not made.

## 2. The rules

| | rule |
|---|---|
| HD1 `[quiet-wrong]` | Only the owed queue hands a slot over, and only once its value is ready: past both of RL1's stamps. A rollback's, a retire's or a clean's slot takes SF1 to SF6 |
| HD2 `[quiet-wrong]` | A handed slot is in one place: the queue, the table, or one append's hands. It leaves the table under the latch, to an append or back to the step, and is released only by the step that took it back |
| HD3 `[quiet-wrong]` | The fill is logged as `VARHEAP_REPLACE` (47), after its undo record, both under the page's hold; its redo lays the value over a live slot of that length and refuses a released one, as kind 46's refuses a live one |
| HD4 | Only an append that may fill a released slot (SF4) asks for a handed one |
| HD5 | The step hands over and takes back under the relation's `IX`, its oid found (RL2). A dropped relation's are forgotten, and counted so |
| HD6 | What no append took by the next step is taken back and released, before that step hands any more over. As many are handed over as appends of that length asked since the last step: a guess, and a wrong one costs a release, not an answer |

## 3. Nothing reaches the value

**HD-L1.** *At a fill, no live version names the slot, and no task or transaction
that read a pointer to it lives.* A ready value is one RL1 lets go: that is L1 to
L3 of S1, which say what may be reached and not what is done next. The release
was the moment S5 counted its grace from, for a slot of any origin; here the
pointer was last readable before the second stamp, which is past. A release at
that moment and a fill at the next are seen by nobody in between, so one write
does for both. ∎

**HD-L2.** *In any durable prefix that holds the fill's record, every transaction
whose undo names the slot, but the filler, has its end record.* That is L4 of
S1's proof, which argues it by the first stamp and so covers an overwriter that
rolled back too; the fill's record is later in the one stream than the release L4
speaks of would have been. ∎ No loser restores a pointer to the slot or releases
the new value.

**HD-L3.** *No look takes a handed slot back, and none needs to.* A page is
looked at, set back and numbered afresh only with no live slot (SB1), and the
superseded value stands until the fill. So an append that took a slot fetches the
page and writes with no second ask, where SF4 needs one.

**HD-L4.** *A drop does not overlap a fill.* The append is under its transaction's
`IX` on the relation from before it asked; the drop's `X` waits for it. After the
drop no append names the oid, and oids are not reissued. ∎

**A slot taken and not filled** - its page does not read, or is not as the lengths
say - is counted refused, its value leaked as a refused release leaks it (RL4).

## 4. The crash points

`V` superseded by `S`, committed; `U` lays `W` over it.

| | prefix ends after | the mount leaves |
|---|---|---|
| H1 | `S`'s commit, `V` ready or handed over | `V` allocated and named by nothing: the leak of Q3 (a), a millisecond wider. No release is owed in the log |
| H2 | `U`'s undo record | `U` a loser: it releases the slot, `V` with it, which is the release `V` was owed |
| H3 | the fill's record, or `U`'s row | `W` laid over `V`, then released by `U`'s undo |
| H4 | `U`'s commit | `W` stands |
| H5 | `U`'s rollback, its release, before `TXN_ABORT` | as H3; the slot waits SF2's stamp, which `U` holds |

The page on the device holds `V`, or `W` under the record's LSN, or `W` under an
older one where a stamp failed: redo finds the same bytes and leaves them. A page
that reads the slot released is refused. No release of `V` is logged, and the
filler's own release of `W` lies under a later LSN; to meet one the fill's stamp
and that release's must both have failed on a pinned frame, and the mount then
stops by name.

**An older build** refuses kind 47 at redo by name, as it does 46. Its own kind
and not 46 with a looser test, so that each keeps refusing the other's slot.

## 5. The cells

| cell | fails without |
|---|---|
| `ASupersededValuesSlotIsHandedToTheNextAppendOfItsLength` | the hand-over |
| `AValueAnOlderReaderStillNeedsIsNotHandedOver` | HD1 |
| `EveryCutAcrossAHandedSlotsFillsKeepsWhatIsCommitted` | HD3's kind |
| `AVarHeapSlotsReplacementReplaysOverALiveSlotAlone` | HD3's refusals |
| `ADroppedRelationsHandedSlotsAreForgotten` | HD5's forgetting |
| `AHandedSlotNotTakenIsTakenBackAheadOfABusierRelation` | HD6's order |
| `ABacklogWaitsEachGraceOnceAndNotOnceABatch` | the batches of a grace standing side by side (§3.4a; no rule of this file) |
| `AValueThatJoinsAWaitingBatchWaitsAGraceOfItsOwn` | a joined batch's new stamp (RL1), or the front batch kept from being joined |
| `AHandedSlotWhoseFillRollsBackIsReleasedAndWaitsItsGrace`, `ASupersededValueIsReplacedWhereItLies` | nothing removed |

Ten lines were taken out one at a time, on the build inputs the stage landed, and each failed its cell: eight for
the first seven rows, two for the eighth. HD2 and HD4 are read, not pinned.

## 6. Marks

HD1 to HD6 are **CLA's proposal, adopted under auto gate (runner run
1798778372857)**; none is the operator's.

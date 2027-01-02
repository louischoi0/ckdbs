# VHEAP-AA-001-S5 - the proof: when a released slot may be filled again, and every crash between

Stage S5 of `workorder-vheap-aa-001-superseded-values-given-back.md` (§2.5), on
`wf-vheap-aa-001` from `ee365963d`. It adds to `vheap-aa-001-s1-proof.md` ("S1"),
whose §5 says it does not cover a slot filled again. G0, L1 to L5, R1 to R3, RL,
SB and E are S1's; SF and Z are this file's. A rule is `[design]`; what is said
of the code is `[source-read]`; §6 names the cell that fails without each rule.

## 1. What is added

A released slot beside a live value takes a value of **exactly its length**, at
the extent it had. The page is not looked at, set back or moved: one slot's
offset and its own bytes are written.

## 2. The rules

| | rule |
|---|---|
| SF1 `[quiet-wrong]` | A slot is noted by the release that took its value, under the page's hold, after the release is logged. A release that found it released already notes nothing |
| SF2 `[quiet-wrong]` | Noted slots are closed into one batch, then `Advance`; the batch is offered only once that stamp is past. One batch at a time |
| SF3 | A slot is in one stage at most: noted, awaiting, offered, claimed |
| SF4 `[quiet-wrong]` | An append takes an offered slot out of the offer by a claim, takes the page's exclusive hold, and fills it only if the claim still stands, asked under that hold. Only an append under a transaction does (SB6) |
| SF5 `[quiet-wrong]` | The look that finds a page empty (SB1, SB2) takes each of its slots out of every stage, a claim included, under the same hold |
| SF6 `[quiet-wrong]` | The fill is logged as `VARHEAP_REFILL` (46), after its undo record, both under the page's hold; its redo lays the value in a released slot of that length |

## 3. The extent

Values are packed from the page's tail in slot order, a slot's length is written
once, at its append, and a release keeps it. So slot `i` lies at the page's value
end less the lengths of slots 0 to `i`, whatever was released or filled since.
`PageRefill` sums them and refuses, before it writes, where a live slot on the
way is not where the sum puts it. Two slots' extents never overlap, so a fill
writes no other value's bytes (R5).

## 4. Who can still hold the slot

**SF-L1.** *At a fill, no live version names the slot, and no task or transaction
that read a pointer to it lives.* The release was the value's one release (L1),
so no newest version named it; the older ones that did are past every reader (L2,
L3) or a rollback's own. A unit that copied the pointer did so while some version
named the slot, so before the release, which comes before the note (SF1), which
comes before the `Advance` (SF2): G0 waited for it. One begun later finds no
version that names it. This is S1's R2 for one slot, and holds whoever released. ∎

**SF-L2.** *In any durable prefix that holds the fill's record, every transaction
whose undo names the slot, but the filler, has its end record.* Each wrote its
undo record while a version named the slot, or is its appender: before the
release, so before the stamp. A transaction leaves its stamp after its end record
is appended (L4), and the log is one stream. ∎ So no earlier loser releases the
new value or restores a pointer to the slot. And one transaction never holds the
slot twice in its trail: its own stamp keeps what it released from being offered.

**SF-L3, why SF5.** A slot is a number on a page, and a set-back gives the numbers
afresh. An offer that outlived one would name a slot whose later release has had
no grace. By SF5 none does: between the look and the set-back no value lands in
the page (SB2, SB6, and SF4 for a slot), so nothing is released there and nothing
is noted. The look knows each slot's key, for the page still holds the lengths
they were noted under. A claim taken before the look fails at SF4's ask; were it
not asked, a fill would land between the look and the set-back, which is Y10's
schedule. ∎

**What SF1's second sentence prevents.** A slot noted twice could be offered,
filled, and offered again while its new value lives; the fill would be refused
(`PageRefill` takes no live slot), but the offer would stand past the new value's
release. L1 leaves one release that acts, so the repeats are a rollback's over
its own statement's and none follows a fill (SF-L2); the test costs a read of the
slot.

The covered cells of index entries (S1's P5) are compared by pointer and length.
S1 already counts a reused slot's two entries as equal, with the same length, and
nothing in its argument rests on the lengths differing.

## 5. The crash points

`V` released by any releaser; `U` fills the slot with `W`. Redo applies over a
lower `page_lsn`; undo then runs over the losers.

| | prefix ends after | the mount leaves |
|---|---|---|
| F1 | the release | the slot released; its note was memory, so it is not offered again until its page is set back |
| F2 | `U`'s undo record | `U` a loser: it releases a slot released already, a no-op. The release precedes the undo record in the log, so the slot does not hold `V` |
| F3 | the fill's record, or `U`'s row | `W` laid, then released by `U`'s undo |
| F4 | `U`'s commit | `W` stands. Under `VARHEAP_APPEND` redo would skip a released slot and `U`'s committed value would be lost with no error, which is why the kind is its own |
| F5 | `U`'s rollback, its release, before `TXN_ABORT` | as F3, the release repeated: nothing filled the slot meanwhile, for `U`'s stamp held |

**The page on the device** is one from before the fill, and the record lays it;
or one stamped with the record, which is then skipped; or, where the stamp after
the append failed, one holding `W` under an older LSN: redo finds the same bytes
in the slot and leaves them, and refuses a slot that holds any others. A torn page
is laid from its image, which the fill's write fetch logged ahead of the record
where one was owed.

**An older build** has no applier for the kind: it refuses the log at redo by
name, before its undo phase, as it does kinds 35 and 37 to 45. A log with no fill
after the redo start replays there, and a filled slot is a slot like any other.
So no superblock moves. A backup, a restore to a point and a standby are each a
mount over a prefix (S1 §5), and need a build with the kind where the prefix
holds one.

**After a mount** nothing is offered: the lists are memory. The walk to the tail
(S4) finds emptied pages, not released slots.

## 6. The cells

| | cell | fails without |
|---|---|---|
| Z1 | `PageRefill`: where the old value lay, and every refusal changes no byte | the extent of §3 |
| Z2 | a slot beside a live value filled, another length not; the chain of a relation updated out of order does not grow | the fill |
| Z3 | Y8's build held over a copied pointer, the page's other value alive | SF2's stamp (R2) |
| Z4 | Y9's rollback held before its `TXN_ABORT`, a committed value beside its own; crash | SF2's stamp (R3) |
| Z5 | an offered slot, and a claimed one, whose page is emptied | SF5; SF4's ask |
| Z6 | the log cut at every record of a release, a fill rolled back, and two committed | SF6's kind |
| Z7 | a fill's redo repeated, and met by another value | the re-application arm |
| | an append not under a transaction, a matching slot offered | `ChainAppend`'s `reuse` (SF4). That its two callers pass it only under a transaction is read, not pinned |
| Z8 | two cores filling slots of the same pages, crash | nothing removed: it pins no one rule |

SF2's order, the `Advance` after the batch is closed (one function makes both), and the hold across SF6's two
records are argued by reading: the first runs on one thread, and no cell holds a
release between the two.

**Why a claim, and not a second ask of the offer as SB6 has for a page** (the
review's cut, declined): a page listed takes many appends, a slot one. Two cores
handed the same lowest slot would send the loser to the tail, and the chain would
grow by every such loss while the slots stayed offered.

## 7. Marks

SF1 to SF6 are **CLA's proposal, adopted under auto gate (runner run
1798773613582)**; none is the operator's.

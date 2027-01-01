#pragma once

#include <array>
#include <atomic>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/function_ref.hpp"
#include "kds/base/latch.hpp"
#include "kds/storage/varheap.hpp"

// **The var-heap pages used again** (VHEAP-AA-001-S3;
// `docs/spec/heap-and-tuple.md` §3.4b; the proof's SB1 to SB7,
// `instructions/v3.7.0/vheap-aa-001-s1-proof.md` §2.3).
//
// A page that is not its chain's tail and whose every slot is released holds
// nothing any version names. It stays in its chain, is set back to empty, and
// takes its relation's next appends ahead of the tail:
//
//   noted     the release that emptied it, or the append that grew the chain
//             past an emptied tail, notes it under the page's hold; or the
//             walk to the chain's tail that the first append after a mount
//             makes, which passes every page emptied before the stop.
//   awaiting  core 0's tick looked at it under a hold, found it empty and off
//             the tail, and **took it off the list under that hold**; the
//             instance's start stamps were advanced after the last look of
//             the step at the relation's pages.
//   listed    that stamp past, the page was formatted empty, logged as a page
//             image, and is offered to appends until one finds it full.
//
// A page can be listed and noted at once: filled in part, then emptied. The
// list keeps it until the look, and an append that lands first is what the
// look then finds.
//
// **`[quiet-wrong]` What the grace protects.** A unit that copied a pointer
// into the page before its slots were released may still follow it, and would
// read another row's value where the bytes were given away; a rollback whose
// `TXN_ABORT` is not appended would release the new value at the next mount.
// Both began before the look, so both are waited for. And no append may land
// between the look and the set-back: the page is not the tail and is not
// listed, and an append asks `Listed` again **under the page's exclusive
// hold** before it writes.
//
// **And the slots filled again** (VHEAP-AA-001-S5; `heap-and-tuple.md` §3.4c;
// SF1 to SF6 of `instructions/v3.7.0/vheap-aa-001-s5-proof.md`). A released slot
// beside a live value takes a value of exactly its length, ahead of the pages
// set back:
//
//   noted     by the release that freed it, under the page's hold.
//   awaiting  in the one batch core 0's tick closed; the start stamps were
//             advanced after it closed. No page is looked at: the release came
//             before the note, so the stamp covers it.
//   offered   that stamp past.
//   claimed   taken by one append, which has yet to hold the page.
//
// A slot is in one stage at most. `[quiet-wrong]` **The look that finds its page
// empty takes it out of whichever it is in** (`TakeSlots`), under the page's
// hold: the page may be set back from there, and the same number then names
// another slot, whose own release has had no grace. So an append asks under
// that hold whether its claim stands (`EndClaim`).
//
// **And a superseded value's slot handed over whole** (VHEAP-AA-001-S6; `heap-and-tuple.md`
// §3.4d; HD1 to HD6 of `instructions/v3.7.0/vheap-aa-001-s6-proof.md`). A value past
// both graces of the owed queue (`txn/owed_values.hpp`) is named by nothing any
// unit can reach, which is all a slot's own grace would wait for. So where
// appends of its length are coming, core 0's tick hands it over unreleased
// (`Hand`), and the append writes over it. `[quiet-wrong]` **Only the owed queue
// hands a slot over**: a rollback's, whose transaction may lack its end record,
// takes the stages above. What no append took by the next step, the step takes
// back and releases. A page holding one is not empty, so no look meets it.
//
// Nothing here is persisted: a restart loses the lists, and the walk above
// fills a chain's pages again, not its slots. What is lost is space, never an
// answer.
//
// **Concurrency.** One leaf latch over everything, taken under a page's hold
// (`Note`, `NoteSlot`, `Listed`, `EndClaim`, `EndHanded`, `TakeSlots`, `Settle`, and `Unlist`
// but for a failed fetch) and held over no page fetch and no other latch. An
// append reads one relaxed counter for each list first, so where nothing is
// offered it takes no latch. At one core the latch is not armed. The stages'
// moves - `Owing` to `List` and `Lose`, `SlotStamp` to `CloseSlotBatch` - are
// core 0's tick alone.

namespace kds::varheap {

class PageReuse {
public:
    // The most pages tracked, every stage counted: 2^20, 8 GiB of them. A page
    // past it is dropped and counted.
    static constexpr std::size_t kMaxPages = std::size_t{1} << 20;
    // The most slots, every stage counted: 2^20, about 64 MiB of them. At it a
    // new one takes the place of one offered, whichever relation's: slots of
    // lengths no append asks for again would otherwise hold the table for good.
    static constexpr std::size_t kMaxSlots = std::size_t{1} << 20;

    struct Counters {
        std::uint64_t noted = 0;     // taken in, cumulative
        std::uint64_t dropped = 0;   // refused by a full table, cumulative
        std::uint64_t pending = 0;   // noted or awaiting, now
        std::uint64_t set_back = 0;  // made available to appends, cumulative
        std::uint64_t listed = 0;    // offered to appends, now
        std::uint64_t lost = 0;      // whose look or set-back failed, cumulative

        // The slots'. One its page's look takes back is in none of them.
        std::uint64_t slots_noted = 0;    // taken in, cumulative
        std::uint64_t slots_dropped = 0;  // given up by a full table, cumulative
        std::uint64_t slots_pending = 0;  // noted or awaiting, now
        std::uint64_t slots_offered = 0;  // offered to appends, now
        std::uint64_t slots_filled = 0;   // filled again, cumulative
        std::uint64_t slots_refused = 0;  // claimed or handed over, and its page unread or at odds, cumulative
        std::uint64_t slots_handed = 0;   // of the filled, those handed over unreleased, cumulative
    };

    // What became of slots handed over, since last asked: values and bytes.
    struct Handed {
        ValueTally filled;
        ValueTally refused;    // taken, and the page unread or at odds
        ValueTally forgotten;  // whose relation was dropped
    };

    explicit PageReuse(std::uint32_t cores) : armed_(cores > 1 ? &latch_ : nullptr) {}
    PageReuse(const PageReuse&) = delete;
    PageReuse& operator=(const PageReuse&) = delete;

    // ---- Any core ---------------------------------------------------------

    // `page` of `owner`'s chain holds no live slot and is not the tail. The
    // caller holds it. One note a page. `found` is a walk's, which did not
    // empty the page: one tracked already, at any stage, is left as it is.
    void Note(std::uint64_t owner, PageId page, bool found = false);

    // The page to try next for an append, or none. Only a place to look:
    // `Listed` is asked again under the page's hold (SB6).
    std::optional<PageId> Candidate(std::uint64_t owner) const;
    bool Listed(std::uint64_t owner, PageId page) const;
    // An append found it full or not the relation's, under its hold, or could
    // not read it, with none.
    void Unlist(std::uint64_t owner, PageId page);

    // Slot `at` of `owner`'s chain, `len` bytes long, was live and is released.
    // The caller holds its page.
    void NoteSlot(std::uint64_t owner, std::uint16_t len, VarHeapPtr at);
    // An offered slot of exactly `len` bytes, now this append's alone, or none:
    // the one in the lowest page, so fills gather. Ended by `EndClaim`.
    std::optional<VarHeapPtr> ClaimSlot(std::uint64_t owner, std::uint16_t len);
    // Whether the claim still stood, asked under the page's hold just before
    // the slot is written; counted as filled.
    bool EndClaim(std::uint64_t owner, std::uint16_t len, VarHeapPtr at);
    // The slot `EndClaim` just counted was not filled after all.
    void CountRefused();

    // A superseded value's slot of exactly `len` bytes, now this append's alone,
    // or none. **Asked by every append that may reuse one**: the asking is
    // counted, and is what the next step hands by. Ended by `EndHanded`.
    std::optional<VarHeapPtr> TakeHanded(std::uint64_t owner, std::uint16_t len);
    void EndHanded(std::uint16_t len, bool filled);

    // The relation is dropped: its pages are another's from here.
    void Forget(std::uint64_t owner);

    Counters counters() const;

    // Runs in an append between its candidate and that page's hold.
    void SetCandidateSeamForTest(std::function<void()> hook) {
        candidate_seam_for_test_ = std::move(hook);
    }
    void CandidateSeam() const {
        if (candidate_seam_for_test_) [[unlikely]] candidate_seam_for_test_();
    }

    // ---- Core 0's tick ------------------------------------------------------

    // The slots, one batch for the instance: the awaiting batch's stamp, or none
    // where none awaits; and up to `kSlotsALatch` of a batch whose stamp is past
    // offered to appends, true while some are left.
    std::optional<std::uint64_t> SlotStamp() const;
    bool OfferSlots();
    // Where none awaits, makes the noted ones the next batch, and **only then**
    // takes its stamp from `advance`.
    void CloseSlotBatch(FunctionRef<std::uint64_t()> advance);
    // Every slot of `page`, whose bytes the caller's look found empty under its
    // hold, out of every stage.
    void TakeSlots(std::uint64_t owner, PageId page, std::span<const std::byte, kPageSize> bytes);

    // The superseded values. What appends asked for since the last step, by
    // length, read once a step before its first `Hand`.
    void SampleAsked();
    // Hands over the slot of a superseded value, which no unit can reach; false
    // where no append is expected to take it, and it is the caller's to release.
    bool Hand(std::uint64_t owner, std::uint16_t len, VarHeapPtr at);
    // The relations with a slot handed over and not taken, and one such slot,
    // the caller's again.
    std::vector<std::uint64_t> HandedOwners() const;
    std::optional<std::pair<VarHeapPtr, std::uint16_t>> TakeBack(std::uint64_t owner);
    Handed TakeHandedOutcome();

    // The relations with a page noted or awaiting, those after the last one
    // served first.
    std::vector<std::uint64_t> Owing() const;

    // A noted page to look at, or none. It stays noted until `Settle`.
    std::optional<PageId> TakeNoted(std::uint64_t owner);
    // What the look found, **called under the page's hold**: empty and off the
    // tail, it leaves the list and awaits; otherwise the note goes.
    void Settle(std::uint64_t owner, PageId page, bool empty);
    // The stamp of every page now awaiting, taken after the last was settled.
    void Stamp(std::uint64_t owner, std::uint64_t stamp);
    // The awaiting pages' stamp; none where no page awaits. Looks are made
    // only then, so a relation has one batch at a time.
    std::optional<std::uint64_t> StampOf(std::uint64_t owner) const;
    // An awaiting page whose stamp is past, which the caller sets back and
    // then lists, or loses.
    std::optional<PageId> TakeAwaiting(std::uint64_t owner);
    void List(std::uint64_t owner, PageId page);
    void Lose(std::uint64_t owner, PageId page);

private:
    struct Entry {
        bool listed = false;
        bool owing = false;  // noted or awaiting
    };
    struct Relation {
        std::unordered_map<PageId, Entry> pages;
        std::deque<PageId> noted;
        std::deque<PageId> awaiting;
        std::deque<PageId> listed;
        std::uint64_t stamp = 0;
    };
    using Relations = std::unordered_map<std::uint64_t, Relation>;
    // Ordered as `ClaimSlot` searches: a relation's, a length's, by page.
    struct Slot {
        std::uint64_t owner = 0;
        std::uint16_t len = 0;
        PageId page = 0;
        std::uint16_t slot = 0;
        auto operator<=>(const Slot&) const = default;
    };
    // Moved between by node, so a move allocates nothing.
    using Slots = std::set<Slot>;

    // By relation, then by length; a length with none left is erased.
    using HandedSlots = std::map<std::uint64_t, std::map<std::uint16_t, std::vector<VarHeapPtr>>>;

    // Under the latch.
    VarHeapPtr PopHanded(HandedSlots::iterator rel,
                         std::map<std::uint16_t, std::vector<VarHeapPtr>>::iterator slots);
    void TakeOffList(Relation& rel, PageId page);
    void DropIfIdle(Relations::iterator rel, PageId page);
    void CountSlots();
    static constexpr std::size_t kSlotsALatch = 256;
    // What appends asked for, by a hash of relation and length. Two that share
    // a word are handed too many, which the next step takes back.
    static constexpr std::size_t kAskedWords = 1024;
    static std::size_t AskedWord(std::uint64_t owner, std::uint16_t len) noexcept {
        return ((owner * 0x9E3779B97F4A7C15u) ^ (len * 0xC2B2AE3D27D4EB4Fu)) >> 54;
    }

    mutable Latch latch_{LatchKind::kOther};
    Latch* const armed_;
    Relations relations_;
    std::size_t tracked_ = 0;
    Counters counters_;
    std::uint64_t last_served_ = 0;
    std::atomic<std::uint64_t> listed_{0};  // `counters_.listed`, read unlatched
    Slots noted_slots_;
    Slots awaiting_slots_;
    Slots offered_slots_;
    Slots claimed_slots_;
    Slot evicted_;  // the last offer a full table gave up, where the next is looked for
    std::uint64_t slot_stamp_ = 0;
    std::atomic<std::uint64_t> offered_{0};  // `counters_.slots_offered`, read unlatched
    HandedSlots handed_;
    Handed handed_outcome_;
    std::atomic<std::uint64_t> handed_count_{0};  // in `handed_`, read unlatched
    // Any core's, relaxed: a lost count is a slot released instead of handed.
    std::array<std::atomic<std::uint32_t>, kAskedWords> asked_{};
    std::array<std::uint32_t, kAskedWords> expected_{};  // core 0's
    std::function<void()> candidate_seam_for_test_;
};

}  // namespace kds::varheap

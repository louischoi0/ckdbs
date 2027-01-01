#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/latch.hpp"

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
// Nothing here is persisted: a restart loses the lists, and the walk above
// fills a chain's again. A page lost is space, never an answer.
//
// **Concurrency.** One leaf latch over everything, taken under a page's hold
// (`Note`, `Listed`, `Settle`, and `Unlist` but for a failed fetch) and held over no page fetch and no
// other latch. An append reads one relaxed counter first, so a relation with
// nothing listed takes no latch. At one core the latch is not armed. The
// stages' moves - `Owing` to `List` and `Lose` - are core 0's tick alone.

namespace kds::varheap {

class PageReuse {
public:
    // The most pages tracked, every stage counted: 2^20, 8 GiB of them. A page
    // past it is dropped and counted.
    static constexpr std::size_t kMaxPages = std::size_t{1} << 20;

    struct Counters {
        std::uint64_t noted = 0;     // taken in, cumulative
        std::uint64_t dropped = 0;   // refused by a full table, cumulative
        std::uint64_t pending = 0;   // noted or awaiting, now
        std::uint64_t set_back = 0;  // made available to appends, cumulative
        std::uint64_t listed = 0;    // offered to appends, now
        std::uint64_t lost = 0;      // whose look or set-back failed, cumulative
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

    // Under the latch.
    void TakeOffList(Relation& rel, PageId page);
    void DropIfIdle(Relations::iterator rel, PageId page);

    mutable Latch latch_{LatchKind::kOther};
    Latch* const armed_;
    Relations relations_;
    std::size_t tracked_ = 0;
    Counters counters_;
    std::uint64_t last_served_ = 0;
    std::atomic<std::uint64_t> listed_{0};  // `counters_.listed`, read unlatched
    std::function<void()> candidate_seam_for_test_;
};

}  // namespace kds::varheap

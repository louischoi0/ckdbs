#pragma once

#include "kds/base/common.hpp"

// **A statement that gives its core back at a read that would wait** (DE,
// `instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md` DE-Q9,
// DE-Q10; `docs/spec/page.md` §12).
//
// A pool miss is a blocking read on the reactor's thread, and every other
// session of the core waits it out. Two kinds of caller may be refused instead:
// one that sets the arm below - a top-level `SELECT`'s head run inline, and a
// step that makes one call under it (`MissRefusalScope`) - and the yielding
// walk's own leaf fetch, by `PageAccess::kScanNoWait`. Either way the store
// first asks the device for the page without waiting
// (`PageDevice::ReadPageNoWait`) and refuses only where it would wait, with
// `StatusCode::kNotResident`.
//
// **The arm is the calling thread's, for one statement's body.** While it is
// set, every fetch that misses the pool on this thread is such a fetch. The
// dispatcher sets it around the body of a statement it can run again - one
// that writes no page and has handed no row on - and drops it before
// anything that records or writes. A reactor runs one statement at a time
// and the body takes no suspension, so a thread-local is per statement, as
// `insert_placement.hpp`'s structural refusal is.
//
// **The note is what the dispatcher obeys, never the outcome** (DE-Q10,
// `[quiet-wrong]`). Some thirty callers on a statement's path recover from
// a failed fetch - a hint miss falls back to a descent, a failed descent to
// a walk, an unreadable undo step to "decided" - and each would turn a
// refusal into an answer. So the store notes the refusal on the thread
// where it makes it, and a body whose note is set is discarded whole and
// run again, whatever it returned. Set only by an armed refusal: the walk's
// own is read off the status by the walk, which may yield and so may not
// leave a thread's word behind.
//
// Lock protocol: none. Five thread-local words, read and written only by
// the thread they belong to; the arm is read on a fetch's miss branch and
// nowhere on a hit.

namespace kds::storage {

namespace detail {
inline thread_local bool g_miss_refusal_armed = false;
// The first page an armed fetch was refused; `kInvalidPageId` is "no note".
inline thread_local PageId g_miss_refusal_page = kInvalidPageId;
inline thread_local PageId g_parked_read_page = kInvalidPageId;
inline thread_local bool g_reads_watched = false;
inline thread_local std::uint64_t g_waited_reads = 0;
}  // namespace detail

inline void ArmMissRefusal() noexcept { detail::g_miss_refusal_armed = true; }
inline void DisarmMissRefusal() noexcept { detail::g_miss_refusal_armed = false; }
inline bool MissRefusalArmed() noexcept { return detail::g_miss_refusal_armed; }

// The store's, at the refusal. The first page refused is the one kept: it is
// the one the statement meets first when it runs again.
inline void NoteMissRefusal(PageId page_id) noexcept {
    if (detail::g_miss_refusal_page == kInvalidPageId) detail::g_miss_refusal_page = page_id;
}
inline bool MissRefusalNoted() noexcept { return detail::g_miss_refusal_page != kInvalidPageId; }
inline PageId MissRefusalPage() noexcept { return detail::g_miss_refusal_page; }

// **The page a park was just taken for**, named by whoever parked for the
// length of the fetch it makes next - the dispatcher around a statement's
// run-again, the walk around its second fetch. The store books no
// `io.page_read` for that page's read: the park was the event, and the copy
// that follows it is not a second one (DE-R9). Not cleared by
// `ClearMissRefusal`, which a run-again passes through.
class ParkedReadScope {
public:
    explicit ParkedReadScope(PageId page_id) noexcept
        : previous_(detail::g_parked_read_page) {
        detail::g_parked_read_page = page_id;
    }
    ~ParkedReadScope() { detail::g_parked_read_page = previous_; }
    ParkedReadScope(const ParkedReadScope&) = delete;
    ParkedReadScope& operator=(const ParkedReadScope&) = delete;

private:
    PageId previous_;
};
inline PageId ParkedReadPage() noexcept { return detail::g_parked_read_page; }

// **Whether a read made inside it waited for the device** (IO-AF-001, `page.md`
// §12.1): what a loop under a window holds around one row's fetch to learn that its
// pages are cold. Inside it alone the store asks a blocking miss first without
// waiting, so a statement with no row to ask ahead for reads as it always did. A
// page the operating system's cache answered did not wait. One made off changes
// nothing, so a read under it still tells a watch outside it. Never held across a
// suspension: the words are the thread's.
class ReadWatch {
public:
    explicit ReadWatch(bool on) noexcept
        : previous_(detail::g_reads_watched), before_(detail::g_waited_reads) {
        detail::g_reads_watched = previous_ || on;
    }
    ~ReadWatch() { detail::g_reads_watched = previous_; }
    ReadWatch(const ReadWatch&) = delete;
    ReadWatch& operator=(const ReadWatch&) = delete;

    bool waited() const noexcept { return detail::g_waited_reads != before_; }

private:
    bool previous_;
    std::uint64_t before_;
};
// The store's two.
inline bool ReadsWatched() noexcept { return detail::g_reads_watched; }
inline void NoteWaitedRead() noexcept { ++detail::g_waited_reads; }

// Once a statement's note has been read: the note, and the arm with it. The
// dispatcher also drops the arm alone at every statement's head
// (`StageStatement`), so a statement that left it set cannot refuse the
// next one's fetches.
inline void ClearMissRefusal() noexcept {
    detail::g_miss_refusal_armed = false;
    detail::g_miss_refusal_page = kInvalidPageId;
}

// **The arm for one call and not a statement's body** (PLAN-AE-002-S1, a gather's
// step; PLAN-AF-001-S4, the decode of a search's row), dropped
// with its note on every way out `[quiet-wrong]`: a note left on the thread is
// obeyed by the next statement's end, which discards that statement's outcome
// and runs it again - an `INSERT` twice. `refused()` is read inside the scope.
class MissRefusalScope {
public:
    explicit MissRefusalScope(bool arm) noexcept {
        ClearMissRefusal();
        if (arm) ArmMissRefusal();
    }
    ~MissRefusalScope() { ClearMissRefusal(); }
    MissRefusalScope(const MissRefusalScope&) = delete;
    MissRefusalScope& operator=(const MissRefusalScope&) = delete;

    // The page a fetch was refused for, or `kInvalidPageId`.
    PageId refused() const noexcept { return MissRefusalPage(); }
};

}  // namespace kds::storage

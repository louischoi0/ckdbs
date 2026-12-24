#include "kds/wal/stamp_audit.hpp"

#include <array>
#include <atomic>
#include <cstddef>

namespace kds::wal {

#ifndef NDEBUG
namespace {

// A thread's pages owed a stamp, each at the highest LSN appended for it: a
// stamp at or past that clears the page. A mutation appends and stamps a
// page or two before its next suspension point, so a few slots are plenty;
// past them a page is counted as an overflow that never clears, which the
// audit then reports - a thread with that many pages unstamped is the
// finding.
struct Note {
    PageId page = kInvalidPageId;
    Lsn lsn = kNoLsn;
};
constexpr std::size_t kNotes = 16;
struct Notes {
    std::array<Note, kNotes> at{};
    std::size_t used = 0;
    bool overflowed = false;
};
thread_local Notes t_notes;

// KG-534's third premise: set by an engine thread that is no reactor, and
// the records naming a page such a thread appended. The count is the
// process's, since the thread that reads it is never the one that moved it.
thread_local bool t_off_reactor = false;
std::atomic<std::uint64_t> g_off_reactor_page_appends{0};

}  // namespace

// Every record kind that writes a page is stamped before its appender
// suspends, `PAGE_INIT` included since WAL-AF-002-S2 (its page is stamped
// whole, `PageStore::StampWholePage`).
void NoteAppendAwaitingStamp(RecordType type, PageId page, Lsn lsn) noexcept {
    if (page == kInvalidPageId) return;
    // These two name a cabin page and change no byte of it: nothing stamps
    // it, and nothing is owed.
    if (type == RecordType::kAssertPending || type == RecordType::kAssertDrop) return;
    // The finding is the append itself, stamped after or not: no suspend
    // audit runs on this thread to ask for the stamp.
    if (t_off_reactor) g_off_reactor_page_appends.fetch_add(1, std::memory_order_relaxed);
    Notes& n = t_notes;
    for (std::size_t i = 0; i < n.used; ++i) {
        if (n.at[i].page == page) {
            if (lsn > n.at[i].lsn) n.at[i].lsn = lsn;
            return;
        }
    }
    if (n.used == kNotes) {
        n.overflowed = true;
        return;
    }
    n.at[n.used++] = Note{page, lsn};
}

void NoteStamp(PageId page, Lsn lsn) noexcept {
    Notes& n = t_notes;
    for (std::size_t i = 0; i < n.used; ++i) {
        // A stamp at `lsn` covers every record of the page at or below it.
        if (n.at[i].page == page && n.at[i].lsn <= lsn) {
            n.at[i] = n.at[--n.used];
            return;
        }
    }
}

bool AppendAwaitsStampOnThisThread() noexcept { return t_notes.used != 0 || t_notes.overflowed; }

void ResetStampAuditForTest() noexcept { t_notes = Notes{}; }

void DeclareOffReactorThread() noexcept { t_off_reactor = true; }

std::uint64_t OffReactorPageAppends() noexcept {
    return g_off_reactor_page_appends.load(std::memory_order_relaxed);
}

void ResetAppendThreadAuditForTest() noexcept {
    g_off_reactor_page_appends.store(0, std::memory_order_relaxed);
}

#else

void NoteAppendAwaitingStamp(RecordType, PageId, Lsn) noexcept {}
void NoteStamp(PageId, Lsn) noexcept {}
bool AppendAwaitsStampOnThisThread() noexcept { return false; }
void ResetStampAuditForTest() noexcept {}
void DeclareOffReactorThread() noexcept {}
std::uint64_t OffReactorPageAppends() noexcept { return 0; }
void ResetAppendThreadAuditForTest() noexcept {}

#endif

}  // namespace kds::wal

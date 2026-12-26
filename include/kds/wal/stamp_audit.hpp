#pragma once

#include <cstdint>

#include "kds/base/common.hpp"
#include "kds/wal/record.hpp"

// **The fuzzy dirty table's premise, checked** (DZ-S1, the DZ order's §2
// item 2): no core yields between a record's append and its page's stamp.
// DO's §5a and its DZ-S0 re-read both rest on it - a record appended and not
// yet stamped is a change a dirty-table walk cannot see in its page's recLSN
// - and before DZ the code stated it and nothing checked it
// (`known-gaps.md`, "The frame table's structure latch (DO)").
//
// A thread notes each record it appends that names a page
// (`WalManager`'s appends), and the store's `StampPageLsn` and `StampWholePage` clear the notes
// its stamp covers. The executor's suspend audit (`exec/step_vm.hpp`) asks
// `AppendAwaitsStampOnThisThread` at every coroutine suspension, so a
// suspension between the two is recorded as the audit's other findings are:
// in debug builds, read by a test, never fatal (`sched/coro.cpp`'s rule).
//
// Every record kind that changes the page it names is noted, `PAGE_INIT`
// included since WAL-AF-002-S2. Release builds note nothing and answer false.
//
// **The appender's thread, checked** (`known-gaps.md` KG-534's third
// premise): the check above is asked where a coroutine suspends, so it
// covers a record only if the thread that appended it is one that runs
// tasks - a core's reactor - or the thread that mounts and shuts down, where
// no cadence checkpoint runs. The engine's other threads - the WAL writer,
// the segment preparer, the data syncer's two, the disk queue's, the
// archiver, a backup's worker - suspend nothing and exclude no core's
// checkpoint task, so a record naming a page appended by one of them would
// sit unstamped where nothing looks. Each declares itself at its entry
// (`DeclareOffReactorThread`); an append naming a page on a declared thread
// is counted for the process (`OffReactorPageAppends`) and makes every
// reactor's suspend audit report it from then on. A thread nobody declared
// is not told from a reactor: a new `std::thread` in the engine declares
// itself or is a reactor. Debug builds only, as above.

namespace kds::wal {

void NoteAppendAwaitingStamp(RecordType type, PageId page, Lsn lsn) noexcept;
void NoteStamp(PageId page, Lsn lsn) noexcept;
bool AppendAwaitsStampOnThisThread() noexcept;
// Drops this thread's notes: a test's, after it provoked one.
void ResetStampAuditForTest() noexcept;

// This thread is one of the engine's that is no reactor: called once, first
// thing, by the thread's own entry function.
void DeclareOffReactorThread() noexcept;
// How many records naming a page a declared thread appended, process-wide.
std::uint64_t OffReactorPageAppends() noexcept;
// Zeroes the count: a test's, after it provoked one.
void ResetAppendThreadAuditForTest() noexcept;

}  // namespace kds::wal

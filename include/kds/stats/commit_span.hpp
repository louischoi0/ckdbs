#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// **The spans of a parked commit's wait** (GC-S1,
// `instructions/v3.6.0/workorder-gc-commit-wait-outside-the-sync.md` §0;
// `docs/spec/wait-events.md`, `commit.wal_flush`). A commit that parks on its
// durable point waits on five things in turn, and `commit.wal_flush` is their
// sum. Each span ends at an instant some thread stamps where it happens:
//
//   w1_drain      the park, to the commit's core running its drain - or to
//                 the start of the device write that carried the commit's
//                 record, where a flush that was not that drain took it
//                 first (another core's, a ring-full appender's, a roll's).
//   w2_flush      to the end of that device write: the drain's wait on the
//                 stream latch, its wait for another thread's write in
//                 flight, and the write.
//   w3_sync_wait  to the start of the device sync whose published durable
//                 point covers the record: a sync in flight is waited out,
//                 and the writer thread is woken.
//   w4_sync       that sync, from the syncing thread's call to its return
//                 (the sync gate's wait included).
//   w5_resume     the sync's return, to the parked task's resume.
//
// The names are the `span` column of `sys.commit_wait_spans` and the infix
// of `SHOW META`'s `cwf_<span>_*` fields.

namespace kds::stats {

enum class CommitSpan : std::uint8_t {
    kDrain = 0,
    kFlush,
    kSyncWait,
    kSync,
    kResume,
    kCount,
};

inline constexpr std::size_t kCommitSpanCount = static_cast<std::size_t>(CommitSpan::kCount);

inline constexpr std::array<const char*, kCommitSpanCount> kCommitSpanNames = {
    "w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume",
};
static_assert(kCommitSpanNames.back() != nullptr, "a CommitSpan without a name");

}  // namespace kds::stats

#pragma once

#include <cstdint>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/manager.hpp"

// **The retire of one key's tombstone, found by its key** (BH-R6 phase 2,
// BH-R7; `instructions/v3.0.0/workorder-bh-purge-key.md`). The primitive
// the statement `PURGE FROM` was built on; that statement is gone
// (KEY-AA-001-S4) and its one caller in the engine is an `INSERT` naming a
// declared-Keystone heap's deleted key (`CommandDispatcher::
// FreeHeapTombstone`, KEY-AA-001-Q12 (a)). A btree's tombstones are retired
// through `exec/tombstone_retire.hpp`, under the same rules.
//
// Protocol, in order, and the order is the correctness:
//
//   1. `HoldTombstone` holds the key's page exclusive - a btree's leaf, a
//      heap's data page through its Keystone index (DN-Q6 (a)) - and hands
//      its slot back if it is still the tombstone `deleter_trx_id` stamped -
//      otherwise the key is skipped (PU12). The version's spills are read
//      from its bytes before anything is written.
//   2. The slot is retired, and `SLOT_RETIRE` at `wal::kNoTxnId` appended,
//      **under that hold**
//      (AT-S21), so a named `INSERT` that places the key after the retire
//      logs after it too.
//   3. The hold is released, and the values the retired version named are
//      added to `retired`: the caller releases them (`ReleaseRetiredSpills`),
//      any time after this returns.
//
// **Retire first, release second, and never the reverse** (`[quiet-wrong]`):
// a crash after a release and before the retire would leave the tombstone
// standing, and a re-run would release its spills a second time - by then
// possibly another value's. A crash between the two leaks that row's
// spills, which is the stated gap.
//
// Both records carry `kNoTxnId`, so analysis never counts them as a
// loser's and undo never reverses them (`analysis.cpp`); redo applies each
// with today's applier. No record kind is added.
//
// The caller has judged the key (RT1: committed deleter, resolved for
// every reader) and holds the relation's `IX`; this function judges
// nothing but the slot's identity.

namespace kds::exec {

// **How long a statement waits for a row it may not write yet** (PU4, PU5,
// BH-Q3 (a); `DispatchOutcome::purge_wait`, set by `PURGE DROPPED COLUMNS`
// and by an autocommit `INSERT` naming a heap's deleted key): an undecided
// writer, or a reader whose snapshot predates the key's delete. A constant
// with no configuration key, and deliberately not
// `lock_wait_fault_net_ms`: that bounds a lost wake and logs its firing as
// a fault, while an open older snapshot is the ordinary case this waits
// out. 1 s, after which the statement is refused `TxnConflict` naming the
// key.
inline constexpr std::uint64_t kPurgeHorizonWaitNs = 1'000'000'000;

enum class PurgeOutcome : std::uint8_t {
    kPurged = 0,
    kSkipped = 1,  // absent, or no longer the judged tombstone
};

StatusOr<PurgeOutcome> PurgeKey(storage::PageStore& store, wal::WalManager* wal,
                                const catalog::TableAccess& access, std::uint64_t id,
                                std::uint64_t deleter_trx_id,
                                std::vector<SpillRef>& retired);

}  // namespace kds::exec

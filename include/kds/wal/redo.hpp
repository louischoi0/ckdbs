#pragma once

#include <cstdint>
#include <set>
#include <span>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/function_ref.hpp"
#include "kds/base/status.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/wal/analysis.hpp"
#include "kds/wal/log_device.hpp"

// Recovery's redo phase (docs/spec/wal.md §12-2,
// docs/workplan-wal-recovery.md RC03): replay the log forward from the
// redo start so the pages hold exactly what they held at the crash -
// **uncommitted changes and undo pages included**, because that state is
// what the undo phase then rolls back from.
//
// ---- The one rule that makes this safe ----------------------------------
//
// RV5: a record is applied iff `record.lsn > page_lsn` of the page it
// names, and applying it stamps `page_lsn = record.lsn`. That is the whole
// of idempotence - no second mechanism, no per-record sequence numbers -
// and it is what lets recovery be interrupted and re-run at any point,
// including by a crash during recovery itself.
//
// Every applier is additionally written to be a no-op on re-application at
// the page level, so the property holds even where the gate would not save
// it (a page whose LSN was lost, a hand-built test). That is deliberate
// belt-and-braces: `page_lsn` is one uint64 in a header that a torn write
// can damage, and the FPI heals the page but the gate is what decides
// whether to reach for it.
//
// ---- Redo places at NAMED positions, never at "wherever" ----------------
//
// Every applier writes at the slot or offset the record names, because
// those positions are **durably referenced elsewhere**: an undo record
// names `(target_page_id, target_slot)`, a tuple's spilled cell names
// `(page_id, slot)` in the var-heap, and a trail entry names
// `(page_id, slot)` advisorily. A replay that re-derived positions by
// appending "wherever the page ends" would reproduce the bytes and break
// every one of those references.
//
// The primitives: `PageView::RedoWriteTuple`, `varheap::PageWriteAt`,
// `UndoPageWriteAt`.
//
// ---- What this phase deliberately does not do ---------------------------
//
// It does not decide visibility, roll anything back, or touch an advisory
// structure. Waystone pages are headerless and are never a replay target
// (`page.md` §1); Cabins declare themselves unobserved after a restart
// (`cabin.md` §9); both are RV7. The assertion records are recognised
// and **left to assertion recovery** (RC07, `exec/assertion_recover.hpp`),
// which replays them from the last checkpoint; redo passes over them.

namespace kds::wal {

struct RedoStats {
    std::uint64_t records = 0;        // records the scan handed to redo
    std::uint64_t applied = 0;        // records whose effect was written
    std::uint64_t skipped_by_lsn = 0; // already reflected on the page (RV5)
    std::uint64_t page_images = 0;    // images restored, verbatim or packed
    std::uint64_t pages_created = 0;  // pages the log named and the store lacked
    std::uint64_t no_page = 0;        // records with no page target (txn, checkpoint)

    // Pages that failed to load with a checksum error and were healed by an
    // image in the range - whether or not a record before the image met the
    // tear first. `page.md` §10's division of labour, counted: the checksum
    // detects, the image heals.
    std::uint64_t pages_healed = 0;
};

// **Redo, one record at a time**, over a store the caller owns: `Redo` runs
// it over a mount's range, and a standby over each segment as it arrives
// (`server/standby_replay.hpp`). Records are handed over in stream order;
// one handed twice is passed over by `page_lsn`.
//
// `assertion_pages`: also apply the page half of the `ASSERT_*` records,
// under the same gates and the same stamp. A mount leaves them to assertion
// recovery, which walks from the anchor it recovers from; a standby moves
// that anchor past them, so nothing after it would write those entries.
class RedoPass {
public:
    RedoPass(storage::PageStore& store, bool assertion_pages) noexcept
        : store_(store), assertion_pages_(assertion_pages) {}

    Status Visit(const DecodedRecord& record);

    // `Corruption`, naming a page, while one that failed its checksum has
    // met no whole-page record since (page.md §10).
    Status CheckHealed() const;

    const RedoStats& stats() const noexcept { return stats_; }

private:
    Status ApplyPage(const DecodedRecord& record, PageId page_id, bool is_image,
                     FunctionRef<Status(std::span<std::byte, kPageSize>)> apply);
    StatusOr<const std::byte*> Admit(PageId page_id, Lsn lsn, storage::PageRef& ref);
    Status RedoUpdateRow(const DecodedRecord& record, bool rebuilt);

    storage::PageStore& store_;
    const bool assertion_pages_;
    RedoStats stats_;
    // Pages the store could not load because their checksum failed. Their
    // records are skipped until an FPI restores them; one still here when
    // the scan ends is the failure the FPI was supposed to prevent.
    std::set<PageId> poisoned_;
    // Rebuilt payloads: a packed row record's, and an UPDATE_ROW's two parts.
    std::vector<std::byte> row_payload_;
    std::vector<std::byte> update_undo_payload_;
    std::vector<std::byte> update_row_payload_;
};

// The page half of an `ASSERT_RESERVE`, `_BUILD`, `_COMMIT` or `_ROLLBACK`,
// onto the Bound Cabin page its envelope names. One body for the two that
// write it: `RedoPass`, and the fold that also rebuilds the directory
// (`exec/assertion_replay.hpp`).
Status ApplyAssertionPage(std::span<std::byte, kPageSize> page, const DecodedRecord& record);

// Replays `analysis`'s range onto `store`.
//
// Fails with Corruption when a record cannot be applied to the page it
// names - a slot past a dense directory, a var-heap value changing length,
// an index entry that does not land where the record says. Each of those
// means the log and the store are not describing the same database, which
// is a mount to refuse rather than a prefix to accept (`txn.md` §8).
//
// A page that fails to load with a checksum error is **held** rather than
// failed on: its records are skipped until an FPI restores it, and only if
// the scan ends with one still poisoned is that Corruption. That ordering
// is why the FPI exists.
//
// Redo writes no stream stamp (page.md section 2b): a formatted page's
// flags word is 0.
//
// **What the caller owes: a redo start at or above the scan start**
// (`analysis.redo_start_lsn >= analysis.scan_start_lsn`), which
// `RecoverCore` floors it to (BC-R2). Analysis enters every page a record
// in its scan names at that record's LSN or below - a page's entry is its
// first nonzero LSN, and a `CHECKPOINT_BEGIN`'s recLSN is below the BEGIN -
// so no record read from the scan start on is below its page's entry, and
// redo keeps no filter by `dirty_pages`: `page_lsn` alone decides. Below
// the scan start analysis has read nothing, and an unfloored caller - a
// test - has a record there applied or passed over by `page_lsn` alone,
// whatever became of its page since: one freed is re-created by a
// `PAGE_INIT` or an image and refuses redo under any other record, and one
// given to something else is written over.
StatusOr<RedoStats> Redo(LogDevice& device, std::uint32_t core_id, storage::PageStore& store,
                         const AnalysisResult& analysis);

// **An UPDATE_ROW as the two records it stands for** (WAL-AE-001, proof §3):
// an UNDO_WRITE naming the undo page and a HEAP_OVERWRITE naming the data
// page, each at the record's LSN, their payloads rebuilt into `undo_buf` and
// `row_buf` byte for byte as today's writer appends them. `record` is kind
// 42 (a packed one is taken through `AsRowRecord` first). Refuses
// `Corruption`, naming the LSN, every payload R5's first check refuses - not
// one encoding, an undo type other than `kOverwrite`, a `kNoTxnId` writer, an
// undo page that is the data page, a record the undo page's own checks
// refuse (`txn::CheckUndoWriteAt`) - so the caller lays neither page.
struct UpdateRowPair {
    DecodedRecord undo;
    DecodedRecord row;
    std::uint16_t slot = 0;
    std::uint16_t tuple_len = 0;
    std::uint64_t tuple_key = 0;     // what the slot's Keystone id must be (Q3)
    std::uint64_t prior_trx_id = 0;  // what the slot's trx_id must be (Q3)
};
// `rebuilt`: `record` is a PACKED_UPDATE_ROW or a DELTA_UPDATE_ROW as
// `AsRowRecord` handed it back, its payload unpadded (`DecodeUpdateRow`).
StatusOr<UpdateRowPair> SplitUpdateRow(const DecodedRecord& record, std::vector<std::byte>& undo_buf,
                                       std::vector<std::byte>& row_buf, bool rebuilt = false);

}  // namespace kds::wal

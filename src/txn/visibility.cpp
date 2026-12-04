#include "kds/txn/visibility.hpp"

#include <string>

#include "kds/base/cycle_guard.hpp"

namespace kds::txn {

StatusOr<Visibility> ResolveThroughUndo(const ReadView& view, UndoLog& undo,
                                         std::uint64_t trx_id, bool deleted,
                                         std::uint64_t undo_ptr, std::uint64_t tuple_key,
                                         std::vector<std::byte>& payload) {
    // The loop is txn.md section 4.3 step 4, and it re-enters at step 2
    // every time - which is why Classify() is called on the *stepped-back*
    // state rather than the predicate being reimplemented here. Bounded by a
    // cycle check, not a length (the audit's G21; `UndoLog::Walk` says why
    // the check is sound here).
    CycleGuard<std::uint64_t> guard(undo_ptr);
    while (undo_ptr != kNoUndoPtr) {
        auto version = undo.Read(undo_ptr);
        if (!version.ok()) return version.status();
        // Before the image is taken: a record about another row is not a
        // version of this one (visibility.hpp).
        if (version.value().tuple_key != tuple_key) {
            return Status::Corruption("undo chain of the row with tuple key " +
                                      std::to_string(tuple_key) + " reached a record of tuple key " +
                                      std::to_string(version.value().tuple_key) + " at " +
                                      std::to_string(undo_ptr));
        }

        switch (version.value().type) {
            case UndoRecordType::kOverwrite:
                // The record carries the bytes as they were before this
                // version overwrote them.
                payload.assign(version.value().image.begin(), version.value().image.end());
                deleted = false;
                break;
            case UndoRecordType::kDeleteMark:
                // **Keep the current payload.** A delete-mark changes no
                // tuple bytes, and if a later overwrite changed them, the
                // newer undo record already restored them on the way down.
                deleted = false;
                break;
            case UndoRecordType::kInsertOver:
                // **The version before this one was a tombstone** (KEY-AA-001,
                // proof IO-3): its bytes, its deleter as the writer, and the
                // delete flag set. `Classify` below then answers "no row" to
                // a view that sees the deleter, and walks on - through the
                // delete's own record, which clears the flag - for one that
                // does not.
                payload.assign(version.value().image.begin(), version.value().image.end());
                deleted = true;
                break;
            case UndoRecordType::kInsert:
            case UndoRecordType::kVarHeapAppend:
                // The version did not exist before this record. An insert's
                // record is written (section 3.6) and reached through its
                // transaction's chain alone: the slot is not stamped with
                // it, so no version walk follows a link to one, and a
                // var-heap append names a value, not a row. Answered here
                // so a link that did reach one reads "nothing before".
                return Visibility::kNoVersion;
            case UndoRecordType::kInvalid:
                return Status::Corruption("undo record at " + std::to_string(undo_ptr) +
                                          " has the invalid type");
        }

        trx_id = version.value().prior_trx_id;
        undo_ptr = version.value().prior_undo_ptr;
        const Visibility verdict = Classify(view, trx_id, deleted, undo_ptr);
        if (verdict != Visibility::kNeedsUndoWalk) return verdict;

        // **Only a link the walk follows is asked of the guard** (EP): a
        // link whose writer the view sees may be stale, even self-naming
        // (`undo_log.hpp`'s purge note).
        if (guard.Revisits(undo_ptr)) {
            return Status::Corruption("undo chain revisits the record at " +
                                      std::to_string(undo_ptr) + "; the links are cyclic");
        }
    }

    // Unreachable through Classify(), which answers kNoVersion for a
    // kNoUndoPtr chain end. Stated rather than assumed: reaching here means
    // the loop's exit condition and the predicate disagree.
    return Visibility::kNoVersion;
}

}  // namespace kds::txn

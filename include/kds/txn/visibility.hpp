#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/txn/read_view.hpp"
#include "kds/txn/undo_log.hpp"

// The visibility predicate: which version of a tuple a read view is
// entitled to (docs/spec/txn.md section 4.3).
//
// ---- Two phases, and the reason is structural ----------------------------
//
// docs/spec/parser-v2.md I15 R1 forbids a page-frame span being live across a
// nested page fetch, and stepping back an undo record *is* a page fetch.
// The step VM decodes under exactly such a span (`PageSpanGuard`), so a
// predicate that walked undo where it is called from would break R1 on
// every invisible row.
//
// So the predicate is split where the span is:
//
//   Classify()          no page fetch, safe under a live span. Answers
//                       outright for the common case and otherwise says
//                       "this needs the chain".
//   ResolveThroughUndo() the walk, run after the span is released.
//
// **The copy is only paid when the answer is not already known.** A tuple
// whose writer is visible - which is every row of a single-transaction
// workload, and every catalog row forever - is decided by Classify() with
// no copy and no fetch: a bootstrap row or the view's own writer costs one
// comparison, a writer below the instance's floor one atomic load, and a
// writer above it one latched window lookup (`read_view.hpp`, AN-S2) - once
// per writer, not per row, on the step VM's walk (`VisibilityMemo`). Only
// an invisible writer pays for the scratch copy, and the copy is a fixed
// number of bytes because invariant 13 makes a row's size a schema
// constant.
//
// ---- Every chain terminates -----------------------------------------------
//
// At an always-visible trx_id == 1 version or at undo_ptr == 0 (a kInsert
// record is not on a version chain: its slot is not stamped with it). The cycle check `UndoLog::Walk` and this walk share is the
// backstop for a damaged chain, not the normal exit; a long chain is not one.

namespace kds::txn {

enum class Visibility : std::uint8_t {
    // This version is the one the view sees; its payload is the tuple's
    // own bytes, untouched.
    kVisible,
    // No version of this tuple is visible to this view. The row does not
    // exist as far as the statement is concerned.
    kNoVersion,
    // Undecidable without the undo chain. The caller must release its page
    // span, copy the tuple out, and call ResolveThroughUndo().
    kNeedsUndoWalk,
};

// Phase 1's three answers, given whether the view can see the writer. The
// one body both Classify() forms below share, so the step VM's memoized form
// and the UPDATE/DELETE path's live one cannot drift apart.
inline Visibility ClassifyFor(bool writer_visible, bool deleted, std::uint64_t undo_ptr) {
    if (writer_visible) {
        // The version exists iff it is not delete-marked. A delete-mark by
        // a writer I can see is a row that is gone for me.
        return deleted ? Visibility::kNoVersion : Visibility::kVisible;
    }
    if (undo_ptr == kNoUndoPtr) {
        // An insert by a writer I cannot see, with nothing before it:
        // "invisible writer, no predecessor" already means "no visible
        // version". An insert's undo record exists for its transaction's
        // chain (section 3.6) and the slot is not stamped with it. **An
        // insert placed over a tombstone is stamped** (`kInsertOver`), so it
        // never reads as this case: a version does lie before it.
        return Visibility::kNoVersion;
    }
    return Visibility::kNeedsUndoWalk;
}

// Phase 1 (txn.md section 4.3 step 2 and 3). No page fetch, safe to call
// with a page span live. **Not pure**: a writer at or above the floor costs
// the view one latched window lookup (`read_view.hpp`) - but still no
// fetch, which is the property the span rule needs.
inline Visibility Classify(const ReadView& view, std::uint64_t trx_id, bool deleted,
                           std::uint64_t undo_ptr) {
    return ClassifyFor(view.Visible(trx_id), deleted, undo_ptr);
}

// Convenience over a tuple the caller already read. Same phase-1 contract:
// no fetch, safe under a span.
inline Visibility Classify(const ReadView& view, const heap::PageView::Tuple& tuple) {
    return Classify(view, tuple.trx_id, tuple.deleted, tuple.undo_ptr);
}

// **`ReadView::Visible`, remembered for one view** (CA,
// `instructions/v3.4.0/workorder-ca-background-advisory-optimizer.md` §7).
// A writer at or above the floor costs the view a lookup under the
// instance's one window latch, and a walk meets the same few writers row
// after row - a bulk load's rows share one `trx_id` per batch - so the
// latch was being taken once per row for an answer it gave the previous
// row.
//
// **Sound because a view's answer for a writer does not change**
// (`read_view.hpp`; `instance_visibility.hpp`, AN-R9): every commit at or
// below `snapshot_lsn` was in the window when the view was minted, every
// commit after it lands above it, and the floor passes an entry above a
// live snapshot only once no registered view needs it. So the first answer
// is the answer, and remembering it is the predicate. **An unregistered
// view is no exception in the memo's direction**: its live answer can move
// false -> true when the floor passes a writer that committed after its
// snapshot, and the frozen first answer is then the one its snapshot is
// entitled to.
//
// One memo per view and per caller: it is never shared between threads,
// and a holder that takes another view takes another memo.
class VisibilityMemo {
public:
    bool Visible(const ReadView& view, std::uint64_t trx_id) {
        for (const Entry& entry : entries_) {
            if (entry.trx_id == trx_id) return entry.visible;
        }
        const bool visible = view.Visible(trx_id);
        entries_[next_] = Entry{trx_id, visible};
        next_ = (next_ + 1) % kEntries;
        return visible;
    }

private:
    // Four writers: one statement's rows rarely span more at once, and a
    // miss costs only the lookup the memo would have saved.
    static constexpr std::size_t kEntries = 4;
    // An empty slot holds the always-visible id's answer, which is every
    // view's (`read_view.hpp`), so it is never a wrong one.
    struct Entry {
        std::uint64_t trx_id = kAlwaysVisibleTrxId;
        bool visible = true;
    };
    Entry entries_[kEntries]{};
    std::size_t next_ = 0;
};

// Classify() through a memo: the same three answers, the window asked once
// per writer rather than once per row.
inline Visibility Classify(const ReadView& view, VisibilityMemo& memo,
                           const heap::PageView::Tuple& tuple) {
    return ClassifyFor(memo.Visible(view, tuple.trx_id), tuple.deleted, tuple.undo_ptr);
}

// Phase 2 (txn.md section 4.3 step 4). Called only after Classify()
// answered kNeedsUndoWalk **and with no span into the tuple's page live**
// (R1): the tuple's bytes are copied into `payload` first, since the walk
// fetches undo pages. A pin or latch on the page may stay held where the
// caller's latch order allows an undo page after it - UPDATE's and
// DELETE's row walk holds its leaf (`WriteWalk::Qualify`, F4).
//
// `payload` is in/out: on entry it holds a copy of the tuple's own payload
// bytes; on return, if the result is kVisible, it holds the visible
// version's. It is the caller's reusable scratch buffer - a step VM
// keeps one across rows, so a scan that never walks allocates nothing.
//
// `trx_id`, `deleted` and `undo_ptr` are the tuple's, as Classify() saw
// them, and `tuple_key` is its Keystone id.
//
// **Every record the walk reads must be about `tuple_key`** (EX-S1; txn.md
// section 3.7): one that names another row is `Corruption`, never a
// version. A view registered with the horizon cannot meet one - no record
// it can follow a link to is recycled (`undo_log.hpp`'s purge note). The
// foreign key reverse check's view registers nothing and walks after its
// leaf visit, so the head it carries can name a page a growth has recycled
// since (`exec/fk_check.cpp`); the comparison refuses that read when the
// record is another key's. A record carries no relation, so a record of
// another relation's row with the same Keystone id is not told apart here:
// that caller brackets the walk with the undo recycle epoch
// (`UndoLog::RecycleEpoch`) and trusts no answer of it, this `Corruption`
// included, when a page was reused in between (KG-051).
StatusOr<Visibility> ResolveThroughUndo(const ReadView& view, UndoLog& undo,
                                         std::uint64_t trx_id, bool deleted,
                                         std::uint64_t undo_ptr, std::uint64_t tuple_key,
                                         std::vector<std::byte>& payload);

// ---- Check visibility (docs/spec/foreign-keys.md §4) ---------------------
//
// What a **constraint check** is entitled to see, which is not what a reader
// is. A foreign key check cannot read at the statement snapshot: a parent
// committed-deleted after that snapshot was taken must still fail the check
// (latest-state semantics, as in commercial engines), and an in-flight
// writer must be *seen* rather than looked through, so the check can fail
// fast instead of blocking (F3).
//
// **It never walks the undo chain, and that is what makes it small.** The
// latest state of a tuple is the version on its page; older versions are by
// definition not the latest. So this is a pure function of the three header
// fields, safe under a live page span, with no phase 2 and no scratch copy.
//
// It is *not* Classify with a different view, and the case that proves it is
// an in-flight **insert** of the parent: `undo_ptr == 0` under an invisible
// writer, which Classify answers kNoVersion - correct for a reader, since no
// version is visible - and which a check must answer kBusy, because the row
// may well be there a moment from now. That single disagreement is why this
// is a sibling function rather than a flag on the other one.
//
// The caller supplies a view minted **at check time**
// (TransactionManager::MintCheckView), not the statement's. Under such a view
// "not visible" means "in flight right now", which is exactly the question
// F3 asks. A transaction's own uncommitted writes stay visible through
// `own_trx_id`, so a check inside a transaction judges by that
// transaction's own pending image with no special case here.
enum class CheckVerdict : std::uint8_t {
    // A row is there, at latest state.
    kLive,
    // No row is there: never inserted, or delete-marked by a writer this
    // view can see.
    kAbsent,
    // Another transaction is writing this row and has not resolved. The
    // answer depends on how it ends. F3 refused on it, there being nothing
    // to wait *on* under a cooperative single-writer core; since AO-S3 the
    // caller waits for the writer's decide and asks again (`fk_check.hpp`).
    kBusy,
};

// `undo_ptr` is deliberately absent from the parameter list: latest state
// never consults it. See the note above.
inline CheckVerdict CheckVisibility(const ReadView& view, std::uint64_t trx_id, bool deleted) {
    if (!view.Visible(trx_id)) return CheckVerdict::kBusy;
    return deleted ? CheckVerdict::kAbsent : CheckVerdict::kLive;
}

inline CheckVerdict CheckVisibility(const ReadView& view, const heap::PageView::Tuple& tuple) {
    return CheckVisibility(view, tuple.trx_id, tuple.deleted);
}

// What a reader carries: the view, and the log it steps back through. One
// struct because the two are useless apart - a view with no log cannot
// resolve an invisible writer, and a log with no view has no question to
// answer.
//
// The default is the pre-MVCC engine exactly: every writer visible, no log
// needed, no copy ever taken. That is what lets the predicate be wired into
// the read path without changing a single existing reply.
struct Snapshot {
    ReadView view = ReadView::Everything();

    // Null is legal only while `view` admits every writer. A view that
    // needs the chain with no log to walk is a caller error, and the
    // reader below reports it rather than guessing.
    UndoLog* undo = nullptr;
};

}  // namespace kds::txn

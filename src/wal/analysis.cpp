#include "kds/wal/analysis.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "kds/wal/log_scanner.hpp"
#include "kds/wal/payload.hpp"

namespace kds::wal {

Lsn RedoStartFrom(Lsn floor_lsn, const std::map<PageId, Lsn>& dirty_pages) noexcept {
    Lsn out = floor_lsn;
    for (const auto& [page_id, rec_lsn] : dirty_pages) {
        (void)page_id;
        // Zero means "dirty but described by no record" - skipped, never
        // min()ed in (wal.md §11-3).
        if (rec_lsn != 0) {
            out = std::min(out, rec_lsn);
        }
    }
    return out;
}

Lsn RedoStartFrom(Lsn floor_lsn, std::span<const CheckpointDirtyPage> dirty_pages) noexcept {
    Lsn out = floor_lsn;
    for (const CheckpointDirtyPage& page : dirty_pages) {
        if (page.rec_lsn != 0) {
            out = std::min(out, page.rec_lsn);
        }
    }
    return out;
}

// **A page's entry is its first nonzero LSN in the scan.** 0 means "no
// recLSN", exactly as the store treats it (`device_page_store.cpp`'s
// stamp adopts the first record after a 0), so a 0 from a
// `CHECKPOINT_BEGIN` gives way to the next LSN that reaches the page;
// kept, the page would pull nothing into the redo start (`wal.md` §12-1).
void AnalysisFold::NoteDirty(PageId page_id, Lsn lsn) {
    auto [it, inserted] = out_.dirty_pages.emplace(page_id, lsn);
    if (!inserted && it->second == 0) it->second = lsn;
}

// The newest unlink of a page wins: an older one of the same id is of a
// leaf freed and reused since.
void AnalysisFold::NotePending(PageId page_id, Lsn lsn) {
    if (page_id == kInvalidPageId) return;
    auto [it, inserted] = out_.pending_leaves.emplace(page_id, lsn);
    if (!inserted && it->second < lsn) it->second = lsn;
}

// Seen as a loser until a terminal record says otherwise. Never
// downgrades an outcome: a transaction that committed does not become
// a loser because a later record still names it.
void AnalysisFold::NoteTxn(std::uint64_t txn_id, TxnOutcome outcome, Lsn lsn) {
    if (txn_id == kNoTxnId) {
        return;
    }
    out_.max_txn_id = std::max(out_.max_txn_id, txn_id);
    auto [it, inserted] = out_.transactions.emplace(txn_id, TxnState{outcome, 0, lsn, 0});
    if (outcome != TxnOutcome::kLoser) it->second.decided_lsn = lsn;
    if (inserted || outcome == TxnOutcome::kLoser) {
        return;
    }
    it->second.outcome = outcome;
}

// RV10's chain head. Always overwritten rather than kept, because the
// scan is forward and the newest record this transaction wrote is the
// one undo must start from - the checkpoint's value is a seed for
// whatever it wrote *before* the scan, not a better answer than a
// record inside it.
void AnalysisFold::NoteUndoHead(std::uint64_t txn_id, std::uint64_t ptr) {
    if (txn_id == kNoTxnId || ptr == 0) {
        return;
    }
    out_.transactions[txn_id].last_undo_ptr = ptr;
}

Status AnalysisFold::Visit(const DecodedRecord& record) {
    // **A retired kind is refused, never skipped** (BP-R4): no build
    // since superblock 22 appends one, so a log carrying one is not this
    // build's (`IsRetiredRecordType`).
    if (IsRetiredRecordType(record.type())) {
        return RetiredRecordRefusal("wal analysis", record.type(), record.header.lsn);
    }

    // Every record whose envelope names a transaction implies that
    // transaction existed, even if its TXN_BEGIN is below the scan
    // start or its id came from a checkpoint's active list.
    //
    // **Except `ASSERT_PENDING`** (CL-R1): a checkpoint writes it, naming a
    // transaction it saw holding a reservation - possibly one whose
    // `TXN_COMMIT` was appended just before, below this scan's start, the
    // registry's pending set being dropped only after the commit record
    // (CL-R5). Noted here it would make that winner a loser, and assertion
    // recovery would take its committed reservations out. A transaction
    // that is truly undecided is already known from its own records or a
    // BEGIN's active list, which is what undo relies on too.
    if (record.type() == RecordType::kAssertPending) {
        out_.max_txn_id = std::max(out_.max_txn_id, record.header.txn_id);
    } else {
        NoteTxn(record.header.txn_id, TxnOutcome::kLoser, record.header.lsn);
    }

    // A page mutation dirties its page as of *this* LSN, unless the
    // page is already known dirty from earlier - the recLSN is the
    // oldest record that must be replayed, so the first nonzero one wins
    // (`NoteDirty`).
    if (record.header.page_id != kInvalidPageId) {
        NoteDirty(record.header.page_id, record.header.lsn);
        out_.max_page_id = (out_.max_page_id == kInvalidPageId)
                               ? record.header.page_id
                               : std::max(out_.max_page_id, record.header.page_id);
    }

    // A split's one record writes every page it names, not only the
    // envelope's (BD-R12): each is dirty as of this LSN, and each id is
    // in use.
    if (IsPageListRecord(record.type())) {
        std::vector<std::byte> unpacked;
        auto images = DecodeSplitPages(record.type(), record.payload, unpacked);
        if (!images.ok()) {
            return images.status().WithContext(std::string("analysis: ") +
                                               RecordTypeName(record.type()) + " at lsn " +
                                               std::to_string(record.header.lsn));
        }
        for (const BtreeSplitImage& image : images.value()) {
            NoteDirty(image.page_id, record.header.lsn);
            out_.max_page_id = (out_.max_page_id == kInvalidPageId)
                                  ? image.page_id
                                  : std::max(out_.max_page_id, image.page_id);
        }
    }

    // An undo record this transaction just wrote becomes the head of
    // its chain. The pointer is (page_id, offset) packed the way
    // `txn::EncodeUndoPtr` packs it - reproduced here rather than
    // called, because `wal/` sits below `txn/` and this is the one
    // place the layering costs a duplicated shift. Pinned by
    // `AnalysisUndoPtrTest` (wal_analysis_test.cpp).
    // **Packed or not** (GA-R6): a PACKED_UNDO_WRITE is read as the
    // UNDO_WRITE it stands beside, and one that does not decode ends the
    // mount here, by name. The other packed row kinds are read by their
    // envelope alone, as their row kinds are.
    if (record.type() == RecordType::kUndoWrite ||
        record.type() == RecordType::kPackedUndoWrite) {
        auto row = AsRowRecord(record, undo_payload_);
        if (!row.ok()) {
            return row.status().WithContext(std::string("analysis: ") +
                                            RecordTypeName(record.type()) + " at lsn " +
                                            std::to_string(record.header.lsn));
        }
        auto decoded = DecodeUndoWrite(row.value().payload);
        if (!decoded.ok()) {
            return decoded.status();
        }
        NoteUndoHead(record.header.txn_id,
                     (static_cast<std::uint64_t>(record.header.page_id)
                      << kAnalysisUndoPtrPageIdShift) |
                         decoded.value().fields.offset);
    }

    // **An UPDATE_ROW** (WAL-AE-001, proof §7), packed or not: the head
    // is the undo part's pointer, **from the payload** - the envelope
    // names the data page - and the undo page is dirty as of this LSN
    // and in use, beside the data page the envelope names.
    if (IsUpdateRowRecord(record.type())) {
        auto row = AsRowRecord(record, undo_payload_);
        auto decoded =
            row.ok() ? DecodeUpdateRow(row.value().payload,
                                       record.type() != RecordType::kUpdateRow)
                     : StatusOr<DecodedUpdateRow>(row.status());
        if (!decoded.ok()) {
            return decoded.status().WithContext(std::string("analysis: ") +
                                                RecordTypeName(record.type()) + " at lsn " +
                                                std::to_string(record.header.lsn));
        }
        const PageId undo_page = decoded.value().fields.undo_page_id;
        NoteDirty(undo_page, record.header.lsn);
        out_.max_page_id = (out_.max_page_id == kInvalidPageId)
                               ? undo_page
                               : std::max(out_.max_page_id, undo_page);
        NoteUndoHead(record.header.txn_id,
                     (static_cast<std::uint64_t>(undo_page) << kAnalysisUndoPtrPageIdShift) |
                         decoded.value().fields.undo_offset);
    }

    switch (record.type()) {
        case RecordType::kTxnCommit:
            NoteTxn(record.header.txn_id, TxnOutcome::kWinner, record.header.lsn);
            break;
        case RecordType::kTxnAbort:
            // Already compensated by records this scan has passed, and
            // redo will replay them. Not a loser (analysis.hpp).
            NoteTxn(record.header.txn_id, TxnOutcome::kAborted, record.header.lsn);
            break;
        case RecordType::kCheckpointBegin: {
            // The seed: both tables as they stood when the checkpoint
            // began. This is why the record is written at all, and why
            // analysis takes it from the scan rather than from a
            // separate read - the scan starts at or before it.
            auto decoded = DecodeCheckpointBegin(record.payload);
            if (!decoded.ok()) {
                return decoded.status();
            }
            for (const CheckpointActiveTxn& t : decoded.value().active_txns) {
                NoteTxn(t.txn_id, TxnOutcome::kLoser, record.header.lsn);
                NoteUndoHead(t.txn_id, t.last_undo_ptr);
            }
            for (const CheckpointDirtyPage& page : decoded.value().dirty_pages) {
                NoteDirty(page.page_id, page.rec_lsn);
                out_.max_page_id = (out_.max_page_id == kInvalidPageId)
                                       ? page.page_id
                                       : std::max(out_.max_page_id, page.page_id);
            }
            for (const CheckpointPendingLeaf& leaf : decoded.value().pending_leaves) {
                NotePending(leaf.page_id, leaf.unlink_lsn);
            }
            break;
        }
        case RecordType::kBtreeUnlink:
            // The envelope names the leaf (`LogBtreeUnlink`).
            NotePending(record.header.page_id, record.header.lsn);
            break;
        default:
            break;
    }
    return Status::OK();
}

StatusOr<AnalysisResult> Analyze(LogDevice& device, std::uint32_t core_id,
                                 const AnalysisStart& start) {
    AnalysisResult out;
    out.scan_start_lsn = start.redo_start_lsn;
    AnalysisFold fold(out);

    auto scan = ScanLog(device, core_id, start.redo_start_lsn,
                        [&fold](const DecodedRecord& record) { return fold.Visit(record); });
    if (!scan.ok()) {
        return scan.status();
    }

    out.end_lsn = scan.value().end_lsn;
    out.stopped_early = scan.value().stopped_early;
    out.records = scan.value().records;

    // The honesty check (analysis.hpp): the anchor was published with the
    // stream's durable end, so a scan that ends before it has lost records
    // the anchor depends on. Refuse the mount rather than replay a prefix.
    if (start.anchor_durable_lsn != 0 && out.end_lsn < start.anchor_durable_lsn) {
        return Status::Corruption(
            "wal analysis: core " + std::to_string(core_id) + "'s stream ends at lsn " +
            std::to_string(out.end_lsn) + ", before the durable point " +
            std::to_string(start.anchor_durable_lsn) +
            " its checkpoint anchor was published with - records the anchor depends on are "
            "missing");
    }

    // The floor is the durable end, which is an *upper* bound rather than
    // a lower one - and that is the difference between this caller and the
    // checkpointer.
    //
    // The checkpointer computes the redo start forward, from a table whose
    // recLSNs all predate the checkpoint it is writing, so flooring at the
    // checkpoint's own LSN is what picks the oldest of them. Analysis
    // recomputes it backward, from a table whose recLSNs are all at or
    // after the point the scan began - so flooring at the scan start would
    // return the scan start every time, and the number would say nothing.
    //
    // Flooring at the end instead makes the answer "the oldest page any
    // record in this range must be replayed from", and "nothing to redo"
    // exactly when no page was dirtied. Same shared rule about skipping a
    // recLSN of 0; different bound, which is what the parameter is for.
    out.redo_start_lsn = RedoStartFrom(out.end_lsn, out.dirty_pages);

    for (const auto& [txn_id, state] : out.transactions) {
        (void)txn_id;
        switch (state.outcome) {
            case TxnOutcome::kWinner: ++out.winners; break;
            case TxnOutcome::kAborted: ++out.aborted; break;
            case TxnOutcome::kLoser: ++out.losers; break;
        }
    }
    return out;
}

}  // namespace kds::wal

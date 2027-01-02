#include "kds/wal/log_scanner.hpp"

#include <memory>
#include <span>
#include <string>
#include <utility>

namespace kds::wal {

StatusOr<SegmentHeaderFields> ValidateSegmentHeader(std::span<const std::byte> header_block,
                                                    std::uint32_t core_id,
                                                    std::uint64_t segment_no,
                                                    std::uint64_t segment_size,
                                                    std::uint64_t volume_id) {
    auto header = DecodeSegmentHeader(header_block);
    if (!header.ok()) {
        return header.status();
    }
    // **Whose log, before which stream**: the directory another volume left
    // holds segments of the right core at the right positions. Neither
    // identity is printed.
    if (header.value().volume_id != volume_id) {
        return Status::Corruption("WalStream: segment " + std::to_string(segment_no) +
                                  " is another volume's: its header carries an identity that is "
                                  "not this volume's, so this log directory was written by a "
                                  "different data file");
    }
    // The header says which stream and which position these bytes belong
    // to; reading past one that disagrees would interleave two streams.
    if (header.value().core_id != core_id) {
        return Status::Corruption("WalStream: segment " + std::to_string(segment_no) +
                                  " belongs to core " + std::to_string(header.value().core_id) +
                                  ", not " + std::to_string(core_id));
    }
    const Lsn start_lsn = segment_no * segment_size;
    if (header.value().segment_no != segment_no || header.value().start_lsn != start_lsn) {
        return Status::Corruption("WalStream: segment " + std::to_string(segment_no) +
                                  " is stamped as segment " +
                                  std::to_string(header.value().segment_no) + " at lsn " +
                                  std::to_string(header.value().start_lsn));
    }
    return header.value();
}

StatusOr<ScanOutcome> ScanLog(LogDevice& device, std::uint32_t core_id, Lsn from_lsn,
                              const RecordVisitor& visit, const TailVisitor& tail) {
    const std::uint64_t segment_size = device.segment_size();
    const std::uint64_t first_segment = device.first_segment();
    const std::uint64_t end_segment = device.end_segment();

    if (segment_size <= kSegmentHeaderSize) {
        return Status::InvalidArgument("ScanLog: segment size " + std::to_string(segment_size) +
                                       " leaves no room for records");
    }
    if (end_segment == first_segment) {
        // Nothing was ever created. The first legal record position is
        // where a fresh stream would place its first record, so a caller
        // comparing end_lsn against append_lsn sees them agree.
        ScanOutcome empty;
        empty.end_lsn = kSegmentHeaderSize;
        return empty;
    }

    // Resolve the start. Zero means "from the beginning" - never a real
    // record LSN, so the two readings cannot collide (record.hpp).
    std::uint64_t segment_no = 0;
    std::uint64_t offset = kSegmentHeaderSize;
    if (from_lsn != 0) {
        segment_no = from_lsn / segment_size;
        offset = from_lsn % segment_size;
        if (segment_no >= end_segment) {
            return Status::InvalidArgument(
                "ScanLog: lsn " + std::to_string(from_lsn) + " names segment " +
                std::to_string(segment_no) + ", at or past the log's end at segment " + std::to_string(end_segment) +
                " that exist");
        }
        if (offset < kSegmentHeaderSize) {
            return Status::InvalidArgument("ScanLog: lsn " + std::to_string(from_lsn) +
                                           " points inside segment " +
                                           std::to_string(segment_no) + "'s header block");
        }
        if ((offset % kRecordAlignment) != 0) {
            return Status::InvalidArgument("ScanLog: lsn " + std::to_string(from_lsn) +
                                           " is not " + std::to_string(kRecordAlignment) +
                                           "-byte aligned, so it cannot name a record");
        }
    }
    // **A start below the live run is Corruption, not a bad argument** (BC-R2):
    // the segment was recycled, so a reader asking for it holds a position the
    // durable anchor no longer covers - redo's floor keeps every reader at or
    // above it, and this is the backstop that refuses rather than reads past.
    // "From the beginning" is the same question when the beginning is gone.
    if (segment_no < first_segment) {
        return Status::Corruption("ScanLog: lsn " + std::to_string(from_lsn) + " names segment " +
                                  std::to_string(segment_no) +
                                  ", which was recycled; the log starts at segment " +
                                  std::to_string(first_segment));
    }

    // Only the first segment of a scan may start part-way in; every later
    // one begins at its first record. Held as their own names rather than
    // re-derived in the loop, where `from_lsn == 0` made the same test read
    // two ways.
    const std::uint64_t start_segment = segment_no;
    const std::uint64_t start_offset = offset;

    ScanOutcome out;
    out.last_segment = segment_no;
    out.end_lsn = start_segment * segment_size + start_offset;

    // One buffer, reused across segments. The visitor contract says a
    // payload does not outlive its call, which is what makes that legal.
    std::vector<std::byte> header_block(kSegmentHeaderSize);

    // **Allocated once and never zeroed**, a measured decision: zeroing 64 MiB
    // per segment that the next `ReadAt` overwrites was most of a scan's cost,
    // and a mount runs two or three scans.
    //
    // `make_unique_for_overwrite` is the one allocation that skips value
    // initialisation. Every byte handed to `RecordReader` below has been written
    // by `ReadAt` first: the span is exactly the range that call filled, so no
    // uninitialised byte is ever read - which is the property that makes this
    // safe rather than merely fast.
    const std::size_t body_capacity = static_cast<std::size_t>(segment_size - kSegmentHeaderSize);
    auto body_storage = std::make_unique_for_overwrite<std::byte[]>(body_capacity);

    for (; segment_no < end_segment; ++segment_no) {
        const Lsn start_lsn = segment_no * segment_size;

        if (Status s = device.ReadAt(segment_no, 0, header_block); !s.ok()) {
            return s;
        }
        auto header = ValidateSegmentHeader(header_block, core_id, segment_no, segment_size,
                                            device.volume_id());
        if (!header.ok()) {
            return header.status();
        }
        out.last_key = header.value().record_key;

        const std::uint64_t body_offset =
            (segment_no == start_segment) ? start_offset : kSegmentHeaderSize;
        const std::uint64_t body_bytes = segment_size - body_offset;

        // The first segment of a scan may start part-way in, so the span is the
        // tail of the buffer's capacity rather than all of it.
        const std::span<std::byte> body(body_storage.get(),
                                        static_cast<std::size_t>(body_bytes));
        if (Status s = device.ReadAt(segment_no, body_offset, body); !s.ok()) {
            return s;
        }

        out.last_segment = segment_no;
        out.sealed = false;
        out.end_lsn = start_lsn + body_offset;

        // **The key is the header's**, the one this function just validated:
        // no caller hands one in, so none can hand in a wrong one.
        RecordReader reader(header.value().record_key, body, start_lsn + body_offset);
        bool sealed = false;
        while (std::optional<DecodedRecord> record = reader.Next()) {
            if (record->type() == RecordType::kPad) {
                // The seal marker. Nothing after it in this segment is part
                // of the stream, whatever those bytes decode to - the one
                // place a scan must ignore something that decodes cleanly.
                sealed = true;
                break;
            }
            out.end_lsn = record->header.lsn + record->header.total_len;
            ++out.records;
            if (Status s = visit(*record); !s.ok()) {
                return s;
            }
        }

        out.sealed = sealed;
        if (!sealed) {
            // **A segment can be sealed without a PAD.** `WalStream::Seal`
            // writes the marker only when the tail can hold a record header;
            // a shorter tail is written as zeroes (`SealLocked`, E1), and the stream
            // continues in the next segment. Read as a torn tail, every record
            // in every later segment would be silently dropped (found by the
            // simulator's crash loop, 2026-08-12).
            //
            // The remainder is what tells a seal from a tear, and it is
            // measured against the same constant the writer decided with:
            // below `kRecordHeaderSize` no marker could have been written, at
            // or above it the absence of one means a record really was torn -
            // the expected shape of a crash, and the end of the stream.
            const std::uint64_t consumed = out.end_lsn - start_lsn;
            const bool sealed_by_exhaustion =
                segment_size - consumed < kRecordHeaderSize && segment_no + 1 < end_segment;
            if (!sealed_by_exhaustion) {
                // **A later segment says this one is damaged, not torn**
                // `[quiet-wrong]`: a roll syncs the segment it leaves, seal
                // and all, before the next exists (wal.md §4.1), so no crash
                // leaves this shape, and ending here would drop every later
                // record with no sign of it.
                if (segment_no + 1 < end_segment) {
                    return Status::Corruption(
                        "ScanLog: segment " + std::to_string(segment_no) +
                        " is damaged: its records end at lsn " + std::to_string(out.end_lsn) +
                        " with no seal, and segment " + std::to_string(segment_no + 1) +
                        " follows it; a segment is sealed before the next one exists, so the "
                        "records past that lsn were written and cannot be read");
                }
                out.stopped_early = reader.stopped_early();
                if (tail) {
                    const auto past_end =
                        body.subspan(static_cast<std::size_t>(consumed - body_offset));
                    if (Status s = tail(segment_no, consumed, past_end); !s.ok()) return s;
                }
                return out;
            }
            // Continue exactly as the PAD path does: the next iteration sets
            // `end_lsn` from that segment's first record.
            out.sealed = true;
            continue;
        }

        // Sealed. A sealed *last* segment means the roll never completed:
        // the stream ends at the segment boundary, which is exactly where
        // WalStream::ScanTail leaves append_lsn_.
        if (segment_no + 1 == end_segment) {
            out.end_lsn = start_lsn + segment_size;
            return out;
        }
    }

    return out;
}

StatusOr<ScanOutcome> ScanLogToEnd(LogDevice& device, std::uint32_t core_id, Lsn from_lsn,
                                   const TailVisitor& tail) {
    // One implementation, per the header's promise: this is ScanLog with a
    // visitor that accepts everything, not a second walk.
    static const RecordVisitor kAcceptAll = [](const DecodedRecord&) { return Status::OK(); };
    return ScanLog(device, core_id, from_lsn, kAcceptAll, tail);
}

}  // namespace kds::wal

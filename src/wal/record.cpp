#include "kds/wal/record.hpp"

#include "kds/base/siphash.hpp"

#include <string>
#include <cstring>

#include "kds/storage/crc32c.hpp"

// rules.md #2: every read/write of on-disk bytes below goes field-by-field
// through a named offset. The mirror structs exist to pin those offsets
// with static_asserts, never to be memcpy'd whole.

namespace kds::wal {
namespace {

template <typename T>
T Load(std::span<const std::byte> bytes, std::size_t offset) {
    T value{};
    std::memcpy(&value, bytes.data() + offset, sizeof(T));
    return value;
}

template <typename T>
void Store(std::span<std::byte> bytes, std::size_t offset, T value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(T));
}

}  // namespace

bool IsAssignedRecordType(std::uint8_t raw) noexcept {
    return raw != static_cast<std::uint8_t>(RecordType::kInvalid) && raw <= kMaxAssignedRecordType;
}

Status RetiredRecordRefusal(const char* pass, RecordType type, Lsn lsn) {
    return Status::Corruption(std::string(pass) + ": " + RecordTypeName(type) + " at lsn " +
                              std::to_string(lsn) +
                              " is a retired record kind, written only below superblock "
                              "version 22");
}

const char* RecordTypeName(RecordType type) noexcept {
    switch (type) {
        case RecordType::kInvalid: return "INVALID";
        case RecordType::kTxnBegin: return "TXN_BEGIN";
        case RecordType::kTxnCommit: return "TXN_COMMIT";
        case RecordType::kTxnAbort: return "TXN_ABORT";
        case RecordType::kPageInit: return "PAGE_INIT";
        case RecordType::kHeapInsert: return "HEAP_INSERT";
        case RecordType::kHeapOverwrite: return "HEAP_OVERWRITE";
        case RecordType::kHeapDeleteMark: return "HEAP_DELETE_MARK";
        case RecordType::kHeapDeleteUnmark: return "HEAP_DELETE_UNMARK";
        case RecordType::kSlotRetire: return "SLOT_RETIRE";
        case RecordType::kAlloc: return "ALLOC";
        case RecordType::kFullPageImage: return "FULL_PAGE_IMAGE";
        case RecordType::kCheckpointBegin: return "CHECKPOINT_BEGIN";
        case RecordType::kCheckpointEnd: return "CHECKPOINT_END";
        case RecordType::kPad: return "PAD";
        case RecordType::kUndoWrite: return "UNDO_WRITE";
        case RecordType::kFree: return "FREE";
        case RecordType::kVarHeapAppend: return "VARHEAP_APPEND";
        case RecordType::kVarHeapRelease: return "VARHEAP_RELEASE";
        case RecordType::kBtreeInsert: return "BTREE_INSERT";
        case RecordType::kBtreeSplit: return "BTREE_SPLIT";
        case RecordType::kBackupBegin: return "BACKUP_BEGIN";
        case RecordType::kBackupEnd: return "BACKUP_END";
        case RecordType::kIndexInsert: return "INDEX_INSERT";
        case RecordType::kAssertReserve: return "ASSERT_RESERVE";
        case RecordType::kAssertCommit: return "ASSERT_COMMIT";
        case RecordType::kAssertRollback: return "ASSERT_ROLLBACK";
        case RecordType::kAssertBuild: return "ASSERT_BUILD";
        case RecordType::kAssertDrop: return "ASSERT_DROP";
        case RecordType::kAssertSnapshot: return "ASSERT_SNAPSHOT";
        case RecordType::kAssertPending: return "ASSERT_PENDING";
        case RecordType::kPackedPageImage: return "PACKED_PAGE_IMAGE";
        case RecordType::kSlotFree: return "SLOT_FREE";
        case RecordType::kPackedBtreeSplit: return "PACKED_BTREE_SPLIT";
        case RecordType::kPackedHeapInsert: return "PACKED_HEAP_INSERT";
        case RecordType::kPackedHeapOverwrite: return "PACKED_HEAP_OVERWRITE";
        case RecordType::kPackedBtreeInsert: return "PACKED_BTREE_INSERT";
        case RecordType::kPackedUndoWrite: return "PACKED_UNDO_WRITE";
        case RecordType::kUpdateRow: return "UPDATE_ROW";
        case RecordType::kPackedUpdateRow: return "PACKED_UPDATE_ROW";
        case RecordType::kBtreeUnlink: return "BTREE_UNLINK";
        case RecordType::kDeltaUpdateRow: return "DELTA_UPDATE_ROW";
        case RecordType::kVarHeapRefill: return "VARHEAP_REFILL";
        case RecordType::kVarHeapReplace: return "VARHEAP_REPLACE";
        case RecordType::kPageHandoff: return "PAGE_HANDOFF";
        case RecordType::kAnchorUpdate: return "ANCHOR_UPDATE";
        case RecordType::kAnchorSlotRemove: return "ANCHOR_SLOT_REMOVE";
        case RecordType::kTxnPrepare: return "TXN_PREPARE";
    }
    return "UNKNOWN";
}

namespace {

// The first version whose header CRC covers the key and the identity.
constexpr std::uint32_t kHeaderCrcCoversKeyFrom = 3;

// A version-3 header's CRC: bytes [0, 32) and [36, kSegmentUsedSize) - every
// used byte but the CRC field itself.
std::uint32_t SegmentHeaderCrc(std::span<const std::byte> block) noexcept {
    const std::uint32_t first =
        storage::Crc32cExtend(storage::kCrc32cInit, block.subspan(0, kSegmentCrcOffset));
    return storage::Crc32cExtend(
        first, block.subspan(kSegmentReservedOffset, kSegmentUsedSize - kSegmentReservedOffset));
}

}  // namespace

std::size_t EncodedRecordSize(std::size_t payload_size) noexcept {
    return AlignToRecord(kRecordHeaderSize + payload_size);
}

std::uint32_t RecordTag(const RecordKey& key, Lsn lsn, std::uint32_t crc32c,
                        std::uint32_t total_len) noexcept {
    // The 16 bytes `lsn || crc32c || total_len`, little-endian, as the two
    // words they are.
    const std::uint64_t words[2] = {
        lsn, static_cast<std::uint64_t>(crc32c) | (static_cast<std::uint64_t>(total_len) << 32)};
    return static_cast<std::uint32_t>(SipHash24Words(key.k0, key.k1, words, 2));
}

StatusOr<std::size_t> EncodeRecord(const RecordKey& key, std::span<std::byte> out,
                                   const RecordSpec& spec, Lsn lsn,
                                   std::span<const std::byte> payload) {
    if (!IsAssignedRecordType(static_cast<std::uint8_t>(spec.type))) {
        return Status::InvalidArgument("wal record: unassigned record type");
    }
    if (spec.txn_id > kMaxTxnId) {
        return Status::InvalidArgument("wal record: txn_id exceeds 48 bits");
    }

    const std::size_t total_len = EncodedRecordSize(payload.size());
    if (total_len > 0xFFFFFFFFull) {
        return Status::InvalidArgument("wal record: payload too large for total_len");
    }
    if (out.size() < total_len) {
        return Status::InvalidArgument("wal record: output buffer smaller than the record");
    }

    Store<std::uint32_t>(out, kRecordTotalLenOffset, static_cast<std::uint32_t>(total_len));
    Store<Lsn>(out, kRecordLsnOffset, lsn);
    Store<std::uint64_t>(out, kRecordTxnIdOffset, spec.txn_id);
    Store<std::uint8_t>(out, kRecordTypeOffset, static_cast<std::uint8_t>(spec.type));
    Store<std::uint8_t>(out, kRecordFlagsOffset, spec.flags);
    Store<std::uint16_t>(out, kRecordReservedOffset, 0);
    Store<PageId>(out, kRecordPageIdOffset, spec.page_id);

    if (!payload.empty()) {
        std::memcpy(out.data() + kRecordHeaderSize, payload.data(), payload.size());
    }
    // Zero the padding: an encoded record must be a pure function of its
    // inputs so the simulator can compare streams byte for byte.
    const std::size_t padding = total_len - kRecordHeaderSize - payload.size();
    if (padding > 0) {
        std::memset(out.data() + kRecordHeaderSize + payload.size(), 0, padding);
    }

    // Last, over everything the CRC covers - which is now final - and the
    // tag over that.
    const std::uint32_t crc = storage::Crc32c(
        out.subspan(kRecordCrcCoverageOffset, total_len - kRecordCrcCoverageOffset));
    Store<std::uint32_t>(out, kRecordTagOffset,
                         RecordTag(key, lsn, crc, static_cast<std::uint32_t>(total_len)));

    return total_len;
}

StatusOr<DecodedRecord> DecodeRecord(const RecordKey& key, std::span<const std::byte> in) {
    if (in.size() < kRecordHeaderSize) {
        return Status::Corruption("wal record: fewer bytes than a header");
    }

    const auto total_len = Load<std::uint32_t>(in, kRecordTotalLenOffset);
    if (total_len < kRecordHeaderSize || (total_len % kRecordAlignment) != 0 ||
        total_len > in.size()) {
        return Status::Corruption("wal record: impossible total_len");
    }

    // **The text names neither value** (wal.md §4.2): a tag is a function
    // of the segment's key.
    const std::uint32_t stored_tag = Load<std::uint32_t>(in, kRecordTagOffset);
    const Lsn lsn = Load<Lsn>(in, kRecordLsnOffset);
    const std::uint32_t crc = storage::Crc32c(
        in.subspan(kRecordCrcCoverageOffset, total_len - kRecordCrcCoverageOffset));
    if (stored_tag != RecordTag(key, lsn, crc, total_len)) {
        return Status::Corruption("wal record: tag mismatch");
    }

    DecodedRecord record{};
    record.header.total_len = total_len;
    record.header.tag = stored_tag;
    record.header.lsn = lsn;
    record.header.txn_id = Load<std::uint64_t>(in, kRecordTxnIdOffset);
    record.header.type = Load<std::uint8_t>(in, kRecordTypeOffset);
    record.header.flags = Load<std::uint8_t>(in, kRecordFlagsOffset);
    record.header.reserved = Load<std::uint16_t>(in, kRecordReservedOffset);
    record.header.page_id = Load<PageId>(in, kRecordPageIdOffset);

    // The payload keeps its padding out: a reader that wants the bytes back
    // must get exactly what was handed to EncodeRecord, which means the
    // payload length has to be recoverable. It is not stored separately -
    // per-type payloads are self-describing or fixed-size, and PAD has no
    // payload at all - so this reports the whole aligned tail and the type
    // codec above it takes what it needs.
    record.payload = in.subspan(kRecordHeaderSize, total_len - kRecordHeaderSize);
    return record;
}

std::optional<DecodedRecord> RecordReader::Next() {
    if (cursor_ >= buffer_.size()) {
        return std::nullopt;
    }

    // ---- Slack is an end; damage is a torn tail -------------------------
    //
    // A built segment's never-written bytes read as zeroes, and a zeroed header
    // decodes as `total_len == 0` - which is "impossible total_len", the
    // same failure a torn record gives. Telling them apart matters because
    // `stopped_early` is what a caller reads to decide whether the stream
    // ended where the writer left it or was cut short: every clean scan ends
    // on slack, so treating slack as damage marks *every* stream torn.
    //
    // Zeroes mean nothing was durably written here, so there is nothing that
    // could have been torn. Only a header with content that fails to decode
    // is a real torn tail - which is still reported, because it means bytes
    // reached the device and did not survive. **On a pooled body it means
    // less** (`log_device.hpp`): the bytes past the stream's end are an
    // earlier segment's, they fail the tag or the `lsn` test below, and the
    // same report is made of a stream that lost nothing.
    const std::size_t remaining = buffer_.size() - cursor_;
    const std::size_t header_span = remaining < kRecordHeaderSize ? remaining : kRecordHeaderSize;
    bool all_zero = true;
    for (std::size_t i = 0; i < header_span; ++i) {
        if (buffer_[cursor_ + i] != std::byte{0}) {
            all_zero = false;
            break;
        }
    }
    if (all_zero) {
        return std::nullopt;  // the writer stopped here
    }

    auto decoded = DecodeRecord(key_, buffer_.subspan(cursor_));
    if (!decoded.ok()) {
        // A bad length or tag is the durable end of the stream, not an
        // error (wal.md section 4.2) - a torn tail looks exactly like this.
        stopped_early_ = true;
        return std::nullopt;
    }

    // A record stamped with an LSN other than where it physically sits
    // means the stream was assembled wrong; treat it as the end rather
    // than trusting a record that disagrees with its own address.
    if (decoded.value().header.lsn != base_lsn_ + cursor_) {
        stopped_early_ = true;
        return std::nullopt;
    }

    cursor_ += decoded.value().header.total_len;
    return decoded.value();
}

Status EncodeSegmentHeader(std::span<std::byte> out, const SegmentHeaderFields& fields) {
    if (out.size() < kSegmentHeaderSize) {
        return Status::InvalidArgument("wal segment: output buffer smaller than the header block");
    }

    // **The whole block is zeroed first**, so no byte of what `out` held
    // survives past the fields: a recycled body's first block is this one,
    // and its old bytes must not (wal.md §4.1).
    std::memset(out.data(), 0, kSegmentHeaderSize);
    Store<std::uint64_t>(out, kSegmentMagicOffset, kSegmentMagic);
    Store<std::uint32_t>(out, kSegmentFormatVersionOffset, fields.format_version);
    Store<std::uint32_t>(out, kSegmentCoreIdOffset, fields.core_id);
    Store<std::uint64_t>(out, kSegmentNoOffset, fields.segment_no);
    Store<Lsn>(out, kSegmentStartLsnOffset, fields.start_lsn);
    Store<std::uint64_t>(out, kSegmentRecordKeyOffset, fields.record_key.k0);
    Store<std::uint64_t>(out, kSegmentRecordKeyOffset + 8, fields.record_key.k1);
    Store<std::uint64_t>(out, kSegmentVolumeIdOffset, fields.volume_id);

    Store<std::uint32_t>(out, kSegmentCrcOffset, SegmentHeaderCrc(out));
    return Status::OK();
}

StatusOr<SegmentHeaderFields> DecodeSegmentHeader(std::span<const std::byte> in) {
    if (in.size() < kSegmentHeaderSize) {
        return Status::Corruption("wal segment: fewer bytes than a header block");
    }

    SegmentHeaderFields f{};
    f.magic = Load<std::uint64_t>(in, kSegmentMagicOffset);
    if (f.magic != kSegmentMagic) {
        return Status::Corruption("wal segment: magic mismatch");
    }

    // **The version first, then the CRC by that version's rule**: a header
    // older than 3 covers bytes [0, 32) alone, and tested by this build's
    // rule it would read as damage instead of as what it is.
    f.format_version = Load<std::uint32_t>(in, kSegmentFormatVersionOffset);
    const std::uint32_t stored_crc = Load<std::uint32_t>(in, kSegmentCrcOffset);
    const std::uint32_t expected_crc =
        f.format_version != 0 && f.format_version < kHeaderCrcCoversKeyFrom
            ? storage::Crc32c(in.subspan(0, kSegmentCrcOffset))
            : SegmentHeaderCrc(in);
    if (stored_crc != expected_crc) {
        return Status::Corruption("wal segment: header crc mismatch");
    }

    if (f.format_version == 0 || f.format_version > kSegmentFormatVersion) {
        return Status::Corruption("wal segment: format_version " +
                                  std::to_string(f.format_version) +
                                  " is not supported by this build");
    }
    if (f.format_version < kMinReadableSegmentFormatVersion) {
        // Refused rather than decoded: the record payloads moved (record.hpp on
        // `kMinReadableSegmentFormatVersion`), so reading one of these would
        // misparse rather than fail. Says which version and which this build
        // needs, because the operator's next step is to discard the stream and
        // there is no migration to point at.
        return Status::Corruption(
            "wal segment: format_version " + std::to_string(f.format_version) +
            " predates this build's record layout and cannot be read; the oldest readable is " +
            std::to_string(kMinReadableSegmentFormatVersion) +
            " (since version 3 a record carries a tag under its segment's key, and the header "
            "the key and the volume's identity)");
    }

    f.core_id = Load<std::uint32_t>(in, kSegmentCoreIdOffset);
    f.segment_no = Load<std::uint64_t>(in, kSegmentNoOffset);
    f.start_lsn = Load<Lsn>(in, kSegmentStartLsnOffset);
    f.crc32c = stored_crc;
    f.record_key.k0 = Load<std::uint64_t>(in, kSegmentRecordKeyOffset);
    f.record_key.k1 = Load<std::uint64_t>(in, kSegmentRecordKeyOffset + 8);
    f.volume_id = Load<std::uint64_t>(in, kSegmentVolumeIdOffset);
    return f;
}

}  // namespace kds::wal

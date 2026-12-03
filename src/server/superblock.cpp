#include "kds/server/superblock.hpp"

#include <algorithm>

#include <cstring>
#include <random>
#include <sys/random.h>
#include <cerrno>
#include <string>

#include "kds/catalog/well_known.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/tagged_cell.hpp"

namespace kds::server {

Status CheckCoreCount(std::uint32_t cores) {
    if (cores == 0) {
        return Status::InvalidArgument("cores must be at least 1");
    }
    if (cores > kMaxCores) {
        return Status::InvalidArgument("cores " + std::to_string(cores) +
                                       " is above kMaxCores (" +
                                       std::to_string(kMaxCores) +
                                       "), the most cores an instance runs");
    }
    return Status::OK();
}

StatusOr<std::uint64_t> DrawVolumeId() {
    for (;;) {
        std::uint64_t id = 0;
        ssize_t got;
        do {
            got = ::getrandom(&id, sizeof(id), 0);
        } while (got < 0 && errno == EINTR);
        if (got != static_cast<ssize_t>(sizeof(id))) {
            return Status::IoError(std::string("superblock: no random bytes for a volume's "
                                               "identity: ") +
                                   (got < 0 ? std::strerror(errno) : "short read"));
        }
        if (id != 0 && id != kUnnamedVolumeId) return id;
    }
}

std::uint64_t DrawLineageId() {
    std::random_device device;
    std::uint64_t id = 0;
    while (id == 0) id = (std::uint64_t{device()} << 32) ^ device();
    return id;
}

SuperBlock::SuperBlock() noexcept : fields_{} {}

SuperBlock SuperBlock::CreateFresh(std::uint64_t now_unix_seconds,
                                   std::uint32_t inline_cell_width,
                                   std::uint32_t core_count) noexcept {
    SuperBlockFields f{};
    f.magic = kSuperBlockMagic;
    f.version = kSuperBlockVersion;
    // **One stream, and there is no parameter for the other** (AM-S4(d),
    // AM-R4a).
    f.log_topology = kSingleStream;
    f.create_time = now_unix_seconds;
    f.last_mount_time = now_unix_seconds;
    f.wal_anchor_count = 0;
    f.inline_cell_width = inline_cell_width;
    // 2, never 1: kBootstrapXid is reserved forever (txn.md section 4.2).
    f.next_trx_id = catalog::kFirstUserTrxId;
    // Not validated here - a constructor must not fail (rules.md #1), and
    // the caller has already run CheckCoreCount before deciding to create a
    // database at all. Exactly the arrangement inline_cell_width uses.
    f.core_count = core_count;
    f.volume_id = kUnnamedVolumeId;  // superblock.hpp's `volume_id()`
    // The anchor table is left zeroed by the member initializer: a fresh
    // database has no checkpoint on any core, which is what an all-zero
    // anchor means (superblock.hpp).
    return SuperBlock(f);
}

StatusOr<SuperBlock> SuperBlock::Decode(std::span<const std::byte, kPageSize> page) {
    SuperBlockFields f{};
    const std::byte* base = page.data() + kSuperBlockBodyOffset;

    std::memcpy(&f.magic, base + kMagicOffset, sizeof(f.magic));
    if (f.magic != kSuperBlockMagic) {
        return Status::Corruption("superblock magic mismatch");
    }

    std::memcpy(&f.version, base + kVersionOffset, sizeof(f.version));
    if (f.version != kSuperBlockVersion) {
        // No migration path exists and none is wanted (D14, and the
        // standing order of 2026-10-07): an image this build did not write
        // is refused, not guessed at. Recreate the database instead.
        // DN-Q9 (a)'s rule: the latest format event is named.
        return Status::Corruption(
            "superblock version " + std::to_string(f.version) + " is not this build's (" +
            std::to_string(kSuperBlockVersion) + ")" +
            (f.version < kSuperBlockVersion
                 ? "; since version 44 a volume carries an identity that every WAL segment's "
                   "header repeats, and a WAL record a tag under its segment's key "
                   "(WAL-AB-001), which an older volume and its log do not have"
                 : ""));
    }
    std::memcpy(&f.log_topology, base + kLogTopologyOffset, sizeof(f.log_topology));
    if (f.log_topology != kSingleStream) {
        // **`kSingleStream` is the only topology this build reads**
        // (AM-S4(d), D14). The version test above already refuses every
        // image this build did not write, and this build writes nothing
        // else - so reaching here means a corrupted or hand-edited topology
        // word, refused by name rather than assumed.
        return Status::Corruption("superblock: log topology " +
                                  std::to_string(f.log_topology) + " is not single (" +
                                  std::to_string(kSingleStream) +
                                  "); this build mounts no other topology, and a per-core-stream "
                                  "volume (" + std::to_string(kPerCoreStreams) +
                                  ") has no migration path - recreate the database");
    }
    std::memcpy(&f.create_time, base + kCreateTimeOffset, sizeof(f.create_time));
    std::memcpy(&f.last_mount_time, base + kLastMountTimeOffset, sizeof(f.last_mount_time));
    std::memcpy(&f.wal_anchor_count, base + kWalAnchorCountOffset, sizeof(f.wal_anchor_count));
    std::memcpy(&f.inline_cell_width, base + kInlineCellWidthOffset, sizeof(f.inline_cell_width));
    if (Status s = storage::CheckInlineCellWidth(f.inline_cell_width); !s.ok()) {
        // A width this build could never have written. Refused here rather
        // than carried forward, because every relation's row size would be
        // computed from it: a nonsense width does not produce an error
        // later, it produces rows decoded at the wrong offsets.
        return Status::Corruption("superblock: " + s.message());
    }

    std::memcpy(&f.next_trx_id, base + kNextTrxIdOffset, sizeof(f.next_trx_id));
    if (f.next_trx_id < catalog::kFirstUserTrxId) {
        // A ceiling below the first user id would reissue kBootstrapXid,
        // the one id every read view trusts unconditionally. There is no
        // repair for that after the fact, so it is refused at the door.
        return Status::Corruption("superblock next_trx_id " + std::to_string(f.next_trx_id) +
                                  " is below the first user transaction id");
    }

    std::memcpy(&f.core_count, base + kCoreCountOffset, sizeof(f.core_count));
    if (Status s = CheckCoreCount(f.core_count); !s.ok()) {
        // A count this build could never have written. Refused here rather
        // than defaulted: a zero is "boot with no cores", not "unset"
        // (superblock.hpp's `core_count`).
        return Status::Corruption("superblock: " + s.message());
    }

    std::memcpy(&f.lineage_id, base + kLineageIdOffset, sizeof(f.lineage_id));
    std::memcpy(&f.restore_backup_id, base + kRestoreBackupIdOffset,
                sizeof(f.restore_backup_id));
    std::memcpy(&f.volume_id, base + kVolumeIdOffset, sizeof(f.volume_id));
    if (f.volume_id == 0) {
        // No identity. Every segment header is compared with this value, and
        // 0 is what a header nobody stamped carries.
        return Status::Corruption("superblock: the volume carries no identity (volume_id 0)");
    }

    SuperBlock sb(f);
    for (std::uint32_t core = 0; core < kMaxCores; ++core) {
        const std::byte* entry = base + kWalAnchorTableOffset + core * kWalAnchorEntrySize;
        WalAnchorFields& a = sb.wal_anchors_[core];
        std::memcpy(&a.checkpoint_lsn, entry + kWalAnchorCheckpointLsnOffset,
                    sizeof(a.checkpoint_lsn));
        std::memcpy(&a.redo_start_lsn, entry + kWalAnchorRedoStartLsnOffset,
                    sizeof(a.redo_start_lsn));
        std::memcpy(&a.durable_lsn, entry + kWalAnchorDurableLsnOffset, sizeof(a.durable_lsn));
        std::memcpy(&a.segment_no, entry + kWalAnchorSegmentNoOffset, sizeof(a.segment_no));
    }
    return sb;
}

void SuperBlock::Encode(std::span<std::byte, kPageSize> page) const {
    // Format only a page that is not already a superblock: FormatPage
    // resets page_lsn, and re-encoding an existing superblock (every mount
    // stamps last_mount_time) must not erase the LSN redo compares against
    // (wal.md section 9).
    if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kSuperBlock)) {
        storage::FormatPage(page, PageType::kSuperBlock);
    }

    std::byte* base = page.data() + kSuperBlockBodyOffset;

    // Zero the body first so bytes beyond kSuperBlockUsedSize (the
    // reserved-for-future-fields tail) are always well-defined, rather
    // than leaking whatever the caller's buffer previously held. The
    // common header below kSuperBlockBodyOffset is left alone.
    std::memset(base, 0, kPageSize - kSuperBlockBodyOffset);

    std::memcpy(base + kMagicOffset, &fields_.magic, sizeof(fields_.magic));
    std::memcpy(base + kVersionOffset, &fields_.version, sizeof(fields_.version));
    std::memcpy(base + kLogTopologyOffset, &fields_.log_topology,
                sizeof(fields_.log_topology));
    std::memcpy(base + kCreateTimeOffset, &fields_.create_time, sizeof(fields_.create_time));
    std::memcpy(base + kLastMountTimeOffset, &fields_.last_mount_time,
                sizeof(fields_.last_mount_time));
    std::memcpy(base + kWalAnchorCountOffset, &fields_.wal_anchor_count,
                sizeof(fields_.wal_anchor_count));
    std::memcpy(base + kInlineCellWidthOffset, &fields_.inline_cell_width,
                sizeof(fields_.inline_cell_width));

    std::memcpy(base + kNextTrxIdOffset, &fields_.next_trx_id, sizeof(fields_.next_trx_id));
    std::memcpy(base + kCoreCountOffset, &fields_.core_count, sizeof(fields_.core_count));
    std::memcpy(base + kLineageIdOffset, &fields_.lineage_id, sizeof(fields_.lineage_id));
    std::memcpy(base + kRestoreBackupIdOffset, &fields_.restore_backup_id,
                sizeof(fields_.restore_backup_id));
    std::memcpy(base + kVolumeIdOffset, &fields_.volume_id, sizeof(fields_.volume_id));

    // The whole table is written, not just the slots in use: an unpublished
    // slot's zeroes are meaningful (superblock.hpp), and writing only the
    // used prefix would leave the rest to the memset above by accident
    // rather than by contract.
    for (std::uint32_t core = 0; core < kMaxCores; ++core) {
        std::byte* entry = base + kWalAnchorTableOffset + core * kWalAnchorEntrySize;
        const WalAnchorFields& a = wal_anchors_[core];
        std::memcpy(entry + kWalAnchorCheckpointLsnOffset, &a.checkpoint_lsn,
                    sizeof(a.checkpoint_lsn));
        std::memcpy(entry + kWalAnchorRedoStartLsnOffset, &a.redo_start_lsn,
                    sizeof(a.redo_start_lsn));
        std::memcpy(entry + kWalAnchorDurableLsnOffset, &a.durable_lsn, sizeof(a.durable_lsn));
        std::memcpy(entry + kWalAnchorSegmentNoOffset, &a.segment_no, sizeof(a.segment_no));
    }
}

WalAnchorFields SuperBlock::wal_anchor(std::uint32_t core_id) const noexcept {
    if (core_id >= kMaxCores) {
        return WalAnchorFields{};
    }
    return wal_anchors_[core_id];
}

Status SuperBlock::SetWalAnchor(std::uint32_t core_id, const WalAnchorFields& anchor) noexcept {
    if (core_id >= kMaxCores) {
        return Status::InvalidArgument("superblock: WAL anchor core_id " +
                                       std::to_string(core_id) + " is at or above kMaxCores");
    }
    if (core_id != 0) {
        // superblock.hpp's SetWalAnchor comment carries the rule: `Decode`
        // admits one topology (AM-S4(d)), so slot 0 is the only slot. The
        // 64-slot array stays in the on-disk layout because
        // shrinking it would be a second format event no reader wants.
        return Status::InvalidArgument(
            "superblock: this database has one WAL stream, so core " + std::to_string(core_id) +
            " has no anchor slot; publish the fold into slot 0 instead");
    }
    wal_anchors_[core_id] = anchor;
    if (core_id + 1 > fields_.wal_anchor_count) {
        fields_.wal_anchor_count = core_id + 1;
    }
    return Status::OK();
}

Status SuperBlock::SetNextTrxId(std::uint64_t next) noexcept {
    if (next < fields_.next_trx_id) {
        return Status::InvalidArgument("superblock: next_trx_id may not move backwards, from " +
                                       std::to_string(fields_.next_trx_id) + " to " +
                                       std::to_string(next));
    }
    fields_.next_trx_id = next;
    return Status::OK();
}

void SuperBlock::MarkMounted(std::uint64_t now_unix_seconds) noexcept {
    fields_.last_mount_time = now_unix_seconds;
}

Status SuperBlock::SetCoreCount(std::uint32_t cores) noexcept {
    if (Status s = CheckCoreCount(cores); !s.ok()) return s;
    fields_.core_count = cores;
    return Status::OK();
}

}  // namespace kds::server

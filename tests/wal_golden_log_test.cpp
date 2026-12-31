#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/storage/crc32c.hpp"
#include "kds/wal/memory_log_device.hpp"
#include "sim/instance.hpp"

// AL-R7's golden log (`instructions/v3.0.0/workorder-al-m0-single-wal.md`):
// the `cores = 1` WAL bytes are pinned, so that every stage of the single
// stream can prove it changed nothing on the path a single-core instance
// runs. One fixed statement script over a fresh in-memory instance, a clean
// shutdown, and a CRC32C over every segment byte the log device holds.
//
// The pin is a *contract on the bytes*, so it moves only when the bytes are
// meant to move - a record format change, a new record on this path - and
// the commit that moves it says why. A mismatch with no such commit is the
// regression this test exists to catch.
//
// Two assertions, deliberately distinct: two fresh instances running the
// script agree with each other (the engine is deterministic on this path),
// and both agree with the pin (the bytes are the pinned bytes). A failure
// of the first is nondeterminism, never a format drift, and must not be
// answered by re-pinning.

namespace kds::sim {
namespace {

// Pinned on `worktree-v3.0.0-arch-revision` from the engine at `d15b5ac`
// (`v2.7.0-134-gd15b5ac`), before AL-S1a touched the stream, as
// 0x07b052c3. **Re-pinned at AT-S21** (on `at-s21-log-under-hold`), and for
// one reason: a spill is noted and logged at its append, under its var-heap
// page's hold - its UNDO_WRITE then its VARHEAP_APPEND - where it was noted
// after the row's placement and logged inside `LogInsert`. Row 6 is the
// script's one spill (the updates spill nothing and no index exists), so its
// two spill records move ahead of the row's own undo record and `HEAP_INSERT`;
// RV3's undo-before-append order holds, and no record's bytes change.
// **Re-pinned when the split relation was retired** (on
// `retire-split-relations`, `raft-marks-2026-09-30.md` §9): bootstrap no
// longer creates `sys.ranges`, so its `sys.objects` and `sys.tables` rows -
// both logged through `InsertRow` - leave the stream, and every later
// record's LSN moves with them.
// **Re-pinned at BB-S3** (on `bb-issue-under-the-leaf`,
// `instructions/v3.0.0/workorder-bb-issue-under-the-leaf.md` BB-R3): a named
// key's encode now precedes its admission, so its `sys.tables` mark record
// follows its spill records where it used to precede them. Row 6 is the
// script's one spill - a heap row, admitted just before `ChainInsert` as the
// heap arm was at BB-S3 - so its UNDO_WRITE and VARHEAP_APPEND move ahead of
// its mark record; no record's bytes change, and every other row's records
// keep their order.
// **Re-pinned at BD-S2** (on `keep-btree-leaf-slots`,
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md` BD-R3 E2): a
// row placed in a B+ tree leaf logs `BTREE_INSERT` (type 29), where it
// logged `HEAP_INSERT` (type 5). `golden_tree`'s two rows are the script's
// two such records; their payloads are byte-identical, so the stream moves
// by the two type bytes and their CRCs, and every heap record is unchanged.
// **Re-pinned at BR-S10** (on `br-backup-restore`, 2026-10-12,
// `instructions/v3.0.0/workorder-br-backup-restore.md` §11): the boot's
// completion checkpoint writes every dirty page before it begins
// (`CheckpointAfterRecovery`), so its CHECKPOINT_BEGIN carries an empty dirty
// table where it listed the bootstrap's pages; that record shrinks and every
// later record's LSN moves with it, and that checkpoint's CHECKPOINT_END names
// its own BEGIN as the redo start. The script's records are otherwise the
// same records; the run's own checkpoints keep their dirty tables.
// **Re-pinned at BV-S1** (on `cn4-transition-refresh`,
// `instructions/v3.2.0/workorder-bv-transition-constraints.md` BV-Q1 (a)):
// bootstrap creates `sys.transitions`, so its `sys.objects`, `sys.tables`
// and six `sys.columns` rows - logged through `InsertRow` - join the stream
// after `sys.assertions'`, and every later record's LSN moves with them. No
// record's format changes.
// **Re-pinned at BW-S1** (on `worktree-bw-instant-add-drop-column`,
// `instructions/v3.3.0/workorder-bw-instant-add-drop-column.md` BW-R9): a
// `sys.columns` row carries a flags byte and a `sys.tables` row a spare-slot
// count, so every catalog row image the stream logs is one or two bytes
// longer and every later LSN moves. No record kind's framing changes.
// **Re-pinned at AQ-S1** (on `worktree-aq-expression-cabins`,
// `instructions/v3.3.0/workorder-aq-expression-cabins.md` AQ-Q9): bootstrap
// creates `sys.cabin_exprs`, so its `sys.objects`, `sys.tables` and six
// `sys.columns` rows join the stream after `sys.transitions'`, and every later
// record's LSN moves with them. The script declares no Cabin, so no record's
// format changes.
// **Re-pinned at BZ-S1** (on `worktree-by-heap-redefine`,
// `instructions/v3.4.0/workorder-bz-heap-hidden-key.md` BZ-R1): `golden_heap`
// is a heap, which is now a btree whose column 0 is a hidden tuple key - its
// `sys.columns` gains that row, its root is a leaf, and its rows log
// `BTREE_INSERT` where they logged `HEAP_INSERT` behind a chain. Every later
// LSN moves. No record kind's framing changes.
// **Re-pinned when `sys.tables` lost its name copy** (on
// `fix-rename-sys-tables-name`, `catalog.md` CT7): every `sys.tables` row
// image the stream logs - an insert or an overwrite of the mark - carries 64
// zero bytes at `kRetiredNameOffset` where it carried the relation's name.
// The row's size is unchanged, so no LSN moves; only those bytes and their
// records' CRCs do.
// **Re-pinned at CD-S3** (on `worktree-cd-column-slot-cleaning`,
// `instructions/v3.4.0/workorder-cd-dropped-column-cleaning.md` CD-OI-5 (a)):
// a `sys.columns` row carries a `generation` word, so every column row image
// the stream logs is four bytes longer and every later LSN moves. No record
// kind's framing changes. Pinned again where the two met, on the merge.
// **Re-pinned at CY-S1** (on `cx-plan-change-option`,
// `instructions/v3.4.0/workorder-cy-managed-statistics.md`): bootstrap
// creates `sys.statistics`, so its `sys.objects` and `sys.tables` rows -
// logged through `InsertRow` - join the stream after `sys.fkeys'`, and every
// later record's LSN moves with them. The relation's own rows are unlogged
// (CR6), so no other record joins and
// no record's format changes.
// **Re-pinned at CX-S1a** (on `cx-plan-change-option`,
// `instructions/v3.4.0/workorder-cx-managed-plans.md`): bootstrap creates
// `sys.plans`, the fourth declaration relation, so its `sys.objects`,
// `sys.tables` and six `sys.columns` rows join the stream and every later
// record's LSN moves with them; its var-heap root takes a page id, so every
// user page named after it is one higher. The script captures no plan, so
// no row of the relation is logged, and no record's format changes.
// **Re-pinned at DB-S1** (on `db-torn-page-healing`,
// `instructions/v3.4.0/workorder-db-torn-page-healing.md` DB-R1): a write
// fetch of a page the device holds logs that page's FULL_PAGE_IMAGE first,
// so the script's stream gains one image of every bootstrap page it writes
// after the boot's flush, each at `kNoTxnId`, and every later LSN moves. No
// record kind is added and none changes its framing (DB-R5).
// **Re-pinned at DH-S1b** (on `dh-page-image-volume`,
// `instructions/v3.4.0/workorder-dh-page-image-volume.md` DH-Q11 (a)): the
// write fetch's image of a page that shrinks is a PACKED_PAGE_IMAGE, record
// kind 35, so each image the script's stream gained at DB-S1 is a shorter
// record of the new kind and every later LSN moves. FULL_PAGE_IMAGE's
// framing is unchanged; the script images no page that fails to pack.
// **Re-pinned at DA-S3** (on `di-shape-identity`,
// `instructions/v3.4.0/workorder-da-access-stats-memory-resident.md` DA-Q1
// (a), superblock 38): bootstrap no longer creates `sys.access_stats`, so
// its two logged rows - `sys.objects`' and `sys.tables`' - leave the
// stream, every later record's LSN moves, and every later row on those two
// pages, bootstrap's own and the script's, lands one slot earlier. No
// record's format changes.
// **The value is the two together**: each re-pin above moved the stream, and
// this is the stream with both, pinned at the merge that joined them.
// **Re-pinned at DN-S2** (on `dn-dd-s4-into-dn-s2`,
// `instructions/v3.5.0/workorder-dn-heap-rowid.md`, superblock 39):
// `golden_heap` is a heap of data pages now - its root is a `kHeapData`
// page's PAGE_INIT with `min_key` 1, its Keystone index is created with it
// (an image of the index root, a `sys.indexes` row, an anchor slot), each
// row is a HEAP_INSERT at its slot and carries an INDEX_INSERT into the
// Keystone index, and every later LSN moves. No record kind changes its
// framing.
// **Re-pinned at DP-S1** (on `worktree-dp-view`,
// `instructions/v3.5.0/workorder-dp-view.md` DP-R8, superblock 40):
// bootstrap creates `sys.views` (page 19), so its `sys.objects` and
// `sys.tables` rows join the stream, every later LSN moves, and every later
// row on those two pages lands one slot later. No record kind changes its
// framing.
// **Re-pinned at DX-S2** (on `dx-pool-under-pressure`,
// `instructions/v3.5.0/workorder-dx-pool-under-pressure.md` §2.4): a
// writeback stamps the checksum into its copy, never the frame, so a page
// image logged from a frame after a writeback carries the frame's checksum
// field as its load or format left it, not the last write's CRC. Those four
// bytes of each such image move, and a PACKED_PAGE_IMAGE packs them as it
// packs any bytes, so its length - and every later LSN - may move with
// them. No record kind or framing changes. Redo never verifies an image's
// checksum, and an image reaches the device only through a writeback, which
// stamps it.
// **Re-pinned at FP-S2** (on `wf-fp`,
// `instructions/v3.6.0/workorder-fp-extension-interface.md`): bootstrap
// creates `sys.extensions`, the fifth declaration relation (page 20, oid
// 169), so its `sys.objects`, `sys.tables` and six `sys.columns` rows join
// the stream and every later record's LSN moves with them; its var-heap root
// takes a page id, so every user page named after it is one higher. The
// script creates no extension, so no row of the relation is logged, and no
// record's format changes.
// **Re-pinned at ED-S1** (on `wf-ed`,
// `instructions/v3.6.0/workorder-ed-backup-second-pass.md` ED-Q1 (a)):
// every CHECKPOINT_END carries a trailing 8-byte wall-clock mark, so each of
// the script's ends is 8 bytes longer and every later LSN moves. The
// simulation's checkpoints read a fixed clock (`SimWallTimeUs`), so the
// bytes stay deterministic. No record kind changes and no decoder reads
// less than before.
// **Re-pinned at FQ-S1** (on `wf-fq`,
// `instructions/v3.6.0/workorder-fq-templated-transaction.md`): bootstrap
// creates `sys.templates`, the sixth declaration relation (page 21, oid 176),
// so its `sys.objects`, `sys.tables` and six `sys.columns` rows join the
// stream and every later record's LSN moves with them; its var-heap root
// takes a page id, so every user page named after it is one higher. The
// script registers no template, so no row of the relation is logged, and no
// record's format changes.
// **Re-pinned at GA-S2** (on `wf-ga`,
// `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` GA-Q3
// (a)): every row record and undo append - a catalog row's and a user row's,
// `HEAP_INSERT`, `HEAP_OVERWRITE`, `BTREE_INSERT`, `UNDO_WRITE` - is logged
// through `WalManager::AppendRow`, packed under the kind that stands beside
// it (38 to 41) where its packed record is shorter, so those records' kinds
// and payloads change and every later record's LSN moves down with them. The
// payload each rebuilds is the payload the row kind carried, byte for byte
// (`wal_packed_row_test.cpp`, `wal_redo_test.cpp`), and no other record's
// format changes.
// **Re-pinned at WAL-AB-001-S2** (on `wal-ab-001-s2-wip`,
// `instructions/v3.6.0/workorder-wal-ab-001-recycled-segment-body.md` Q2
// (a), segment format 3): every segment's header carries its `RecordKey` and
// the volume's identity under its CRC, and every record's bytes 4 to 7 are
// the tag under that key where the record's CRC32C stood. No record's
// length, LSN, kind or payload moves. The log stays a function of the
// script alone: a simulated device draws its keys from
// `LogDevice::DrawRecordKey`'s fixed sequence and is bootstrapped under
// `kUnnamedVolumeId` - which `TheSingleCoreScriptIsDeterministic` reads.
// **Re-pinned at WAL-AE-001-S2** (on `wf-wal-ae-001`,
// `instructions/v3.6.0/workorder-wal-ae-001-update-as-one-record.md` E1):
// the script's two logged `UPDATE`s each log one `UPDATE_ROW` (42, packed
// 43) where they logged an `UNDO_WRITE` and a `HEAP_OVERWRITE`, so those
// records' kinds, lengths and payloads change and every later record's LSN
// moves down with them. The two payloads the record rebuilds are the ones the
// two records carried, byte for byte (`wal_update_row_test.cpp`); no other
// record's format changes.
// **Re-pinned at goal run G1798165042035** (`docs/spec/wal.md` §10, a packed
// image's format 2): the script's page images and split pages are logged under
// the byte code where it is shorter, so those records' lengths and payloads
// change and every later record's LSN moves down with them. The page each
// rebuilds is the page that was logged, byte for byte
// (`wal_payload_test.cpp`, `wal_redo_test.cpp`); no other record's format
// changes.
// **Re-pinned at KEY-AB-001-S1** (on `wf-key-ab-001`,
// `instructions/v3.7.0/workorder-key-ab-001-a-bounded-key-in-52-bits.md` Q7
// (a), superblock 45): a `sys.indexes` row holds eight key columns, so the
// one the script logs - `golden_heap`'s Keystone index's - is 8 bytes longer
// and every later record's LSN moves. No other row moves: the script's ids
// are below 2^48, whose words read the same at 52 bits, and it embeds no key,
// so its `sys.tables` rows are 0 where the key's columns are now. No record
// kind changes its framing.
constexpr std::uint32_t kGoldenLogCrc = 0xccbcb061u;

const char* const kScript[] = {
    "CREATE TABLE golden_heap (id int64, v int64, name varchar) HEAP",
    "CREATE TABLE golden_tree (id int64, v int64, name varchar) BTREE",
    "INSERT INTO golden_heap VALUES (1, 10, 'one')",
    "INSERT INTO golden_heap VALUES (2, 20, 'two')",
    "INSERT INTO golden_heap VALUES (3, 30, 'three')",
    "INSERT INTO golden_tree VALUES (1, 100, 'hundred')",
    "INSERT INTO golden_tree VALUES (2, 200, 'two hundred')",
    "UPDATE golden_heap SET v = 21 WHERE id = 2",
    "DELETE FROM golden_heap WHERE id = 3",
    "BEGIN",
    "INSERT INTO golden_heap VALUES (4, 40, 'four')",
    "UPDATE golden_tree SET v = 201 WHERE id = 2",
    "COMMIT",
    "BEGIN",
    "INSERT INTO golden_heap VALUES (5, 50, 'five')",
    "ROLLBACK",
    // A value past the inline width, so the var-heap logs too.
    "INSERT INTO golden_heap VALUES (6, 60, '"
    "spilled-spilled-spilled-spilled-spilled-spilled-spilled-spilled-"
    "spilled-spilled-spilled-spilled-spilled-spilled-spilled-spilled')",
};

// The whole log, segment by segment, as the device holds it after the
// clean shutdown - including the segment headers and the zeroed tails, so
// that a record moving by one byte moves the answer.
std::uint32_t LogCrc(wal::MemoryLogDevice& device) {
    const std::uint64_t segment_size = device.segment_size();
    std::vector<std::byte> segment(static_cast<std::size_t>(segment_size));
    std::vector<std::byte> all;
    all.reserve(static_cast<std::size_t>(segment_size * device.end_segment()));
    for (std::uint64_t no = 0; no < device.end_segment(); ++no) {
        EXPECT_TRUE(device.ReadAt(no, 0, segment).ok());
        all.insert(all.end(), segment.begin(), segment.end());
    }
    return storage::Crc32c(all);
}

std::uint32_t RunScript() {
    // Its own segment size, pinned with the bytes: the golden is a statement
    // about the record format, and the simulator's default segment moved for
    // recycling (BC-S4) without the format moving at all.
    SimInstanceOptions options;
    options.wal_segment_bytes = 1ull << 20;
    auto created = SimInstance::Create(options);
    EXPECT_TRUE(created.ok()) << created.status().message();
    if (!created.ok()) return 0;
    SimInstance& db = *created.value();
    for (const char* sql : kScript) {
        const std::string reply = db.Execute(sql);
        EXPECT_NE(reply.rfind("ERR", 0), 0u) << sql << " -> " << reply;
    }
    EXPECT_TRUE(db.CleanShutdown().ok());
    return LogCrc(db.log_device());
}

TEST(WalGoldenLog, TheSingleCoreScriptIsDeterministic) {
    EXPECT_EQ(RunScript(), RunScript());
}

TEST(WalGoldenLog, TheSingleCoreScriptWritesThePinnedBytes) {
    const std::uint32_t crc = RunScript();
    EXPECT_EQ(crc, kGoldenLogCrc) << "actual crc32c 0x" << std::hex << crc
                                  << " - if the bytes were meant to move, re-pin "
                                     "in the same commit and say why";
}

}  // namespace
}  // namespace kds::sim

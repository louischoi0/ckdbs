#pragma once

// sim/integrity.hpp — the instance-wide integrity sweep (bench/workplan-
// teststrategy SIM02): CheckInstance() walks a **quiesced** instance and
// reports every violated structural invariant it can see, each finding
// tagged with the check that produced it so a corrupted byte names its
// category.
//
// What it checks, against docs/spec/heap-and-tuple.md's numbered invariants:
//
//   kPageHeader     page header validates; on the device-backed overload,
//                   every allocated non-headerless page is readable (which
//                   re-verifies its checksum on a cold read) and validates.
//   kCatalog        ListTables walks, oids and names are unique, every
//                   user relation resolves to a TableAccess.
//   kChainOrder     invariants 2 and 3: every tuple's id >= its page's
//                   min_key, and each page's ids sit entirely below the
//                   successor page's min_key along the leaf chain.
//   kBtreeStructure separators: an internal entry's sep_key equals its
//                   child page's min_key, entries ascend, levels descend.
//   kKeystone       invariant 5: reserved bits zero (the decode masks the id,
//                   so "id <= kMaxKeystoneId" is not a check that can fire).
//   kRowSize        invariant 13: payload length equals the relation's
//                   RowLayout row_size, exactly; and a dropped column
//                   flagged clean (CD-S3) holds a zero cell with its null
//                   bit set in every row.
//   kTrxId          a stored trx_id at or above the instance's own ceiling
//                   names a transaction that was never issued. The caller
//                   hands the in-memory ceiling: page 0's is as old as the
//                   last anchor (`txn/trx_id.hpp`). 0 skips the check.
//   kUndoPtr        every nonzero undo_ptr decodes plausibly and points at
//                   a kUndo page. The chain walk it once included was
//                   retired by the undo purge - a settled page recycles,
//                   so a committed tuple's pointer may legally name bytes
//                   that belong to newer records now (integrity.cpp says
//                   why the two surviving halves stay true under reuse).
//   kVarHeap        the per-relation var-heap chain is walkable and typed
//                   kVarHeap; every kSpilled cell resolves to bytes of the
//                   recorded length on a page of this relation's own chain.
//   kSlotOrder      every page's slot order is its key order - a page's
//                   keyed slots, live and delete-marked, ascend by Keystone
//                   id: a btree leaf's by placement (BD-R1,
//                   `instructions/v3.0.0/workorder-bd-sorted-leaf-named-
//                   keys.md`), a heap page's by issue order (BB-R7). The
//                   sim drives one session on core 0, so this guards the
//                   single-core and recovery paths; a
//                   cross-core window is the two-core rig's to reach.
//
// Deliberately out of scope for v1, stated rather than implied: catalog
// relations (`sys.*`) are checked at the catalog level only — their rows
// are typed catalog codecs, not user tuples, so the per-tuple checks do
// not apply to them (`sys.assertions`, the one exception, is stored in
// user tuple format and is skipped with them). The documented-gap ghost detector (docs/spec/txn.md section 8) lives
// in the loop's oracle reconciliation, not here: an uncommitted-but-
// surviving row is structurally indistinguishable from a committed one,
// which is precisely the gap.
//
// The sweep never mutates and holds no page span across a cross-page
// fetch: per-tuple facts that need another page (undo pointers, spilled
// cells) are collected during the walk and resolved after it — the same
// span discipline docs/spec/parser-v2.md I15 R1 imposes on the executor.

#include <cstdint>
#include <string>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/storage/device_page_store.hpp"
#include "kds/storage/page_device.hpp"
#include "kds/storage/page_store.hpp"

namespace kds::sim {

enum class CheckKind : std::uint8_t {
    kPageHeader = 0,
    kCatalog = 1,
    kChainOrder = 2,
    kBtreeStructure = 3,
    kKeystone = 4,
    kRowSize = 5,
    kTrxId = 6,
    kUndoPtr = 7,
    kVarHeap = 8,
    kSlotOrder = 9,
};

const char* CheckKindName(CheckKind kind);

struct Finding {
    CheckKind kind;
    PageId page_id;  // kInvalidPageId when the finding is not page-scoped
    std::string detail;
};

struct IntegrityReport {
    std::vector<Finding> findings;

    // Coverage counters, so "clean" is distinguishable from "looked at
    // nothing".
    std::size_t relations_swept = 0;
    std::size_t pages_swept = 0;
    std::size_t tuples_swept = 0;

    bool ok() const { return findings.empty(); }

    // Findings of one category — the corruption tests key on this.
    std::size_t CountOf(CheckKind kind) const;

    // One line per finding, or "integrity clean" with the coverage counts.
    std::string Summary() const;
};

// The catalog-reachable sweep: everything the catalog can name, walked
// through the same PageStore interface the engine reads through.
IntegrityReport CheckInstance(storage::PageStore& store, catalog::Catalog& catalog,
                              std::uint64_t next_trx_id);

// The device-backed sweep adds what only a DevicePageStore can offer: every
// *allocated* page is fetched (verifying its checksum if it is not already
// resident) and its header validated, headerless pages excluded by the
// store's own map.
IntegrityReport CheckInstance(storage::DevicePageStore& store,
                              storage::PageDevice& device,
                              catalog::Catalog& catalog, std::uint64_t next_trx_id);

}  // namespace kds::sim

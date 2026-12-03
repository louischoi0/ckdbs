#pragma once

#include <cstdint>

#include "kds/base/log.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"
#include "kds/server/superblock.hpp"
#include "kds/storage/page_store.hpp"
#include "kds/storage/tagged_cell.hpp"

// Whole-database bring-up: given a PageStore, load an existing database or
// create a fresh one - and bootstrap the catalog **only if fresh**.
//
// That condition is the whole point of this file. Catalog::Bootstrap()
// unconditionally (re)creates the fixed catalog pages, so running it
// against an existing database would clobber real data. The fresh/existing
// branch here - decided by whether a valid SuperBlock image already sits
// at kds::server::kSuperBlockPageId - exists to make that mistake
// impossible to make by accident.

namespace kds::bootstrap {

// Everything a caller needs after bringing a database up: the loaded or
// freshly-created SuperBlock, and a Catalog ready for use. `catalog` holds
// a reference to the `store` passed to BootstrapDatabase() - the caller
// must keep that PageStore alive at least as long as this result.
struct BootstrapResult {
    server::SuperBlock superblock;
    catalog::Catalog catalog;
    // Whether this call made the volume (the fresh path below) rather than
    // found it. A created volume is in the pool only: nothing here writes
    // it back, and the caller that opens a log beside it makes it durable
    // first (`Expeditor::Open`, wal.md §4.1).
    bool created = false;
};

// Brings a database up on `store`:
//   - If a valid SuperBlock image (correct magic) is already at
//     kds::server::kSuperBlockPageId, loads it, stamps last_mount_time to
//     `now_unix_seconds`, and encodes it into the page's frame (nothing here
//     syncs it; the store writes it back like any dirty page). The
//     catalog's fixed pages are assumed to already exist and are left
//     untouched - Catalog::Bootstrap() is NOT called on this path.
//   - If a page is there but does not decode as a SuperBlock, refuses with
//     the decode's error and touches nothing - a corrupt database is never
//     mistaken for a fresh one.
//   - Otherwise (NotFound: no page there yet), treats this as a fresh
//     database: creates the page and encodes a brand-new SuperBlock, then
//     runs Catalog::Bootstrap() to allocate the fixed catalog pages and
//     populate their bootstrap rows.
//
// `inline_cell_width` is the running configuration's kds.inline_cell_width
// (storage/tagged_cell.hpp). On the fresh path it is **pinned** into the
// new superblock; on the existing path it is **validated** against the
// pinned one and a disagreement refuses the mount with InvalidArgument,
// naming both values (docs/rules/rule-fixed-length-tuple.md section 4). The check
// is not pedantry: on-disk tuple layout is computed from the width, so a
// database opened under a different one decodes every row at the wrong
// offsets rather than failing.
//
// `cores` is the running configuration's `cores`, **recorded, not pinned**
// (AT-S9): nothing on the volume names a core and the WAL is one stream, so
// a mount at another count rewrites the superblock's count and logs the
// change (`crosscore.md` CC7-CC10).
//
// Fails if `store` reports an unexpected error at any step, if
// `inline_cell_width` or `cores` is outside its legal range, if the width
// disagrees with the pinned one, or if Catalog::Bootstrap() fails on the
// fresh path.
//
// `log` (optional, component tag "bootstrap") receives the one fact this
// function decides and nothing else can recover afterwards: whether this
// was a fresh database or an existing one. The returned Catalog carries
// the same logger, so catalog writes are reported from here on. It must
// outlive both the call and the returned result.
// **Every volume this build creates is `kSingleStream`** (AR0 M0, AL-S1c's
// flip), chosen once here and pinned for the life of the volume.
//
// **There is no parameter for the other topology** (AM-R4a, D14): a v3
// build mounts only volumes it created, and `superblock.cpp`'s `Decode`
// refuses any image that is not `kSuperBlockVersion`. The per-core-stream
// topology, the lease, the CC7 fault grants and the stamp claim retired
// (AM-S4(d), AW-S1b); their history is at cf889b63.
//
// `kPerCoreStreams` survives as a *value* `Decode` still names, because a
// field it cannot read is a field it must refuse rather than assume.
//
// **`volume_id` is the identity a volume created here carries for life**
// (`SuperBlock::volume_id`); an existing volume keeps its own and the
// argument is not read. It is the caller's to supply, never drawn here: the
// server draws one (`server::DrawVolumeId`), and a simulation or a cell
// leaves the default, so that what it writes is a function of its inputs.
StatusOr<BootstrapResult> BootstrapDatabase(
    storage::PageStore& store, std::uint64_t now_unix_seconds,
    std::uint32_t inline_cell_width = storage::kDefaultInlineCellWidth,
    std::uint32_t cores = 1, Logger* log = nullptr,
    std::uint64_t volume_id = kUnnamedVolumeId);

}  // namespace kds::bootstrap

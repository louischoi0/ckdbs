#pragma once

// Incremental backups (ED-S3, `docs/spec/backup.md` B15-B17): what a chain
// member stores beside its data copy, which pages an incremental copies,
// and how a restore lays a chain down.
//
// **Every path B backup an ED build writes carries `kds.crc`**: the CRC32C
// of every page of its data copy as it stands when STOP's worker checks it
// (the copier's read, then STOP's map images), one little-endian `uint32`
// a page id - 0.05 % of the volume. That table is what a child is diffed
// against. **An incremental's `kds.db` is sparse**: only the pages it
// copied are written, at their own offsets, and `kds.pages` lists them, one
// little-endian `uint32` a page id, ascending.
//
// **ED-R3, the copy rule** (`MustCopyPage`): a page is skipped only when its
// id is inside the parent's table, its bytes hash as the parent's did, and
// either it is all zeros or its type is a logged one
// (`storage::IsLoggedPageType`) whose `page_lsn` is below the parent's start
// - so a miss needs both a change that moved no stamp and a CRC32C
// collision on that page (ED-S0's census: `page_lsn` alone is not a
// complete test). Page 0 is always copied.
//
// No locking: every function here works on files a caller owns.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/status.hpp"
#include "kds/server/backup_manifest.hpp"

namespace kds::server {

inline constexpr const char* kBackupPageCrcName = "kds.crc";
inline constexpr const char* kBackupPageListName = "kds.pages";
// ED-Q3 (a): a chain is a full backup and at most this many incrementals.
inline constexpr std::uint32_t kMaxIncrementalDepth = 8;

// The parent an incremental is diffed against, read from its directory at
// `BACKUP COPY ... INCREMENTAL FROM`.
struct IncrementalParent {
    std::uint64_t backup_id = 0;
    std::uint64_t start_lsn = 0;
    std::uint64_t stop_lsn = 0;
    std::uint32_t depth = 0;               // the parent's own chain depth
    std::vector<std::uint32_t> page_crc;   // its `kds.crc`
};

// Reads and checks a parent: a path B backup of this instance's lineage
// whose files match its manifest, carrying `kds.crc`, started at or before
// `start_lsn`, and shallow enough for one more member.
StatusOr<IncrementalParent> ReadIncrementalParent(const std::string& dir, std::uint64_t lineage_id,
                                                  std::uint64_t start_lsn);

bool MustCopyPage(const IncrementalParent& parent, PageId id,
                  std::span<const std::byte, kPageSize> page, std::uint32_t crc);

// `values` as little-endian `uint32`s in `dir/name`, durably, described in
// `out` for the manifest.
Status WriteU32File(const std::string& dir, const std::string& name,
                    const std::vector<std::uint32_t>& values, BackupFile* out);
StatusOr<std::vector<std::uint32_t>> ReadU32File(const std::string& path);

// One member of a chain as a restore names it.
struct ChainMember {
    std::string dir;
    BackupManifest manifest;
};

// ED-R1: `members` are the incrementals after `base`, in order. Each must
// name its predecessor's identity (backup id, start, stop) and lineage, and
// the chain must fit `kMaxIncrementalDepth`; a missing, reordered or
// foreign member is refused naming it, before anything is written.
Status CheckChain(const ChainMember& base, const std::vector<ChainMember>& members);

// Lays every member's copied pages over `data_file` (the base's copy),
// oldest first, sizes the file to the last member's `data_pages`, and
// checks every page against the last member's `kds.crc`: a chain that does
// not reproduce what its last member read is refused, naming the page.
Status AssembleChain(const std::vector<ChainMember>& members, const std::string& data_file);

}  // namespace kds::server

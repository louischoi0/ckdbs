#include "kds/server/backup_chain.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>

#include <fcntl.h>
#include <unistd.h>

#include "kds/storage/crc32c.hpp"
#include "kds/storage/page_header.hpp"

namespace kds::server {
namespace {

namespace fs = std::filesystem;

struct Fd {
    int fd = -1;
    explicit Fd(int f) : fd(f) {}
    ~Fd() {
        if (fd >= 0) ::close(fd);
    }
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
};

Status Errno(const std::string& what) { return Status::IoError(what + ": " + std::strerror(errno)); }

Status PreadAll(int fd, std::byte* out, std::size_t len, std::uint64_t offset,
                const std::string& what) {
    std::size_t done = 0;
    while (done < len) {
        const ::ssize_t n = ::pread(fd, out + done, len - done, static_cast<::off_t>(offset + done));
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return Errno("backup: read " + what);
        if (n == 0) return Status::Corruption("backup: " + what + " ends early");
        done += static_cast<std::size_t>(n);
    }
    return Status::OK();
}

std::string Identity(const BackupManifest& m) {
    return "backup " + std::to_string(m.backup_id) + " (lsn " + std::to_string(m.start_lsn) +
           " .. " + std::to_string(m.stop_lsn) + ")";
}

bool HasFile(const BackupManifest& m, const char* name) {
    return std::any_of(m.files.begin(), m.files.end(),
                       [&](const BackupFile& f) { return f.name == name; });
}

}  // namespace

StatusOr<std::vector<std::uint32_t>> ReadU32File(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) return Status::NotFound("backup: cannot read " + path);
    std::vector<char> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (raw.size() % 4 != 0) {
        return Status::Corruption("backup: " + path + " is not a whole number of entries");
    }
    std::vector<std::uint32_t> values(raw.size() / 4);
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto* b = reinterpret_cast<const unsigned char*>(raw.data() + i * 4);
        values[i] = std::uint32_t{b[0]} | std::uint32_t{b[1]} << 8 | std::uint32_t{b[2]} << 16 |
                    std::uint32_t{b[3]} << 24;
    }
    return values;
}

Status WriteU32File(const std::string& dir, const std::string& name,
                    const std::vector<std::uint32_t>& values, BackupFile* out) {
    std::vector<std::byte> raw(values.size() * 4);
    for (std::size_t i = 0; i < values.size(); ++i) {
        for (int k = 0; k < 4; ++k) {
            raw[i * 4 + k] = static_cast<std::byte>(values[i] >> (8 * k));
        }
    }
    const std::string path = (fs::path(dir) / name).string();
    {
        Fd f(::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
        if (f.fd < 0) return Errno("backup: create " + path);
        if (Status s = PwriteAll(f.fd, raw.data(), raw.size(), 0, path); !s.ok()) return s;
        if (::fsync(f.fd) != 0) return Errno("backup: fsync " + path);
    }
    out->name = name;
    out->size = raw.size();
    out->crc32c = storage::Crc32cExtend(storage::kCrc32cInit, raw);
    return Status::OK();
}

StatusOr<IncrementalParent> ReadIncrementalParent(const std::string& dir, std::uint64_t lineage_id,
                                                  std::uint64_t start_lsn) {
    auto read = ReadManifest(dir);
    if (!read.ok()) return read.status();
    const BackupManifest& m = read.value();
    const std::string named = "BACKUP COPY INCREMENTAL: the parent " + dir + " (" + Identity(m) + ")";
    if (m.path != 'B' || !HasFile(m, kBackupPageCrcName)) {
        return Status::InvalidArgument(named + " carries no page table (" + kBackupPageCrcName +
                                       "); a parent is a base backup this build's copier wrote");
    }
    if (m.lineage_id != lineage_id) {
        return Status::InvalidArgument(named + " is of lineage " + std::to_string(m.lineage_id) +
                                       ", not this instance's " + std::to_string(lineage_id));
    }
    if (m.start_lsn > start_lsn) {
        return Status::InvalidArgument(named + " starts after this backup's start lsn " +
                                       std::to_string(start_lsn));
    }
    if (m.chain_depth >= kMaxIncrementalDepth) {
        return Status::InvalidArgument(named + " is already " + std::to_string(m.chain_depth) +
                                       " incrementals deep; a chain holds at most " +
                                       std::to_string(kMaxIncrementalDepth) +
                                       " - take a full backup");
    }
    if (Status s = VerifyBackupFiles(dir, m); !s.ok()) return s;
    auto crc = ReadU32File((fs::path(dir) / kBackupPageCrcName).string());
    if (!crc.ok()) return crc.status();
    IncrementalParent parent;
    parent.backup_id = m.backup_id;
    parent.start_lsn = m.start_lsn;
    parent.stop_lsn = m.stop_lsn;
    parent.depth = m.chain_depth;
    parent.page_crc = std::move(crc.value());
    return parent;
}

bool MustCopyPage(const IncrementalParent& parent, PageId id,
                  std::span<const std::byte, kPageSize> page, std::uint32_t crc) {
    if (id == 0 || id >= parent.page_crc.size() || crc != parent.page_crc[id]) return true;
    if (std::all_of(page.begin(), page.end(), [](std::byte b) { return b == std::byte{0}; })) {
        return false;  // zeros then and zeros now
    }
    // A page that fails its own checksum is written, so the incremental's
    // finish checks it as a full backup's would (B9a, B9b).
    if (!storage::VerifyPageChecksum(page).ok()) return true;
    return !storage::IsLoggedPageType(storage::RawPageType(page)) ||
           storage::GetPageLsn(page) >= parent.start_lsn;
}

Status CheckChain(const ChainMember& base, const std::vector<ChainMember>& members) {
    if (base.manifest.chain_depth != 0) {
        return Status::InvalidArgument(
            "restore: " + base.dir + " (" + Identity(base.manifest) +
            ") is an incremental backup; a chain is laid from its full backup, named first");
    }
    if (members.size() > kMaxIncrementalDepth) {
        return Status::InvalidArgument("restore: a chain holds at most " +
                                       std::to_string(kMaxIncrementalDepth) + " incrementals");
    }
    const BackupManifest* prev = &base.manifest;
    for (std::size_t i = 0; i < members.size(); ++i) {
        const BackupManifest& m = members[i].manifest;
        const std::string named = "restore: incremental " + std::to_string(i + 1) + ", " +
                                  members[i].dir + " (" + Identity(m) + ")";
        if (m.chain_depth == 0) {
            return Status::InvalidArgument(named + " is a full backup, not an incremental");
        }
        if (m.lineage_id != prev->lineage_id || m.parent_backup_id != prev->backup_id ||
            m.parent_start_lsn != prev->start_lsn || m.parent_stop_lsn != prev->stop_lsn ||
            m.chain_depth != prev->chain_depth + 1) {
            return Status::InvalidArgument(
                named + " names parent backup " + std::to_string(m.parent_backup_id) + " (lsn " +
                std::to_string(m.parent_start_lsn) + " .. " + std::to_string(m.parent_stop_lsn) +
                ") at depth " + std::to_string(m.chain_depth - 1) + ", not " + Identity(*prev) +
                " at depth " + std::to_string(prev->chain_depth) +
                "; a chain is named oldest first, every member, none foreign");
        }
        prev = &m;
    }
    return Status::OK();
}

Status AssembleChain(const std::vector<ChainMember>& members, const std::string& data_file) {
    if (members.empty()) return Status::OK();
    Fd out(::open(data_file.c_str(), O_RDWR | O_CLOEXEC));
    if (out.fd < 0) return Errno("restore: open " + data_file);
    std::array<std::byte, kPageSize> page{};
    for (const ChainMember& member : members) {
        auto pages = ReadU32File((fs::path(member.dir) / kBackupPageListName).string());
        if (!pages.ok()) return pages.status();
        const std::string copy = (fs::path(member.dir) / kBackupDataFileName).string();
        Fd in(::open(copy.c_str(), O_RDONLY | O_CLOEXEC));
        if (in.fd < 0) return Errno("restore: open " + copy);
        for (const std::uint32_t id : pages.value()) {
            const std::uint64_t at = std::uint64_t{id} * kPageSize;
            if (Status s = PreadAll(in.fd, page.data(), kPageSize, at, copy); !s.ok()) return s;
            if (Status s = PwriteAll(out.fd, page.data(), kPageSize, at, data_file); !s.ok()) {
                return s;
            }
        }
    }
    const ChainMember& last = members.back();
    const std::uint64_t pages = last.manifest.data_pages;
    if (::ftruncate(out.fd, static_cast<::off_t>(pages * kPageSize)) != 0) {
        return Errno("restore: size " + data_file);
    }
    auto crc = ReadU32File((fs::path(last.dir) / kBackupPageCrcName).string());
    if (!crc.ok()) return crc.status();
    if (crc.value().size() != pages) {
        return Status::Corruption("restore: " + last.dir + "'s page table holds " +
                                  std::to_string(crc.value().size()) + " pages, its manifest " +
                                  std::to_string(pages));
    }
    for (std::uint64_t id = 0; id < pages; ++id) {
        if (Status s = PreadAll(out.fd, page.data(), kPageSize, id * kPageSize, data_file);
            !s.ok()) {
            return s;
        }
        if (storage::Crc32cExtend(storage::kCrc32cInit, page) != crc.value()[id]) {
            return Status::Corruption(
                "restore: page " + std::to_string(id) + " laid down from the chain does not "
                "match what " + Identity(last.manifest) + " read; the chain is not this backup's");
        }
    }
    if (::fsync(out.fd) != 0) return Errno("restore: fsync " + data_file);
    return Status::OK();
}

}  // namespace kds::server

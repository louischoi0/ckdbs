#include "sim/standby.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "kds/storage/cabin_bound_page.hpp"
#include "kds/storage/free_map.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/wal/analysis.hpp"
#include "kds/wal/redo.hpp"
#include "sim/integrity.hpp"
#include "sim/rng.hpp"

namespace kds::sim {

namespace {

using Archive = std::map<std::uint64_t, std::vector<std::byte>>;
using Page = std::array<std::byte, kPageSize>;

// `held`'s segments from `first`, up to the first one it lacks.
StatusOr<std::unique_ptr<wal::MemoryLogDevice>> LogOf(const Archive& held, std::uint64_t first,
                                                      std::uint64_t segment_size) {
    std::vector<std::vector<std::byte>> segments;
    for (auto it = held.find(first); it != held.end() && it->first == first + segments.size();
         ++it) {
        segments.push_back(it->second);
    }
    if (segments.empty()) return Status::NotFound("no segment " + std::to_string(first));
    return LogDeviceOf(segment_size, first, segments);
}

Archive WholeLog(const SimBackupImage& image, const Archive& archive) {
    Archive all = archive;
    for (std::size_t i = 0; i < image.segments.size(); ++i) {
        all.emplace(image.first_segment + i, image.segments[i]);  // the archive's where both
    }
    return all;
}

// The pages two replays must agree on: every one but page 0, whose anchor is
// each one's own, and an assertion's entry pages, which a mount's redo leaves
// to its later pass - the promoted instance's answers cover those.
StatusOr<std::map<PageId, Page>> ComparablePages(storage::PageDevice& device) {
    std::map<PageId, Page> out;
    Page page{};
    for (PageId id = 1; id < device.page_capacity(); ++id) {
        if (Status s = device.ReadPage(id, page); !s.ok()) return s;
        if (storage::RawPageType(page) == static_cast<std::uint8_t>(PageType::kCabinBound)) {
            continue;
        }
        if (std::any_of(page.begin(), page.end(), [](std::byte b) { return b != std::byte{0}; })) {
            out.emplace(id, page);
        }
    }
    return out;
}

// The mount's own analysis and redo over the same volume and log, written
// back: what the standby's pages are held to.
StatusOr<std::map<PageId, Page>> RedoOfAMount(const SimInstanceOptions& options,
                                              const SimBackupImage& image, const Archive& all) {
    auto device = LayOutBackup(options, image);
    if (!device.ok()) return device.status();
    auto log = LogOf(all, image.first_segment, options.wal_segment_bytes);
    if (!log.ok()) return log.status();
    auto store = storage::DevicePageStore::Open(
        *device.value(), storage::FrameCapacity{options.buffer_pool_frames},
        server::kFirstUserPageId);
    if (!store.ok()) return store.status();
    storage::DrainOnPressure drain(*store.value());
    auto analysis = wal::Analyze(*log.value(), 0, {image.start, image.stop});
    if (!analysis.ok()) return analysis.status();
    if (auto redone = wal::Redo(*log.value(), 0, *store.value(), analysis.value()); !redone.ok()) {
        return redone.status();
    }
    if (Status s = store.value()->Sync(); !s.ok()) return s;
    return ComparablePages(*device.value());
}

Status SamePages(const std::map<PageId, Page>& want, storage::PageDevice& device) {
    auto got = ComparablePages(device);
    if (!got.ok()) return got.status();
    for (const auto& [id, page] : want) {
        auto it = got.value().find(id);
        if (it == got.value().end()) {
            return Status::Corruption("page " + std::to_string(id) + " is missing");
        }
        const auto [a, b] = std::mismatch(page.begin(), page.end(), it->second.begin());
        if (a != page.end()) {
            return Status::Corruption("page " + std::to_string(id) + " (type " +
                                      std::to_string(storage::RawPageType(page)) +
                                      ") differs from byte " +
                                      std::to_string(a - page.begin()));
        }
    }
    for (const auto& [id, page] : got.value()) {
        if (want.count(id) == 0) {
            return Status::Corruption("page " + std::to_string(id) + " should not be there");
        }
    }
    return Status::OK();
}

// Every assertion entry on `instance`'s pages, by page and slot: what the
// comparison above leaves out, after each side's recovery has written its
// half. No statement shows a lost one - the directory's counts come from a
// snapshot.
StatusOr<std::map<std::pair<PageId, std::uint16_t>, std::string>> AssertionEntries(
    SimInstance& instance) {
    if (Status s = instance.store().Sync(); !s.ok()) return s;
    std::map<std::pair<PageId, std::uint16_t>, std::string> out;
    Page page{};
    for (PageId id = 1; id < instance.page_device().page_capacity(); ++id) {
        if (!instance.store().IsAllocated(id)) continue;
        if (Status s = instance.page_device().ReadPage(id, page); !s.ok()) return s;
        if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kCabinBound)) {
            continue;
        }
        auto view = storage::cabin::BoundCabinPage::Open(page);
        if (!view.ok()) return view.status();
        for (std::uint16_t i = 0; i < view.value().entry_count(); ++i) {
            auto entry = view.value().Read(i);
            if (!entry.ok()) return entry.status();
            std::array<std::byte, storage::cabin::kEntryBytes> raw{};
            if (Status s = storage::cabin::EncodeEntry(entry.value(), raw); !s.ok()) return s;
            out[{id, i}] = std::string(reinterpret_cast<const char*>(raw.data()), raw.size());
        }
    }
    return out;
}

}  // namespace

StatusOr<std::unique_ptr<SimStandby>> SimStandby::LayOut(const SimInstanceOptions& options,
                                                         const SimBackupImage& image) {
    std::unique_ptr<SimStandby> standby(new SimStandby());
    standby->options_ = options;
    auto device = LayOutBackup(options, image);
    if (!device.ok()) return device.status();
    standby->device_ = std::move(device.value());
    for (std::size_t i = 0; i < image.segments.size(); ++i) {
        standby->local_[image.first_segment + i] = image.segments[i];
    }
    return standby;
}

Status SimStandby::Publish() {
    if (Status s = replay_->PublishRestartPoint(); !s.ok()) return s;
    local_.erase(local_.begin(), local_.lower_bound(replay_->first_needed_segment()));
    return Status::OK();
}

Status SimStandby::Start() {
    replay_.reset();
    auto opened = server::StandbyReplay::Open(
        *device_, storage::FrameCapacity{options_.buffer_pool_frames}, options_.wal_segment_bytes);
    if (!opened.ok()) return opened.status();
    replay_ = std::move(opened.value());
    auto log = LogOf(local_, replay_->first_needed_segment(), options_.wal_segment_bytes);
    if (!log.ok()) return log.status();
    if (Status s = replay_->Start(*log.value()); !s.ok()) return s;
    return Publish();
}

Status SimStandby::Follow(const Archive& archive) {
    for (;;) {
        const std::uint64_t segment = replay_->next_segment();
        auto archived = archive.find(segment);
        if (archived == archive.end()) return Publish();
        auto log = LogDeviceOf(options_.wal_segment_bytes, segment, {archived->second});
        if (!log.ok()) return log.status();
        if (Status s = replay_->Check(*log.value()); !s.ok()) return s;
        local_[segment] = archived->second;
        if (Status s = replay_->Apply(*log.value()); !s.ok()) return s;
        if (replay_->restart_point_due()) {
            if (Status s = Publish(); !s.ok()) return s;
        }
    }
}

StatusOr<std::unique_ptr<SimInstance>> SimStandby::Promote(const SimInstanceOptions& options) && {
    const std::uint64_t first = replay_->first_needed_segment();
    replay_.reset();
    auto log = LogOf(local_, first, options.wal_segment_bytes);
    if (!log.ok()) return log.status();
    return SimInstance::CreateOverDevices(options, std::move(device_), std::move(log.value()));
}

StatusOr<StandbyVerdict> CheckStandby(const SimInstanceOptions& options,
                                      const SimBackupImage& image, const Archive& archive,
                                      const std::vector<std::string>& queries, std::uint64_t seed,
                                      std::uint64_t crashes) {
    StandbyVerdict verdict;
    const Archive all = WholeLog(image, archive);
    auto want = RedoOfAMount(options, image, all);
    if (!want.ok()) return want.status().WithContext("the mount's redo");

    auto clean = SimStandby::LayOut(options, image);
    if (!clean.ok()) return clean.status();
    clean.value()->device().ResetStats();
    if (Status s = clean.value()->Run(archive); !s.ok()) return s.WithContext("the standby");
    const std::uint64_t writes = clean.value()->device().stats().writes;
    verdict.operations = writes + clean.value()->device().stats().syncs;
    verdict.restart_points = clean.value()->replay().progress().restart_points;
    verdict.segments = all.rbegin()->first - (image.stop - 1) / options.wal_segment_bytes;
    if (Status s = SamePages(want.value(), clean.value()->device()); !s.ok()) {
        return s.WithContext("the uncrashed standby against the mount's redo");
    }

    Rng rng(seed);
    const std::uint64_t runs = crashes == 0 ? verdict.operations : crashes;
    for (std::uint64_t run = 0; run < runs; ++run) {
        const std::uint64_t at = crashes == 0 ? run : rng.Below(verdict.operations);
        const std::string where = "crashed at operation " + std::to_string(at) + " of " +
                                  std::to_string(verdict.operations);
        auto laid = SimStandby::LayOut(options, image);
        if (!laid.ok()) return laid.status();
        SimStandby& standby = *laid.value();
        if (at < writes) {
            standby.device().LosePowerAtWrite(at, [] {});
        } else {
            standby.device().FailNextSync(Status::IoError("injected"), at - writes);
        }
        const Status struck = standby.Run(archive);
        standby.Drop();
        if (struck.ok()) {
            return Status::Corruption("the standby " + where + " finished as if nothing struck");
        }
        ++verdict.crashes;
        const auto cut = standby.device().CrashPersisting(rng.Next(), /*tear=*/true);
        standby.device().ClearInjections();
        if (cut.torn.has_value()) ++verdict.tears;
        if (Status s = standby.Run(archive); !s.ok()) {
            // Unlogged pages alone may stay torn (`standby_replay.hpp`).
            const bool unlogged = cut.torn.has_value() &&
                                  (*cut.torn == server::kSuperBlockPageId ||
                                   storage::IsMapPageId(*cut.torn));
            if (unlogged && s.code() == StatusCode::kCorruption) {
                ++verdict.tears_refused;
                continue;
            }
            return s.WithContext("the standby " + where +
                                 (cut.torn ? ", page " + std::to_string(*cut.torn) + " torn"
                                           : std::string()) +
                                 ", started again");
        }
        if (Status s = SamePages(want.value(), standby.device()); !s.ok()) {
            return s.WithContext("the standby " + where);
        }
    }

    // The promoted volume beside a crash mount of the same log.
    SimBackupImage whole = image;
    whole.segments.clear();
    for (const auto& [segment, bytes] : all) {
        if (segment >= image.first_segment) whole.segments.push_back(bytes);
    }
    auto mounted = SimInstance::CreateFromBackup(options, whole);
    if (!mounted.ok()) return mounted.status().WithContext("the crash mount");
    auto promoted = std::move(*clean.value()).Promote(options);
    if (!promoted.ok()) return promoted.status().WithContext("the promoted standby");
    for (SimInstance* instance : {mounted.value().get(), promoted.value().get()}) {
        if (Status s = instance->SettleReclaim(); !s.ok()) return s;
        const IntegrityReport report =
            CheckInstance(instance->store(), instance->page_device(), instance->catalog());
        if (!report.ok()) {
            return Status::Corruption(
                (instance == promoted.value().get() ? "the promoted standby: " : "the mount: ") +
                report.Summary());
        }
    }
    auto a = AssertionEntries(*mounted.value());
    auto b = AssertionEntries(*promoted.value());
    if (!a.ok() || !b.ok()) return a.ok() ? b.status() : a.status();
    // The mount writes only those of assertions it still has, so the standby
    // may hold more: a dropped one's, on pages nothing names.
    for (const auto& [at, entry] : a.value()) {
        auto held = b.value().find(at);
        if (held == b.value().end() || held->second != entry) {
            return Status::Corruption(
                "assertion entry " + std::to_string(at.second) + " of page " +
                std::to_string(at.first) + " is " +
                (held == b.value().end() ? "missing from the promoted standby"
                                         : "not the crash mount's"));
        }
    }
    for (const std::string& query : queries) {
        const std::string a = mounted.value()->Execute(query);
        const std::string b = promoted.value()->Execute(query);
        if (a != b) {
            return Status::Corruption("'" + query + "': the crash mount answers\n" + a +
                                      "\nand the promoted standby\n" + b);
        }
    }
    return verdict;
}

}  // namespace kds::sim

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

StatusOr<std::unique_ptr<SimStandby>> SimStandby::Copy() const {
    std::unique_ptr<SimStandby> copy(new SimStandby());
    copy->options_ = options_;
    copy->local_ = local_;
    auto device = storage::MemoryPageDevice::Create(options_.extent_pages, options_.initial_pages);
    if (!device.ok()) return device.status();
    copy->device_ = std::move(device.value());
    const std::uint32_t pages = device_->page_capacity();
    std::vector<std::byte> bytes(static_cast<std::size_t>(pages) * kPageSize);
    if (Status s = device_->ReadPageRun(0, pages, bytes); !s.ok()) return s;
    if (Status s = copy->device_->EnsureCapacity(pages); !s.ok()) return s;
    if (Status s = copy->device_->WritePageRun(0, pages, bytes); !s.ok()) return s;
    if (Status s = copy->device_->Sync(); !s.ok()) return s;
    return copy;
}

Status SimStandby::EndFollowing() {
    if (Status s = replay_->PublishPromotionPoint(kPromotedLineage); !s.ok()) return s;
    local_.erase(local_.begin(), local_.lower_bound(replay_->first_needed_segment()));
    replay_.reset();
    return Status::OK();
}

StatusOr<std::unique_ptr<SimInstance>> SimStandby::Unbooted() const {
    auto copy = Copy();
    if (!copy.ok()) return copy.status();
    auto log = LogOf(local_, local_.begin()->first, options_.wal_segment_bytes);
    if (!log.ok()) return log.status();
    return SimInstance::OverDevices(options_, std::move(copy.value()->device_),
                                    std::move(log.value()));
}

namespace {

// Reclaim driven to its end, the volume's own checks, and `queries` answered.
StatusOr<std::vector<std::string>> Settled(SimInstance& instance,
                                           const std::vector<std::string>& queries) {
    if (Status s = instance.SettleReclaim(); !s.ok()) return s;
    const IntegrityReport report =
        CheckInstance(instance.store(), instance.page_device(), instance.catalog(),
                      instance.superblock().next_trx_id());
    if (!report.ok()) return Status::Corruption(report.Summary());
    std::vector<std::string> answers;
    for (const std::string& query : queries) answers.push_back(instance.Execute(query));
    return answers;
}

Status SameAnswers(const std::vector<std::string>& queries, const std::vector<std::string>& want,
                   const std::vector<std::string>& got) {
    for (std::size_t i = 0; i < queries.size(); ++i) {
        if (want[i] != got[i]) {
            return Status::Corruption("'" + queries[i] + "': the crash mount answers\n" + want[i] +
                                      "\nand the promoted standby\n" + got[i]);
        }
    }
    return Status::OK();
}

// Cuts `standby`'s last point at each of its writes and syncs: what is left is
// a standby, which follows, is promoted and answers `want`.
Status CrashTheLastPoint(const SimStandby& standby, const Archive& archive,
                         const std::vector<std::string>& queries,
                         const std::vector<std::string>& want, Rng& rng, StandbyVerdict& verdict) {
    std::uint64_t writes = 0;
    std::uint64_t operations = 0;
    // The first turn is uncut, and counts them.
    for (std::uint64_t turn = 0; turn <= operations; ++turn) {
        auto copy = standby.Copy();
        if (!copy.ok()) return copy.status();
        SimStandby& one = *copy.value();
        if (Status s = one.Start(); !s.ok()) return s;
        one.device().ResetStats();
        if (turn == 0) {
            if (Status s = one.EndFollowing(); !s.ok()) return s;
            writes = one.device().stats().writes;
            operations = writes + one.device().stats().syncs;
            verdict.promotion_operations += operations;
            continue;
        }
        const std::uint64_t at = turn - 1;
        if (at < writes) {
            one.device().LosePowerAtWrite(at, [] {});
        } else {
            one.device().FailNextSync(Status::IoError("injected"), at - writes);
        }
        const std::string where = "the last point, cut at operation " + std::to_string(at);
        if (one.EndFollowing().ok()) return Status::Corruption(where + ", ended all the same");
        one.Drop();
        ++verdict.promotions_crashed;
        // Page 0 is most of what a last point writes, and torn it refuses by
        // name (S1's cells); whole or absent, it has to go on.
        (void)one.device().CrashPersisting(rng.Next(), /*tear=*/false);
        one.device().ClearInjections();
        if (Status s = one.Run(archive); !s.ok()) return s.WithContext(where);
        if (Status s = one.EndFollowing(); !s.ok()) return s.WithContext(where);
        auto instance = one.Unbooted();
        if (!instance.ok()) return instance.status();
        if (Status s = instance.value()->Reboot(); !s.ok()) return s.WithContext(where);
        auto got = Settled(*instance.value(), queries);
        if (!got.ok()) return got.status().WithContext(where);
        if (Status s = SameAnswers(queries, want, got.value()); !s.ok()) {
            return s.WithContext(where);
        }
    }
    return Status::OK();
}

// Cuts the first mount of `standby`'s volume - undo, the assertion pass, the
// completion checkpoint - at `crashes` of its operations on either device (0:
// at every one). The next start is a crash mount and answers `want`.
Status CrashTheMount(const SimStandby& standby, const std::vector<std::string>& queries,
                     const std::vector<std::string>& want, std::uint64_t crashes, Rng& rng,
                     StandbyVerdict& verdict) {
    auto counted = standby.Unbooted();
    if (!counted.ok()) return counted.status();
    counted.value()->page_device().ResetStats();
    const auto log_before = counted.value()->log_device().stats();
    if (Status s = counted.value()->Reboot(); !s.ok()) return s;
    const auto pages = counted.value()->page_device().stats();
    const auto log = counted.value()->log_device().stats();
    const std::uint64_t ends[] = {pages.writes, pages.writes + pages.syncs,
                                  pages.writes + pages.syncs + log.writes - log_before.writes,
                                  pages.writes + pages.syncs + log.writes - log_before.writes +
                                      log.syncs - log_before.syncs};
    verdict.promotion_operations += ends[3];

    const std::uint64_t runs = crashes == 0 ? ends[3] : crashes;
    for (std::uint64_t run = 0; run < runs; ++run) {
        const std::uint64_t at = crashes == 0 ? run : rng.Below(ends[3]);
        auto made = standby.Unbooted();
        if (!made.ok()) return made.status();
        SimInstance& instance = *made.value();
        wal::MemoryLogDevice& cut_log = instance.log_device();
        const Status injected = Status::IoError("injected");
        if (at < ends[0]) {
            instance.page_device().LosePowerAtWrite(at, [&cut_log] { cut_log.LosePower(); });
        } else if (at < ends[1]) {
            instance.page_device().FailNextSync(injected, at - ends[0]);
        } else if (at < ends[2]) {
            cut_log.FailNextWrite(injected, at - ends[1]);
        } else {
            cut_log.FailNextSync(injected, at - ends[2]);
        }
        (void)instance.Reboot();  // the power goes, whatever it made of the failure
        const auto cut = instance.CrashWithPowerCut(rng.Below(instance.UnsyncedLogBytes() + 1),
                                                    rng.Next(), /*tear=*/true);
        instance.page_device().ClearInjections();
        cut_log.ClearInjections();
        ++verdict.promotions_crashed;
        if (cut.torn.has_value()) ++verdict.promotion_tears;
        const std::string where =
            "the promoted mount, cut at operation " + std::to_string(at) + " of " +
            std::to_string(ends[3]) +
            (cut.torn ? ", page " + std::to_string(*cut.torn) + " torn" : std::string());
        if (Status s = instance.Reboot(); !s.ok()) {
            if (cut.torn.has_value() && !instance.last_tear_imaged()) {
                ++verdict.promotion_tears_refused;
                continue;
            }
            return s.WithContext(where + ", started again");
        }
        auto got = Settled(instance, queries);
        if (!got.ok()) return got.status().WithContext(where);
        if (Status s = SameAnswers(queries, want, got.value()); !s.ok()) {
            return s.WithContext(where);
        }
    }
    return Status::OK();
}

}  // namespace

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
    auto followed = clean.value()->Copy();  // what the crashed promotions start from
    if (!followed.ok()) return followed.status();
    if (Status s = clean.value()->EndFollowing(); !s.ok()) return s;
    auto promoted = clean.value()->Unbooted();
    if (!promoted.ok()) return promoted.status();
    if (Status s = promoted.value()->Reboot(); !s.ok()) {
        return s.WithContext("the promoted standby");
    }
    if (promoted.value()->superblock().lineage_id() != SimStandby::kPromotedLineage) {
        return Status::Corruption("the promoted standby is not of its own lineage");
    }
    for (SimInstance* instance : {mounted.value().get(), promoted.value().get()}) {
        // Settled before the entries are compared; the queries run after it.
        if (auto s = Settled(*instance, {}); !s.ok()) {
            return s.status().WithContext(instance == promoted.value().get()
                                              ? "the promoted standby"
                                              : "the mount");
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
    std::vector<std::string> answers;
    std::vector<std::string> promoted_answers;
    for (const std::string& query : queries) {
        answers.push_back(mounted.value()->Execute(query));
        promoted_answers.push_back(promoted.value()->Execute(query));
    }
    if (Status s = SameAnswers(queries, answers, promoted_answers); !s.ok()) return s;

    if (Status s = CrashTheLastPoint(*followed.value(), archive, queries, answers, rng, verdict);
        !s.ok()) {
        return s;
    }
    if (Status s = CrashTheMount(*clean.value(), queries, answers, crashes, rng, verdict);
        !s.ok()) {
        return s;
    }
    return verdict;
}

}  // namespace kds::sim

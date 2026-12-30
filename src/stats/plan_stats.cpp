#include "kds/stats/plan_stats.hpp"

#include <new>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "kds/catalog/catalog.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/page_store.hpp"

namespace kds::stats {

namespace {

// splitmix64's finalizer: a deterministic spread for the hash and for the
// prior's descent choices, which must not depend on a clock or an address.
std::uint64_t Mix(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

std::uint64_t MonotonicNs() noexcept {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now().time_since_epoch())
                                          .count());
}

// A page a prior may read: the expected type, owned by the relation (or by
// nothing, a page that predates owner stamping). A freed and reused page
// fails here and discards the seed (PS1).
Status CheckOwned(std::span<std::byte, kPageSize> page, PageType type, catalog::Oid oid) {
    const storage::PageHeaderFields header = storage::ReadPageHeader(page);
    if (header.page_type != static_cast<std::uint8_t>(type) ||
        (header.owner_oid != 0 && header.owner_oid != oid)) {
        return Status::NotFound("a prior's page is not the relation's");
    }
    return Status::OK();
}

// A leaf's live slots - read, and not delete-marked - and its delete-marked
// ones, undecided versions as they lie (PS1). A retired slot is neither.
struct LeafSlots {
    std::size_t live = 0;
    std::size_t marked = 0;
};
LeafSlots SlotsOf(heap::PageView& leaf) {
    const std::uint16_t slots = leaf.slot_count();
    heap::PageView::Tuple tuple{};
    LeafSlots out;
    for (std::uint16_t slot = 0; slot < slots; ++slot) {
        if (leaf.TryReadTupleIn(slot, slots, tuple) != heap::PageView::TupleRead::kRead) continue;
        ++(tuple.deleted ? out.marked : out.live);
    }
    return out;
}

// The relation's clustered root: its anchor's, else its descriptor.
StatusOr<PageId> ClusteredRoot(storage::PageStore& store, const catalog::TableAccess& access) {
    if (access.anchor_page_id == kInvalidPageId) return access.desc_page_id;
    auto anchor = store.GetForRead(access.anchor_page_id);
    if (!anchor.ok()) return anchor.status();
    if (Status s = CheckOwned(anchor.value().bytes(), PageType::kAnchor, access.oid); !s.ok()) {
        return s;
    }
    return storage::AnchorClusteredRoot(anchor.value().bytes());
}

Status SpentBudget() { return Status::ResourceExhausted("the steward's seed budget is spent"); }

// What one page of a prior's read gives, copied out under its hold. The page
// is let go when this returns, before the caller asks for another (the
// header's rule).
struct NodeFacts {
    bool leaf = false;
    std::uint16_t level = 0;   // an internal node's
    std::uint16_t fanout = 0;  // an internal node's children
    // The children asked for, by position: up to `kPriorDescents` of them.
    std::array<PageId, PlanStats::kPriorDescents> children{};
    std::size_t nchildren = 0;
    LeafSlots slots;  // a leaf's
};

// The tree a prior samples: a btree's clustered tree, or a heap's Keystone
// index, whose one entry a row (the Keystone never moves) is counted as the
// row - a deleted row's entry too, until its slot is released
// (`index.md` §2.3), so a heap's prior is high by those.
struct PriorTree {
    PageId root = kInvalidPageId;
    catalog::Oid owner = 0;  // the pages' `owner_oid`: the relation's, or the index's
    bool index = false;
};

// An internal node's level, fan-out and the children `want` names (below),
// `child(p)` being the node's p-th child.
template <class Node, class Child>
StatusOr<NodeFacts> InternalFacts(const Node& node, std::size_t want, std::uint64_t salt,
                                  Child&& child) {
    NodeFacts facts;
    facts.level = node.level();
    facts.fanout = static_cast<std::uint16_t>(node.entry_count() + 1);
    std::array<std::size_t, PlanStats::kPriorDescents> positions{};
    std::size_t count = 0;
    want = std::min(want, positions.size());
    if (want <= 1) {
        positions[count++] = salt == 0 ? 0 : static_cast<std::size_t>(Mix(salt) % facts.fanout);
    } else if (facts.fanout <= want) {
        for (std::size_t p = 0; p < facts.fanout; ++p) positions[count++] = p;
    } else {
        const std::size_t rest = facts.fanout - 1;  // children before the rightmost
        for (std::size_t k = 0; k + 1 < want; ++k) positions[count++] = k * rest / (want - 1);
        positions[count++] = rest;
    }
    for (std::size_t k = 0; k < count; ++k) {
        if (positions[k] == 0) {
            facts.children[k] = node.leftmost_child();
            continue;
        }
        auto id_at = child(static_cast<std::uint16_t>(positions[k] - 1));
        if (!id_at.ok()) return id_at.status();
        facts.children[k] = id_at.value();
    }
    facts.nchildren = count;
    return facts;
}

// Reads one page. For an internal node `want` children are named: with
// `want` 1, the one `salt` picks (child 0 for salt 0); with more, every
// child where the node has no more than `want`, else the rightmost and
// `want - 1` spread evenly over the rest - the rightmost apart because an
// append-built tree's rightmost subtree is the one not full.
StatusOr<NodeFacts> ReadNode(storage::PageStore& store, PageId id, const PriorTree& tree,
                             std::size_t& budget, std::size_t want, std::uint64_t salt) {
    if (budget == 0) return SpentBudget();
    --budget;
    auto page = store.GetForRead(id);
    if (!page.ok()) return page.status();
    NodeFacts facts;
    const PageType leaf_type = tree.index ? PageType::kIndexLeaf : PageType::kBtreeLeaf;
    const PageType internal_type = tree.index ? PageType::kIndexInternal : PageType::kBtreeInternal;
    const storage::PageHeaderFields header = storage::ReadPageHeader(page.value().bytes());
    if (header.page_type == static_cast<std::uint8_t>(leaf_type)) {
        if (Status s = CheckOwned(page.value().bytes(), leaf_type, tree.owner); !s.ok()) return s;
        facts.leaf = true;
        if (tree.index) {
            facts.slots.live = index::IndexLeafView(page.value().bytes()).entry_count();
        } else {
            heap::PageView leaf(page.value().bytes());
            facts.slots = SlotsOf(leaf);
        }
        return facts;
    }
    if (Status s = CheckOwned(page.value().bytes(), internal_type, tree.owner); !s.ok()) {
        return s;
    }
    if (tree.index) {
        const index::IndexInternalView node(page.value().bytes());
        return InternalFacts(node, want, salt, [&node](std::uint16_t e) { return node.Child(e); });
    }
    const btree::InternalView node(page.value().bytes());
    return InternalFacts(node, want, salt, [&node](std::uint16_t e) -> StatusOr<PageId> {
        auto entry = node.Entry(e);
        if (!entry.ok()) return entry.status();
        return entry.value().child;
    });
}

}  // namespace

std::size_t PlanKeyHash::operator()(const PlanKey& key) const noexcept {
    std::uint64_t h = Mix(key.fetch_id ^ key.n);
    for (std::size_t i = 0; i < key.n && i < key.oids.size(); ++i) h = Mix(h ^ key.oids[i]);
    return static_cast<std::size_t>(h);
}

std::int16_t BandOf(double v) noexcept {
    if (!(v > 1.0)) return 0;
    return static_cast<std::int16_t>(std::lround(2.0 * std::log2(v)));
}

double BandCentre(std::int16_t band) noexcept { return std::exp2(band / 2.0); }

std::size_t LeafRowCapacity(std::uint32_t row_size) noexcept {
    // A leaf's body after the common and slotted headers and the tail's
    // sibling link, over one tuple's slot entry, MVCC header and row.
    constexpr std::size_t kBody =
        kPageSize - storage::kPageHeaderSize - heap::kHeaderSize - sizeof(PageId);
    const std::size_t per_row = heap::kSlotOnDiskSize + heap::kTupleHeaderOnDiskSize + row_size;
    return std::max<std::size_t>(1, kBody / per_row);
}

StatusOr<double> ReadRelationPrior(storage::PageStore& store, const catalog::TableAccess& access,
                                   std::size_t& budget,
                                   std::optional<double>* delete_marked) {
    // A heap's rows are read through its Keystone index (ER-S1): its data
    // pages are a chain in no order, which no bounded descent samples.
    PriorTree tree{access.desc_page_id, access.oid, false};
    if (access.heap()) {
        const catalog::TableAccess::IndexRef* keystone = nullptr;
        for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
            if (ix.keystone) keystone = &ix;
        }
        if (keystone == nullptr) return Status::NotFound("a heap with no Keystone index");
        tree = PriorTree{keystone->root_page_id, keystone->index_oid, true};
    }
    if (access.anchor_page_id != kInvalidPageId) {
        if (budget == 0) return SpentBudget();
        --budget;
        auto anchor = store.GetForRead(access.anchor_page_id);
        if (!anchor.ok()) return anchor.status();
        if (Status s = CheckOwned(anchor.value().bytes(), PageType::kAnchor, access.oid); !s.ok()) {
            return s;
        }
        if (!tree.index) {
            tree.root = storage::AnchorClusteredRoot(anchor.value().bytes());
        } else {
            // The slot names the root a growth moved to (CI-Q11 (b)). No
            // slot means the tree was reclaimed (BY-R10): the access's root
            // may be another's page, so the seed is discarded.
            auto slot = storage::AnchorIndexRoot(anchor.value().bytes(), tree.owner);
            if (!slot.ok()) return slot.status();
            if (slot.value() == kInvalidPageId) {
                return Status::NotFound("a heap's Keystone index has no anchor slot");
            }
            tree.root = slot.value();
        }
    }  // the anchor is let go before the root is asked for

    auto top = ReadNode(store, tree.root, tree, budget, PlanStats::kPriorDescents, 0);
    if (!top.ok()) return top.status();
    // Height 1: the root's live slots, exact up to undecided versions (an
    // index leaf's entries, which carry no delete mark: none is reported).
    if (top.value().leaf) {
        if (delete_marked != nullptr && !tree.index) {
            *delete_marked = static_cast<double>(top.value().slots.marked);
        }
        return static_cast<double>(top.value().slots.live);
    }

    // Height 2 or more, stratified by the root's children (CC-Q6 (c)): a
    // descent under each child the root named - every child when there are
    // no more than `kPriorDescents`, else the rightmost and the rest spread -
    // multiplying the fan-outs below it, then reading the leaf it reaches for
    // its live slots. Exact in leaves up to height 3 with few root children;
    // an append-built tree's under-full rightmost subtree is measured, not
    // averaged in. A budget spent mid-way keeps what finished.
    const NodeFacts& root_facts = top.value();
    const bool sampled_rest = root_facts.fanout > root_facts.nchildren;
    double rest_sum = 0;
    std::size_t rest_done = 0;
    std::optional<double> rightmost;
    double live_sum = 0;
    double marked_sum = 0;
    std::size_t sampled = 0;
    bool spent = false;
    for (std::size_t c = 0; c < root_facts.nchildren && !spent; ++c) {
        PageId at = root_facts.children[c];
        double product = 1;  // the leaves under this child
        bool complete = true;
        for (std::uint16_t level = static_cast<std::uint16_t>(root_facts.level - 1); level >= 1;
             --level) {
            auto node = ReadNode(store, at, tree, budget, 1,
                                 Mix(access.oid) ^ (c * 131u + level));
            if (!node.ok()) {
                spent = node.status().code() == StatusCode::kResourceExhausted;
                complete = false;
                break;
            }
            if (node.value().leaf || node.value().level != level) {
                complete = false;  // the tree moved under the read
                break;
            }
            product *= node.value().fanout;
            at = node.value().children[0];
        }
        if (!complete) continue;
        const bool is_rightmost = sampled_rest && c + 1 == root_facts.nchildren;
        if (is_rightmost) {
            rightmost = product;
        } else {
            rest_sum += product;
            ++rest_done;
        }
        auto leaf = ReadNode(store, at, tree, budget, 1, 0);
        if (!leaf.ok()) {
            spent = leaf.status().code() == StatusCode::kResourceExhausted;
            continue;
        }
        if (!leaf.value().leaf) continue;  // the tree moved under the read
        live_sum += static_cast<double>(leaf.value().slots.live);
        marked_sum += static_cast<double>(leaf.value().slots.marked);
        ++sampled;
    }
    // No leaf read: a later step retries with a whole budget rather than
    // publish the constant fill; a tree whose leaves no read could reach
    // keeps it.
    if (sampled == 0 && spent) return SpentBudget();
    if (rest_done == 0 && !rightmost.has_value()) {
        return Status::NotFound("no descent of the prior completed");
    }
    const double rest_mean = rest_done > 0 ? rest_sum / static_cast<double>(rest_done)
                                           : rightmost.value_or(0);
    double leaves = 0;
    if (sampled_rest) {
        // The rightmost as measured, the others as their sample's mean.
        leaves = rightmost.value_or(rest_mean) +
                 static_cast<double>(root_facts.fanout - 1) * rest_mean;
    } else {
        leaves = static_cast<double>(root_facts.fanout) * rest_mean;
    }
    // An index leaf's capacity is not the row's: a heap whose leaves no
    // read reached has no prior.
    if (sampled == 0 && tree.index) return Status::NotFound("no leaf of the prior was read");
    const double per_leaf =
        sampled > 0 ? live_sum / static_cast<double>(sampled)
                    : static_cast<double>(LeafRowCapacity(access.layout.row_size)) *
                          PlanStats::kAssumedLeafFill;
    // The delete-marked slots of the same leaves, scaled the same way
    // (DF-S4); left as it was where no leaf was read.
    if (delete_marked != nullptr && sampled > 0 && !tree.index) {
        *delete_marked = leaves * marked_sum / static_cast<double>(sampled);
    }
    return leaves * per_leaf;
}

// ---- The snapshot ----------------------------------------------------------

PlanStatsSnapshot::PlanStatsSnapshot(std::uint64_t generation,
                                     std::vector<std::pair<catalog::Oid, std::int16_t>> priors,
                                     std::vector<std::pair<PlanKey, Posterior>> posteriors,
                                     std::vector<std::pair<catalog::Oid, std::int16_t>> managed,
                                     std::vector<ColumnStatistics::Row> columns)
    : generation_(generation),
      priors_(std::move(priors)),
      posteriors_(std::move(posteriors)),
      managed_(std::move(managed)),
      columns_(std::move(columns)) {
    std::sort(priors_.begin(), priors_.end());
    std::sort(managed_.begin(), managed_.end());
    std::sort(posteriors_.begin(), posteriors_.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
}

namespace {

std::optional<double> BandIn(const std::vector<std::pair<catalog::Oid, std::int16_t>>& bands,
                             catalog::Oid oid) noexcept {
    const auto it = std::lower_bound(
        bands.begin(), bands.end(), oid,
        [](const std::pair<catalog::Oid, std::int16_t>& p, catalog::Oid o) { return p.first < o; });
    if (it == bands.end() || it->first != oid) return std::nullopt;
    return BandCentre(it->second);
}

}  // namespace

std::optional<double> PlanStatsSnapshot::RelationRows(catalog::Oid oid) const noexcept {
    if (std::optional<double> managed = BandIn(managed_, oid); managed.has_value()) return managed;
    return BandIn(priors_, oid);
}

std::optional<double> PlanStatsSnapshot::ObservedRows(catalog::Oid oid) const noexcept {
    return BandIn(priors_, oid);
}

bool PlanStatsSnapshot::Managed(catalog::Oid oid) const noexcept {
    return BandIn(managed_, oid).has_value();
}

const PlanStatsSnapshot::Posterior* PlanStatsSnapshot::Find(const PlanKey& key) const noexcept {
    const auto it = std::lower_bound(
        posteriors_.begin(), posteriors_.end(), key,
        [](const std::pair<PlanKey, Posterior>& p, const PlanKey& k) { return p.first < k; });
    if (it == posteriors_.end() || !(it->first == key)) return nullptr;
    return &it->second;
}

// ---- The store -------------------------------------------------------------

const ColumnStatistic* PlanStatsSnapshot::Column(catalog::Oid relation,
                                                 const catalog::SysColumnRow& row) const noexcept {
    const std::pair key{relation, ColumnKey{row.oid, row.generation}};
    const auto it = std::lower_bound(columns_.begin(), columns_.end(), key,
                                     [](const ColumnStatistics::Row& at, const auto& k) {
                                         return std::pair{at.relation, at.statistic->column} < k;
                                     });
    if (it == columns_.end() || it->relation != relation || !it->statistic->Describes(row)) {
        return nullptr;
    }
    return it->statistic.get();
}

PlanStats::PlanStats(std::uint32_t cores) {
    const std::uint32_t parts = std::max<std::uint32_t>(cores, 1);
    parts_.reserve(parts);
    for (std::uint32_t c = 0; c < parts; ++c) parts_.push_back(std::make_unique<Part>());
}

void PlanStats::Fold(std::uint32_t core, const PlanObservation& observation) noexcept {
    const StatisticsRecordScope recording("a planned run's observation");
    if (core >= parts_.size()) return;
    Part& part = *parts_[core];
    // Tried, never waited for (`rules.md` §3a (b)): the one other taker is
    // the steward's copy, and an observation that meets it is the count's
    // loss - the planner's statistics are advisory.
    const LatchGuard hold(&part.latch, std::try_to_lock);
    if (!hold.owns()) {
        part_busy_.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    // Open addressing over a fixed table: no allocation on this path. A new
    // key past half the table is dropped and counted, so probes stay short;
    // the steward empties the table every step.
    const std::size_t start = PlanKeyHash{}(observation.key) % kKeysPerPart;
    for (std::size_t probe = 0; probe < kKeysPerPart; ++probe) {
        PartEntry& entry = part.entries[(start + probe) % kKeysPerPart];
        if (entry.used && !(entry.key == observation.key)) continue;
        if (!entry.used) {
            if (part.used >= kKeysPerPart / 2) break;
            entry = PartEntry{};
            entry.key = observation.key;
            entry.used = true;
            ++part.used;
        }
        for (std::size_t m = 1; m < kPosteriorMasks; ++m) {
            if ((observation.present & (1u << m)) == 0) continue;
            entry.sum[m] += observation.rows[m];
            ++entry.count[m];
        }
        entry.declines |= observation.declines;
        return;
    }
    part_drops_.fetch_add(1, std::memory_order_relaxed);
}

void PlanStats::WantPriors(std::uint32_t core, std::span<const catalog::Oid> oids) noexcept {
    const StatisticsRecordScope recording("a planned run's wanted priors");
    if (core >= parts_.size() || oids.empty()) return;
    Part& part = *parts_[core];
    // Tried: a want that meets the steward's copy is asked again by the
    // next planned run that meets the relation without a prior.
    const LatchGuard hold(&part.latch, std::try_to_lock);
    if (!hold.owns()) {
        part_busy_.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    bool queued = false;
    for (const catalog::Oid oid : oids) {
        const auto end = part.wanted.begin() + static_cast<std::ptrdiff_t>(part.nwanted);
        if (std::find(part.wanted.begin(), end, oid) != end) continue;
        if (part.nwanted < part.wanted.size()) {
            part.wanted[part.nwanted++] = oid;
            queued = true;
        }
    }
    if (queued) want_pending_.store(true, std::memory_order_release);
}

void PlanStats::AddWanted(
    const std::pair<std::array<catalog::Oid, kWantedPerPart>, std::size_t>& taken) {
    for (std::size_t i = 0; i < taken.second; ++i) {
        const catalog::Oid oid = taken.first[i];
        if (std::find(wanted_.begin(), wanted_.end(), oid) == wanted_.end()) {
            wanted_.push_back(oid);
        }
    }
}

bool PlanStats::Reband(std::int16_t& band, bool& banded, double v) noexcept {
    const double at = v > 1.0 ? 2.0 * std::log2(v) : 0.0;
    if (banded && std::abs(at - band) < 0.75) return false;
    const auto next = static_cast<std::int16_t>(std::lround(at));
    const bool moved = !banded || next != band;
    band = next;
    banded = true;
    return moved;
}

void PlanStats::Merge(std::uint64_t now_ns) {
    // Every part's entries are copied out under its latch - into room made
    // before the hold, so the hold is a copy and nothing else - and the
    // latch is let go before anything here touches `master_` or `wanted_`.
    // A core's statement end meets the copy or nothing, and never waits
    // for it; nor does this step wait for a statement's fold (DL-Q17): a
    // part found busy keeps its entries for the next step.
    std::unordered_map<PlanKey, PartEntry, PlanKeyHash> merged;
    std::vector<PartEntry> taken;
    taken.reserve(kKeysPerPart / 2);  // a part holds at most half its slots
    for (const std::unique_ptr<Part>& part_ptr : parts_) {
        Part& part = *part_ptr;
        taken.clear();
        std::pair<std::array<catalog::Oid, kWantedPerPart>, std::size_t> wanted{};
        {
            const LatchGuard hold(&part.latch, std::try_to_lock);
            if (!hold.owns()) continue;
            if (part.used != 0) {
                for (PartEntry& entry : part.entries) {
                    if (!entry.used) continue;
                    taken.push_back(entry);
                    entry.used = false;
                }
                part.used = 0;
            }
            wanted = part.TakeWanted();
        }
        AddWanted(wanted);
        // Summed across the cores first, so a posterior moves by one step
        // however many cores ran its statement.
        for (const PartEntry& entry : taken) {
            PartEntry& sum = merged[entry.key];
            sum.key = entry.key;
            for (std::size_t m = 1; m < kPosteriorMasks; ++m) {
                sum.sum[m] += entry.sum[m];
                sum.count[m] += entry.count[m];
            }
            sum.declines |= entry.declines;
        }
    }

    // Room for the new keys, made once a step: the least recently seen go.
    // A key this step merged is the most recently seen whatever its stored
    // stamp says (that is refreshed only by the fold below), so it is never
    // a victim: erased here it would be re-created empty, its value, band
    // hysteresis and declines lost, and `master_` would end above the bound.
    std::size_t fresh = 0;
    for (const auto& [key, entry] : merged) fresh += master_.count(key) == 0 ? 1 : 0;
    if (master_.size() + fresh > kMaxMasterKeys) {
        std::vector<std::pair<std::uint64_t, PlanKey>> by_age;
        by_age.reserve(master_.size());
        for (const auto& [key, master] : master_) {
            if (merged.count(key) == 0) by_age.emplace_back(master.seen_ns, key);
        }
        const std::size_t drop = std::min(by_age.size(), master_.size() + fresh - kMaxMasterKeys);
        std::nth_element(by_age.begin(), by_age.begin() + static_cast<std::ptrdiff_t>(drop),
                         by_age.end());
        for (std::size_t i = 0; i < drop; ++i) master_.erase(by_age[i].second);
        dirty_ = true;
    }

    for (const auto& [key, entry] : merged) {
        Master& master = master_[key];
        master.seen_ns = now_ns;
        for (std::size_t m = 1; m < kPosteriorMasks; ++m) {
            if (entry.count[m] == 0) continue;
            const double mean =
                static_cast<double>(entry.sum[m]) / static_cast<double>(entry.count[m]);
            const auto bit = static_cast<std::uint16_t>(1u << m);
            bool banded = (master.present & bit) != 0;
            // The first observation sets the value; later ones move it a
            // quarter of the way (alpha = 1/4, PS4).
            master.value[m] = banded ? master.value[m] + (mean - master.value[m]) / 4.0 : mean;
            if (Reband(master.band[m], banded, master.value[m])) dirty_ = true;
            master.present |= bit;
        }
        if (entry.declines != 0) {
            if ((entry.declines & ~master.declines) != 0) dirty_ = true;  // published at once
            master.declines |= entry.declines;
            master.declined_ns = now_ns;
        }
    }
    // A decline no run has repeated within the TTL lapses (PS3).
    for (auto& [key, master] : master_) {
        if (master.declines != 0 && now_ns - master.declined_ns >= kDeclineTtlNs) {
            master.declines = 0;
            dirty_ = true;
        }
    }
}

Status PlanStats::Seed(catalog::Catalog& catalog, storage::PageStore& store, catalog::Oid oid,
                       std::uint64_t now_ns, std::size_t& budget) {
    auto access = catalog.InitTableAccess(oid);
    if (!access.ok()) {
        // Dropped or unreadable: its prior is gone; posteriors naming it are
        // unreachable, since oids are never reissued.
        if (priors_.erase(oid) != 0) dirty_ = true;
        // Tried (DL-Q17). An entry a view's read kept this step from erasing
        // stays for the process's life - the prior is gone, so nothing
        // seeds the oid again - and no view shows it: the relation is gone.
        if (const LatchGuard hold(&space_latch_, std::try_to_lock); hold.owns()) {
            delete_marked_.erase(oid);
        }
        return Status::OK();
    }
    const std::size_t before = budget;
    std::optional<double> marked;  // empty: no leaf sampled
    auto rows = ReadRelationPrior(store, *access.value(), budget, &marked);
    seed_pages_.fetch_add(before - budget, std::memory_order_relaxed);
    if (!rows.ok()) {
        if (rows.status().code() == StatusCode::kResourceExhausted) return rows.status();
        return Status::OK();  // a mismatched page: this seed is discarded
    }
    seeds_.fetch_add(1, std::memory_order_relaxed);
    Prior& prior = priors_[oid];
    // **The space estimate, beside the prior and never in it** (DF-R8): the
    // side table is read by `sys.relation_stats` alone; `dirty_` does not
    // move for it, so no snapshot is published and no generation moves.
    // After the prior's own entry, so every relation here has one there and
    // the erase above finds both.
    if (marked.has_value()) {
        // Tried (DL-Q17): this step runs on a reactor. A sample that meets
        // a view's read is left for the relation's next seed.
        if (const LatchGuard hold(&space_latch_, std::try_to_lock); hold.owns()) {
            delete_marked_[oid] = static_cast<std::uint64_t>(std::llround(*marked));
        }
    }
    prior.seeded_ns = now_ns;
    prior.carried = false;
    if (Reband(prior.band, prior.banded, std::max(rows.value(), 1.0))) dirty_ = true;
    return Status::OK();
}

bool PlanStats::Install(std::vector<std::pair<catalog::Oid, std::int16_t>> priors,
                        std::vector<std::pair<PlanKey, PlanStatsSnapshot::Posterior>> posteriors,
                        bool wait) {
    // Under the installers' latch, whole: the steward and an operator's
    // statement on another core both install, and each reads the other's
    // half here. The steward tries it (DL-Q17).
    const LatchGuard installing =
        wait ? LatchGuard(&install_latch_) : LatchGuard(&install_latch_, std::try_to_lock);
    if (!installing.owns()) return false;
    Objects objects;
    if (!ReadObjects(wait, &objects)) return false;
    return InstallLocked(std::move(priors), std::move(posteriors), std::move(objects), wait);
}

bool PlanStats::ReadObjects(bool wait, Objects* out) const {
    if (wait) {
        out->bands = managed_.PublishedBands();
    } else if (!managed_.TryPublishedBands(&out->bands)) {
        return false;
    }
    return columns_ == nullptr || columns_->Published(wait, &out->columns, &out->column_moves);
}

bool PlanStats::InstallLocked(
    std::vector<std::pair<catalog::Oid, std::int16_t>> priors,
    std::vector<std::pair<PlanKey, PlanStatsSnapshot::Posterior>> posteriors,
    Objects objects, bool wait) {
    // **Built with no latch a compile can meet** (`rules.md` §3a (d)): the
    // sorts and the copies are done here, and the publish latch is held
    // for the pointer alone.
    const std::uint64_t next = generation_.load(std::memory_order_relaxed) + 1;
    std::shared_ptr<const PlanStatsSnapshot> snapshot = std::make_shared<const PlanStatsSnapshot>(
        next, std::move(priors), std::move(posteriors), std::move(objects.bands),
        std::move(objects.columns));
    {
        const LatchGuard hold = wait ? LatchGuard(&publish_latch_)
                                     : LatchGuard(&publish_latch_, std::try_to_lock);
        if (!hold.owns()) return false;
        current_.swap(snapshot);
    }
    // `snapshot` is the one replaced: let go here, outside the latch.
    generation_.store(next, std::memory_order_release);
    installed_column_moves_.store(objects.column_moves, std::memory_order_relaxed);
    return true;
}

bool PlanStats::RepublishManaged(bool wait) {
    // `wait`: an operator's statistics statement, which may wait for
    // another install (DL-Q16). Not `wait`: a relation's drop or the
    // steward, which wait for nothing. `current_` is read under the
    // installers' latch - only an installer writes it.
    const LatchGuard installing =
        wait ? LatchGuard(&install_latch_) : LatchGuard(&install_latch_, std::try_to_lock);
    if (!installing.owns()) return false;
    Objects objects;
    if (!ReadObjects(wait, &objects)) return false;
    // **Only when a band moved** (CY-Q31 (a)) or a column's version did: a new
    // generation re-keys every core's order memo (§6a), so a re-gather that
    // lands in its band - most of them, by PS5's hysteresis - costs no core a
    // compile.
    if (current_ != nullptr && current_->managed_ == objects.bands &&
        installed_column_moves_.load(std::memory_order_relaxed) == objects.column_moves) {
        return true;
    }
    std::vector<std::pair<catalog::Oid, std::int16_t>> priors;
    std::vector<std::pair<PlanKey, PlanStatsSnapshot::Posterior>> posteriors;
    if (current_ != nullptr) {
        priors = current_->priors_;
        posteriors = current_->posteriors_;
    }
    if (!InstallLocked(std::move(priors), std::move(posteriors), std::move(objects), wait)) {
        return false;
    }
    publishes_.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void PlanStats::ForgetRelation(catalog::Oid oid) noexcept {
    // **A relation's drop waits for no statistics statement and no install**
    // (`rules.md` §3a; DL-Q19): each latch is tried, and what is busy is
    // left to the steward's next step - the oid queued, the republish owed.
    // The drop's own answer does not depend on either: an oid is never
    // issued again, so an object that outlives its relation by a step
    // prices nothing.
    const std::optional<bool> published = managed_.TryForget(oid);
    if (!published.has_value()) {
        OwedForget* owed = new (std::nothrow) OwedForget{oid, nullptr};
        if (owed == nullptr) {
            // No memory for the queue: the one case that waits, for the
            // store's latch.
            if (managed_.Forget(oid)) republish_owed_.store(true, std::memory_order_relaxed);
            return;
        }
        owed->next = owed_forgets_.load(std::memory_order_relaxed);
        while (!owed_forgets_.compare_exchange_weak(owed->next, owed, std::memory_order_release,
                                                    std::memory_order_relaxed)) {
        }
        return;
    }
    if (*published && !RepublishManaged(/*wait=*/false)) {
        republish_owed_.store(true, std::memory_order_relaxed);
    }
}

void PlanStats::RefreshRelation(catalog::Oid oid, const RelationStatistic& stat) {
    if (managed_.TryRefresh(oid, stat).value_or(false) && !RepublishManaged(/*wait=*/false)) {
        republish_owed_.store(true, std::memory_order_relaxed);
    }
}

void PlanStats::ApplyOwedForgets() {
    // The steward's: every drop's forget that met a held latch. One that
    // meets it again goes back on the queue for the next step.
    OwedForget* owed = owed_forgets_.exchange(nullptr, std::memory_order_acquire);
    while (owed != nullptr) {
        OwedForget* next = owed->next;
        const std::optional<bool> published = managed_.TryForget(owed->oid);
        if (published.has_value()) {
            if (*published) republish_owed_.store(true, std::memory_order_relaxed);
            delete owed;
        } else {
            owed->next = owed_forgets_.load(std::memory_order_relaxed);
            while (!owed_forgets_.compare_exchange_weak(owed->next, owed,
                                                        std::memory_order_release,
                                                        std::memory_order_relaxed)) {
            }
        }
        owed = next;
    }
}

PlanStats::~PlanStats() {
    OwedForget* owed = owed_forgets_.exchange(nullptr, std::memory_order_acquire);
    while (owed != nullptr) {
        OwedForget* next = owed->next;
        delete owed;
        owed = next;
    }
}

void PlanStats::Publish(bool wait_for_install) {
    std::vector<std::pair<catalog::Oid, std::int16_t>> priors = ExportPriors();
    std::vector<std::pair<PlanKey, PlanStatsSnapshot::Posterior>> posteriors;
    posteriors.reserve(master_.size());
    for (const auto& [key, master] : master_) {
        PlanStatsSnapshot::Posterior p;
        p.band = master.band;
        p.present = master.present;
        p.declines = master.declines;
        posteriors.emplace_back(key, p);
    }
    // The steward's step tries (`wait_for_install` false): a publish that
    // meets another installer or a pin's copy stays dirty for the next step.
    if (!Install(std::move(priors), std::move(posteriors), wait_for_install)) return;
    publishes_.fetch_add(1, std::memory_order_relaxed);
    dirty_ = false;
}

Status PlanStats::StewardStep(catalog::Catalog& catalog, storage::PageStore& store,
                              std::uint64_t now_ns) {
    const std::uint64_t started = MonotonicNs();
    ApplyOwedForgets();
    Merge(now_ns);

    std::size_t budget = kSeedPageBudget;
    // Wanted oids first, then the known ones round-robin past the cursor.
    Status seeded = SeedWantedOids(catalog, store, now_ns, budget);
    for (std::size_t visited = 0; seeded.ok() && visited < priors_.size(); ++visited) {
        auto it = priors_.upper_bound(reseed_cursor_);
        if (it == priors_.end()) it = priors_.begin();
        reseed_cursor_ = it->first;
        if (!it->second.carried && now_ns - it->second.seeded_ns < kReseedNs) continue;
        seeded = Seed(catalog, store, it->first, now_ns, budget);
    }

    // A relation's drop that could not republish where it ran is owed here.
    if (republish_owed_.exchange(false, std::memory_order_relaxed)) dirty_ = true;
    // And a column's version that a gather, a drop or a prune moved.
    if (columns_ != nullptr &&
        columns_->published_moves() != installed_column_moves_.load(std::memory_order_relaxed)) {
        dirty_ = true;
    }
    if (dirty_) Publish(/*wait_for_install=*/false);
    // Wanted oids a spent budget left go to the next early step, not the
    // next second (PS4a).
    if (!wanted_.empty()) want_pending_.store(true, std::memory_order_relaxed);
    // One writer, the steward: a plain compare and store.
    const std::uint64_t took = MonotonicNs() - started;
    if (took > steward_ns_max_.load(std::memory_order_relaxed)) {
        steward_ns_max_.store(took, std::memory_order_relaxed);
    }
    // A spent budget is the step's normal end, not a failure.
    if (!seeded.ok() && seeded.code() != StatusCode::kResourceExhausted) return seeded;
    return Status::OK();
}

Status PlanStats::SeedWantedOids(catalog::Catalog& catalog, storage::PageStore& store,
                                 std::uint64_t now_ns, std::size_t& budget) {
    Status seeded = Status::OK();
    while (!wanted_.empty() && seeded.ok()) {
        const catalog::Oid oid = wanted_.back();
        const auto known = priors_.find(oid);
        if (known != priors_.end() && !known->second.carried &&
            now_ns - known->second.seeded_ns < kReseedNs) {
            wanted_.pop_back();
            continue;
        }
        seeded = Seed(catalog, store, oid, now_ns, budget);
        if (seeded.ok()) wanted_.pop_back();
    }
    return seeded;
}

Status PlanStats::SeedWanted(catalog::Catalog& catalog, storage::PageStore& store,
                             std::uint64_t now_ns) {
    if (!want_pending_.exchange(false, std::memory_order_acquire)) return Status::OK();
    // The wanted oids alone, each part tried (DL-Q17): a busy part keeps its
    // oids and the flag is raised again, so the next early step asks it.
    for (const std::unique_ptr<Part>& part_ptr : parts_) {
        Part& part = *part_ptr;
        std::pair<std::array<catalog::Oid, kWantedPerPart>, std::size_t> wanted{};
        {
            const LatchGuard hold(&part.latch, std::try_to_lock);
            if (!hold.owns()) {
                want_pending_.store(true, std::memory_order_relaxed);
                continue;
            }
            wanted = part.TakeWanted();
        }
        AddWanted(wanted);
    }
    std::size_t budget = kSeedPageBudget;
    const Status seeded = SeedWantedOids(catalog, store, now_ns, budget);
    // A spent budget leaves oids for the next early step, not the next
    // second; a full pool's refusal (budget left) waits for the 1 s step.
    if (seeded.code() == StatusCode::kResourceExhausted && budget == 0) {
        want_pending_.store(true, std::memory_order_relaxed);
    }
    if (dirty_) Publish(/*wait_for_install=*/false);
    if (!seeded.ok() && seeded.code() != StatusCode::kResourceExhausted) return seeded;
    return Status::OK();
}

std::optional<std::uint64_t> PlanStats::EstDeleteMarked(catalog::Oid oid) const {
    const LatchGuard hold(&space_latch_);
    const auto found = delete_marked_.find(oid);
    if (found == delete_marked_.end()) return std::nullopt;
    return found->second;
}

std::shared_ptr<const PlanStatsSnapshot> PlanStats::Current() const {
    const LatchGuard hold(&publish_latch_);
    return current_;
}

bool PlanStats::TryCurrent(std::shared_ptr<const PlanStatsSnapshot>* out) const {
    const LatchGuard hold(&publish_latch_, std::try_to_lock);
    if (!hold.owns()) return false;
    *out = current_;
    return true;
}

void PlanStats::SeedPriors(std::span<const std::pair<catalog::Oid, std::int16_t>> bands) {
    if (bands.empty()) return;
    for (const auto& [oid, band] : bands) {
        Prior& prior = priors_[oid];
        prior.band = band;
        prior.banded = true;
        prior.carried = true;
    }
    Publish(/*wait_for_install=*/true);  // a mount: no reactor runs yet
}

std::vector<std::pair<catalog::Oid, std::int16_t>> PlanStats::ExportPriors() const {
    std::vector<std::pair<catalog::Oid, std::int16_t>> out;
    out.reserve(priors_.size());
    for (const auto& [oid, prior] : priors_) {
        if (prior.banded) out.emplace_back(oid, prior.band);
    }
    return out;
}

std::vector<catalog::SysStatisticsRow> PlanStats::ExportStatistics() const {
    std::vector<catalog::SysStatisticsRow> out;
    for (const auto& [oid, band] : ExportPriors()) {
        catalog::SysStatisticsRow row{};
        row.kind = catalog::kStatisticsRelation;
        row.rel_oid = oid;
        row.band = band;
        out.push_back(row);
    }
    const auto version_row = [&out](catalog::Oid oid, const RelationStatistic& stat,
                                    std::uint8_t state, std::uint64_t ordinal = 0) {
        catalog::SysStatisticsRow row{};
        row.kind = catalog::kStatisticsVersion;
        row.rel_oid = oid;
        row.count = ordinal;
        row.state = state;
        row.origin = static_cast<std::uint8_t>(stat.origin);
        row.version = stat.version;
        row.rows = stat.rows;
        row.leaves = stat.leaves;
        row.made_us = stat.made_us;
        out.push_back(row);
    };
    for (const StatisticsSlotView& slot : managed_.Slots()) {
        catalog::SysStatisticsRow row{};
        row.kind = catalog::kStatisticsSlot;
        row.rel_oid = slot.oid;
        row.count = slot.last_version;
        row.flags = slot.locked ? catalog::kStatisticsLocked : 0;
        out.push_back(row);
        if (slot.published.has_value()) {
            version_row(slot.oid, *slot.published, catalog::kStatisticsPublished);
        }
        if (slot.pending.has_value()) {
            version_row(slot.oid, *slot.pending, catalog::kStatisticsPending);
        }
        // The history is in replacement order, which is not version order
        // (a `PUBLISH` of an older pending version replaces a newer one), and
        // a catalog chain keeps no row order (invariant 4): each replaced
        // row carries its place.
        for (std::size_t at = 0; at < slot.history.size(); ++at) {
            version_row(slot.oid, slot.history[at], catalog::kStatisticsReplaced, at);
        }
    }
    return out;
}

void PlanStats::LoadStatistics(std::span<const catalog::SysStatisticsRow> rows) {
    std::vector<std::pair<catalog::Oid, std::int16_t>> priors;
    std::map<catalog::Oid, StatisticsSlotView> slots;
    // Each relation's replaced versions with their place in its history.
    std::map<catalog::Oid, std::vector<std::pair<std::uint64_t, RelationStatistic>>> replaced;
    for (const catalog::SysStatisticsRow& row : rows) {
        if (row.kind == catalog::kStatisticsRelation) {
            priors.emplace_back(row.rel_oid, row.band);
            continue;
        }
        if (row.kind == catalog::kStatisticsColumns) continue;  // the column store's
        StatisticsSlotView& slot = slots[row.rel_oid];
        slot.oid = row.rel_oid;
        if (row.kind == catalog::kStatisticsSlot) {
            slot.locked = (row.flags & catalog::kStatisticsLocked) != 0;
            slot.last_version = std::max(slot.last_version, row.count);
            continue;
        }
        if (row.kind != catalog::kStatisticsVersion) continue;
        if (!IsStatisticsOrigin(row.origin)) {
            continue;  // an origin this build does not know prices nothing
        }
        const auto origin = static_cast<StatisticsOrigin>(row.origin);
        RelationStatistic stat;
        stat.version = row.version;
        stat.origin = origin;
        stat.rows = row.rows;
        stat.leaves = row.leaves;
        stat.made_us = row.made_us;
        // Versions only grow, whatever a slot row said (CY-R6).
        slot.last_version = std::max(slot.last_version, stat.version);
        if (row.state == catalog::kStatisticsPublished) {
            slot.published = stat;
        } else if (row.state == catalog::kStatisticsPending) {
            slot.pending = stat;
        } else if (row.state == catalog::kStatisticsReplaced) {
            replaced[row.rel_oid].emplace_back(row.count, stat);
        }
    }
    std::vector<StatisticsSlotView> loaded;
    loaded.reserve(slots.size());
    for (auto& [oid, slot] : slots) {
        std::vector<std::pair<std::uint64_t, RelationStatistic>>& kept = replaced[oid];
        std::stable_sort(kept.begin(), kept.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [at, stat] : kept) slot.history.push_back(stat);
        loaded.push_back(std::move(slot));
    }
    const bool any_managed = !loaded.empty();
    managed_.Load(std::move(loaded));
    if (priors.empty()) {
        if (any_managed) RepublishManaged();  // the managed objects alone
    } else {
        SeedPriors(priors);  // publishes, the managed bands with it
    }
}

void PlanStats::PublishForTest(
    std::vector<std::pair<catalog::Oid, std::int16_t>> priors,
    std::vector<std::pair<PlanKey, PlanStatsSnapshot::Posterior>> posteriors) {
    (void)Install(std::move(priors), std::move(posteriors), /*wait=*/true);
}

PlanStats::Counters PlanStats::counters() const noexcept {
    Counters c;
    c.part_drops = part_drops_.load(std::memory_order_relaxed);
    c.part_busy = part_busy_.load(std::memory_order_relaxed);
    c.seeds = seeds_.load(std::memory_order_relaxed);
    c.seed_pages = seed_pages_.load(std::memory_order_relaxed);
    c.publishes = publishes_.load(std::memory_order_relaxed);
    c.steward_ns_max = steward_ns_max_.load(std::memory_order_relaxed);
    return c;
}

// ---- A core's source -------------------------------------------------------

std::shared_ptr<const PlanStatsSnapshot> PlanStatsSource::Pin() {
    const StatisticsRecordScope recording("a compile's pin of the planner's snapshot");
    if (stats_ == nullptr) return nullptr;
    const std::uint64_t generation = stats_->generation();
    if (generation != cached_generation_) {
        // **Tried, never waited for**: the latch is held for a pointer, by
        // an install's swap or another core's pin. A pin that meets one
        // prices from the snapshot it has - the statistics are advisory -
        // and asks again at the next pin, the generation still unmatched.
        std::shared_ptr<const PlanStatsSnapshot> now;
        if (stats_->TryCurrent(&now)) {
            cached_ = std::move(now);
            cached_generation_ = cached_ != nullptr ? cached_->generation() : generation;
        }
    }
    return cached_;
}

// ---- A `GATHER STATISTICS` walk (CY-S1b) -----------------------------------

Status RelationGather::Start(storage::PageStore& store, const catalog::TableAccess& access) {
    auto root = ClusteredRoot(store, access);
    if (!root.ok()) return root.status();
    auto first = btree::BtreeLeftmostLeaf(store, root.value());
    if (!first.ok()) return first.status();
    next_ = first.value();
    started_ = true;
    return Status::OK();
}

Status RelationGather::Step(storage::PageStore& store, std::uint32_t leaves) {
    for (std::uint32_t walked = 0; walked < leaves && next_ != kInvalidPageId; ++walked) {
        if (Status s = chain_.Visit(next_); !s.ok()) return s;
        auto page = store.GetForRead(next_);
        if (!page.ok()) return page.status();
        // A btree's leaf, or a heap's data page (DN): the walk is either's
        // one chain of row pages.
        if (!CheckOwned(page.value().bytes(), PageType::kBtreeLeaf, oid_).ok() &&
            !CheckOwned(page.value().bytes(), PageType::kHeapData, oid_).ok()) {
            return Status::TxnConflict(
                "page " + std::to_string(next_) + " is no longer a leaf of relation oid " +
                std::to_string(oid_) + "; the gather stopped and published nothing");
        }
        heap::PageView leaf(page.value().bytes());
        rows_ += SlotsOf(leaf).live;
        ++leaves_;
        next_ = leaf.next_page_id();
    }  // each leaf let go before its sibling is asked for
    return Status::OK();
}

}  // namespace kds::stats

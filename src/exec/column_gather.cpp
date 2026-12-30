#include "kds/exec/column_gather.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "kds/catalog/well_known.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/btree/btree_page.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/heap/rowid.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/tagged_cell.hpp"

namespace kds::exec {
namespace {

// The descents that learn the tree's shape: the rightmost, and four spread
// over the rest (`stats::ReadRelationPrior`'s `kPriorDescents` beside one).
constexpr std::uint32_t kProbes = 5;
// Descents a moving tree may cut before the gather is given up.
constexpr std::uint32_t kMaxMoved = 64;
constexpr double kRightmost = 2.0;  // `Descend`'s `at`: the root's last child

Status Moved() { return Status::TxnConflict("the relation's tree moved under a gather"); }

bool Owned(std::span<const std::byte, kPageSize> page, PageType type, catalog::Oid owner) {
    const storage::PageHeaderFields header = storage::ReadPageHeader(page);
    return header.page_type == static_cast<std::uint8_t>(type) &&
           (header.owner_oid == 0 || header.owner_oid == owner);
}

std::uint64_t BigEndian64(std::span<const std::byte> bytes) {
    std::uint64_t v = 0;
    for (std::size_t i = 0; i < 8; ++i) v = v << 8 | std::to_integer<std::uint64_t>(bytes[i]);
    return v;
}

// Drops the ring's page however a descent ends: no latch and no pin outlives
// a step (R5). The sample's last step drops the ring itself.
struct ReleaseHeldPage {
    const std::unique_ptr<storage::ScanFetcher>& ring;
    ~ReleaseHeldPage() {
        if (ring != nullptr) ring->Release();
    }
};

// Whether a range over the type is priced by a histogram (CY-Q6 (a)): bytes
// share prefixes, and an interval compares by `=` alone.
bool HasHistogram(std::uint32_t type_val) {
    return !catalog::IsPrefixKeyedType(type_val) && type_val != catalog::kTypeValInterval;
}

}  // namespace

ColumnGather::ColumnGather(catalog::Oid relation, std::vector<stats::ColumnKey> columns)
    : relation_(relation), asked_(std::move(columns)) {}

Status ColumnGather::BindColumns(const catalog::TableAccess& access) {
    for (const stats::ColumnKey& key : asked_) {
        for (const catalog::SysColumnRow& row : access.schema.columns) {
            if (row.oid != key.oid || row.generation != key.generation || row.dropped()) continue;
            columns_.push_back({key, static_cast<std::uint16_t>(row.pos)});
        }
    }
    if (columns_.empty()) return Status::NotFound("no column asked for is there any more");
    schema_ = access.schema;
    layout_ = access.layout;
    heap_ = access.heap();
    return Status::OK();
}

Status ColumnGather::StepPages(storage::PageStore& store, const catalog::TableAccess& access) {
    const std::uint64_t digest = catalog::ColumnSetDigest(access.schema);
    if (columns_.empty()) {
        if (Status s = BindColumns(access); !s.ok()) return s;
        digest_ = digest;
    } else if (digest != digest_) {
        return Status::NotFound("the relation's columns changed under the gather");
    }
    if (ring_ == nullptr) ring_ = store.OpenScanRing(kRingFrames);
    const ReleaseHeldPage release{ring_};
    Status s = located_ ? Sample(access) : Probe(access);
    if (s.code() == StatusCode::kTxnConflict && ++moved_ < kMaxMoved) return Status::OK();
    return s;
}

StatusOr<ColumnGather::Reached> ColumnGather::Descend(const catalog::TableAccess& access,
                                                      double at) {
    // Each fetch lets the page before it go, so no two are ever held: a split
    // holds pages bottom-up (`btree.hpp`).
    PageId root = access.desc_page_id;
    catalog::Oid owner = access.oid;
    std::uint32_t rowid_offset = 0;
    if (heap_) {
        const catalog::TableAccess::IndexRef* keystone = nullptr;
        for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
            if (ix.keystone) keystone = &ix;
        }
        if (keystone == nullptr) return Status::NotFound("a heap with no Keystone index");
        root = keystone->root_page_id;
        owner = keystone->index_oid;
        rowid_offset = keystone->key_width + index::kIndexTupleKeyWidth;
    }
    if (access.anchor_page_id != kInvalidPageId) {
        auto anchor = ring_->Fetch(access.anchor_page_id);
        if (!anchor.ok()) return anchor.status();
        if (!Owned(anchor.value(), PageType::kAnchor, access.oid)) return Moved();
        if (!heap_) {
            root = storage::AnchorClusteredRoot(anchor.value());
        } else {
            auto slot = storage::AnchorIndexRoot(anchor.value(), owner);
            if (!slot.ok()) return slot.status();
            if (slot.value() == kInvalidPageId) return Moved();
            root = slot.value();
        }
    }

    const PageType leaf_type = heap_ ? PageType::kIndexLeaf : PageType::kBtreeLeaf;
    const PageType internal_type = heap_ ? PageType::kIndexInternal : PageType::kBtreeInternal;
    Reached reached;
    PageId page = root;
    double within = at;  // the fraction of this node's children
    std::uint16_t expected = 0;
    for (bool top = true;; top = false) {
        auto bytes = ring_->Fetch(page);
        if (!bytes.ok()) return bytes.status();
        if (Owned(bytes.value(), leaf_type, owner)) {
            if (!top && expected != 0) return Moved();
            break;
        }
        if (!Owned(bytes.value(), internal_type, owner)) return Moved();
        std::uint16_t level = 0;
        std::uint16_t fanout = 0;
        PageId child = kInvalidPageId;
        const auto pick = [&](const auto& node, auto&& child_at) -> Status {
            level = node.level();
            fanout = static_cast<std::uint16_t>(node.entry_count() + 1);
            std::uint16_t n = 0;
            if (top && at >= kRightmost) {
                n = static_cast<std::uint16_t>(fanout - 1);
                within = 0.5;
            } else {
                // The root's last child weighs what its leaves are of a
                // sibling's, and nothing while the siblings are probed; every
                // other node's children weigh one each.
                double last = 1.0;
                if (top && !located_) last = 0.0;
                if (top && located_ && typical_ > 0) last = rightmost_ / typical_;
                const double x = within * (static_cast<double>(fanout - 1) + last);
                const std::uint16_t most =
                    last > 0 || fanout < 2 ? fanout - 1 : fanout - 2;
                n = static_cast<std::uint16_t>(
                    std::min<double>(std::floor(x), static_cast<double>(most)));
                within = x - n;
                if (last > 0 && n + 1 == fanout) within /= last;
                within = std::clamp(within, 0.0, 0.999999);
            }
            if (n == 0) {
                child = node.leftmost_child();
                return Status::OK();
            }
            auto id = child_at(static_cast<std::uint16_t>(n - 1));
            if (!id.ok()) return id.status();
            child = id.value();
            return Status::OK();
        };
        Status picked;
        if (heap_) {
            const index::IndexInternalView node(bytes.value());
            picked = pick(node, [&](std::uint16_t e) { return node.Child(e); });
        } else {
            const btree::InternalView node(bytes.value());
            picked = pick(node, [&](std::uint16_t e) -> StatusOr<PageId> {
                auto entry = node.Entry(e);
                if (!entry.ok()) return entry.status();
                return entry.value().child;
            });
        }
        if (!picked.ok()) return picked;
        if (level == 0 || (!top && level != expected)) return Moved();
        if (top) {
            reached.root_fanout = fanout;
        } else {
            reached.below_root *= fanout;
        }
        page = child;
        expected = static_cast<std::uint16_t>(level - 1);
        // A btree's leaf is the caller's to read, and a probe reads none.
        if (!heap_ && expected == 0) {
            reached.leaf = page;
            return reached;
        }
    }
    if (!heap_) {
        reached.leaf = page;
        return reached;
    }
    auto held = ring_->Fetch(page);
    if (!held.ok()) return held.status();
    if (!Owned(held.value(), leaf_type, owner)) return Moved();
    const index::IndexLeafView leaf(held.value());
    reached.entries = leaf.entry_count();
    if (reached.entries == 0) return reached;
    const auto n = static_cast<std::uint16_t>(std::min<double>(
        within * reached.entries, static_cast<double>(reached.entries - 1)));
    auto entry = leaf.Entry(n);
    if (!entry.ok()) return entry.status();
    if (entry.value().size() < rowid_offset + index::kIndexRowidWidth) return Moved();
    reached.leaf = heap::DecodeRowid(BigEndian64(entry.value().subspan(rowid_offset))).page_id;
    return reached;
}

Status ColumnGather::Probe(const catalog::TableAccess& access) {
    const double at = probes_ == 0 ? kRightmost
                                   : (static_cast<double>(probes_) - 0.5) / (kProbes - 1);
    auto reached = Descend(access, at);
    if (!reached.ok()) return reached.status();
    const Reached& r = reached.value();
    ++probes_;
    if (r.entries != 0) {
        entries_ += (r.entries - entries_) / ++entries_n_;
    }
    root_fanout_ = r.root_fanout;
    if (probes_ == 1) {
        rightmost_ = r.below_root;
    } else {
        typical_ += (r.below_root - typical_) / ++typical_n_;
    }
    // One leaf, or a btree whose root's children are its leaves: counted.
    const bool counted = r.root_fanout == 0 || (!heap_ && r.below_root == 1.0 && probes_ == 1);
    if (!counted && probes_ < kProbes) return Status::OK();

    double tree_leaves = 1;
    if (r.root_fanout != 0) {
        if (typical_n_ == 0) typical_ = rightmost_;
        tree_leaves = (root_fanout_ - 1) * typical_ + rightmost_;
    }
    if (heap_) {
        rows_ = tree_leaves * entries_;  // the entries, a deleted row's until its release
        wanted_ = static_cast<std::size_t>(
            std::min<double>(static_cast<double>(kSampleLeaves), std::ceil(rows_)));
    } else {
        leaves_ = tree_leaves;
        wanted_ = static_cast<std::size_t>(
            std::min<double>(static_cast<double>(kSampleLeaves), std::ceil(leaves_)));
    }
    located_ = true;
    if (wanted_ == 0) EndSampling();
    return Status::OK();
}

Status ColumnGather::Sample(const catalog::TableAccess& access) {
    // Allocated and first touched before any page is held (R5).
    auto copy = std::make_unique<PageCopy>();
    const double at = (static_cast<double>(next_sample_) + 0.5) / static_cast<double>(wanted_);
    auto reached = Descend(access, at);
    if (!reached.ok()) return reached.status();
    const PageId leaf = reached.value().leaf;
    if (leaf != kInvalidPageId && std::find(seen_.begin(), seen_.end(), leaf) == seen_.end()) {
        auto bytes = ring_->Fetch(leaf);
        if (!bytes.ok()) return bytes.status();
        // Copied under the shared latch and let go: no value of it is read
        // while a writer of the leaf could be waiting.
        std::memcpy(copy->data(), bytes.value().data(), kPageSize);
        ring_->Release();
        if (!Owned(*copy, heap_ ? PageType::kHeapData : PageType::kBtreeLeaf, relation_)) {
            return Moved();
        }
        seen_.push_back(leaf);
        pages_.push_back(std::move(copy));
    }
    if (++next_sample_ == wanted_) EndSampling();
    return Status::OK();
}

void ColumnGather::EndSampling() {
    sampled_ = true;
    ring_.reset();
    leaf_ = 0;
    slot_ = 0;
}

std::span<const std::byte> ColumnGather::RowAt(std::uint32_t at) const {
    heap::PageView page(std::span<std::byte, kPageSize>(*pages_[at >> 16]));
    heap::PageView::Tuple tuple{};
    const auto slot = static_cast<std::uint16_t>(at & 0xFFFF);
    // The copy is this object's own, and `SortRows` read the slot whole.
    (void)page.TryReadTupleIn(slot, page.slot_count(), tuple);
    return tuple.payload;
}

Status ColumnGather::DecodeAt(std::uint32_t at, const Column& column,
                              parser::AstValue& out) const {
    const std::span<const std::byte> row = RowAt(at);
    if (column.pos == 0) {  // the Keystone word, whose flags are no part of the id
        auto id = KeystoneIdOfPayload(row);
        if (!id.ok()) return id.status();
        out.type = parser::ValueType::kInt;
        out.int_val = static_cast<std::int64_t>(id.value());
        return Status::OK();
    }
    const std::uint32_t begin = layout_.offsets[column.pos];
    std::vector<PendingSpill> spills;
    return DecodeOneValueInto(schema_.columns[column.pos],
                              row.subspan(begin, layout_.cell_ends[column.pos] - begin),
                              column.pos, out, &spills);
}

int ColumnGather::Compare(const Value& a, const Value& b) noexcept {
    if (a.bytes != nullptr || b.bytes != nullptr) {
        const std::size_t n = std::min(a.len, b.len);
        const int c = n == 0 ? 0 : std::memcmp(a.bytes, b.bytes, n);
        if (c != 0) return c;
        return a.len < b.len ? -1 : (a.len > b.len ? 1 : 0);
    }
    return a.num < b.num ? -1 : (b.num < a.num ? 1 : 0);
}

Status ColumnGather::SortRows() {
    const Column& column = columns_[next_column_];
    const std::uint32_t type_val = schema_.columns[column.pos].type_val;
    const std::uint32_t begin = layout_.offsets[column.pos];
    const std::uint32_t width = layout_.cell_ends[column.pos] - begin;
    const auto first = static_cast<std::uint32_t>(values_.size());
    std::size_t looked = 0;
    parser::AstValue decoded;
    while (leaf_ < pages_.size() && looked < kRowsPerStep) {
        heap::PageView page(std::span<std::byte, kPageSize>(*pages_[leaf_]));
        const std::uint16_t slots = page.slot_count();
        for (; slot_ < slots && looked < kRowsPerStep; ++slot_, ++looked) {
            heap::PageView::Tuple tuple{};
            // Live slots, undecided versions as they lie (PS1's rule).
            if (page.TryReadTupleIn(slot_, slots, tuple) != heap::PageView::TupleRead::kRead ||
                tuple.deleted) {
                continue;
            }
            if (tuple.payload.size() != layout_.row_size) {
                return Status::Corruption("a sampled row is not of its relation's row size");
            }
            if (next_column_ == 0) ++rows_read_;
            if (catalog::NullBitIsSet(tuple.payload, layout_, column.pos)) {
                ++nulls_;
                continue;
            }
            Value value;
            value.at = static_cast<std::uint32_t>(leaf_ << 16) | slot_;
            const std::span<const std::byte> cell = tuple.payload.subspan(begin, width);
            if (catalog::IsTaggedCellType(type_val)) {
                auto held = storage::DecodeCell(cell);
                if (!held.ok()) return held.status();
                if (held.value().tag == storage::CellTag::kSpilled) {
                    ++spilled_;
                    continue;
                }
                value.bytes = cell.data() + storage::kCellInlineBytesOffset;
                value.len = held.value().len;
            } else if (type_val == catalog::kTypeValChar) {
                value.bytes = cell.data();  // to its first NUL, as the decoder reads it
                const void* nul = std::memchr(cell.data(), 0, cell.size());
                value.len = nul == nullptr
                                ? static_cast<std::uint32_t>(cell.size())
                                : static_cast<std::uint32_t>(static_cast<const std::byte*>(nul) -
                                                             cell.data());
            } else {
                if (Status s = DecodeAt(value.at, column, decoded); !s.ok()) return s;
                auto key = OrderKeyOf(type_val, decoded);
                if (!key.ok()) return key.status();
                value.num = key.value().num;
            }
            values_.push_back(value);
        }
        if (slot_ >= slots) {
            ++leaf_;
            slot_ = 0;
        }
    }
    if (values_.size() > first) {
        std::sort(values_.begin() + first, values_.end(),
                  [](const Value& a, const Value& b) { return Compare(a, b) < 0; });
        runs_.push_back({first, static_cast<std::uint32_t>(values_.size())});
    }
    if (leaf_ >= pages_.size()) {
        const auto after = [this](const Run& a, const Run& b) {
            return Compare(values_[a.next], values_[b.next]) > 0;
        };
        std::make_heap(runs_.begin(), runs_.end(), after);
        fold_ = Fold::kMerge;
    }
    return Status::OK();
}

void ColumnGather::MergeValues() {
    const auto after = [this](const Run& a, const Run& b) {
        return Compare(values_[a.next], values_[b.next]) > 0;
    };
    // The list kept as a heap whose least common value is at the front.
    const auto commoner = [](const Group& a, const Group& b) { return a.rows > b.rows; };
    const auto close_group = [&] {
        if (groups_.empty()) return;
        const Group& g = groups_.back();
        if (g.rows == 1) ++singles_;
        const Group entry{static_cast<std::uint32_t>(groups_.size() - 1), g.rows};
        if (common_.size() < kCommonValues) {
            common_.push_back(entry);
            std::push_heap(common_.begin(), common_.end(), commoner);
        } else if (entry.rows > common_.front().rows) {
            std::pop_heap(common_.begin(), common_.end(), commoner);
            common_.back() = entry;
            std::push_heap(common_.begin(), common_.end(), commoner);
        }
    };
    for (std::size_t n = 0; n < kValuesPerStep && !runs_.empty(); ++n) {
        std::pop_heap(runs_.begin(), runs_.end(), after);
        Run& run = runs_.back();
        const std::uint32_t value = run.next++;
        if (groups_.empty() || Compare(values_[groups_.back().value], values_[value]) != 0) {
            close_group();
            groups_.push_back({value, 1});
        } else {
            ++groups_.back().rows;
        }
        if (run.next == run.end) {
            runs_.pop_back();
        } else {
            std::push_heap(runs_.begin(), runs_.end(), after);
        }
    }
    if (!runs_.empty()) return;
    close_group();
    PickCommon();
}

void ColumnGather::PickCommon() {
    // Every value where the sample holds no more than the list does; else
    // those commoner than the average by a quarter, a value read once never.
    if (groups_.size() > kCommonValues) {
        const double average = static_cast<double>(values_.size()) / groups_.size();
        std::erase_if(common_, [&](const Group& g) {
            return g.rows < 2 || static_cast<double>(g.rows) <= 1.25 * average;
        });
    }
    // In value order for the histogram's walk, which passes them by.
    std::sort(common_.begin(), common_.end(),
              [](const Group& a, const Group& b) { return a.value < b.value; });
    rest_ = values_.size();
    for (const Group& g : common_) rest_ -= g.rows;
    const std::size_t rest_groups = groups_.size() - common_.size();
    const bool wanted =
        HasHistogram(schema_.columns[columns_[next_column_].pos].type_val) && rest_groups >= 2;
    buckets_ = wanted ? std::min(kHistogramBuckets, rest_groups - 1) : 0;
    fold_ = wanted ? Fold::kBounds : Fold::kClose;
}

void ColumnGather::StepBounds() {
    for (std::size_t n = 0; n < kGroupsPerStep && next_group_ < groups_.size();
         ++n, ++next_group_) {
        if (next_common_ < common_.size() && common_[next_common_].value == next_group_) {
            ++next_common_;
            continue;
        }
        ranked_ += groups_[next_group_].rows;
        // Bound j is the value at rank j (rest - 1) / buckets.
        while (bounds_.size() <= buckets_ &&
               ranked_ > bounds_.size() * (rest_ - 1) / buckets_) {
            bounds_.push_back(groups_[next_group_].value);
        }
    }
    if (next_group_ >= groups_.size()) fold_ = Fold::kClose;
}

Status ColumnGather::CloseColumn() {
    const Column& column = columns_[next_column_];
    if (next_column_ == 0) {
        // Settled by the first column's pass, which counted the rows.
        const double a_leaf =
            pages_.empty() ? 0 : static_cast<double>(rows_read_) / pages_.size();
        if (heap_) {
            leaves_ = a_leaf > 0 ? std::max<double>(pages_.size(), std::ceil(rows_ / a_leaf))
                                 : static_cast<double>(pages_.size());
        } else {
            rows_ = leaves_ * a_leaf;
        }
        if (whole()) rows_ = static_cast<double>(rows_read_);
    }
    stats::ColumnStatistic out;
    out.column = column.key;
    out.type_val = schema_.columns[column.pos].type_val;
    out.leaves_read = pages_.size();
    out.leaves = leaves_;
    out.rows_read = rows_read_;
    out.rows = rows_;
    out.nulls = nulls_;
    out.spilled = spilled_;
    const auto n = static_cast<double>(values_.size());
    const auto d = static_cast<double>(groups_.size());
    out.distinct = d;
    if (!whole() && n > 0) {
        // Haas and Stokes' Duj1, `n d / (n - f1 + f1 n / N)`, as PostgreSQL
        // reads a sample: the least reliable of the figures (Q2).
        const double all = std::max(n, rows_ * n / static_cast<double>(rows_read_));
        const auto once = static_cast<double>(singles_);
        out.distinct = std::clamp(n * d / (n - once + once * n / all), d, all);
    }
    std::sort(common_.begin(), common_.end(), [](const Group& a, const Group& b) {
        return a.rows != b.rows ? a.rows > b.rows : a.value < b.value;
    });
    for (const Group& g : common_) {
        stats::ColumnStatistic::Common& kept = out.common.emplace_back();
        kept.rows = g.rows;
        if (Status s = DecodeAt(values_[groups_[g.value].value].at, column, kept.value); !s.ok()) {
            return s;
        }
    }
    for (const std::uint32_t value : bounds_) {
        if (Status s = DecodeAt(values_[value].at, column, out.bounds.emplace_back()); !s.ok()) {
            return s;
        }
    }
    results_.push_back(std::move(out));
    ++next_column_;
    fold_ = Fold::kSort;
    leaf_ = 0;
    slot_ = 0;
    nulls_ = spilled_ = singles_ = ranked_ = rest_ = 0;
    next_group_ = next_common_ = buckets_ = 0;
    values_.clear();
    runs_.clear();
    groups_.clear();
    common_.clear();
    bounds_.clear();
    return Status::OK();
}

Status ColumnGather::StepFold() {
    if (done()) return Status::OK();
    switch (fold_) {
        case Fold::kSort: return SortRows();
        case Fold::kMerge: MergeValues(); return Status::OK();
        case Fold::kBounds: StepBounds(); return Status::OK();
        case Fold::kClose: return CloseColumn();
    }
    return Status::OK();
}

}  // namespace kds::exec

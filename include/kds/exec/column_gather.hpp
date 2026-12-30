#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/base/int128.hpp"
#include "kds/base/status.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/stats/column_statistics.hpp"
#include "kds/storage/page_store.hpp"

// **One gather of a relation's column statistics, as data** (PLAN-AE-002-S1;
// `docs/spec/plan-stats.md` §10). It is no task and holds nothing between two
// calls: no page, no pin, no lock unit, no epoch, no catalog pointer (R5; the
// census §2.2). Each call is one short step that its caller runs when the
// instance is quiet (`CommandDispatcher::TickColumnGather`).
//
// ---- The steps -------------------------------------------------------------
//
//  1. `StepPages`, one descent each, under the relation's `IS`: five to learn
//     the tree's shape, then one for each of up to `kSampleLeaves` evenly
//     spaced leaves, whose page is **copied and let go** before a value of it
//     is read.
//  2. `StepFold`, over the copies alone and with nothing held: a column at a
//     time, its values sorted `kRowsPerStep` at a time and merged
//     `kValuesPerStep` at a time, so no step is one long sort.
//
// **Evenly spaced leaves** (census §3): the k-th descent takes, at each
// internal node, the child at the same fraction of its fan-out. The root's
// rightmost child, whose subtree an append-built tree leaves part full, is
// weighed by the leaves it holds against its siblings', as
// `stats::ReadRelationPrior` sets it apart. A heap's data pages are a chain in
// no order, so its Keystone index is descended and the leaf entry reached
// names the page: a page is drawn in proportion to its entries, and drawn
// twice is read once.
//
// **A leaf that moved between two steps is of no interest**: nothing of a step
// but the copies and counts crosses to the next.
//
// ---- Memory ----------------------------------------------------------------
//
// Bounded by construction, whatever the relation: `kSampleLeaves` pages of
// 8 KiB (1.6 MiB), and one column's values at 32 bytes each with their groups
// at 8, of at most `kSampleLeaves` leaves of the narrowest row (under 2 MiB).
// So no sketch (R5 as the census reads it).

namespace kds::exec {

// Whether a range over the type is priced by a histogram (CY-Q6 (a)): bytes
// share prefixes, and an interval compares by `=` alone.
bool HasHistogram(std::uint32_t type_val) noexcept;

class ColumnGather {
public:
    static constexpr std::size_t kSampleLeaves = 200;  // the sample and the floor (Q2, Q4)
    static constexpr std::size_t kRingFrames = 8;
    static constexpr std::size_t kRowsPerStep = 128;
    static constexpr std::size_t kValuesPerStep = 128;
    static constexpr std::size_t kGroupsPerStep = 4096;
    static constexpr std::size_t kCommonValues = 100;  // CY-Q5 (a)
    static constexpr std::size_t kHistogramBuckets = 100;

    ColumnGather(catalog::Oid relation, std::vector<stats::ColumnKey> columns);
    ColumnGather(const ColumnGather&) = delete;
    ColumnGather& operator=(const ColumnGather&) = delete;

    // Whether the next step reads pages, and so needs the relation held.
    bool reads_pages() const noexcept { return !sampled_; }
    bool done() const noexcept { return sampled_ && next_column_ >= columns_.size(); }

    // One descent, over the relation as it resolves now.
    //
    // `NotResident`: a page would have been waited for (the caller armed the
    // refusal) - ask for it and take the same step again. `TxnConflict`: the
    // tree moved under the descent more often than the bound allows.
    // `NotFound`: a column asked for changed. Those two and anything else of
    // the store's end the gather.
    Status StepPages(storage::PageStore& store, const catalog::TableAccess& access);

    // One step over the copies.
    Status StepFold();

    std::size_t leaves_read() const noexcept { return pages_.size(); }
    double leaves() const noexcept { return leaves_; }
    double rows() const noexcept { return rows_; }
    // Whether the next `StepPages` is the first, which binds the columns.
    bool unbound() const noexcept { return columns_.empty(); }
    // Whether every leaf the tree is estimated to have was read: its counts are
    // taken for the relation's.
    bool whole() const noexcept { return static_cast<double>(pages_.size()) >= leaves_; }

    // Once `done()`: a statistic a column, but for who made it and when.
    std::vector<stats::ColumnStatistic> TakeResults() { return std::move(results_); }

private:
    using PageCopy = std::array<std::byte, kPageSize>;
    struct Column {
        stats::ColumnKey key;
        std::uint16_t pos = 0;
    };
    // One sampled value: a number, or bytes inside a page copy. `at` finds its
    // row again (`leaf << 16 | slot`), to decode it where it is kept.
    struct Value {
        Int128 num = 0;
        const std::byte* bytes = nullptr;
        std::uint32_t len = 0;
        std::uint32_t at = 0;
    };
    struct Run {
        std::uint32_t next = 0;
        std::uint32_t end = 0;
    };
    struct Group {
        std::uint32_t value = 0;  // index into `values_`
        std::uint32_t rows = 0;
    };
    enum class Fold : std::uint8_t { kSort, kMerge, kBounds, kClose };

    // Where one descent ended. `below_root` is the product of the fan-outs
    // under the root's child it took: the leaves under that child, estimated.
    struct Reached {
        PageId leaf = kInvalidPageId;  // a btree's leaf, or a heap's data page
        std::uint16_t root_fanout = 0;  // 0 where the root is the leaf
        double below_root = 1;
        std::uint16_t entries = 0;  // the Keystone index leaf's, on a heap
    };
    // `at` in [0, 1) of the root's children, weighed, once `located_`; of all
    // but the last while the tree is probed; above 1, the last.
    StatusOr<Reached> Descend(const catalog::TableAccess& access, double at);
    Status Probe(const catalog::TableAccess& access);
    Status Sample(const catalog::TableAccess& access);
    void EndSampling();
    Status BindColumns(const catalog::TableAccess& access);

    std::span<const std::byte> RowAt(std::uint32_t at) const;
    Status DecodeAt(std::uint32_t at, const Column& column, parser::AstValue& out) const;
    static int Compare(const Value& a, const Value& b) noexcept;
    Status SortRows();
    void MergeValues();
    void PickCommon();
    void StepBounds();
    Status CloseColumn();

    const catalog::Oid relation_;
    const std::vector<stats::ColumnKey> asked_;
    std::vector<Column> columns_;
    // The relation's shape as first resolved; a change of its columns ends
    // the gather, so every page copy is read by the layout it was written in.
    catalog::Schema schema_;
    catalog::RowLayout layout_;
    std::uint64_t digest_ = 0;

    // ---- The sample -------------------------------------------------------
    std::unique_ptr<storage::ScanFetcher> ring_;
    bool heap_ = false;
    std::uint32_t moved_ = 0;   // descents a moving tree cut
    std::uint32_t probes_ = 0;
    double typical_ = 0;        // leaves under a child of the root, the mean probed
    std::uint32_t typical_n_ = 0;
    double rightmost_ = 0;      // and under the rightmost
    double entries_ = 0;        // entries of a Keystone index leaf, the mean probed
    std::uint32_t entries_n_ = 0;
    std::uint16_t root_fanout_ = 0;
    bool located_ = false;
    bool sampled_ = false;
    std::size_t wanted_ = 0;    // descents of the sample
    std::size_t next_sample_ = 0;
    double leaves_ = 0;
    double rows_ = 0;
    std::vector<PageId> seen_;
    std::vector<std::unique_ptr<PageCopy>> pages_;
    std::uint64_t rows_read_ = 0;

    // ---- One column's fold --------------------------------------------------
    std::size_t next_column_ = 0;
    Fold fold_ = Fold::kSort;
    std::size_t leaf_ = 0;
    std::uint16_t slot_ = 0;
    std::uint64_t nulls_ = 0;
    std::uint64_t spilled_ = 0;
    std::vector<Value> values_;
    std::vector<Run> runs_;  // a heap of the runs with a value left, least first
    std::vector<Group> groups_;
    std::vector<Group> common_;  // `value` is an index into `groups_` here
    std::uint64_t singles_ = 0;
    // The histogram's walk of the groups.
    std::vector<std::uint32_t> bounds_;
    std::size_t next_group_ = 0;
    std::size_t next_common_ = 0;
    std::uint64_t ranked_ = 0;
    std::uint64_t rest_ = 0;
    std::size_t buckets_ = 0;

    std::vector<stats::ColumnStatistic> results_;
};

}  // namespace kds::exec

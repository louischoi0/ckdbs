#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "kds/base/int128.hpp"
#include "kds/base/status.hpp"
#include "kds/exec/bytes_fold.hpp"
#include "kds/exec/chain_frame.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/parser/ast.hpp"

// The fold (docs/spec/aggregate.md §5, workplan AG03).
//
// ---- It is a consumer of the row stream, not a step -------------------
//
// AG1 places aggregation **outside the executor**. The dispatcher already
// owns a statement's `RowSink`; an aggregated statement's sink body becomes
// `Accumulate(frame)`, and `Finish(emit)` produces the output rows once the
// chain has run. The executor never learns that aggregation exists, which
// is what makes the compiled chain byte-identical to the same statement
// without the fold - and therefore what lets every property already proved
// of a chain hold for an aggregated statement with no new proof.
//
// The seam is deliberately the same one Waystone lives outside of, for the
// same reason: a second place that reasons about statement shape is a
// second answer to "what does this statement do".
//
// ---- Zero allocations per row -----------------------------------------
//
// Folding a row into a group that already exists must allocate nothing.
// The group key is encoded into a **reused scratch buffer**, probed
// heterogeneously so the lookup never materialises a `std::string`, and the
// item states are folded in place. Allocation happens exactly when a row
// founds a new group, which is bounded by `AggregateLimits::max_groups`.
//
// The no-GROUP-BY form skips the map entirely: one state row, folded in
// place, no key encoded and no hash computed.
//
// ---- Mergeable state is an invariant, not a feature (AG-M) -------------
//
// Every aggregate's running state supports `Merge`, such that folding a row
// stream in one pass and folding two disjoint partitions of it then merging
// give the same output rows. Nothing calls it since the step pipeline's
// partial aggregates retired (AT-S10; history at cf889b63); the invariant
// stays pinned by its test. `AVG` is carried as a `(sum, count)` pair for
// it: partials merge by addition and the divide waits for `Finish`.

namespace kds::exec {

// What a completed fold hands back: one output row, in the spec's item
// order. The span views the aggregator's own buffer and is valid only for
// the duration of the call - a consumer that keeps it copies it.
using AggregateSink = std::function<Status(std::span<const parser::AstValue>)>;

// AG11's caps. **A cap refuses, never truncates or spills** - the same
// discipline Cabin's caps state, and for the same reason: a truncated group
// set is a wrong answer with a right answer's shape.
//
// The defaults are spec §6's numbers, overridden by the config keys
// `aggregate_max_groups` / `aggregate_max_distinct`. Nothing may depend on
// either value, only on the rule they enforce.
struct AggregateLimits {
    std::size_t max_groups = 65536;
    std::size_t max_distinct = 1048576;
};

class Aggregator final : public BytesFold {
public:
    // `spec` and `labels` are **borrowed** and must outlive the aggregator.
    // Both live on the `StepChain` the statement is executing, which the
    // dispatcher holds for exactly that long.
    //
    // `labels` is the chain's `column_names` - the one place a name
    // survives compilation - and is used only to make an overflow error
    // name the aggregate that overflowed.
    static StatusOr<Aggregator> Create(const AggregateSpec& spec,
                                       std::span<const std::string> labels,
                                       AggregateLimits limits = {});

    // An aggregator with nothing to fold. Usable only after `Reset`.
    Aggregator() = default;

    // Points a **reused** aggregator at one statement's fold, keeping every
    // buffer's capacity: the group vector, the index's buckets, the key
    // scratch and the output scratch (workplan AP03).
    //
    // The dispatcher already hoists `trail_scratch_` and `replay_scratch_`
    // for the same reason and against the same measurement - constructing a
    // collector per statement cost 18% on a point join - and a fold costs
    // about **4 microseconds of server CPU** on a tuple key lookup, roughly 6.5% of
    // what the whole statement spends there, almost all of it setup rather
    // than per-row work.
    //
    // **`spec` and `labels` are borrowed for the statement, not for the
    // aggregator's life.** They live on the `StepChain` being executed, so a
    // reused aggregator holds dangling pointers between statements by
    // construction - which is safe only because nothing reads it there.
    // `Reset` is what makes each statement's borrow explicit, and is the
    // reason this is not a constructor argument on a member that outlives
    // every chain.
    Status Reset(const AggregateSpec& spec, std::span<const std::string> labels,
                 AggregateLimits limits = {});

    // Folds one row of the chain's output. Called from the statement's row
    // sink, once per row the chain emits.
    Status Accumulate(const ChainFrame& frame);

    // **The same fold from a row's bytes** (`bytes_fold.hpp`, EH-S1), for the
    // global form over one relation: no GROUP BY, no DISTINCT, and every
    // argument a column of that relation whose value lies whole in the row -
    // which is every type but `varchar` and `bytea`, whose value may be a
    // spill and would need a fetch the leaf's hold forbids. `PrepareBytesFold` answers
    // whether this statement is that; `AccumulateBytes` decodes the cells
    // the items read with the row decoder the frame's path uses
    // (`DecodeColumnsInto`) and folds each through `FoldValue`, the one body
    // both paths share, so the two cannot answer differently. A row may come
    // by either path within one statement: the first row, and any whose
    // visible version is in the undo log, come through `Accumulate`.
    bool PrepareBytesFold(const catalog::Schema& schema, const catalog::RowLayout& layout,
                          std::uint16_t rel_slot) override;
    Status AccumulateBytes(std::span<const std::byte> payload) override;

    // Emits the output rows in **first-seen order** - the order the chain's
    // deterministic row stream founded each group (AG6). Hash-iteration
    // order would vary by seed and growth history, which the
    // deterministic-test rule forbids; the groups live in a vector and this
    // walks it, so the order is by construction rather than by sorting.
    Status Finish(const AggregateSink& emit);

    // **AG-M**, the merge invariant. Folds `other`'s groups into this one:
    // addition for COUNT and SUM, comparison for MIN and MAX, union for
    // DISTINCT - such that folding a row stream in one pass and folding two
    // disjoint partitions of it then merging give the same output rows.
    //
    // This aggregator's group order is preserved and `other`'s unseen
    // groups are appended in their own order, so first-seen determinism
    // (AG6) survives a merge with a defined partition order.
    //
    // **Nothing calls it; the test is its only consumer** - the header says
    // why the invariant stays.
    Status Merge(Aggregator&& other);

    // How many groups the fold founded. The global form is always 1.
    std::size_t group_count() const noexcept { return groups_.size(); }

private:
    // Heterogeneous lookup for the DISTINCT sets, which are keyed by
    // `std::string` and probed by `std::string_view`: without
    // `is_transparent` every probe would materialise a string, and the
    // per-row allocation this class exists to avoid would be back. The
    // group table below has its own hash (`HashKey`).
    struct KeyHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view v) const noexcept {
            return std::hash<std::string_view>{}(v);
        }
    };

    // One aggregate's running state.
    //
    // The three counters are not exclusive by kind on purpose: `COUNT`
    // needs only `count`, `SUM` needs `sum` and `has_value`, `MIN`/`MAX`
    // need `extreme` and `has_value`. Sharing one struct costs a few bytes
    // per item per group and keeps `Merge` a single switch instead of a
    // union to discriminate.
    struct ItemState {
        std::int64_t count = 0;

        // SUM's accumulator. int64 with checked addition (AG3): an
        // overflow is a statement error, never a wrapped number.
        std::int64_t sum = 0;

        // The wide decimal's accumulator (`kTypeValDecimalWide` items):
        // int128, same checked-addition discipline, a wider register.
        // Separate from `sum` rather than replacing it, because the int64
        // accumulator is a *product contract* (§3.3's overflow point) and
        // widening it silently would move where SUM over int64 fails.
        Int128 sum_wide = 0;

        // Whether any **non-NULL** argument was seen. This is what makes
        // §3.1's "NULL when the group has none" a property of the fold
        // rather than of the values: `SUM`/`MIN`/`MAX` emit NULL for a
        // group they never saw a value in, which is not the same as a
        // group whose values summed to zero.
        bool has_value = false;

        // MIN/MAX's running extreme, valid when `has_value`.
        parser::AstValue extreme;

        // DISTINCT's observed-value set, over the **same encoding the
        // group key uses** - so "distinct" means exactly what "same group
        // key" means, including how NULL and the empty string are told
        // apart. Distinctness is per `(group, item)`, which is why the set
        // lives here and not on the aggregator.
        //
        // Null unless this item declared the word *and* the function is one
        // it changes: `MIN`/`MAX` accept DISTINCT and ignore it (AG2's
        // no-op), since an extreme of a set equals the extreme of
        // its support - so building one would cost memory and a cap budget
        // to compute an identical answer. A statement without the word
        // allocates nothing at all for the feature.
        std::unique_ptr<std::unordered_set<std::string, KeyHash, std::equal_to<>>> distinct;
    };

    struct Group {
        // The grouping values, kept so the output row can carry them
        // back. Founding a group allocates; folding into one does not.
        std::vector<parser::AstValue> keys;
        std::vector<ItemState> items;
    };

    Aggregator(const AggregateSpec& spec, std::span<const std::string> labels,
               AggregateLimits limits)
        : spec_(&spec), labels_(labels), limits_(limits) {}

    // Appends one value to `out` in the encoding both the group key and
    // DISTINCT use: a tag byte (null / int / str) then the value's own
    // bytes, length-prefixed for a string so `('a','bc')` and `('ab','c')`
    // cannot collide.
    //
    // **One encoder for both**, deliberately: spec §3.2 defines distinctness
    // as "the same value encoding the group key uses", and two encoders
    // would be two answers to what "the same value" means.
    static Status EncodeValue(const parser::AstValue& value, std::string& out);

    // Whether an item keeps a DISTINCT set: it declared the word, and the
    // function is one the word changes.
    static bool NeedsDistinct(const AggregateItem& item) noexcept;

    // A zeroed group with its DISTINCT sets built. The one place a group
    // comes into being, so the global form and a keyed one cannot differ
    // in what they carry.
    Group NewGroup() const;

    // Folds one group's states into another's (AG-M's per-item half).
    Status MergeGroup(Group& into, Group& from);

    // Folds one row into one group's item states.
    Status FoldInto(Group& group, const ChainFrame& frame);
    // One non-`*` aggregate item's fold of one value: the NULL test, DISTINCT
    // and the function's arm. The whole of what a value does to a group.
    Status FoldValue(Group& group, std::size_t i, const parser::AstValue& value);

    // The label an error message names an item by.
    std::string LabelOf(std::size_t item_index) const;

    const AggregateSpec* spec_ = nullptr;
    std::span<const std::string> labels_;
    AggregateLimits limits_;

    // First-seen order, by construction. The group table below finds a
    // position in here by its encoded key.
    std::vector<Group> groups_;
    // **The group table** (EH-S2): a group's encoded key, found by an
    // open-addressing table over one arena of key bytes. Founding a group
    // appends its key to the arena and its index to a slot: no node, no
    // string of its own, so the table allocates only when it grows. A slot
    // holds the group's index plus one (0: empty) beside the key's hash,
    // and a probe compares the hash before the bytes. **The table decides
    // which group a row folds into and nothing else**: the groups live in
    // `groups_` in the order they were founded, which is the emit order
    // (AG6), and no iteration ever walks the table.
    struct GroupSlot {
        std::uint64_t hash = 0;
        std::size_t group_plus_one = 0;  // 0: empty
    };
    struct KeySpan {
        std::size_t at = 0;
        std::size_t length = 0;
    };
    std::vector<GroupSlot> table_;     // a power of two, at most half full
    std::vector<KeySpan> key_spans_;   // one a group, in `groups_` order
    std::string key_arena_;
    // The group `key` names, or `groups_.size()` if none does.
    std::size_t FindGroup(std::string_view key, std::uint64_t hash) const noexcept;
    // Files `key` under the group just appended to `groups_`.
    void FileGroup(std::string_view key, std::uint64_t hash);
    static std::uint64_t HashKey(std::string_view key) noexcept;

    // Reused across every row. `clear()` keeps the capacity, so the encode
    // allocates on the first row of a statement and never again.
    std::string key_scratch_;

    // Reused across every emitted row, for the same reason.
    std::vector<parser::AstValue> out_scratch_;

    // The encoded candidate a DISTINCT item probes with. Separate from the
    // group key's buffer only because they are live at the same time would
    // be one bug away; both are reused and neither allocates after the
    // first row.
    std::string value_scratch_;

    // `PrepareBytesFold`'s answer for this statement: the relation, the
    // columns the items read (a decode mask) and the slots they are decoded
    // into, indexed by column position as the row decoder writes them. Null
    // `bytes_schema_` means the statement folds through the frame alone.
    const catalog::Schema* bytes_schema_ = nullptr;
    const catalog::RowLayout* bytes_layout_ = nullptr;
    std::uint64_t bytes_columns_ = 0;
    std::vector<parser::AstValue> bytes_slots_;

    // Entries across every DISTINCT set in this statement, against
    // `AggregateLimits::max_distinct`. Summed rather than per set, because
    // the resource being bounded is the statement's memory and a hundred
    // small sets cost what one large one does.
    std::size_t distinct_entries_ = 0;

    // For each item, which group key it reads - meaningful only for a
    // non-aggregate item, which AG5 guarantees is a grouping column.
    // Resolved once in Create() rather than searched per group.
    std::vector<std::size_t> item_key_index_;
};

}  // namespace kds::exec

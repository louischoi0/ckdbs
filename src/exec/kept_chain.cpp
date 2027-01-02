#include "kds/exec/kept_chain.hpp"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "kds/catalog/well_known.hpp"
#include "kds/storage/keystone.hpp"

namespace kds::exec::kept_chain {

namespace {

// The largest tuple key (invariant 11).
constexpr std::int64_t kMaxTupleKey = static_cast<std::int64_t>(kMaxKeystoneId);

// Records each declaration a compile makes and forwards it.
class Recorder final : public PositionSink {
public:
    explicit Recorder(PositionSink* inner) noexcept : inner_(inner) {}
    void Position(catalog::Oid rel, catalog::Oid unqualified_in) override {
        declarations_.push_back({rel, unqualified_in});
        if (inner_ != nullptr) inner_->Position(rel, unqualified_in);
    }

    struct Declaration {
        catalog::Oid rel = 0;
        catalog::Oid unqualified_in = 0;
    };
    const std::vector<Declaration>& declarations() const noexcept { return declarations_; }

private:
    PositionSink* inner_;
    std::vector<Declaration> declarations_;
};

// One hole's place in a kept chain: a step's key operand (`residual < 0`)
// or one of its residual's literals.
struct Slot {
    std::uint32_t step = 0;
    int residual = -1;
    std::uint32_t hole = 0;
    bool tuple_key = false;
};

// The slot's one type. `declines` 0: a kept chain. Above 0: no chain, only
// how many compiles in a row under `key` this statement's shape declined -
// so a statement the cache cannot serve stops paying the recorder and the
// shape check at every execution (EU-Sz: +0.4 µs of compile, 23 % to 29 %,
// on a declined range or `ORDER BY` read), and tries again once the
// catalog moves.
struct Kept final : parser::KeptExtension {
    Key key;
    StepChain chain;
    std::vector<Slot> slots;
    std::vector<Recorder::Declaration> declarations;
    std::uint32_t declines = 0;
    // The executions a skip has compiled straight; mutable as the slot is
    // (one session's, `kept_parse.hpp`).
    mutable std::uint32_t skipped = 0;
};

// Where a statement's chain is kept (the header): `core`'s slot of a
// template's parse, else the parse's own. Either holds nothing but a `Kept`.
class Place {
public:
    Place(const parser::KeptParse& parse, std::uint32_t core) noexcept
        : parse_(parse), cores_(parse.core_slots.empty() ? nullptr : &parse.core_slots[core]) {}
    const Kept* get() const noexcept {
        return static_cast<const Kept*>(cores_ != nullptr ? cores_->get()
                                                          : parse_.kept_chain.get());
    }
    void Set(std::unique_ptr<Kept> kept) const {
        if (cores_ != nullptr) {
            *cores_ = std::move(kept);
        } else {
            parse_.kept_chain = std::move(kept);
        }
    }

private:
    const parser::KeptParse& parse_;
    std::unique_ptr<parser::KeptExtension>* cores_;
};

// Shape declines in a row, under one catalog state, before the shape check
// is skipped. A value out of its slot's class is no shape decline, but a
// value can still change the shape (a negative tuple key compiles a walk),
// so one or two are not taken as the statement's.
constexpr std::uint32_t kDeclinesBeforeSkip = 4;
// One execution in this many under a skip checks the shape again: the
// check's 0.4 µs (EU-Sz) amortized to under 0.01 µs a call.
constexpr std::uint32_t kSkipLapse = 64;

// Why `SlotsOf` kept nothing: a bound value out of its slot's class, or the
// chain's shape.
enum class Decline { kValue, kShape };

// An integer whose digits wrapped in the lexer (a `uint64` value past
// int64's range, bound into a hole) is no slot's: a compile refuses it
// against an `int64` column (`CoerceLiteralToColumn`), and its `int_val`
// is not its value.
bool Fits(const parser::AstValue& v, bool tuple_key) noexcept {
    if (v.type != parser::ValueType::kInt || parser::IntLiteralWrapped(v)) return false;
    return !tuple_key || (v.int_val >= 1 && v.int_val <= kMaxTupleKey);
}

// The slots of a chain whose shape admits keeping (the header), or why not.
std::optional<std::vector<Slot>> SlotsOf(catalog::Catalog& catalog, const StepChain& chain,
                                         const parser::BoundStatement& bound, Decline& why) {
    why = Decline::kShape;
    if (!chain.hoisted.empty() || chain.aggregate.has_value()) return std::nullopt;
    // `[quiet-wrong]` A chain that read the clock holds one statement's
    // instant, as a literal no slot rebinds (types.md §2e).
    if (chain.determinism != DeterminismClass::kD0) return std::nullopt;
    // A declined `PLAN` clause may be met by another value: a predicate
    // Cabin's arm is.
    if (chain.plan_note.has_value() && chain.plan_note->clause == PlanNote::Clause::kDeclined) {
        return std::nullopt;
    }
    const std::vector<std::uint32_t>& offsets = bound.kept->value_offsets();
    if (offsets.empty()) return std::nullopt;  // `Bind` gives one value an offset
    const auto hole_of = [&](const parser::AstValue& v) -> int {
        if (v.byte_offset == 0) return -1;
        for (std::size_t h = 0; h < offsets.size(); ++h) {
            if (offsets[h] == v.byte_offset) return static_cast<int>(h);
        }
        return -1;
    };
    // A slot is admitted where the compile left the bound value as it was.
    const auto admits = [&](const parser::AstValue& in_chain, int hole, bool tuple_key) {
        const parser::AstValue& bound_value = bound.values[static_cast<std::size_t>(hole)].value;
        return Fits(in_chain, tuple_key) && Fits(bound_value, tuple_key) &&
               in_chain.int_val == bound_value.int_val;
    };
    std::vector<bool> covered(offsets.size());
    // A hole only a computed value reads (0) is covered by that value.
    for (std::size_t h = 0; h < offsets.size(); ++h) covered[h] = offsets[h] == 0;
    std::vector<Slot> slots;
    for (std::uint32_t s = 0; s < chain.steps.size(); ++s) {
        const Step& step = chain.steps[s];
        if (step.kind != AccessKind::kLookup && step.kind != AccessKind::kProbe) return std::nullopt;
        if (step.key_set.has_value() || step.range.has_value() || step.cabin.has_value() ||
            step.index.has_value() || step.build.has_value() || !step.sub_chains.empty() ||
            !step.fn_residual.empty() || !step.bool_residual.empty() ||
            step.boxed.has_value()) {
            return std::nullopt;
        }
        auto access = catalog.InitTableAccess(step.rel_oid);
        if (!access.ok() || access.value()->schema.key_form != catalog::kKeyFormIssued) {
            return std::nullopt;
        }
        if (step.key.has_value() && step.key->kind == OperandKind::kLiteral) {
            // A key literal the compile built itself carries no byte (an
            // embedded key's code): never rebound.
            if (step.key->literal.byte_offset == 0) return std::nullopt;
            if (const int h = hole_of(step.key->literal); h >= 0) {
                if (!admits(step.key->literal, h, /*tuple_key=*/true)) {
                    why = Decline::kValue;
                    return std::nullopt;
                }
                slots.push_back({s, -1, static_cast<std::uint32_t>(h), true});
                covered[static_cast<std::size_t>(h)] = true;
            }
        }
        for (std::size_t r = 0; r < step.residual.size(); ++r) {
            const StepPredicate& p = step.residual[r];
            if (p.rhs.kind != OperandKind::kLiteral) continue;
            const int h = hole_of(p.rhs.literal);
            if (h < 0) continue;
            // The column the value is compared with, on this chain's own
            // steps: an `int64`, so no coercion read the value.
            if (p.lhs.up != 0 || p.lhs.rel_slot >= chain.steps.size()) return std::nullopt;
            auto column_access = catalog.InitTableAccess(chain.steps[p.lhs.rel_slot].rel_oid);
            if (!column_access.ok()) return std::nullopt;
            const auto& columns = column_access.value()->schema.columns;
            if (p.lhs.col_pos >= columns.size() ||
                columns[p.lhs.col_pos].type_val != catalog::kTypeValInt64) {
                return std::nullopt;
            }
            if (!admits(p.rhs.literal, h, /*tuple_key=*/false)) {
                why = Decline::kValue;
                return std::nullopt;
            }
            slots.push_back({s, static_cast<int>(r), static_cast<std::uint32_t>(h), false});
            covered[static_cast<std::size_t>(h)] = true;
        }
    }
    // A hole found in none of these places is somewhere this check does not
    // read, where its value may be shape.
    for (const bool c : covered) {
        if (!c) return std::nullopt;
    }
    return slots;
}

// `key` with the catalog's two counters as they read now.
void ReadCatalogState(const catalog::Catalog& catalog, Key& key) noexcept {
    key.schema_word = catalog.schema_word_now();
    key.catalog_version = catalog.catalog_version();
}

// Keeps `chain`, compiled from `bound` under `key` with `recorder`'s
// declarations, where its shape admits it. A value out of class leaves the
// slot as it was (a kept chain stays kept); a shape counts a decline.
void Keep(const parser::BoundStatement& bound, const Place& place, catalog::Catalog& catalog,
          const Key& key, const StepChain& chain, const Recorder& recorder) {
    Decline why = Decline::kShape;
    auto slots = SlotsOf(catalog, chain, bound, why);
    if (!slots.has_value()) {
        if (why == Decline::kValue) return;
        const Kept* const prior = place.get();
        auto declined = std::make_unique<Kept>();
        declined->key = key;
        declined->declines =
            prior != nullptr && prior->declines != 0 && prior->key == key ? prior->declines + 1 : 1;
        place.Set(std::move(declined));
        return;
    }
    auto kept = std::make_unique<Kept>();
    kept->key = key;
    kept->chain = chain;
    kept->slots = std::move(*slots);
    kept->declarations = recorder.declarations();
    place.Set(std::move(kept));
}

// This execution's chain from the kept one, its declarations made into
// `declare` first; nullopt where none is kept, a value does not fit its
// slot, or `key` (its catalog state read after the declarations) differs -
// the last clears the slot. A nullopt may follow the declarations, whose
// binding the caller then discards.
std::optional<StepChain> Serve(const parser::BoundStatement& bound, const Place& place,
                               catalog::Catalog& catalog, Key key, PositionSink& declare) {
    const Kept* const kept = place.get();
    if (kept == nullptr || kept->declines != 0) return std::nullopt;
    for (const Slot& slot : kept->slots) {
        if (!Fits(bound.values[slot.hole].value, slot.tuple_key)) return std::nullopt;
    }
    for (const Recorder::Declaration& d : kept->declarations) {
        declare.Position(d.rel, d.unqualified_in);
    }
    ReadCatalogState(catalog, key);
    if (!(key == kept->key)) {
        place.Set(nullptr);
        return std::nullopt;
    }
    StepChain chain = kept->chain;
    for (const Slot& slot : kept->slots) {
        const parser::AstValue& value = bound.values[slot.hole].value;
        Step& step = chain.steps[slot.step];
        parser::AstValue& target =
            slot.residual < 0 ? step.key->literal
                              : step.residual[static_cast<std::size_t>(slot.residual)].rhs.literal;
        target.int_val = value.int_val;
        target.raw_int_text = value.raw_int_text;
    }
    // `[quiet-wrong]` The kept chain's is another bind's.
    chain.empty = EmptyBy(chain);
    return chain;
}

}  // namespace

StatusOr<StepChain> CompileOrServe(catalog::Catalog& catalog, const parser::BoundStatement* bound,
                                   std::uint32_t core, bool keepable, Key key,
                                   PositionSink& declare, FunctionRef<void()> discard_binding,
                                   FunctionRef<StatusOr<StepChain>(PositionSink*)> compile,
                                   std::uint64_t& served) {
    if (!keepable || bound == nullptr) return compile(&declare);
    if (!bound->kept->core_slots.empty() && core >= bound->kept->core_slots.size()) {
        return compile(&declare);
    }
    const Place place(*bound->kept, core);
    // A shape declined `kDeclinesBeforeSkip` times in a row under this
    // catalog state compiles as any statement does, but for one execution
    // in `kSkipLapse` (EU-Q11 (b)), which checks the shape again - a run of
    // sentinel values or the statistics may have been what declined it. A
    // moved catalog lifts the skip at once (`Keep` counts afresh).
    if (const Kept* const slot = place.get();
        slot != nullptr && slot->declines >= kDeclinesBeforeSkip &&
        ++slot->skipped % kSkipLapse != 0) {
        Key now = key;
        ReadCatalogState(catalog, now);
        if (now == slot->key) return compile(&declare);
    }
    if (auto kept = Serve(*bound, place, catalog, key, declare); kept.has_value()) {
        ++served;
        return std::move(*kept);
    }
    // Declined, perhaps after declaring: the compile declares again, and the
    // binding is the compile's alone (`ReadBorrow` asks each relation once
    // whatever it is told).
    discard_binding();
    ReadCatalogState(catalog, key);
    Recorder recorder(&declare);
    auto compiled = compile(&recorder);
    // Kept only if no DDL moved the catalog's state during the compile.
    if (compiled.ok()) {
        Key after = key;
        ReadCatalogState(catalog, after);
        if (after == key) Keep(*bound, place, catalog, key, compiled.value(), recorder);
    }
    return compiled;
}

}  // namespace kds::exec::kept_chain

#include "kds/exec/kept_chain.hpp"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "kds/catalog/well_known.hpp"

namespace kds::exec::kept_chain {

namespace {

// The largest tuple key (invariant 11: 48 bits).
constexpr std::int64_t kMaxTupleKey = (std::int64_t{1} << 48) - 1;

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

struct Kept final : parser::KeptExtension {
    Key key;
    StepChain chain;
    std::vector<Slot> slots;
    std::vector<Recorder::Declaration> declarations;
};

// An integer whose digits wrapped in the lexer (a `uint64` value past
// int64's range, bound into a hole) is no slot's: a compile refuses it
// against an `int64` column (`CoerceLiteralToColumn`), and its `int_val`
// is not its value.
bool Fits(const parser::AstValue& v, bool tuple_key) noexcept {
    if (v.type != parser::ValueType::kInt || parser::IntLiteralWrapped(v)) return false;
    return !tuple_key || (v.int_val >= 1 && v.int_val <= kMaxTupleKey);
}

// The slots of a chain whose shape admits keeping (the header), or nullopt.
std::optional<std::vector<Slot>> SlotsOf(catalog::Catalog& catalog, const StepChain& chain,
                                         const parser::BoundStatement& bound) {
    if (!chain.hoisted.empty() || chain.aggregate.has_value()) return std::nullopt;
    const std::vector<std::uint32_t>& offsets = bound.kept->hole_offsets();
    if (offsets.empty()) return std::nullopt;  // `Bind` gives one value a hole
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
    std::vector<bool> covered(offsets.size(), false);
    std::vector<Slot> slots;
    for (std::uint32_t s = 0; s < chain.steps.size(); ++s) {
        const Step& step = chain.steps[s];
        if (step.kind != AccessKind::kLookup && step.kind != AccessKind::kProbe) return std::nullopt;
        if (step.key_set.has_value() || step.range.has_value() || step.cabin.has_value() ||
            step.index.has_value() || step.build.has_value() || !step.sub_chains.empty() ||
            !step.fn_residual.empty() || !step.bool_residual.empty() ||
            step.from_row.has_value()) {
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
                if (!admits(step.key->literal, h, /*tuple_key=*/true)) return std::nullopt;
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
                columns[p.lhs.col_pos].type_val != catalog::kTypeValInt64 ||
                !admits(p.rhs.literal, h, /*tuple_key=*/false)) {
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
// declarations, where its shape admits it; else clears the slot.
void Keep(const parser::BoundStatement& bound, catalog::Catalog& catalog, const Key& key,
          const StepChain& chain, const Recorder& recorder) {
    auto slots = SlotsOf(catalog, chain, bound);
    if (!slots.has_value()) {
        bound.kept->kept_chain.reset();
        return;
    }
    auto kept = std::make_shared<Kept>();
    kept->key = key;
    kept->chain = chain;
    kept->slots = std::move(*slots);
    kept->declarations = recorder.declarations();
    bound.kept->kept_chain = std::move(kept);
}

// This execution's chain from the kept one, its declarations made into
// `declare` first; nullopt where none is kept, a value does not fit its
// slot, or `key` (its catalog state read after the declarations) differs -
// the last clears the slot. A nullopt may follow the declarations, whose
// binding the caller then discards.
std::optional<StepChain> Serve(const parser::BoundStatement& bound, catalog::Catalog& catalog,
                               Key key, PositionSink& declare) {
    // The slot holds nothing but a `Kept` (`Keep`).
    const auto* kept = static_cast<const Kept*>(bound.kept->kept_chain.get());
    if (kept == nullptr) return std::nullopt;
    for (const Slot& slot : kept->slots) {
        if (!Fits(bound.values[slot.hole].value, slot.tuple_key)) return std::nullopt;
    }
    for (const Recorder::Declaration& d : kept->declarations) {
        declare.Position(d.rel, d.unqualified_in);
    }
    ReadCatalogState(catalog, key);
    if (!(key == kept->key)) {
        bound.kept->kept_chain.reset();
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
    return chain;
}

}  // namespace

StatusOr<StepChain> CompileOrServe(catalog::Catalog& catalog, const parser::BoundStatement* bound,
                                   bool keepable, Key key, PositionSink& declare,
                                   FunctionRef<void()> discard_binding,
                                   FunctionRef<StatusOr<StepChain>(PositionSink*)> compile,
                                   std::uint64_t& served) {
    if (!keepable || bound == nullptr) return compile(&declare);
    if (auto kept = Serve(*bound, catalog, key, declare); kept.has_value()) {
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
        if (after == key) Keep(*bound, catalog, key, compiled.value(), recorder);
    }
    return compiled;
}

}  // namespace kds::exec::kept_chain

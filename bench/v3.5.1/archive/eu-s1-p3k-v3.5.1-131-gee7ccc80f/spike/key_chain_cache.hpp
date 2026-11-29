// EU-S1 spike: P3-K, a key-descent chain kept on a prepared statement
// (workorder-eu-prepared-chain-reuse.md EU-Q10 (a)). Never merged.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <vector>

#include "kds/catalog/catalog.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/kept_parse.hpp"

namespace kds::exec::key_chain {

// Records every declaration a compile makes, forwarding it.
class Recorder final : public PositionSink {
public:
    explicit Recorder(PositionSink* inner) : inner_(inner) {}
    void Position(catalog::Oid rel, catalog::Oid unqualified_in) override {
        decls.push_back({rel, unqualified_in});
        if (inner_ != nullptr) inner_->Position(rel, unqualified_in);
    }
    struct Decl {
        catalog::Oid rel;
        catalog::Oid ns;
    };
    std::vector<Decl> decls;

private:
    PositionSink* inner_;
};

struct Key {
    std::uint64_t word = 0;
    catalog::Oid default_namespace = 0;
    int join_order = 0;
    std::uint64_t join_build_max_rows = 0;
    std::uint64_t sort_max_rows = 0;
    bool operator==(const Key&) const = default;
};

struct Slot {
    std::uint32_t step = 0;
    int residual = -1;  // -1: the step's key operand
    std::uint32_t hole = 0;
    bool tuple_key = false;
};

struct Entry {
    Key key;
    StepChain chain;
    std::vector<Slot> slots;
    std::vector<Recorder::Decl> decls;
};

inline thread_local const char* g_why = "";
inline bool ValueFits(const parser::AstValue& v, bool tuple_key) {
    if (v.type != parser::ValueType::kInt) return false;
    if (tuple_key) return v.int_val >= 1 && v.int_val <= ((std::int64_t{1} << 48) - 1);
    return true;
}

// The slots of an eligible chain, or nullopt.
inline std::optional<std::vector<Slot>> SlotsOf(catalog::Catalog& catalog, const StepChain& chain,
                                                const parser::BoundStatement& bound) {
    if (!chain.hoisted.empty() || chain.aggregate.has_value()) { g_why = "r1"; return std::nullopt; }
    const std::vector<std::uint32_t>& offsets = bound.kept->hole_offsets();
    if (offsets.size() != bound.values.size() || offsets.empty()) { g_why = "r2"; return std::nullopt; }
    std::vector<bool> covered(offsets.size(), false);
    std::vector<Slot> slots;
    auto hole_of = [&](const parser::AstValue& a) -> int {
        if (a.byte_offset == 0) return -1;
        for (std::size_t i = 0; i < offsets.size(); ++i) {
            if (offsets[i] == a.byte_offset) return static_cast<int>(i);
        }
        return -1;
    };
    for (std::uint32_t s = 0; s < chain.steps.size(); ++s) {
        const Step& step = chain.steps[s];
        if (step.kind != AccessKind::kLookup && step.kind != AccessKind::kProbe) { g_why = "r3"; return std::nullopt; }
        if (step.key_set.has_value() || step.range.has_value() || step.cabin.has_value() ||
            step.index.has_value() || step.build.has_value() || !step.sub_chains.empty() ||
            !step.fn_residual.empty() || !step.bool_residual.empty() || step.from_row.has_value()) {
            { g_why = "r4"; return std::nullopt; }
        }
        auto access = catalog.InitTableAccess(step.rel_oid);
        if (!access.ok()) { g_why = "r5"; return std::nullopt; }
        const catalog::TableAccess& ta = *access.value();
        if (ta.schema.key_form != catalog::kKeyFormIssued) { g_why = "r6"; return std::nullopt; }
        if (step.key.has_value() && step.key->kind == OperandKind::kLiteral) {
            // A key literal the compiler built itself (an embedded key's
            // code) carries no byte: refused, never rebound (S0 review 7).
            if (step.key->literal.byte_offset == 0) { g_why = "r-nobyte"; return std::nullopt; }
            const int h = hole_of(step.key->literal);
            if (h >= 0) {
                const parser::AstValue& hv = bound.values[h].value;
                if (!ValueFits(step.key->literal, true) || !ValueFits(hv, true) ||
                    step.key->literal.int_val != hv.int_val) {
                    { g_why = "r7"; return std::nullopt; }
                }
                slots.push_back({s, -1, static_cast<std::uint32_t>(h), true});
                covered[h] = true;
            }
        }
        for (std::size_t r = 0; r < step.residual.size(); ++r) {
            const StepPredicate& p = step.residual[r];
            if (p.rhs.kind != OperandKind::kLiteral) continue;
            const int h = hole_of(p.rhs.literal);
            if (h < 0) continue;
            // The residual's column is this step's own (rel_slot is the step index).
            if (p.lhs.up != 0 || p.lhs.rel_slot >= chain.steps.size()) { g_why = "r8"; return std::nullopt; }
            auto col_access = catalog.InitTableAccess(chain.steps[p.lhs.rel_slot].rel_oid);
            if (!col_access.ok()) { g_why = "r9"; return std::nullopt; }
            const auto& cols = col_access.value()->schema.columns;
            if (p.lhs.col_pos >= cols.size() || cols[p.lhs.col_pos].type_val != catalog::kTypeValInt64) {
                { g_why = "r10"; return std::nullopt; }
            }
            const parser::AstValue& hv = bound.values[h].value;
            if (!ValueFits(p.rhs.literal, false) || !ValueFits(hv, false) ||
                p.rhs.literal.int_val != hv.int_val) {
                { g_why = "r11"; return std::nullopt; }
            }
            slots.push_back({s, static_cast<int>(r), static_cast<std::uint32_t>(h), false});
            covered[h] = true;
        }
    }
    for (const bool c : covered) {
        if (!c) { g_why = "r12"; return std::nullopt; }
    }
    return slots;
}

inline void Fill(const parser::BoundStatement& bound, catalog::Catalog& catalog, const Key& key,
                 const StepChain& chain, const Recorder& rec) {
    auto slots = SlotsOf(catalog, chain, bound);
    if (std::getenv("KDS_EU_DEBUG") != nullptr) {
        std::fprintf(stderr, "eu fill %s slots=%d why=%s steps=%zu offsets=%zu\n", bound.text.c_str(),
                     slots.has_value() ? static_cast<int>(slots->size()) : -1, g_why, chain.steps.size(),
                     bound.kept->hole_offsets().size());
        for (const Step& st : chain.steps) {
            std::fprintf(stderr, "  kind=%d key=%d keylit_off=%u res=%zu\n", static_cast<int>(st.kind),
                         st.key.has_value() ? static_cast<int>(st.key->kind) : -1,
                         st.key.has_value() ? st.key->literal.byte_offset : 0u, st.residual.size());
        }
        for (auto o : bound.kept->hole_offsets()) std::fprintf(stderr, "  hole_off=%u\n", o);
    }
    if (!slots.has_value()) {
        bound.kept->exec_cache.reset();
        return;
    }
    auto entry = std::make_shared<Entry>();
    entry->key = key;
    entry->chain = chain;
    entry->slots = std::move(*slots);
    entry->decls = rec.decls;
    bound.kept->exec_cache = std::move(entry);
}

// The chain for this execution, or nullopt (compile fresh). The borrow is
// declared before the word is read (EU-R2).
inline std::optional<StepChain> Serve(const parser::BoundStatement& bound, catalog::Catalog& catalog,
                                      Key key, PositionSink* declare) {
    auto entry = std::static_pointer_cast<Entry>(bound.kept->exec_cache);
    if (entry == nullptr) return std::nullopt;
    for (const parser::HoleValue& hv : bound.values) {
        (void)hv;
    }
    for (const Slot& slot : entry->slots) {
        if (!ValueFits(bound.values[slot.hole].value, slot.tuple_key)) return std::nullopt;
    }
    if (declare != nullptr) {
        for (const Recorder::Decl& d : entry->decls) declare->Position(d.rel, d.ns);
    }
    key.word = catalog.schema_word_now();
    if (!(key == entry->key)) {
        bound.kept->exec_cache.reset();
        return std::nullopt;
    }
    StepChain chain = entry->chain;
    for (const Slot& slot : entry->slots) {
        const parser::AstValue& hv = bound.values[slot.hole].value;
        Step& step = chain.steps[slot.step];
        parser::AstValue& target = slot.residual < 0 ? step.key->literal
                                                     : step.residual[slot.residual].rhs.literal;
        target.int_val = hv.int_val;
        target.raw_int_text = hv.raw_int_text;
    }
    return chain;
}

}  // namespace kds::exec::key_chain

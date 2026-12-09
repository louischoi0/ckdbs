#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "kds/base/latch.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/template_catalog.hpp"
#include "kds/parser/kept_parse.hpp"

// The instance's table of templated transactions (FQ-S2,
// `docs/spec/template.md` §6): each template's **definition** as its row's
// source parses - the name, the parameters, each statement with its holes -
// kept so a call reads no `sys.templates` page and parses no source.
//
// **A cache, never the authority** (FQ-R3): the row is. Emptying the table
// costs each template one scan and one parse at its next call and changes no
// result; a mount starts with it empty and fills nothing eagerly.
//
// **A stale definition is never served** (FQ-R4, `[quiet-wrong]`). An entry
// carries the instance's **template generation** as it stood **before** its
// row was read, and is served only to a call that reads the same generation
// (TMPL-AB-001-S1; `catalog/instance_words.hpp`). `CREATE TEMPLATE`, `DROP
// TEMPLATE` and `ALTER TEMPLATE ... REPLAN` move it once their row's writer
// has returned, whatever it answered and before their own answer or wait for
// the log (`CommandDispatcher::TemplateRowWritten`), so:
//
//   - an entry read before a drop's delete is stamped with a generation the
//     drop then moves, and is not served again;
//   - a call that read the generation before the move and was served is a
//     call that ran before the drop was answered;
//   - a fill that raced a create is stamped with the older generation and is
//     read again once the create has published.
//
// **Nothing but a `sys.templates` row's write moves the generation**: a
// definition is made from its row alone - source, stored plans, namespace -
// so a DDL on a relation, a tree's root growth or a catalog-writing
// transaction's ending, each of which moves the schema word, leaves every
// definition and its parses kept. The three template DDLs are the row's only
// writers: each refuses inside a transaction and runs under the plan DDL
// claim, and the row is placed and retired outside any transaction. The one
// catalog fact a definition's making reads - that no bound relation is gone
// (`CommandDispatcher::TemplateBodyOf`) - cannot change while the row
// stands: every DDL that would drop or rename a bound relation is refused
// while a template names it. **A DDL that removes a bound relation without
// that refusal must move the generation too.** Any template's DDL empties
// the table one entry at a time: coarser than a template's own row revision,
// and never wrong.
//
// **What is not kept**: a statement's borrows and its compiled form. A call
// still binds its arguments into each statement and runs it as the statement
// it is.
//
// **Latch protocol** (`docs/rules/rules.md` §3): a partition's latch guards
// its map and is held for one lookup, install or erase, across no I/O;
// nothing is taken under it. A definition is immutable once installed and
// handed out by shared pointer, so a call reads it with no latch held.

namespace kds::exec {

// **A `CHECK`'s predicate, parsed** (TMPL-AB-001-S1, `template.md` §6): the
// text the predicate is parsed from - the statement with the word `CHECK`
// blanked and each `$name` an identifier of its own - where each name stands
// in it, and the parse. A function of the definition's text alone, so it
// holds no catalog state and is every core's, immutable. **The typed tree is
// not kept**: a carried name's type is its column's as the statement that
// bound it described it at this call, which the definition's key does not
// cover, so the predicate is typed at each call from this parse.
struct KeptCheck {
    std::string text;
    // {the byte a name's identifier stands at in `text`, the name's index}.
    std::vector<std::pair<std::uint32_t, std::uint16_t>> names;
    std::shared_ptr<const parser::Expr> predicate;
};

struct KeptTemplate {
    // **A body statement's parse, kept** (FQ-S3; `parser/kept_parse.hpp`,
    // EA's): the statement's text with each `$name` a `?` hole
    // (`TemplateHoleMarks`), parsed once where the definition is read. A call
    // binds its arguments' values into the holes and its statement parses
    // nothing; `parse` is null where the statement keeps none - the query
    // grammar's forms, a hole the bind's walk does not reach - and it then
    // runs its bound text, as every statement did before. **It holds no
    // catalog state**: names are resolved at every compile, so no DDL on a
    // relation makes it stale (`kept_parse.hpp`), and the definition's own
    // generation guards the text it is a parse of.
    //
    // Shared by every core, so immutable: **the parse's `kept_chain` slot is
    // never touched for a template's statement** - it is one session's by
    // its contract (`exec/kept_chain.hpp`), and a call's point read keeps
    // its chain in a slot of its core's own (`CommandDispatcher::ReadFormFor`,
    // TMPL-AB-001-S4).
    struct Statement {
        std::string hole_text;  // what `parse` is a parse of; outlives it
        std::shared_ptr<const parser::KeptParse> parse;
        // A `CHECK`'s predicate (above), where the statement is one and its
        // predicate parses; a `CHECK` with none is parsed at each call.
        std::optional<KeptCheck> check;
    };

    std::string name;
    catalog::Oid namespace_oid = 0;
    TemplateDef def;
    // One per statement of `def`, or empty where none was asked for.
    std::vector<Statement> statements;
    // **Each parameter's declared type as an expression's typer names it**
    // (GB-S2): what a `CHECK` reads a parameter as. Filled where the
    // definition is read and its body holds a `CHECK`, else empty; an entry
    // that is not concrete is a type no `CHECK` reads (`bool`), refused by
    // name where one does. A function of the definition's text alone, so it
    // holds no catalog state.
    std::vector<SetType> parameter_types;
    // **Whether a call of this body lexes each argument once**, at its head,
    // every hole then taking a copy (`Session::TemplateCallRun::values`,
    // TMPL-AB-001-S1): where the body's kept parses hold at least
    // `kHolesAParameterToLexOnce` holes a parameter. Any other body lexes an
    // argument where each hole of it is bound, as before. A function of the
    // definition's text.
    bool lexes_arguments_once = false;
    // The instance's template generation, read before the row was.
    std::uint64_t generation = 0;

    std::size_t kept_parses() const noexcept {
        std::size_t n = 0;
        for (const Statement& statement : statements) n += statement.parse != nullptr ? 1 : 0;
        return n;
    }
};

// A statement's kept parse, from its text with every `$name` a hole
// (`hole_text`), or nullopt: it keeps one where the kept parse's rules do
// **and its holes are the template's, one for one and in order** - a body
// that writes a `?` of its own has more, keeps none and is refused by its
// text as before. The one test, for the table and for registration's GB-R4.
inline std::optional<parser::KeptParse> KeptParseOf(const TemplateStatement& statement,
                                                    const std::string& hole_text) {
    auto parse = parser::KeptParse::Of(hole_text);
    if (!parse.has_value() || parse->holes() != statement.holes.size()) return std::nullopt;
    return parse;
}

// **Holes a parameter from which one lex an argument is the cheaper**
// (TMPL-AB-001-S1). Measured on a spike at `55f069866`
// (`bench/v3.6.28/results-tmpl-ab-001-s1-head-split-v3.6.28-5-g55f069866.md`
// §3): a hole's lex of its argument about 0.046 us, an argument lexed once
// about 0.055 us and a hole's copy of it about 0.014 us, so one lex is ahead
// from 1.7 holes a parameter - a ten-line NewOrder holds 9.7 and a Payment
// 2.2, and one district's Delivery, at 1.3, is left as it was.
inline constexpr std::size_t kHolesAParameterToLexOnce = 2;

// Fills `kept->statements` and `kept->lexes_arguments_once` from `kept->def`.
inline void KeepStatementParses(KeptTemplate* kept) {
    const std::vector<TemplateArgument> marks = TemplateHoleMarks(kept->def.names());
    kept->statements.clear();
    kept->statements.resize(kept->def.statements.size());
    const std::size_t parameters = kept->def.parameters.size();
    std::size_t holes = 0;  // of a parameter, in a statement that keeps a parse
    for (std::size_t i = 0; i < kept->def.statements.size(); ++i) {
        const TemplateStatement& statement = kept->def.statements[i];
        KeptTemplate::Statement& out = kept->statements[i];
        // A `CHECK` is no statement of the native grammar: its predicate is
        // parsed by the dispatcher where it reads the definition
        // (`KeptCheck`, `FillKeptTemplate`) and typed and evaluated at the
        // call (`RunTemplateCheck`).
        if (statement.kind == TemplateStatementKind::kCheck) continue;
        out.hole_text = BindTemplateStatement(statement, marks);
        auto parse = KeptParseOf(statement, out.hole_text);
        if (!parse.has_value()) continue;
        out.parse = std::make_shared<const parser::KeptParse>(std::move(*parse));
        for (const TemplateStatement::Hole& hole : statement.holes) {
            holes += hole.parameter < parameters ? 1 : 0;
        }
    }
    kept->lexes_arguments_once =
        parameters != 0 && holes >= kHolesAParameterToLexOnce * parameters;
}

class TemplateTable {
public:
    static constexpr std::size_t kPartitions = 16;
    // 1,024 definitions for the instance; a template past its partition's
    // share is read from its row at each call (FQ-Q7).
    static constexpr std::size_t kMaxKeptPerPartition = 64;

    // The definition named `name` (case-insensitively) kept under
    // `generation`, or null. An entry kept under another is dropped.
    std::shared_ptr<const KeptTemplate> Find(std::string_view name, std::uint64_t generation) {
        const std::string key = Folded(name);
        Partition& partition = PartitionOf(key);
        const LatchGuard hold(&partition.latch);
        const auto it = partition.by_name.find(key);
        if (it == partition.by_name.end()) return nullptr;
        if (it->second->generation != generation) {
            partition.by_name.erase(it);
            return nullptr;
        }
        hits_.fetch_add(1, std::memory_order_relaxed);
        return it->second;
    }

    // What `Find` would serve for `name` under `generation`, or null: the
    // view's question, which counts no hit and drops nothing.
    std::shared_ptr<const KeptTemplate> Held(std::string_view name, std::uint64_t generation) {
        const std::string key = Folded(name);
        Partition& partition = PartitionOf(key);
        const LatchGuard hold(&partition.latch);
        const auto it = partition.by_name.find(key);
        if (it == partition.by_name.end() || it->second->generation != generation) return nullptr;
        return it->second;
    }
    bool Holds(std::string_view name, std::uint64_t generation) {
        return Held(name, generation) != nullptr;
    }

    // Keeps `kept`, over any entry of its name. A full partition first
    // drops what it holds under another generation - entries no call can be
    // served again, which would otherwise hold their places until their own
    // names were asked for - and `kept` is not kept where it is still full.
    void Keep(std::shared_ptr<const KeptTemplate> kept) {
        const std::string key = Folded(kept->name);
        Partition& partition = PartitionOf(key);
        const LatchGuard hold(&partition.latch);
        if (partition.by_name.size() >= kMaxKeptPerPartition &&
            partition.by_name.find(key) == partition.by_name.end()) {
            std::erase_if(partition.by_name, [&](const auto& entry) {
                return entry.second->generation != kept->generation;
            });
            if (partition.by_name.size() >= kMaxKeptPerPartition) return;
        }
        partition.by_name[key] = std::move(kept);
        fills_.fetch_add(1, std::memory_order_relaxed);
    }

    // Drops every definition: the template DDL's own, for a catalog with no
    // instance generation to move (a fixture). It reaches this table only: two
    // dispatchers over one word-less catalog, each with a table of its own,
    // are not told of each other's template DDL - a configuration no
    // instance has, since an instance's cores share its words and this
    // table.
    void Clear() {
        for (Partition& partition : partitions_) {
            const LatchGuard hold(&partition.latch);
            partition.by_name.clear();
        }
    }

    // Calls served from the table, and definitions installed.
    std::uint64_t hits() const noexcept { return hits_.load(std::memory_order_relaxed); }
    std::uint64_t fills() const noexcept { return fills_.load(std::memory_order_relaxed); }

private:
    struct Partition {
        Latch latch{LatchKind::kPlanTable};
        std::unordered_map<std::string, std::shared_ptr<const KeptTemplate>> by_name;
    };

    static std::string Folded(std::string_view name) {
        std::string out(name);
        for (char& c : out) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return out;
    }
    Partition& PartitionOf(const std::string& key) noexcept {
        return partitions_[std::hash<std::string>{}(key) % kPartitions];
    }

    std::array<Partition, kPartitions> partitions_;
    std::atomic<std::uint64_t> hits_{0};
    std::atomic<std::uint64_t> fills_{0};
};

}  // namespace kds::exec

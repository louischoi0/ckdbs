#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "kds/catalog/schema.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/kept_parse.hpp"

// **A template's write, its expressions typed once and rebound** (the write's
// counterpart of `kept_chain.hpp`).
//
// A body's write keeps its typed `RETURNING` list, a body's `UPDATE` its
// compiled SET list and WHERE, and an `INSERT` its value expressions' typed
// trees. A later call gives the literals its values and runs the typer's
// coercion of each again, instead of typing every node. An `UPDATE` keeps its
// filled copy of the statement too, and fills it again, and the plan its own
// `PLAN (...)` clause resolved to; an `INSERT` its rows.
//
// **Why the kept tree answers what typing would** `[quiet-wrong]`:
//
// - **The schema is the same one.** The trees are served only to a run whose
//   `TableAccess` is the very fill they were typed against
//   (`TableAccess::fill`). What drops a kept chain - the schema word moving,
//   this core's catalog version moving - drops this core's cached entry, and
//   the next one is another fill: an `ALTER`, a `DROP` and `CREATE`, a
//   rollback of either, another relation of the name. The fill is asked in
//   place of the two counters because a statement types against the entry it
//   holds, not against the word as it reads it. The statement is the kept
//   parse's, which a template's DDL replaces whole.
// - **A value is argument, never shape.** What the typer decides from is a
//   literal's kind, never its value: a run whose holes are of other kinds is
//   typed whole. Where a value does enter a type, nothing is kept
//   (`CollectHoleLeaves`).
// - **Every refusal is typing's own.** A value its type refuses is served
//   nothing: the run types its statement whole and meets the refusal, or the
//   first of several, where it always did. An evaluation's refusal comes
//   from the evaluator either way.
// - The statement copy (`Update`) is the parser's alone: it reads no schema,
//   and each run writes every hole of it outside the SET expressions, which
//   are read through `expr_holes` (`BoundStatement::FillUpdate`). An
//   `INSERT`'s rows are the same: each run writes every hole of them and
//   every value an expression gives, and nothing after that edits them.
// - The plan is the clause's, whose items hold no value, resolved against the
//   same fill: what it names - an index, a column - is that fill's. A clause
//   that is refused keeps nothing, so the refusal is met again.
// - A WHERE is kept only as a list of comparisons with literals
//   (`KeepWhere`): it names no other relation, so it is a function of the
//   fill and its literals, and each hole's literal is an integer an `int64`
//   column takes as it stands, which no compile changes. A value of another
//   kind, or one that wrapped in the lexer, is compiled whole. The rows it
//   finds are looked for with the run's own statement either way.
// - A `RETURNING` list holds no hole, so what is kept of it is the schema's
//   alone, under the fill it was typed against. A refused one keeps nothing.
// - A foreign key's constant is folded from the rebound tree at every run,
//   and `NOW()` is the evaluation's, from its statement's context.
//
// **Ownership**: a slot is one core's (`KeptParse::core_slots`), read and
// written by that core's thread alone, with no latch and no atomic. A
// `KeptWrite` holds it for one run of the statement, which does not leave its
// thread; while it is held, another run of the same statement on that core
// finds it taken and types its own. Two sessions' calls share a slot one
// after the other, and every run gives every hole its value before a tree is
// read.

namespace kds::exec {

struct AdminPlan;

class KeptWrite {
public:
    // What an `UPDATE` decodes a row into and evaluates its SET list into.
    // **Only the room is reused**: a run sizes both, sets a constant
    // assignment's value before its first row, and gives every other slot
    // its row's value, or `kUndecoded`, before anything reads it.
    struct RowRoom {
        std::vector<parser::AstValue> row;
        std::vector<parser::AstValue> values;
    };
    // The slot's, or null where this holds none.
    RowRoom* Room() noexcept;

    // The slot of `core` on `bound`'s parse, held until this ends; none where
    // the parse has no slots, or `bound` runs a filled copy (`folded`).
    KeptWrite(const parser::BoundStatement& bound, std::uint32_t core);
    ~KeptWrite();
    KeptWrite(const KeptWrite&) = delete;
    KeptWrite& operator=(const KeptWrite&) = delete;

    // This run's `UPDATE`, filled in the slot's own copy, or null: the run
    // takes a copy of its own.
    const parser::UpdateStmt* Update();

    // `CompileAssignments`' answer for `assignments` over `access` with this
    // run's values, or null: compile them. `key_at` is set as it sets it.
    const std::vector<CompiledAssignment>* Assignments(
        const catalog::TableAccess& access, const std::vector<parser::Assignment>& assignments,
        std::optional<std::uint32_t>* key_at);
    // Keeps what `CompileAssignments` answered, where it may be, and says
    // where it stands for this run: the slot, or `compiled` left as it is.
    const std::vector<CompiledAssignment>* Keep(const catalog::TableAccess& access,
                                                const std::vector<parser::Assignment>& assignments,
                                                std::vector<CompiledAssignment>& compiled,
                                                std::optional<std::uint32_t> key_at);

    // What the statement's own `PLAN (...)` resolved to on an earlier run over
    // these trees' columns, or null: resolve it. Asked after `Assignments`.
    std::shared_ptr<const AdminPlan> Plan() const;
    // Keeps it beside the trees this run was served or kept, if any.
    void KeepPlan(std::shared_ptr<const AdminPlan> plan);

    // This run's rows of an `INSERT`, filled in the slot's own copy, or null:
    // the run copies them, and `KeepInsert` moves that copy into the slot,
    // each `?` of `written`'s rows filled. It answers where the rows stand for
    // this run: the slot, or `rows` left as it is. A value written as an
    // expression holds what an earlier run evaluated until this one does.
    parser::InsertStmt* Insert();
    parser::InsertStmt* KeepInsert(const parser::InsertStmt& written,
                                   std::optional<parser::InsertStmt>& rows);

    // The same for an `INSERT`: one tree for each of its value expressions.
    using Trees = std::vector<std::unique_ptr<TypedSetExpr>>;
    const Trees* Values(const catalog::TableAccess& access);
    void Keep(const catalog::TableAccess& access,
              const std::vector<parser::InsertStmt::ValueExpr>& exprs, Trees trees);

    // The `UPDATE`'s compiled WHERE with this run's values in place, or null:
    // the run compiles it whole and hands it to `KeepWhere`.
    const Step* Where(const catalog::TableAccess& access);
    // Moves `compiled` into the slot where it is comparisons with literals
    // alone and every hole is an integer compared with an `int64` column;
    // the run reads what this answers, the slot's or `compiled` itself.
    const Step* KeepWhere(const catalog::TableAccess& access, Step& compiled);

    // What the dispatcher keeps to answer the statement's `RETURNING` over
    // `access`, which it alone reads, or null. A `RETURNING` holds no hole
    // (`parser/kept_parse.hpp`), so what is kept is of the schema alone.
    parser::KeptExtension* Returning(const catalog::TableAccess& access) const;
    // Keeps it, where there is a slot to keep it in; `kept` is left as it is
    // otherwise.
    parser::KeptExtension* KeepReturning(const catalog::TableAccess& access,
                                         std::unique_ptr<parser::KeptExtension>& kept);

    // Whether this run's trees were the slot's.
    bool served() const noexcept { return served_; }

private:
    struct Slot;
    // Whether the slot's trees are of `access` and take this run's values.
    bool Rebound(const catalog::TableAccess& access);

    const parser::BoundStatement& bound_;
    Slot* slot_ = nullptr;
    bool served_ = false;
};

}  // namespace kds::exec

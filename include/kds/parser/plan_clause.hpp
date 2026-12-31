#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kds/base/status.hpp"

// **The plan's items, one production for both surfaces** (FO-R4,
// instructions/v3.6.0/workorder-fo-plan-clause-templated-transaction.md §3.2):
// a statement's own `PLAN [STRICT] ( <items> )` clause (FO-S1) and a stored
// plan's variant body (`CREATE PLAN ... VARIANT <name> WHEN | ELSE <items>`,
// `exec/plan_ddl.cpp`) are read by `ParsePlanItems` and nothing else.
//
//   plan_items  := plan_item { plan_item }      -- each kind at most once
//   plan_item   := ORDER '(' binding { ',' binding } [ ',' '*' ] ')'
//                | ACCESS binding [NOT] arm { ',' binding [NOT] arm }
//                | BUILD binding (ON | OFF) { ',' binding (ON | OFF) }
//                | TRAIL (ON | OFF)
//   arm         := TUPLE_KEY ['(' (POINT | SET | RANGE) ')']
//                | INDEX [name] ['(' (PROBE | RANGE | ORDERED | SKIP) ')'] [CAP integer]
//                | CABIN ['(' column ')'] | SCAN
//   binding     := name { '.' name }            -- a view's path (DP-Q7)
//
// The words are matched as identifiers by text; nothing is reserved. **The
// one value a clause holds is `CAP`'s integer, the plan's own and no argument
// of the statement's** (FO-R7 as PLAN-AG-001-Q4 amends it): the lexer counts
// it for none (`Lexer::ReadToken`), so a clause moves no argument position
// and no `arg_hash`, and `plan_id` alone folds it. No `?` and no `$name` is
// part of the production. What an item *means* - a pin
// restricts the ladder and never forces it (CX-R2, FO-R2) - is
// `exec/admin_plans.hpp`'s `ArmPin`; this header is the syntax alone.

namespace kds::parser {

class Lexer;

// The arm classes a pin names, with `exec::ArmPin::Arm`'s values (a
// `static_assert` in `admin_plans.hpp` holds the two together).
enum class PlanArm : std::uint8_t { kLadder, kTupleKey, kIndex, kCabin, kScan };
enum class PlanBuild : std::uint8_t { kLadder, kOn, kOff };
// Level 2's forms (FO-S2, §3.2): which arm of its class a pin is met by;
// `kAny`, every arm of the class. `exec::ArmPin::Form`'s values.
enum class PlanForm : std::uint8_t { kAny, kPoint, kSet, kRange, kProbe, kIndexRange, kOrdered, kSkip };
// `TRAIL ON | OFF` (FO-S2); `kDefault` where the clause wrote none.
enum class PlanTrail : std::uint8_t { kDefault, kOn, kOff };

// A pin's word - `TUPLE_KEY`, `INDEX`, `CABIN`, `SCAN` - the one spelling the
// grammar reads, a `sys.plans` row stores and `ANALYZE` prints; and the arm a
// word names, case-insensitively, or nullopt.
std::string_view PlanArmName(PlanArm arm) noexcept;
std::optional<PlanArm> PlanArmFromName(std::string_view word) noexcept;
// A form's word, `POINT` ... `SKIP`, as the grammar reads it after its
// arm (empty for `kAny`).
std::string_view PlanFormName(PlanForm form) noexcept;

struct PlanItems {
    // `ORDER (...)`: the bindings in executed order; `order_at` its `(`.
    bool has_order = false;
    std::uint32_t order_at = 0;
    std::vector<std::string> order;
    // `ORDER (a, b, *)`: `order` is a leading prefix, the rest the other
    // sources' (FO-S2).
    bool order_rest = false;
    PlanTrail trail = PlanTrail::kDefault;
    std::uint32_t trail_at = 0;
    struct Access {
        std::string binding;
        std::uint32_t binding_at = 0;
        PlanArm arm = PlanArm::kLadder;
        bool forbid = false;
        // A pinned index's name or a pinned Cabin's column; empty for none.
        std::string name;
        std::uint32_t name_at = 0;
        PlanForm form = PlanForm::kAny;
        std::uint32_t form_at = 0;
        // `CAP n` on a pinned index, 1 or more; 0 where none is written.
        std::uint32_t cap = 0;
        std::uint32_t cap_at = 0;
    };
    std::vector<Access> access;
    struct Build {
        std::string binding;
        std::uint32_t binding_at = 0;
        PlanBuild build = PlanBuild::kLadder;
    };
    std::vector<Build> builds;

    bool empty() const noexcept {
        return !has_order && access.empty() && builds.empty() && trail == PlanTrail::kDefault;
    }
};

// A statement's own clause (FO-S1): `PLAN [STRICT] ( <items> )`.
struct PlanClause {
    std::uint32_t byte_offset = 0;  // the `PLAN` word
    // `STRICT` (FO-Q2): a clause this execution's values leave nothing for
    // is refused `PlanUnmet` rather than declined.
    bool strict = false;
    PlanItems items;
};

// Reads items from the lexer's next token until one that begins no item,
// which is left unread. At least one item; an item kind written twice is
// refused `InvalidArgument` at its word's byte, as is everything the
// production does not read.
Status ParsePlanItems(Lexer& lexer, PlanItems& out);

// `InvalidArgument` where `sql` writes a `?` as `CAP`'s bound, in a statement's
// clause or a `CREATE PLAN`'s. For a session that pastes bound values into the
// text: past the paste the parser reads an integer and cannot tell.
Status CheckNoBoundCap(std::string_view sql);

// `PLAN [STRICT] (`: whether the lexer's next token opens a clause. `PLAN`
// opens one only before `(` or `STRICT`, so a relation aliased or a column
// named `plan` keeps its meaning (FO-Q1).
bool AtPlanClause(Lexer& lexer);

// `PLAN [STRICT] ( <items> )`, the lexer standing on `PLAN`.
StatusOr<PlanClause> ParsePlanClause(Lexer& lexer);

}  // namespace kds::parser

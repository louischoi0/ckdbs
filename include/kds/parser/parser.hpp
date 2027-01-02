#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "kds/base/status.hpp"
#include "kds/parser/ast.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/parser/lexer.hpp"

// Recursive-descent parser for the KDS SQL subset; ast.hpp documents the
// grammar. Every Parse*() method follows one contract: return or propagate
// a non-ok Status on the first syntax error and stop. There is no error
// recovery and no backtracking - once a production fails, the parse fails.
//
// rules.md #1: `throw` is forbidden, so every fallible step here returns
// Status/StatusOr rather than throwing - this is pure, syscall-free
// engine logic (no clock reads, no I/O), so unlike main.cpp/tcp_server.cpp
// there is nothing here that needs an injectable platform interface.

namespace kds::parser {

struct HoleValue;  // kept_parse.hpp

class Parser {
public:
    explicit Parser(std::string_view sql) noexcept : sql_(sql), lexer_(sql) {}

    // A template's registration parse (TMPL-AA-001-S3): a compared value's
    // fold that overflows or divides by zero over the registration's
    // placeholders stands in as `1` at its operator's byte, the statement
    // left to the call, which folds its own values.
    void DeferArithmeticRefusals() noexcept { defer_arith_refusals_ = true; }

    // Parses exactly one statement from the input given at construction.
    // Fails with InvalidArgument (message describes the syntax error) if
    // the input is empty, uses an unsupported keyword, or is otherwise
    // malformed - including trailing garbage after an otherwise-valid
    // statement: only EOF may follow one.
    StatusOr<Statement> Parse();

    // The statement's fingerprint, computed **during** the parse rather than
    // by a second pass over the text (lexer.hpp).
    //
    // **Valid exactly when the lexer reached end of input**, which a
    // successful `Parse()` always does - it checks that only EOF follows a
    // complete statement - and a failed one sometimes does, when it failed
    // *because* the input ran out. Both of those are honest: the accumulator
    // saw the whole token stream, so its hash is the whole statement's.
    //
    // A parse that stopped in the middle - trailing garbage, an unexpected
    // token with more text behind it - saw a prefix, and a hash of a prefix
    // is not a prefix of a hash. That answers nullopt rather than something
    // plausible. A caller that needs a fingerprint for text like that wants
    // `FingerprintOf()`, which lexes it independently to the end.
    //
    // nullopt is also the ordinary answer for a statement that simply has
    // no pattern - `CREATE TABLE`, `SHOW`, anything whose leading word is
    // not SELECT/INSERT/UPDATE/DELETE - which is not an error and never was.
    std::optional<Fingerprint> fingerprint() const noexcept { return lexer_.fingerprint(); }

    // The statement's arguments, collected by the parse's own lexer (EM's
    // C3, `Lexer::CollectArguments`): asked before `Parse()`, and after a
    // successful one equal to `ArgumentsOf` of the text. nullptr unasked.
    void CollectArguments() noexcept { lexer_.CollectArguments(); }
    const std::vector<StatementArgument>* arguments() const noexcept {
        return lexer_.collects_arguments() ? &lexer_.arguments() : nullptr;
    }

    // Whether the parse met a locking clause (`ParseLockClause` consumed a
    // `FOR`), accepted or refused. A statement that reached one is answered
    // by the grammar that read it up to there, never by a fallback to the
    // other grammar's refusal (DC-R2): the dispatcher reads this.
    bool met_lock_clause() const noexcept { return met_lock_clause_; }

    // **A `?` read as a typed hole** (EA-S1, `kept_parse.hpp`): asked before
    // `Parse()`, every `?` a value production reads becomes a `kParam`
    // value carrying the marker's byte and, in `int_val`, its 0-based
    // ordinal among the holes read. Unasked, a `?` is refused where a value
    // is read, as it always was. Only `KeepParse` asks.
    void AdmitHoles() noexcept { admit_holes_ = true; }
    std::uint32_t holes_read() const noexcept { return holes_read_; }
    // What the production that read each hole takes, by ordinal: any value, a
    // `LIMIT`'s or an `OFFSET`'s count, a `LIKE`'s pattern.
    enum class HoleTakes : std::uint8_t { kAny, kCount, kPattern };
    const std::vector<HoleTakes>& hole_takes() const noexcept { return hole_takes_; }

    // **A constant null test read and folded** (PLAN-AB-001): asked before
    // `Parse()`, each block's `WHERE` - a SELECT's, a subquery's, an
    // UPDATE's, a DELETE's - admits `<literal> IS [NOT] NULL` as a condition
    // and is handed on without it, what it decided in `where_dropped`.
    // Unasked the form is refused at its `IS`: a caller asks only where every
    // reader of its statement takes a `kFalse` conjunct and the dropped list.
    void AdmitConstantNullTests() noexcept { admit_null_tests_ = true; }
    // Each test read, in text order: the byte of its literal and its truth.
    // Where there is one, the statement is not the text's whole.
    struct NullTest {
        std::uint32_t byte = 0;
        bool truth = false;
    };
    const std::vector<NullTest>& null_tests() const noexcept { return null_tests_; }

    // **The query grammar** (BU-S4, `workorder-bu-basic-query-surface.md`
    // BU-Q8, BU-Q9): one SELECT, or set operations over several, with value
    // expressions wherever a value stands, `DISTINCT`, every join kind,
    // derived tables, `GROUP BY`/`HAVING` over expressions and `ORDER BY` an
    // expression, alias or ordinal. What the native grammar refuses and this
    // one reads runs on the query layer (`exec/query_layer.hpp`); the native
    // `Parse()` is always tried first and is unchanged by this entry.
    StatusOr<Query> ParseQuery();

    // A WHERE clause's body alone, to the end of the text, as the native
    // grammar reads it: the query layer asks this of one top-level term so a
    // relation's walk can carry it (BU-Q8). The text is the statement's,
    // blanked outside the term, so every byte reported is the statement's.
    // Under `AdmitConstantNullTests` it is folded, and what the fold dropped is
    // not handed on: the caller has checked the whole term.
    StatusOr<std::vector<Condition>> ParseConditions();

    // `CREATE VIEW ...` or `DROP VIEW ...`, the whole statement (`ViewStmt`).
    StatusOr<ViewStmt> ParseView();

    // `WARM <relation> WHERE ...`, the whole statement (`WarmStmt`).
    StatusOr<WarmStmt> ParseWarm();

    // One value expression to the end of the text, by a SET value's grammar
    // (BJ-S2's levels): a templated transaction's `CHECK` predicate (GB-S2,
    // `docs/spec/template.md` §4a). The text is the caller's, so every byte
    // reported is a byte of it.
    StatusOr<std::shared_ptr<const Expr>> ParseExpression();

private:
    // A WHERE's tree as its conjunct list, its negations pushed to the leaves
    // (PLAN-AC-001) and folded where a constant null test was read since
    // `tests_before` of them were.
    StatusOr<std::vector<Condition>> FoldedConjuncts(BoolExpr&& tree, std::size_t tests_before,
                                                     std::vector<Condition>& dropped) const;
    StatusOr<CreateTableStmt> ParseCreateTable();
    StatusOr<ColumnDef> ParseColumnDef();
    // The column definition after its name, which the caller has read.
    StatusOr<ColumnDef> ParseColumnDefNamed(std::string name, std::uint32_t name_byte_offset);
    // A column's type with its arguments, into `col`, whose name is set.
    Status ParseColumnType(ColumnDef& col);
    StatusOr<InsertStmt> ParseInsert();
    StatusOr<UpdateStmt> ParseUpdate();
    StatusOr<DeleteStmt> ParseDelete();
    // `head_byte`: the `PURGE` token's, where an unknown statement is refused.
    StatusOr<PurgeStmt> ParsePurge(std::uint32_t head_byte);
    // `native`, or `NotImplemented` around it when it refused the WHERE of
    // an UPDATE or DELETE the query grammar reads (parser-v2.md I10).
    Status DeclineDmlWhereExpression(Status native) const;

    // `{CREATE | DROP} CABIN ON <table>(<column>)`, with the leading two
    // words already consumed. One production for both, since they differ
    // only in `drop` - see CabinStmt (ast.hpp).
    StatusOr<CabinStmt> ParseCabin(bool drop);
    StatusOr<IndexStmt> ParseIndex(bool drop);

    // `{CREATE | DROP} NAMESPACE <name>` (AF-T3, AF-6's shape (a);
    // `docs/spec/namespace.md` NS7), with the leading two words already
    // consumed. One production for both, for ParseCabin's reason.
    StatusOr<NamespaceStmt> ParseNamespace(bool drop);

    // `ALTER TABLE <t> RENAME TO <new> | RENAME COLUMN <old> TO <new>`
    // (docs/spec/alter.md AL7), with `ALTER` already consumed. Every other
    // form under ALTER is refused here, by name and position (AL1).
    StatusOr<AlterStmt> ParseAlter();

    // `{CREATE | DROP} ASSERTION ...` (docs/spec/assertion.md §3), with the
    // leading two words already consumed. One production for both, for
    // ParseCabin's reason - see AssertionStmt (ast.hpp).
    StatusOr<AssertionStmt> ParseAssertion(bool drop);
    // `CREATE`/`DROP TRANSITION` (BV-S2): TransitionStmt in ast.hpp.
    StatusOr<TransitionStmt> ParseTransition(bool drop);
    // One `(<state>, ...)` list of a Transition clause; `what` names the
    // clause in a refusal.
    Status ParseTransitionStates(std::vector<AstValue>& out, std::string_view what);

    // A parenthesised comma-separated column list, as both halves of a
    // CREATE INDEX declaration and an assertion's GROUP BY list are. `what`
    // names the list in every error.
    //
    // `cap == 0` means **no cap**, which is what an assertion's GROUP BY list
    // takes: `assertion.md` §3 declares no ceiling on it, and inventing
    // one here would settle a number nothing has measured. An index's lists
    // pass their own `[PROPOSED]` caps, which are refusals and never
    // truncations (docs/spec/index.md §13).
    Status ParseDeclaredColumnList(std::vector<IndexColumnRef>& out, const char* what,
                                   std::size_t cap);

    // `depth` is how many query blocks enclose this one: 0 at the top
    // level, +1 per predicate-position subquery. Carried as a parameter
    // rather than as parser state because it must unwind exactly with the
    // recursion, and a member would have to be restored by hand on every
    // error path (V07).
    StatusOr<SelectStmt> ParseSelect(std::uint32_t depth);

    // `( SELECT ... )` in predicate position. Consumes both parens and
    // enforces kMaxSubqueryDepth.
    StatusOr<std::shared_ptr<SelectStmt>> ParseSubquery(std::uint32_t depth);
    // The rest of a subquery whose `(` is already consumed and whose `SELECT` is
    // next, parsed as a block at `select_depth`. `close_at`, when given, gets the
    // byte of the `)` that ended it.
    StatusOr<std::shared_ptr<SelectStmt>> ParseSubqueryAfterOpen(std::uint32_t select_depth,
                                                                 std::uint32_t* close_at = nullptr);

    // FROM-list productions (V05). ParseRelationRef takes `<name> [AS
    // <alias>]`; ParseJoins takes zero or more `JOIN <rel> ON <q> = <q>`
    // and appends them in written order.
    StatusOr<RelationRef> ParseRelationRef();
    Status ParseJoins(SelectStmt& stmt);

    // `<name>` or `<ns>.<name>` - the one production every relation name in
    // the grammar goes through since AF-T3 (ast.hpp's namespace-qualifier
    // rule). `schema` is left empty when the name was written unqualified.
    //
    // `offset`, when given, receives the byte of what was written **first**
    // - the qualifier if there is one - so a refusal about a namespace
    // points at the namespace rather than at the name after the dot.
    //
    // Which namespaces exist is the catalog's question and not this
    // production's, exactly as `RelationRef::schema` has always said: an
    // unknown one fails at resolution, where the message can name what does
    // exist.
    Status ParseQualifiedName(std::string& schema, std::string& name,
                              std::uint32_t* offset = nullptr);
    Status CheckDistinctBindings(const SelectStmt& stmt) const;

    // `x` or `a.x`. ParseQualifiedColumn is the ON-clause form: the same
    // production, refusing the unqualified spelling.
    StatusOr<ColumnName> ParseColumnName();
    StatusOr<ColumnName> ParseQualifiedColumn();

    // `*`, or a comma-separated list of items. Sets `star` for `*` and
    // otherwise appends one `SelectItem` per entry, aggregated or not
    // (V06, AG01).
    //
    // **Items land in a caller-owned vector, not in the statement.** Where
    // they finally go depends on whether a GROUP BY follows and whether any
    // item is an aggregate - neither of which is known here - so the parse
    // stages them and `ParseSelect` decides between `projection` and
    // `agg_items` once both are in hand.
    // `outermost` is a statement's own block, where an item may be a distance
    // to a constant and, in a text that holds a distance, carry an alias.
    Status ParseSelectList(std::vector<SelectItem>& items, bool& star, bool outermost);

    // One entry of a select list: a column, or `<agg>( [DISTINCT] col | * )`,
    // or where `distances` a distance to a constant.
    StatusOr<SelectItem> ParseSelectItem(bool distances = false);
    // Whether the text from here on calls a distance by name.
    bool DistanceAhead() const;
    // The text from `begin` to the next token, as an unaliased output column
    // is headed.
    std::string WrittenFrom(std::uint32_t begin);

    // `GROUP BY <col> [, ...]`, with the two words already consumed.
    Status ParseGroupBy(SelectStmt& stmt);

    // `HAVING <agg> <op> <val> [AND ...]`, with the word already consumed
    // (docs/inflight/in-progress/workplan-having.md HV-1). Shape only: that the left side is an
    // aggregate the fold can answer, and that the right side is a literal,
    // are this production's; whether the aggregate typechecks and whether a
    // plain column is a grouping key are the compiler's.
    Status ParseHaving(SelectStmt& stmt);

    // The pagination tail of a query block: `[ORDER BY <key> [ASC]]
    // [LIMIT <n>] [OFFSET <m>]` (spec I11, workplan V09, amended by
    // docs/inflight/in-progress/workplan-having.md HV4). Every refusal lives here with the
    // production - subquery position, an ordinal, an expression, an
    // aggregate key on a statement with no fold to answer it, `LIMIT` over
    // a fold - so there is one answer to what the tail admits.
    Status ParsePaginationTail(SelectStmt& stmt, bool aggregated, std::uint32_t depth);

    // The locking clause at a query's end (DC, docs/spec/parser-v2.md I11a):
    // `FOR UPDATE`, absent-is-ok. `FOR` and every word after it are ordinary
    // identifiers matched by text at clause position, as the tail's are. One
    // production for both grammars, so a spelling is refused the same way
    // wherever it is written: `FOR SHARE`, `FOR KEY SHARE`, `FOR NO KEY
    // UPDATE`, `OF`, `NOWAIT` and `SKIP LOCKED` by name at their own byte.
    // `into` null says this position admits no locking clause, and
    // `declined_here` names the position in that refusal, which carries the
    // byte of `FOR`.
    Status ParseLockClause(std::optional<SelectStmt::LockClause>* into,
                           std::string_view declined_here);

    // One count clause of the tail - `LIMIT <n>` or `OFFSET <m>` -
    // absent-is-ok, refused over aggregated output and inside a subquery
    // with the clause's own byte. One production for both, since they
    // differ only in the word and where the count lands.
    Status ParseCountClause(std::string_view word, bool aggregated, std::uint32_t depth,
                            std::optional<std::uint64_t>& out, std::optional<CountHole>& hole);

    // The count in a LIMIT or OFFSET clause: a non-negative integer
    // literal, decoded from its digits so a value past int64 refuses
    // rather than wraps (token.hpp's digits() note). `clause` names the
    // clause in every error.
    // With `hole`, a `?` is admitted under `AdmitHoles`: `*hole` is set and the
    // count answered is 0, which the caller leaves unset.
    StatusOr<std::uint64_t> ParsePaginationCount(std::string_view clause,
                                                 std::optional<CountHole>* hole = nullptr);

    StatusOr<AstValue> ParseValue();
    StatusOr<CompareOp> ParseCompareOp();
    // One condition as a leaf - or, for a value list or a negated form
    // (BU-S2), the subtree it means.
    StatusOr<BoolExpr> ParseOneCondition(std::uint32_t depth);

    // AP-S4's call, its head already read as `head`: `(`, column
    // arguments and a distance's one constant, `)`. Whether `head` names a
    // function at all is the compiler's to answer (exec/functions.hpp).
    StatusOr<FunctionCall> ParseFunctionCall(ColumnName head);
    // Whether a name just read, with `(` next, is a call this grammar
    // admits in a predicate: unqualified, and not an aggregate's name -
    // which keeps the refusal it has always had there.
    bool StartsFunctionCall(const ColumnName& head);
    // The time arithmetic a comparison's right side opens with `NOW` or
    // `CAST`, its head read and its `(` next (`Condition::rhs_expr()`).
    StatusOr<std::shared_ptr<const Expr>> ParseTimeExpression(const Token& head);
    // The rest of a comparison whose left side is a call. `depth` is its
    // block's, as for every condition.
    StatusOr<Condition> ParseFunctionComparison(Condition cond, std::uint32_t depth);
    // `IS [NOT] NULL`, if it is next: true and `op` set, false if not.
    StatusOr<bool> ParseIsNull(CompareOp& op);
    // A comparison's right side, after its operator: a column, a call (which
    // makes the condition a kCompareFunction), or a value.
    Status ParseComparisonRhs(Condition& cond, std::uint32_t depth);
    // **A compared value, perhaps written as integer arithmetic**
    // (TMPL-AA-001-S3, `parser-v2.md` I10a): a value, then any of `+ - * /
    // %` and its operand, with parentheses and a unary minus inside it.
    // Folded at once where every leaf is a literal; where a leaf is a `?`
    // hole, the tree is left in `*expr` for the kept parse's bind to fold
    // and the value answered is a placeholder no reader is handed.
    StatusOr<AstValue> ParseBoundValue(std::shared_ptr<const Expr>* expr);
    StatusOr<std::shared_ptr<const Expr>> ParseArithSum(std::shared_ptr<const Expr> first);
    StatusOr<std::shared_ptr<const Expr>> ParseArithProduct(std::shared_ptr<const Expr> first);
    StatusOr<std::shared_ptr<const Expr>> ParseArithOperand();
    // `dropped` takes the conditions a constant null test decided.
    StatusOr<std::vector<Condition>> ParseOptionalWhere(std::uint32_t depth,
                                                        std::vector<Condition>& dropped);

    // A WHERE's boolean structure (BU-S1): `OR` binds loosest, then `AND`
    // (one chain production, `is_or` saying which), then `NOT`; a
    // parenthesized group or one condition is the primary.
    StatusOr<BoolExpr> ParseBoolChain(std::uint32_t depth, bool is_or);
    StatusOr<BoolExpr> ParseBoolNot(std::uint32_t depth);
    // `IN (v, ...)` after its `(` (BU-S2): a disjunction of equalities, or
    // for `NOT IN` a conjunction of inequalities.
    StatusOr<BoolExpr> ParseValueList(ColumnName col, bool negated, std::uint32_t at);

    StatusOr<std::string> ParseIdent();

    // ---- The query grammar (BU-S4) ----------------------------------------
    // `UNION`/`EXCEPT` over `INTERSECT` terms, then the shared tail.
    StatusOr<std::shared_ptr<const Query>> ParseQueryExpr();
    StatusOr<std::shared_ptr<const Query>> ParseQueryTerm();
    StatusOr<std::shared_ptr<const Query>> ParseQueryPrimary();
    StatusOr<std::shared_ptr<const QueryBlock>> ParseQueryBlock();
    Status ParseQueryTail(Query& q);
    StatusOr<FromItem> ParseFromItem();
    Status ParseQueryJoins(QueryBlock& block);
    // A nested query in parentheses whose `(` at `open` is consumed: the
    // query, and its `)`.
    StatusOr<std::shared_ptr<const Query>> ParseNestedQuery(const Token& open);
    // The rest of a primary that began with the identifier `tok`, already
    // consumed: a column, a call, a CASE.
    StatusOr<std::shared_ptr<const Expr>> ParseExprAfterIdent(const Token& tok);
    // `(SELECT ...)` as a value, its `(` at `open` and already consumed; `op`
    // is the form, `lhs` an `IN`'s operand.
    StatusOr<std::shared_ptr<const Expr>> ParseExprQuerySubquery(const Token& open, ExprOp op,
                                                                 std::shared_ptr<const Expr> lhs);
    // `COUNT(*)`, `SUM([DISTINCT] expr)`, ... with the name and `(` consumed.
    StatusOr<std::shared_ptr<const Expr>> ParseExprAggregate(const Token& name, AggFunc func);
    // What may follow a value at comparison level in the query grammar:
    // `[NOT] IN`, `[NOT] BETWEEN`, `[NOT] LIKE`, or nothing.
    StatusOr<std::shared_ptr<const Expr>> ParseExprQueryComparison(std::shared_ptr<const Expr> lhs);

    // A SET value (BJ-S2, BJ-S5): one bare literal into `a.val`, anything
    // else into `a.expr`. The levels below are precedence climbing in
    // PostgreSQL's order, loosest first: OR, AND, NOT, IS, the comparisons,
    // `||`, `+ -`, `* / %`, a unary sign, then `::`.
    Status ParseSetValue(Assignment& a);
    Status ParseInsertTail(InsertStmt& stmt);
    Status ParseOutputItems(std::vector<OutputItem>& items);
    Status ParseReturning(Returning& out);
    // A statement's own `PLAN [STRICT] (...)` (FO-S1), where the lexer
    // stands on one; else nothing is read.
    Status ParseOptionalPlanClause(std::optional<PlanClause>& out);
    StatusOr<RelationRef> ParseOtherRelation(const std::string& target);
    Status ParseRowValueAssignments(std::vector<Assignment>& out);
    // The `col = value, ...` list after `SET` - an UPDATE's and `ON CONFLICT
    // DO UPDATE`'s (CG) - with the row-value form (BJ-Q7).
    Status ParseAssignmentList(std::vector<Assignment>& out);
    StatusOr<std::shared_ptr<const Expr>> ParseExprOr();
    StatusOr<std::shared_ptr<const Expr>> ParseExprAnd();
    StatusOr<std::shared_ptr<const Expr>> ParseExprNot();
    StatusOr<std::shared_ptr<const Expr>> ParseExprIs();
    StatusOr<std::shared_ptr<const Expr>> ParseExprComparison();
    StatusOr<std::shared_ptr<const Expr>> ParseExprConcat();
    StatusOr<std::shared_ptr<const Expr>> ParseExprAdditive();
    StatusOr<std::shared_ptr<const Expr>> ParseExprMultiplicative(
        std::shared_ptr<const Expr> first);
    StatusOr<std::shared_ptr<const Expr>> ParseExprUnary();
    StatusOr<std::shared_ptr<const Expr>> ParseExprPostfix();
    StatusOr<std::shared_ptr<const Expr>> ParseExprPrimary();
    StatusOr<std::shared_ptr<const Expr>> ParseExprCall(const Token& name);
    StatusOr<std::shared_ptr<const Expr>> ParseExprCase(const Token& kw);
    // `name ( [expr, ...] )` for a scalar function (BJ-S6); `POSITION(a IN b)`
    // and `MOD(a, b)` are the two spellings that are not that shape.
    StatusOr<std::shared_ptr<const Expr>> ParseExprFunction(const Token& name);
    // A type name with its optional `(width)` or `(precision, scale)`.
    Status ParseTypeSpec(TypeSpec& out);
    // Any `::type` after `operand`.
    StatusOr<std::shared_ptr<const Expr>> ParseCastSuffix(std::shared_ptr<const Expr> operand);

    // One argument of a parameterized type - `decimal(10, 2)`'s 10 and 2.
    // `what` names it in the error, so a client is told which of the two
    // was wrong rather than that "a type argument" was.
    StatusOr<std::uint32_t> ParseTypeArgument(std::string_view what);
    Status ExpectKeyword(std::string_view keyword);
    Status ExpectToken(TokenType type, std::string_view desc);
    void ConsumeOptionalSemicolon();

    // The statement text as handed in, kept so text can be sliced out of it
    // verbatim: an assertion's `source_text` and a SET value subquery's
    // `subquery_sql`. Non-owning: a Parser does not outlive its string.
    std::string_view sql_;

    Lexer lexer_;

    // Nesting of parentheses and unary signs in a SET value, bounded so a
    // hostile statement cannot recurse the stack away.
    std::uint32_t expr_depth_ = 0;
    // The parentheses and `NOT`s around the WHERE node being parsed, across
    // the whole statement - every subquery's WHERE included (BU-Q2).
    std::uint32_t bool_nest_ = 0;
    // While a comparison's time arithmetic is read (`ParseTimeExpression`),
    // the depth of the block it stands in: a subquery the value grammar reads
    // there is that block's, under `kMaxSubqueryDepth`. Unset in a SET value.
    std::optional<std::uint32_t> comparison_depth_;
    // Set while a SELECT that is a value inside another statement is parsed:
    // a `;` is that statement's end, not a way to end the subquery early.
    bool inside_value_subquery_ = false;
    // A literal a SET value began with, already read, for the levels above the
    // primary to carry on from (`ParseSetValue`): when an operator follows it,
    // the expression chain is entered with the literal as its first primary.
    std::shared_ptr<const Expr> pending_primary_;
    // Set by `ParseQuery`: the expression levels read the query grammar's
    // forms (qualified columns, aggregates, `IN`, `LIKE`, subqueries).
    bool query_mode_ = false;
    // Set while `ON CONFLICT DO UPDATE`'s SET list is read (CG): a SET value
    // may then name a qualified column, `EXCLUDED.<col>` above all.
    bool conflict_set_ = false;
    // The byte of an UPDATE's or DELETE's `WHERE`, once its parse reaches it.
    std::optional<std::uint32_t> dml_where_byte_;
    // The query blocks open around the one being parsed, bounded by
    // `kMaxSubqueryDepth`.
    std::uint32_t query_depth_ = 0;
    // Set once `ParseLockClause` consumes a `FOR` (`met_lock_clause()`).
    bool met_lock_clause_ = false;
    bool met_distance_ = false;  // `SelectStmt::distances`
    bool admit_holes_ = false;
    bool admit_null_tests_ = false;
    std::vector<NullTest> null_tests_;
    std::uint32_t holes_read_ = 0;
    std::vector<HoleTakes> hole_takes_;  // `holes_read_` of them
    // Parentheses and unary minuses open in a compared value's arithmetic
    // (`ParseArithOperand`).
    std::uint32_t arith_nesting_ = 0;
    bool arith_refused_ = false;  // a compared value's fold refused (TMPL-AA-001-S3)
    bool defer_arith_refusals_ = false;  // `DeferArithmeticRefusals`
};

// Convenience free function: Parser(sql).Parse().
StatusOr<Statement> Parse(std::string_view sql);

// **The value of a compared value's integer arithmetic** (TMPL-AA-001-S3):
// `+ - * / %` and a unary minus over integer literals, in `int64`, checked.
// A leaf that is no integer literal (a string, a numeric, `NULL`, an unfilled
// hole) is refused `NotImplemented` at its byte; an overflow `OutOfRange` and
// a division by zero `InvalidArgument`, each at its operator's byte. The
// answer is an integer literal standing at the root operator's byte, never
// a hole's.
// `holes` answers a `?` operand by its ordinal (`KeptParse`); its refusals
// name the `?`'s byte.
StatusOr<AstValue> FoldValueArithmetic(const Expr& e,
                                       const std::vector<HoleValue>* holes = nullptr);

}  // namespace kds::parser

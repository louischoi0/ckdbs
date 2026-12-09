"""Applies TMPL-AB-001-S0's premise counters to a source tree (never committed).

GB-S0's patch carried to `55f069866`, with the call's head, `WithReturning`'s
parts, the write's plan and window, and the heap bytes of a part added.

    python3 tmpl_ab_spike_patch.py <tree>      then copy gb_spike.hpp to <tree>/include/kds/base/
"""
import sys

S = sys.argv[1]
G = "kds::gb_spike::"


def patch(path, old, new, count=1):
    p = S + "/" + path
    with open(p) as f:
        s = f.read()
    n = s.count(old)
    if n != count:
        raise SystemExit(f"{path}: expected {count} of {old[:70]!r}, found {n}")
    with open(p, "w") as f:
        f.write(s.replace(old, new))


def inc(path, after):
    patch(path, after, after + '#include "kds/base/gb_spike.hpp"\n')


cd = "src/server/command_dispatcher.cpp"
inc(cd, '#include "kds/server/command_dispatcher.hpp"\n')

# ---- the spans ------------------------------------------------------------
patch(cd, """sched::Coro CommandDispatcher::DispatchAsync(std::string_view line, Session* session,
                                             DispatchOutcome* out) {
""", f"""sched::Coro CommandDispatcher::DispatchAsync(std::string_view line, Session* session,
                                             DispatchOutcome* out) {{
    {G}AsyncScope gb_async(line);
""")
patch(cd, """DispatchOutcome CommandDispatcher::DispatchInner(std::string_view line, Session& session) {
    StampStatement(session);
""", f"""DispatchOutcome CommandDispatcher::DispatchInner(std::string_view line, Session& session) {{
    {G}InnerScope gb_inner;
    StampStatement(session);
""")
# ---- the call -------------------------------------------------------------
patch(cd, """        auto call = exec::ParseTemplateCall(line);
""", f"""        auto call = [&] {{
            {G}Timer gb_t({G}kCallParse);
            return exec::ParseTemplateCall(line);
        }}();
""")
patch(cd, """            fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments));
            if (template_parses_kept_ && !statement.reads_carried) {
                fresh->kept_bound[i] =
                    BindKeptStatement(*fresh->kept, i, fresh->arguments, fresh->bound[i]);
            }
""", f"""            {{
                {G}Timer gb_t({G}kCallBindText);
                fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments));
            }}
            if (template_parses_kept_ && !statement.reads_carried) {{
                {G}Timer gb_t({G}kCallBindKept);
                fresh->kept_bound[i] =
                    BindKeptStatement(*fresh->kept, i, fresh->arguments, fresh->bound[i]);
            }}
""")
# ---- the call's head, part by part (TMPL-AB-001-S0) ---------------------------
patch(cd, """        // ---- The call's head: everything that can refuse it before BEGIN ----
""", f"""        // ---- The call's head: everything that can refuse it before BEGIN ----
        {G}Timer gb_head({G}kCallHead);
""")
patch(cd, """        const std::uint64_t word = catalog_.schema_word_now();
        std::shared_ptr<const exec::KeptTemplate> kept =
            templates_->Find(call.value().name, word);
""", f"""        {G}Timer gb_find({G}kCallFind);
        const std::uint64_t word = catalog_.schema_word_now();
        std::shared_ptr<const exec::KeptTemplate> kept =
            templates_->Find(call.value().name, word);
        gb_find.Stop();
""")
patch(cd, """        for (std::size_t i = 0; i < def.parameters.size(); ++i) {
            if (Status s = exec::CheckTemplateArgument(def.parameters[i],
""", f"""        {G}Timer gb_args({G}kCallArgs);
        for (std::size_t i = 0; i < def.parameters.size(); ++i) {{
            if (Status s = exec::CheckTemplateArgument(def.parameters[i],
""")
patch(cd, """        // FQ-Q6: the rank the body's most demanding statement needs, asked
""", """        gb_args.Stop();
        // FQ-Q6: the rank the body's most demanding statement needs, asked
""")
patch(cd, """        auto fresh = std::make_unique<Session::TemplateCallRun>();
        fresh->line = std::string(line);
""", f"""        {G}Timer gb_alloc({G}kCallAlloc);
        auto fresh = std::make_unique<Session::TemplateCallRun>();
        fresh->line = std::string(line);
""")
patch(cd, """        fresh->kept_bound.resize(statements);
""", """        fresh->kept_bound.resize(statements);
        gb_alloc.Stop();
""")
patch(cd, """            if (Status s = CheckOfCall(*run, statement, StatementContextFor(session)); !s.ok()) {
""", f"""            {G}Timer gb_chk({G}kCallCheck);
            if (Status s = CheckOfCall(*run, statement, StatementContextFor(session)); !s.ok()) {{
""")
patch(cd, """            auto carried = BindCarriedStatement(*run, run->next, template_parses_kept_);
""", f"""            {G}Timer gb_bc({G}kCallBindCarried);
            auto carried = BindCarriedStatement(*run, run->next, template_parses_kept_);
""")
patch(cd, """            if (Status s = BindCarried(*run, statement, carry); !s.ok()) return Refused(s);
""", f"""            {G}Timer gb_cy({G}kCallCarry);
            if (Status s = BindCarried(*run, statement, carry); !s.ok()) return Refused(s);
""")
patch(cd, """    DispatchOutcome committed = HandleCommit(session);
    if (!succeeded(committed)) {
        if (session.in_explicit_txn()) (void)HandleRollback(session);
        AppendToRefusal(committed, "; template '" + done->def().name +
""", f"""    DispatchOutcome committed = HandleCommit(session);
    {G}Timer gb_tail({G}kCallTail);
    if (!succeeded(committed)) {{
        if (session.in_explicit_txn()) (void)HandleRollback(session);
        AppendToRefusal(committed, "; template '" + done->def().name +
""")
# ---- WithReturning, part by part (TMPL-AB-001-S0) ------------------------------
patch(cd, """    // The statement's own parse again, or its kept parse (EA-S1).
    auto parsed = ParseKeepingShape(line, &session);
    if (!parsed.ok()) return out;
    const parser::Returning* returning = nullptr;
""", f"""    // The statement's own parse again, or its kept parse (EA-S1).
    auto parsed = [&] {{
        {G}Timer gb_t({G}kRetParse);
        return ParseKeepingShape(line, &session);
    }}();
    if (!parsed.ok()) return out;
    const parser::Returning* returning = nullptr;
""")
patch(cd, """    if (auto refused = ReturningWithoutTransaction(*returning, scope.txn)) return Refused(*refused);
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {
""", f"""    if (auto refused = ReturningWithoutTransaction(*returning, scope.txn)) return Refused(*refused);
    {G}Timer gb_rres({G}kRetResolve);
    auto oid = ResolveNames(session, [&](const txn::ReadView* v) {{
""")
patch(cd, """    // ---- The items, typed over the relation's live columns ---------------
""", f"""    gb_rres.Stop();
    {G}Timer gb_ritems({G}kRetItems);
    // ---- The items, typed over the relation's live columns ---------------
""")
patch(cd, """    // ---- The rows this statement wrote, in the order it wrote them -------
""", f"""    gb_ritems.Stop();
    {G}Timer gb_rtrail({G}kRetTrail);
    // ---- The rows this statement wrote, in the order it wrote them -------
""")
patch(cd, """    TextResultSink text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    if (Status s = sink.Describe(std::move(fields)); !s.ok()) return Refused(s);
    std::vector<parser::AstValue> image(ta.schema.columns.size());
""", """    gb_rtrail.Stop();
    TextResultSink text_sink;
    ResultSink& sink = SinkFor(session, text_sink);
    if (Status s = sink.Describe(std::move(fields)); !s.ok()) return Refused(s);
    std::vector<parser::AstValue> image(ta.schema.columns.size());
""")
patch(cd, """        if (auto read = ReadRowByKey(page_store_, ta, key, payload); !read.ok()) {
            return Refused(read.status());
        }
        spills.clear();
""", f"""        if (auto read = [&] {{
                {G}Timer gb_t({G}kRetRead);
                return ReadRowByKey(page_store_, ta, key, payload);
            }}();
            !read.ok()) {{
            return Refused(read.status());
        }}
        spills.clear();
""")
# ---- the UPDATE's plan and window (TMPL-AB-001-S0) -----------------------------
patch(cd, """    const std::optional<txn::LockKey> declared =
        arm_target.has_value() ? std::nullopt : DeclaredWriteBorrow(ta, stmt.where);
""", f"""    {G}Timer gb_wp({G}kWritePlan);
    const std::optional<txn::LockKey> declared =
        arm_target.has_value() ? std::nullopt : DeclaredWriteBorrow(ta, stmt.where);
""")
patch(cd, """        NoteWritePlan(plan, walk.pin_declined());
    }
    // ---- A key UPDATE (KEY-AA-001-S5; `heap-and-tuple.md` §4.1f) ----------
""", """        NoteWritePlan(plan, walk.pin_declined());
    }
    gb_wp.Stop();
    // ---- A key UPDATE (KEY-AA-001-S5; `heap-and-tuple.md` §4.1f) ----------
""")
# ---- the heap bytes of a part, and the sizes a form would hold -------------------
patch(cd, """#include "kds/base/gb_spike.hpp"
""", """#include "kds/base/gb_spike.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/exec/step_compiler.hpp"
#include <new>
void* operator new(std::size_t n) {
    void* p = std::malloc(n == 0 ? 1 : n);
    if (p == nullptr) throw std::bad_alloc();
    if (kds::gb_spike::g_bytes) {
        const std::size_t got = malloc_usable_size(p);
        kds::gb_spike::g_alloc_net += static_cast<std::int64_t>(got);
        kds::gb_spike::g_alloc_gross += got;
    }
    return p;
}
void operator delete(void* p) noexcept {
    if (kds::gb_spike::g_bytes && p != nullptr) {
        kds::gb_spike::g_alloc_net -= static_cast<std::int64_t>(malloc_usable_size(p));
    }
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
namespace {
const int gb_sizes_set = [] {
    std::size_t* s = kds::gb_spike::g_sizes;
    s[0] = sizeof(kds::exec::Step);
    s[1] = sizeof(kds::exec::StepPredicate);
    s[2] = sizeof(kds::exec::CompiledAssignment);
    s[3] = sizeof(kds::exec::SelectList);
    s[4] = sizeof(kds::exec::TypedSetExpr);
    s[5] = sizeof(kds::parser::AstValue);
    s[6] = sizeof(kds::catalog::TableAccess);
    s[7] = sizeof(kds::parser::UpdateStmt);
    return 0;
}();
}  // namespace
""")
patch(cd, """        DispatchOutcome out;
        if (select) {""", f"""        const {G}BodyScope gb_body(run->def().name, run->next);
        DispatchOutcome out;
        if (select) {{""")
# ---- begin / commit / scope --------------------------------------------------
patch(cd, """                                               Session& session) {
    if (txn_ == nullptr) {
        return {"ERR this server was built without a transaction manager", false};""",
      f"""                                               Session& session) {{
    {G}Timer gb_t({G}kBegin);
    if (txn_ == nullptr) {{
        return {{"ERR this server was built without a transaction manager", false}};""")
patch(cd, "DispatchOutcome CommandDispatcher::HandleCommit(Session& session) {\n",
      f"DispatchOutcome CommandDispatcher::HandleCommit(Session& session) {{\n    {G}Timer gb_t({G}kCommit);\n")
patch(cd, """    Session& session, std::optional<txn::IsolationLevel> isolation) {
    WriteScope scope;
""", f"""    Session& session, std::optional<txn::IsolationLevel> isolation) {{
    {G}Timer gb_t({G}kScope);
    WriteScope scope;
""")
patch(cd, "StatusOr<txn::LeasedSnapshot> CommandDispatcher::SnapshotFor(Session& session) {\n",
      f"StatusOr<txn::LeasedSnapshot> CommandDispatcher::SnapshotFor(Session& session) {{\n    {G}Timer gb_t({G}kScope);\n")
patch(cd, "Status CommandDispatcher::EndWrite(Session& session, WriteScope& scope, const Status& result) {\n",
      f"Status CommandDispatcher::EndWrite(Session& session, WriteScope& scope, const Status& result) {{\n    {G}Timer gb_t({G}kScope);\n")
# ---- claim, locate, row read, qualify ----------------------------------------------
patch(cd, "                                                      FunctionRef<Status()> before_wait) {\n",
      f"                                                      FunctionRef<Status()> before_wait) {{\n    {G}ClaimTimer gb_t;\n")
patch(cd, "    StatusOr<bool> Claim(const Row& row, bool declared, txn::LockMode mode) {\n",
      f"    StatusOr<bool> Claim(const Row& row, bool declared, txn::LockMode mode) {{\n        {G}Timer gb_t({G}kClaim);\n")
patch(cd, "    StatusOr<std::optional<Row>> Qualify(heap::PageView& page, std::uint16_t slot) {\n",
      f"    StatusOr<std::optional<Row>> Qualify(heap::PageView& page, std::uint16_t slot) {{\n        {G}Timer gb_t({G}kQualify);\n")
patch(cd, "    const catalog::TableAccess& access, std::uint64_t tuple_key, storage::PageAccess leaf) {\n",
      f"    const catalog::TableAccess& access, std::uint64_t tuple_key, storage::PageAccess leaf) {{\n    {G}Timer gb_t({G}kLocate);\n")
patch(cd, """                                 std::uint64_t key,
                                 std::vector<std::byte>& payload) {
""", f"""                                 std::uint64_t key,
                                 std::vector<std::byte>& payload) {{
    {G}Timer gb_t({G}kRowRead);
""")
# ---- parse / materialize -------------------------------------------------------------
patch(cd, "        return kept->Materialize();",
      f"        {G}MatTimer gb_t;\n        return kept->Materialize();")
patch(cd, """    StatusOr<parser::Statement> parsed =
        kept != nullptr ? StatusOr<parser::Statement>(kept->Materialize()) : run->parser->Parse();""",
      f"""    StatusOr<parser::Statement> parsed =
        kept != nullptr ? [&] {{
            {G}MatTimer gb_t;
            return StatusOr<parser::Statement>(kept->Materialize());
        }}() : run->parser->Parse();""")
# ---- bind regions ---------------------------------------------------------------
patch(cd, """                                                std::string_view statement) {
    if (auto refused = AnalyzeWithReturning(stmt.returning)) return Refused(*refused);
""", f"""                                                std::string_view statement) {{
    {G}Timer gb_bind({G}kBind);
    if (auto refused = AnalyzeWithReturning(stmt.returning)) return Refused(*refused);
""")
patch(cd, "    // Resolve the SET list before touching storage, so a bad target fails\n",
      "    gb_bind.Stop();\n    // Resolve the SET list before touching storage, so a bad target fails\n")
patch(cd, """    // Resolved under the writing session's view (DT3c): a write to a
    // relation another transaction created and has not committed must not
    // find it.
    auto oid = ResolveNames(scope.session, [&](const txn::ReadView* v) {
        // An INSERT is never parked""", f"""    {G}Timer gb_bind({G}kBind);
    // Resolved under the writing session's view (DT3c): a write to a
    // relation another transaction created and has not committed must not
    // find it.
    auto oid = ResolveNames(scope.session, [&](const txn::ReadView* v) {{
        // An INSERT is never parked""")
patch(cd, "    // ---- The relation's intention, before anything is admitted (AT-S5e,",
      "    gb_bind.Stop();\n    // ---- The relation's intention, before anything is admitted (AT-S5e,")
patch(cd, "\n    const parser::SelectStmt* through = stmt.views.empty() ? nullptr : &stmt;\n",
      f"\n    {G}Timer gb_bind({G}kBind);\n    const parser::SelectStmt* through = stmt.views.empty() ? nullptr : &stmt;\n")
patch(cd, "    const std::string& binding = stmt.from.binding();\n    auto predicates",
      "    gb_bind.Stop();\n    const std::string& binding = stmt.from.binding();\n    auto predicates")
# ---- insert -----------------------------------------------------------------------------
patch(cd, "        auto e = EvaluateInsertExpressions(ta, written, context);",
      f"        auto e = [&] {{\n            {G}Timer gb_t({G}kInsEval);\n            return EvaluateInsertExpressions(ta, written, context);\n        }}();")
patch(cd, "    auto normalized = NormalizeInsertRows(ta, valued);",
      f"    auto normalized = [&] {{\n        {G}Timer gb_t({G}kInsNorm);\n        return NormalizeInsertRows(ta, valued);\n    }}();")
patch(cd, """    const auto encode = [&]() -> Status {
        const auto log_spill = SpillLogFor(scope, oid, row_id);""",
      f"""    const auto encode = [&]() -> Status {{
        {G}Timer gb_t({G}kEncode);
        const auto log_spill = SpillLogFor(scope, oid, row_id);""")
patch(cd, "    const auto place = [&]() -> StatusOr<storage::InsertPlacement> {\n",
      f"    const auto place = [&]() -> StatusOr<storage::InsertPlacement> {{\n        {G}Timer gb_t({G}kPlace);\n")
patch(cd, "        auto present = exec::LocateRow(page_store_, ta, row_id);",
      f"        auto present = [&] {{\n            {G}Timer gb_t({G}kPlaceLocate);\n            return exec::LocateRow(page_store_, ta, row_id);\n        }}();")
patch(cd, "            auto issued = catalog_.AllocateRowId(oid);",
      f"            auto issued = [&] {{\n                {G}Timer gb_t({G}kIdIssue);\n                return catalog_.AllocateRowId(oid);\n            }}();")
patch(cd, """    const exec::FkParentVerdicts& fk_held, InsertRowResult& out, bool moved) {
""", f"""    const exec::FkParentVerdicts& fk_held, InsertRowResult& out, bool moved) {{
    {G}Timer gb_t({G}kInsRow);
    const {G}InsRowScope gb_irs;
""")
# ---- update's apply -----------------------------------------------------------------------
patch(cd, "    auto apply = [&](PageId page_id, heap::PageView& page, std::uint16_t slot) -> Status {\n        auto qualified = walk.Qualify(page, slot);",
      f"    auto apply = [&](PageId page_id, heap::PageView& page, std::uint16_t slot) -> Status {{\n        {G}Timer gb_t({G}kApply);\n        auto qualified = walk.Qualify(page, slot);")
# ---- returning ------------------------------------------------------------------------------
patch(cd, """    if (out.response.rfind("ERR", 0) == 0 || !ContainsWordIgnoringCase(line, "RETURNING")) {
        return out;
    }
""", f"""    if (out.response.rfind("ERR", 0) == 0 || !ContainsWordIgnoringCase(line, "RETURNING")) {{
        return out;
    }}
    {G}Timer gb_ret({G}kReturning);
    const {G}ReturningScope gb_rs;
""")

# ---- parser, compiler, exec, wal, txn, kwp --------------------------------------------------
pc = "src/parser/parser.cpp"
inc(pc, '#include "kds/parser/parser.hpp"\n')
patch(pc, """StatusOr<Statement> Parser::Parse() {
    Token tok = lexer_.Next();
""", f"""StatusOr<Statement> Parser::Parse() {{
    {G}Timer gb_t({G}kParse);
    Token tok = lexer_.Next();
""")
sc = "src/exec/step_compiler.cpp"
inc(sc, '#include "kds/exec/step_compiler.hpp"\n')
patch(sc, """                            const StatementContext* context, const PlanOptions* plan) {
    // **No chain is compiled for a locking statement** (DC-R2)""",
      f"""                            const StatementContext* context, const PlanOptions* plan) {{
    {G}Timer gb_t({G}kCompileChain);
    // **No chain is compiled for a locking statement** (DC-R2)""")
patch(sc, """                            const parser::SelectStmt* absorbed) {
    Scope scope = OneRelationScope(access, binding, absorbed);""",
      f"""                            const parser::SelectStmt* absorbed) {{
    {G}Timer gb_t({G}kCompileWhere);
    Scope scope = OneRelationScope(access, binding, absorbed);""")
patch(sc, """                          std::optional<std::uint32_t>* key_at) {
    if (key_at != nullptr) key_at->reset();
    // An empty schema cannot happen for a relation the catalog resolved""",
      f"""                          std::optional<std::uint32_t>* key_at) {{
    {G}Timer gb_t({G}kCompileSet);
    if (key_at != nullptr) key_at->reset();
    // An empty schema cannot happen for a relation the catalog resolved""")
patch(sc, """                                       const parser::SelectStmt* absorbed) {
    const Scope scope = OneRelationScope(access, binding, absorbed);
    SelectList out;""", f"""                                       const parser::SelectStmt* absorbed) {{
    {G}Timer gb_t({G}kCompileSel);
    const Scope scope = OneRelationScope(access, binding, absorbed);
    SelectList out;""")
se = "src/exec/set_expr.cpp"
inc(se, '#include "kds/exec/set_expr.hpp"\n')
patch(se, """                                                            const ExprScope& scope) {
    Typer typer(scope);
    auto typed = typer.Type(expr);""", f"""                                                            const ExprScope& scope) {{
    {G}RetTypeTimer gb_rt;
    Typer typer(scope);
    auto typed = typer.Type(expr);""")
im = "src/exec/index_maintain.cpp"
inc(im, '#include "kds/exec/index_maintain.hpp"\n')
patch(im, """                       const IndexWriteLog* log, std::uint64_t rowid, bool* appended) {
    // The one test a relation with no index pays.""", f"""                       const IndexWriteLog* log, std::uint64_t rowid, bool* appended) {{
    {G}Timer gb_t({G}kIndexMaint);
    // The one test a relation with no index pays.""")
wm = "src/wal/manager.cpp"
inc(wm, '#include "kds/wal/manager.hpp"\n')
patch(wm, "StatusOr<Lsn> WalManager::Append(const RecordSpec& spec, std::span<const std::byte> payload) {\n",
      f"StatusOr<Lsn> WalManager::Append(const RecordSpec& spec, std::span<const std::byte> payload) {{\n    {G}Timer gb_t({G}kWalAppend);\n")
tm = "src/txn/manager.cpp"
inc(tm, '#include "kds/txn/manager.hpp"\n')
patch(tm, """StatusOr<std::uint64_t> TransactionManager::AppendUndo(Transaction& txn,
                                                       UndoRecordFields fields, std::uint64_t tuple_key,
                                                       std::span<const std::byte> image) {
""", f"""StatusOr<std::uint64_t> TransactionManager::AppendUndo(Transaction& txn,
                                                       UndoRecordFields fields, std::uint64_t tuple_key,
                                                       std::span<const std::byte> image) {{
    {G}Timer gb_t({G}kUndo);
""")
kw = "src/server/kwp_session.cpp"
inc(kw, '#include "kds/server/kwp_session.hpp"\n')
patch(kw, "        auto bound_kept = BindKept(stmt->kept, stmt->sql, params.value());\n",
      f"        {G}KwpBindTimer gb_kb;\n        auto bound_kept = BindKept(stmt->kept, stmt->sql, params.value());\n")
# the text path's bind (a `CALL` keeps no parse: its literals are pasted) - TMPL-AB-001-S0
patch(kw, """    StatusOr<std::string> bound = kept != nullptr ? StatusOr<std::string>(kept->text)
                                                  : Substitute(stmt->sql, params.value());
""", """    std::optional<kds::gb_spike::KwpBindTimer> gb_ks;
    if (kept == nullptr) gb_ks.emplace();
    StatusOr<std::string> bound = kept != nullptr ? StatusOr<std::string>(kept->text)
                                                  : Substitute(stmt->sql, params.value());
    gb_ks.reset();
""")
# ---- what a kept form's serve would copy (TMPL-AB-001-S0): made and dropped ---------
patch(cd, """const int gb_sizes_set = [] {""", """std::unique_ptr<kds::exec::TypedSetExpr> GbClone(const kds::exec::TypedSetExpr& e) {
    auto n = std::make_unique<kds::exec::TypedSetExpr>();
    n->kind = e.kind;
    n->op = e.op;
    n->type = e.type;
    n->byte_offset = e.byte_offset;
    n->op_byte_offset = e.op_byte_offset;
    n->literal = e.literal;
    n->column_no = e.column_no;
    n->function = e.function;
    n->places = e.places;
    n->subquery_id = e.subquery_id;
    if (e.lhs != nullptr) n->lhs = GbClone(*e.lhs);
    if (e.rhs != nullptr) n->rhs = GbClone(*e.rhs);
    for (const auto& a : e.args) n->args.push_back(a != nullptr ? GbClone(*a) : nullptr);
    return n;
}
const int gb_sizes_set = [] {""")
patch(cd, """    if (key_at.has_value() && arm_target.has_value()) {
        // KU-9 (K-7): `written_keys` records the holder's old key, so a
""", f"""    {{
        {G}Timer gb_t({G}kSetCopy);
        for (const exec::CompiledAssignment& c : compiled) {{
            if (c.expr != nullptr) {G}g_sink += reinterpret_cast<std::uintptr_t>(GbClone(*c.expr).get());
        }}
    }}
    if (key_at.has_value() && arm_target.has_value()) {{
        // KU-9 (K-7): `written_keys` records the holder's old key, so a
""")
patch(cd, """    // KU-9, before any lock the SET list's parents could wait on: a key
    // UPDATE names one row by its key whole, or is refused here.
""", f"""    {{
        {G}Timer gb_t({G}kStepCopy);
        const exec::Step gb_copy = predicates.value();
        {G}g_sink += gb_copy.residual.size();
    }}
    // KU-9, before any lock the SET list's parents could wait on: a key
    // UPDATE names one row by its key whole, or is refused here.
""")
patch(cd, """    if (!list.ok()) return Refused(list.status());
    // **The window's first rows** (TMPL-AA-001-S1): `ORDER BY <tuple key>
""", f"""    if (!list.ok()) return Refused(list.status());
    {{
        {G}Timer gb_t({G}kStepCopy);
        const exec::Step gb_copy = predicates.value();
        {G}g_sink += gb_copy.residual.size();
    }}
    {{
        {G}Timer gb_t({G}kSelCopy);
        const exec::SelectList gb_copy = list.value();
        {G}g_sink += gb_copy.projection.size();
    }}
    // **The window's first rows** (TMPL-AA-001-S1): `ORDER BY <tuple key>
""")
print("ok")

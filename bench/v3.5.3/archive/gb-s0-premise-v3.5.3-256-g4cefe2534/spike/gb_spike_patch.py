"""Applies GB-S0's premise counters to a source tree (never committed).

    python3 gb_spike_patch.py <tree>      then copy gb_spike.hpp to <tree>/include/kds/base/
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
patch(cd, """            fresh->bound.push_back(
                exec::BindTemplateStatement(fresh->def().statements[i], fresh->arguments));
            if (template_parses_kept_) {
                fresh->kept_bound[i] =
                    BindKeptStatement(*fresh->kept, i, fresh->arguments, fresh->bound[i]);
            }
""", f"""            {{
                {G}Timer gb_t({G}kCallBindText);
                fresh->bound.push_back(
                    exec::BindTemplateStatement(fresh->def().statements[i], fresh->arguments));
            }}
            if (template_parses_kept_) {{
                {G}Timer gb_t({G}kCallBindKept);
                fresh->kept_bound[i] =
                    BindKeptStatement(*fresh->kept, i, fresh->arguments, fresh->bound[i]);
            }}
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
patch(cd, "    const parser::SelectStmt* through = stmt.views.empty() ? nullptr : &stmt;\n",
      f"    {G}Timer gb_bind({G}kBind);\n    const parser::SelectStmt* through = stmt.views.empty() ? nullptr : &stmt;\n")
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
patch(cd, """    const exec::FkParentVerdicts& fk_held, InsertRowResult& out) {
""", f"""    const exec::FkParentVerdicts& fk_held, InsertRowResult& out) {{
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
patch(sc, """                          const SubqueryResolver* subqueries) {
    // An empty schema cannot happen for a relation the catalog resolved""",
      f"""                          const SubqueryResolver* subqueries) {{
    {G}Timer gb_t({G}kCompileSet);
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
print("ok")

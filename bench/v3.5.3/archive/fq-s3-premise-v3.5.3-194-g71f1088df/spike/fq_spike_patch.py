"""Applies FQ-S3's premise counters to a source tree (never committed).

    python3 fq_spike_patch.py <tree>     then copy fq_spike.hpp to include/kds/base/
"""
import sys

S = sys.argv[1]


def patch(path, old, new, count=1):
    p = S + "/" + path
    with open(p) as f:
        s = f.read()
    n = s.count(old)
    if n != count:
        raise SystemExit(f"{path}: expected {count} of {old[:60]!r}, found {n}")
    s = s.replace(old, new)
    with open(p, "w") as f:
        f.write(s)


cd = "src/server/command_dispatcher.cpp"
patch(cd, '#include "kds/server/command_dispatcher.hpp"\n',
      '#include "kds/server/command_dispatcher.hpp"\n#include "kds/base/fq_spike.hpp"\n')
patch(cd, """DispatchOutcome CommandDispatcher::HandleCall(std::string_view line, Session& session) {
""", """DispatchOutcome CommandDispatcher::HandleCall(std::string_view line, Session& session) {
    const kds::fq_spike::CallScope fq_call(line);
""")
patch(cd, """        auto call = exec::ParseTemplateCall(line);
""", """        std::uint64_t fq_p0 = kds::fq_spike::NowNs();
        auto call = exec::ParseTemplateCall(line);
        kds::fq_spike::g_slot->ns[kds::fq_spike::kCallParse] += kds::fq_spike::NowNs() - fq_p0;
        ++kds::fq_spike::g_slot->n[kds::fq_spike::kCallParse];
""")
patch(cd, """        for (const exec::TemplateStatement& statement : fresh->def().statements) {
            fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments));
        }
""", """        for (const exec::TemplateStatement& statement : fresh->def().statements) {
            const kds::fq_spike::Timer fq_t(kds::fq_spike::kBind);
            fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments));
        }
""")

pc = "src/parser/parser.cpp"
patch(pc, '#include "kds/parser/parser.hpp"\n',
      '#include "kds/parser/parser.hpp"\n#include "kds/base/fq_spike.hpp"\n')
patch(pc, """StatusOr<Statement> Parser::Parse() {
    Token tok = lexer_.Next();
""", """StatusOr<Statement> Parser::Parse() {
    const kds::fq_spike::Timer fq_t(kds::fq_spike::kParse);
    Token tok = lexer_.Next();
""")

sc = "src/exec/step_compiler.cpp"
patch(sc, '#include "kds/exec/step_compiler.hpp"\n',
      '#include "kds/exec/step_compiler.hpp"\n#include "kds/base/fq_spike.hpp"\n')
patch(sc, """                            const StatementContext* context, const PlanOptions* plan) {
    // **No chain is compiled for a locking statement** (DC-R2)""",
      """                            const StatementContext* context, const PlanOptions* plan) {
    const kds::fq_spike::Timer fq_t(kds::fq_spike::kCompile);
    // **No chain is compiled for a locking statement** (DC-R2)""")
patch(sc, """                            const parser::SelectStmt* absorbed) {
    Scope scope = OneRelationScope(access, binding, absorbed);""",
      """                            const parser::SelectStmt* absorbed) {
    const kds::fq_spike::Timer fq_t(kds::fq_spike::kCompileWhere);
    Scope scope = OneRelationScope(access, binding, absorbed);""")
patch(sc, """                          const SubqueryResolver* subqueries) {
    // An empty schema cannot happen for a relation the catalog resolved""",
      """                          const SubqueryResolver* subqueries) {
    const kds::fq_spike::Timer fq_t(kds::fq_spike::kCompileSet);
    // An empty schema cannot happen for a relation the catalog resolved""")
print("ok")

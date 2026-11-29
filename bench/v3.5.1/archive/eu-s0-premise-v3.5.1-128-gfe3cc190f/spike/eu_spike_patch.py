import sys
S = sys.argv[1]

def patch(path, old, new, count=1):
    p = S + "/" + path
    s = open(p).read()
    n = s.count(old)
    if n != count:
        raise SystemExit(f"{path}: expected {count} of {old[:60]!r}, found {n}")
    s = s.replace(old, new)
    open(p, "w").write(s)

# --- command_dispatcher.cpp: kind at the head, materialize timed, meta section
cd = "src/server/command_dispatcher.cpp"
patch(cd, '#include "kds/server/command_dispatcher.hpp"\n',
      '#include "kds/server/command_dispatcher.hpp"\n#include "kds/base/eu_spike.hpp"\n')
patch(cd, """DispatchOutcome CommandDispatcher::DispatchAndStage(std::string_view line, Session* session) {
""", """DispatchOutcome CommandDispatcher::DispatchAndStage(std::string_view line, Session* session) {
    kds::eu_spike::SetKindFromText(line);
""")
patch(cd, """            statement_pattern_id_ = kept->fingerprint.pattern_id;
        }
        return kept->Materialize();""", """            statement_pattern_id_ = kept->fingerprint.pattern_id;
        }
        const kds::eu_spike::Timer eu_t(kds::eu_spike::kMaterialize);
        return kept->Materialize();""")
patch(cd, """    StatusOr<parser::Statement> parsed =
        kept != nullptr ? StatusOr<parser::Statement>(kept->Materialize()) : run->parser->Parse();""",
"""    std::uint64_t eu_m0 = kept != nullptr ? kds::eu_spike::NowNs() : 0;
    StatusOr<parser::Statement> parsed =
        kept != nullptr ? StatusOr<parser::Statement>(kept->Materialize()) : run->parser->Parse();
    if (kept != nullptr) kds::eu_spike::Add(kds::eu_spike::kMaterialize, kds::eu_spike::NowNs() - eu_m0);""")
patch(cd, """    section("waystone");
""", """    section("eu_spike");
    os << kds::eu_spike::Text();
    section("waystone");
""")

# --- step_compiler.cpp
sc = "src/exec/step_compiler.cpp"
patch(sc, '#include "kds/exec/step_compiler.hpp"\n',
      '#include "kds/exec/step_compiler.hpp"\n#include "kds/base/eu_spike.hpp"\n')
patch(sc, """                            const StatementContext* context, const PlanOptions* plan) {
    // **No chain is compiled for a locking statement** (DC-R2)""",
"""                            const StatementContext* context, const PlanOptions* plan) {
    const kds::eu_spike::Timer eu_t(kds::eu_spike::kCompile);
    // **No chain is compiled for a locking statement** (DC-R2)""")
# CompileWhere top level
patch(sc, """                            const parser::SelectStmt* absorbed) {
    Scope scope = OneRelationScope(access, binding, absorbed);""",
"""                            const parser::SelectStmt* absorbed) {
    const kds::eu_spike::Timer eu_t(kds::eu_spike::kCompileWhere);
    Scope scope = OneRelationScope(access, binding, absorbed);""")
# resolution in the bind loop
patch(sc, """        auto oid = catalog.ResolveRelation(
            rel->schema, rel->table_name,
            rel->namespace_oid != 0 ? rel->namespace_oid : default_namespace, rel->byte_offset,
            view);""", """        std::uint64_t eu_r0 = kds::eu_spike::NowNs();
        auto oid = catalog.ResolveRelation(
            rel->schema, rel->table_name,
            rel->namespace_oid != 0 ? rel->namespace_oid : default_namespace, rel->byte_offset,
            view);
        std::uint64_t eu_r = kds::eu_spike::NowNs() - eu_r0;""")
patch(sc, """        auto access = catalog.InitTableAccess(oid.value());
        if (!access.ok()) return access.status();
        BoundRelation bound{rel->display(), access.value()};""",
"""        eu_r0 = kds::eu_spike::NowNs();
        auto access = catalog.InitTableAccess(oid.value());
        eu_r += kds::eu_spike::NowNs() - eu_r0;
        if (kds::eu_spike::g_depth[kds::eu_spike::kCompile] + kds::eu_spike::g_depth[kds::eu_spike::kCompileWhere] > 0)
            kds::eu_spike::Add(kds::eu_spike::kResolve, eu_r);
        if (!access.ok()) return access.status();
        BoundRelation bound{rel->display(), access.value()};""")
# written order first, counted only when another order compiles after it
patch(sc, """    const auto compile_order = [&](const std::vector<std::size_t>& order,""",
"""    int eu_compiles = 0;
    std::uint64_t eu_written_ns = 0;
    struct EuWritten {
        std::uint64_t* ns;
        int* compiles;
        ~EuWritten() { if (*compiles > 1) kds::eu_spike::Add(kds::eu_spike::kWrittenFirst, *ns); }
    };
    const EuWritten eu_written{&eu_written_ns, &eu_compiles};
    const auto compile_order = [&](const std::vector<std::size_t>& order,""")
patch(sc, """                                       nullptr) -> StatusOr<StepChain> {
        Scope permuted = scope;  // whole, so no field is dropped""",
"""                                       nullptr) -> StatusOr<StepChain> {
        ++eu_compiles;
        Scope permuted = scope;  // whole, so no field is dropped""")
patch(sc, """    auto best = compile_order(order);""",
"""    std::uint64_t eu_w0 = kds::eu_spike::NowNs();
    auto best = compile_order(order);
    eu_written_ns = kds::eu_spike::NowNs() - eu_w0;""")
print("ok")

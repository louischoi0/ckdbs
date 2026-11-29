import sys
S = sys.argv[1]

def patch(path, old, new, count=1):
    p = S + "/" + path
    s = open(p).read()
    n = s.count(old)
    if n != count:
        raise SystemExit(f"{path}: expected {count} of {old[:70]!r}, found {n}")
    open(p, "w").write(s.replace(old, new))

kh = "include/kds/parser/kept_parse.hpp"
patch(kh, """    std::uint32_t holes() const noexcept { return holes_; }
""", """    std::uint32_t holes() const noexcept { return holes_; }
    // EU-S1 spike: each hole's `?` byte, by hole index; and the exec layer's
    // kept chain (P3-K), opaque here.
    const std::vector<std::uint32_t>& hole_offsets() const noexcept { return hole_offsets_; }
    mutable std::shared_ptr<void> exec_cache;
""")
patch(kh, """    std::uint32_t holes_ = 0;
""", """    std::uint32_t holes_ = 0;
    std::vector<std::uint32_t> hole_offsets_;
""")

kc = "src/parser/kept_parse.cpp"
patch(kc, """    HoleWalk(const std::vector<HoleValue>* values, std::uint32_t holes)
        : values_(values), reached_(holes, false) {}
""", """    HoleWalk(const std::vector<HoleValue>* values, std::uint32_t holes)
        : values_(values), reached_(holes, false) {}
    std::vector<std::uint32_t>* offsets_ = nullptr;
""")
patch(kc, """        reached_[index] = true;
        if (values_ == nullptr) return nullptr;""", """        reached_[index] = true;
        if (offsets_ != nullptr) (*offsets_)[index] = hole.byte_offset;
        if (values_ == nullptr) return nullptr;""")
patch(kc, """    if (!kept.Fill(kept.statement_, nullptr)) return std::nullopt;
    return kept;""", """    kept.hole_offsets_.assign(kept.holes_, 0);
    HoleWalk probe(nullptr, kept.holes_);
    probe.offsets_ = &kept.hole_offsets_;
    probe.Walk(kept.statement_);
    if (!probe.all_reached()) return std::nullopt;
    return kept;""")

cd = "src/server/command_dispatcher.cpp"
patch(cd, '#include "kds/server/command_dispatcher.hpp"\n',
      '#include "kds/server/command_dispatcher.hpp"\n#include "kds/exec/key_chain_cache.hpp"\n')
patch(cd, """        // Under `written` the options are handed only while a plan is
        // enabled, so an instance with none compiles as it always did.
        return exec::Compile(catalog_, stmt, v, &borrow, context,
                             plan.search || admin_plans_->any() ? &plan : nullptr);
    });""", """        // EU-S1 spike (P3-K): a prepared statement's key-descent chain,
        // kept and rebound; filled and served only with no minted view, no
        // view in the instance, no administrator's plan, and not for ANALYZE.
        const bool eu_cacheable = kept != nullptr && v == nullptr && !analyze &&
                                  !catalog_.AnyView() && !admin_plans_->any() &&
                                  [] { static const bool off = std::getenv("KDS_EU_NO_CACHE") != nullptr; return !off; }();
        exec::key_chain::Key eu_key;
        eu_key.default_namespace = context->default_namespace;
        eu_key.join_order = static_cast<int>(join_order);
        eu_key.join_build_max_rows = plan.join_build_max_rows;
        eu_key.sort_max_rows = plan.sort_max_rows;
        if (eu_cacheable) {
            if (auto hit = exec::key_chain::Serve(*kept, catalog_, eu_key, &borrow);
                hit.has_value()) {
                return StatusOr<exec::StepChain>(std::move(*hit));
            }
            run->binding = {};  // a served-then-declined lookup declared already
        }
        eu_key.word = catalog_.schema_word_now();
        exec::key_chain::Recorder eu_rec(&borrow);
        // Under `written` the options are handed only while a plan is
        // enabled, so an instance with none compiles as it always did.
        auto eu_fresh = exec::Compile(catalog_, stmt, v, &eu_rec, context,
                                      plan.search || admin_plans_->any() ? &plan : nullptr);
        if (eu_cacheable && eu_fresh.ok() && catalog_.schema_word_now() == eu_key.word) {
            exec::key_chain::Fill(*kept, catalog_, eu_key, eu_fresh.value(), eu_rec);
        }
        return eu_fresh;
    });""")
print("ok")

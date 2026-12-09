#!/usr/bin/env python3
# TMPL-AB-001-S1: the head's bind split on S0's spike copy (never committed
# to the engine). Adds three parts:
#   call_bind_lex   BindKeptStatement's HoleValueOfLiteral loop (inside call_bind_kept)
#   call_lex_once   probe: each parameter's argument lexed once a call
#   call_bind_copy  probe: a statement's hole values copied from those
import pathlib, sys
S = pathlib.Path(sys.argv[1])
def sub(path, old, new):
    p = S / path
    s = p.read_text()
    assert s.count(old) == 1, (path, old[:60], s.count(old))
    p.write_text(s.replace(old, new))

H = 'include/kds/base/gb_spike.hpp'
sub(H, '''    kSelCopy,      // a copy of the locking read's SelectList, made and dropped
    kParts''', '''    kSelCopy,      // a copy of the locking read's SelectList, made and dropped
    kCallBindLex,  // S1: BindKeptStatement's HoleValueOfLiteral loop (inside kCallBindKept)
    kCallLexOnce,  // S1 probe: each parameter's argument lexed once a call
    kCallBindCopy, // S1 probe: a statement's hole values copied from the once-lexed ones
    kParts''')
sub(H, '''"write_plan", "step_copy", "set_copy", "sel_copy"};''',
       '''"write_plan", "step_copy", "set_copy", "sel_copy",
    "call_bind_lex", "call_lex_once", "call_bind_copy"};''')

C = 'src/server/command_dispatcher.cpp'
sub(C, '''    std::vector<parser::HoleValue> values;
    values.reserve(statement.holes.size());
    for (const exec::TemplateStatement::Hole& hole : statement.holes) {
        auto value = parser::HoleValueOfLiteral(arguments[hole.parameter].text);
        if (!value.ok()) return nullptr;
        values.push_back(std::move(value.value()));
    }
    auto bound = parser::Bind(kept.statements[index].parse, std::move(values), text);
    return bound.ok() ? bound.value() : nullptr;''',
'''    std::vector<parser::HoleValue> values;
    values.reserve(statement.holes.size());
    {
        kds::gb_spike::Timer gb_l(kds::gb_spike::kCallBindLex);
        for (const exec::TemplateStatement::Hole& hole : statement.holes) {
            auto value = parser::HoleValueOfLiteral(arguments[hole.parameter].text);
            if (!value.ok()) return nullptr;
            values.push_back(std::move(value.value()));
        }
    }
    auto bound = parser::Bind(kept.statements[index].parse, std::move(values), text);
    return bound.ok() ? bound.value() : nullptr;''')
sub(C, '''        gb_alloc.Stop();
        for (std::size_t i = 0; i < statements; ++i) {
            const exec::TemplateStatement& statement = fresh->def().statements[i];
            {
                kds::gb_spike::Timer gb_t(kds::gb_spike::kCallBindText);
                fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments));
            }''',
'''        gb_alloc.Stop();
        std::vector<std::optional<parser::HoleValue>> gb_once;
        {
            kds::gb_spike::Timer gb_o(kds::gb_spike::kCallLexOnce);
            const std::size_t gb_p = fresh->def().parameters.size();
            gb_once.reserve(gb_p);
            for (std::size_t p = 0; p < gb_p; ++p) {
                auto v = parser::HoleValueOfLiteral(fresh->arguments[p].text);
                if (v.ok()) {
                    gb_once.emplace_back(std::move(v.value()));
                } else {
                    gb_once.emplace_back(std::nullopt);
                }
            }
        }
        for (std::size_t i = 0; i < statements; ++i) {
            const exec::TemplateStatement& statement = fresh->def().statements[i];
            if (template_parses_kept_ && !statement.reads_carried) {
                kds::gb_spike::Timer gb_c(kds::gb_spike::kCallBindCopy);
                std::vector<parser::HoleValue> gb_vals;
                gb_vals.reserve(statement.holes.size());
                for (const exec::TemplateStatement::Hole& hole : statement.holes) {
                    if (hole.parameter < gb_once.size() && gb_once[hole.parameter].has_value()) {
                        gb_vals.push_back(*gb_once[hole.parameter]);
                    }
                }
            }
            {
                kds::gb_spike::Timer gb_t(kds::gb_spike::kCallBindText);
                fresh->bound.push_back(exec::BindTemplateStatement(statement, fresh->arguments));
            }''')
print('patched')

# ---- the CHECK split: text, parse, typing, cells, evaluation (inside call_check)
sub(H, '''    kCallBindCopy, // S1 probe: a statement's hole values copied from the once-lexed ones
    kParts''', '''    kCallBindCopy, // S1 probe: a statement's hole values copied from the once-lexed ones
    kCheckText,    // S1: RunTemplateCheck's names, bound text and hole bytes
    kCheckParse,   // S1: RunTemplateCheck's ParseExpression
    kCheckType,    // S1: RunTemplateCheck's TypeQueryExpression (scope made with it)
    kCheckEval,    // S1: RunTemplateCheck's EvaluateQueryExpression
    kCheckCells,   // S1: CheckOfCall's types and image (ParameterCell: a lex and a coerce)
    kParts''')
sub(H, '''"call_bind_lex", "call_lex_once", "call_bind_copy"};''',
       '''"call_bind_lex", "call_lex_once", "call_bind_copy",
    "check_text", "check_parse", "check_type", "check_eval", "check_cells"};''')
sub(C, '''    const std::vector<exec::TemplateArgument> names = CheckHoleNames(def.names());
    std::string text = exec::BindTemplateStatement(statement, names);''',
'''    kds::gb_spike::Timer gb_ct(kds::gb_spike::kCheckText);
    const std::vector<exec::TemplateArgument> names = CheckHoleNames(def.names());
    std::string text = exec::BindTemplateStatement(statement, names);''')
sub(C, '''    parser::Parser parser(text);
    auto expr = parser.ParseExpression();
    if (!expr.ok()) {
        // The grammar is a `SET` value's, and so are its refusals' words.''',
'''    gb_ct.Stop();
    kds::gb_spike::Timer gb_cp(kds::gb_spike::kCheckParse);
    parser::Parser parser(text);
    auto expr = parser.ParseExpression();
    gb_cp.Stop();
    if (!expr.ok()) {
        // The grammar is a `SET` value's, and so are its refusals' words.''')
sub(C, '''    exec::ExprScope scope;
    scope.clause = "in a CHECK";''', '''    kds::gb_spike::Timer gb_cy(kds::gb_spike::kCheckType);
    exec::ExprScope scope;
    scope.clause = "in a CHECK";''')
sub(C, '''    auto typed = exec::TypeQueryExpression(*expr.value(), scope);
    if (!typed.ok()) return typed.status();
    if (!typed.value()->type.concrete() || typed.value()->type.type_val != catalog::kTypeValBool) {''',
'''    auto typed = exec::TypeQueryExpression(*expr.value(), scope);
    gb_cy.Stop();
    if (!typed.ok()) return typed.status();
    if (!typed.value()->type.concrete() || typed.value()->type.type_val != catalog::kTypeValBool) {''')
sub(C, '''    if (image == nullptr) return Status::OK();
    auto value = exec::EvaluateQueryExpression(*typed.value(), *image, context, nullptr);''',
'''    if (image == nullptr) return Status::OK();
    kds::gb_spike::Timer gb_ce(kds::gb_spike::kCheckEval);
    auto value = exec::EvaluateQueryExpression(*typed.value(), *image, context, nullptr);
    gb_ce.Stop();''')
sub(C, '''    const exec::TemplateDef& def = run.def();
    const std::size_t parameters = def.parameters.size();
    std::vector<exec::SetType> types(def.names());
    std::vector<parser::AstValue> image(def.names());''',
'''    kds::gb_spike::Timer gb_cc(kds::gb_spike::kCheckCells);
    const exec::TemplateDef& def = run.def();
    const std::size_t parameters = def.parameters.size();
    std::vector<exec::SetType> types(def.names());
    std::vector<parser::AstValue> image(def.names());''')
sub(C, '''        types[i] = CarriedSetType(carried.type_val, carried.type_mod);
        image[i] = carried.cell;
    }
    return RunTemplateCheck(def, statement, types, &image, context);''',
'''        types[i] = CarriedSetType(carried.type_val, carried.type_mod);
        image[i] = carried.cell;
    }
    gb_cc.Stop();
    return RunTemplateCheck(def, statement, types, &image, context);''')
print('patched check')

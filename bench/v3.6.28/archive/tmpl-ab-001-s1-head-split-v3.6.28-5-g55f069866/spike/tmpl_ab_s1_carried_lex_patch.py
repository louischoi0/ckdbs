#!/usr/bin/env python3
# TMPL-AB-001-S1: BindCarriedStatement's parameter lexes under one timer
# (call_carried_lex, inside call_bind_carried), on the spike copy.
import pathlib, sys
S = pathlib.Path(sys.argv[1])
def sub(path, old, new):
    p = S / path
    s = p.read_text()
    assert s.count(old) == 1, (path, old[:60], s.count(old))
    p.write_text(s.replace(old, new))
H = 'include/kds/base/gb_spike.hpp'
sub(H, '''    kCheckCells,   // S1: CheckOfCall's types and image (ParameterCell: a lex and a coerce)
    kParts''', '''    kCheckCells,   // S1: CheckOfCall's types and image (ParameterCell: a lex and a coerce)
    kCallCarriedLex, // S1: BindCarriedStatement's parameter holes lexed (inside kCallBindCarried)
    kParts''')
sub(H, '''"check_text", "check_parse", "check_type", "check_eval", "check_cells"};''',
       '''"check_text", "check_parse", "check_type", "check_eval", "check_cells", "call_carried_lex"};''')
C = 'src/server/command_dispatcher.cpp'
sub(C, '''    const std::size_t parameters = kept.def.parameters.size();
    std::vector<parser::HoleValue> values;
    values.reserve(statement.holes.size());
    for (const exec::TemplateStatement::Hole& hole : statement.holes) {
        if (hole.parameter < parameters) {
            auto value = parser::HoleValueOfLiteral(run.arguments[hole.parameter].text);''',
'''    const std::size_t parameters = kept.def.parameters.size();
    {
        // The probe: the same lexes, made and dropped under one timer; the
        // loop below is untouched, so this part is extra work inside
        // call_bind_carried and equal to what that loop's lexes cost.
        kds::gb_spike::Timer gb_cl(kds::gb_spike::kCallCarriedLex);
        std::vector<parser::HoleValue> gb_vals;
        gb_vals.reserve(statement.holes.size());
        for (const exec::TemplateStatement::Hole& hole : statement.holes) {
            if (hole.parameter >= parameters) continue;
            auto v = parser::HoleValueOfLiteral(run.arguments[hole.parameter].text);
            if (v.ok()) gb_vals.push_back(std::move(v.value()));
        }
    }
    std::vector<parser::HoleValue> values;
    values.reserve(statement.holes.size());
    for (const exec::TemplateStatement::Hole& hole : statement.holes) {
        if (hole.parameter < parameters) {
            auto value = parser::HoleValueOfLiteral(run.arguments[hole.parameter].text);''')
print('patched carried lex')

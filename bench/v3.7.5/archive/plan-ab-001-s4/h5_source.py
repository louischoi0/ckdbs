#!/usr/bin/env python3
"""PLAN-AB-001-S4, H5: writes the microbenchmark both arms build.

  h5_source.py <tree>/bench/compile_split_bench.cpp     (edited in place, in a copied tree)

`bench/compile_split_bench.cpp` with two changes: its parsers admit constant
null tests where the tree has the call, as the dispatcher's do (so one source
serves the base and the build), and three one-relation shapes whose WHERE is
longer than one comparison. No shape holds a constant null test.
"""
import sys

path = sys.argv[1]
text = open(path).read()


def swap(old, new):
    global text
    if text.count(old) != 1:
        sys.exit(f"{text.count(old)} of: {old}")
    text = text.replace(old, new)


swap("struct Result {\n", """// As the dispatcher's parse, where the tree has the call.
template <typename P>
void Admit(P& parser) {
    if constexpr (requires { parser.AdmitConstantNullTests(); }) parser.AdmitConstantNullTests();
}

std::string LiteralLeft(int k) {
    return "SELECT id FROM pb_bars WHERE " + std::to_string(k) + " < close AND sym = 7";
}
std::string Groups(int k) {
    return "SELECT id FROM pb_bars WHERE (sym = " + std::to_string(k % 50) +
           " OR sym = 3) AND NOT (close = 6 OR close = 9)";
}
std::string EightConjuncts(int k) {
    return "SELECT id FROM pb_bars WHERE sym = " + std::to_string(k % 50) +
           " AND close > 1 AND close < 9000 AND close != 12 AND close != 15 AND id > 1 AND "
           "id < 1900 AND sym != 49";
}

struct Result {
""")
swap("        auto parsed = parser->Parse();\n", "        Admit(*parser);\n        auto parsed = parser->Parse();\n")
swap("            auto parsed = parser.Parse();\n            checksum",
     "            Admit(parser);\n            auto parsed = parser.Parse();\n            checksum")
swap("""        {"one-relation statement, no plan", OneRelation, nullptr},
""", """        {"one-relation statement, no plan", OneRelation, nullptr},
        {"literal on the left", LiteralLeft, nullptr},
        {"two groups", Groups, nullptr},
        {"eight conjuncts", EightConjuncts, nullptr},
""")
open(path, "w").write(text)

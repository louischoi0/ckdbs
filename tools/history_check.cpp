// The history checker of `tests/bs/history.hpp` over a history a live server's
// clients recorded, one item a line on stdin (`tools/ha_drill.py` writes it
// and compiles this):
//
//   T c|a|i            a transaction: committed, aborted, indeterminate
//   A <key> <value>    its append
//   R <key> <values>   its read, the list in order
//   F <key> <values>   a key's list after every transaction ended
//
// Prints what was checked and each anomaly; exits 1 where there is one, 2 on a
// line it cannot read.

#include <iostream>
#include <iterator>
#include <sstream>

#include "tests/bs/history.hpp"

int main() {
    using namespace kds::history;
    std::vector<Txn> txns;
    std::map<std::uint64_t, std::vector<std::uint64_t>> final_lists;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream in(line);
        char kind = 0;
        bool good = static_cast<bool>(in >> kind);
        if (good && kind == 'T') {
            char outcome = 0;
            in >> outcome;
            good = outcome == 'c' || outcome == 'a' || outcome == 'i';
            txns.push_back({txns.size() + 1,
                            outcome == 'c'   ? Outcome::kCommitted
                            : outcome == 'a' ? Outcome::kAborted
                                             : Outcome::kIndeterminate,
                            {}});
        } else if (good) {
            Op op;
            good = static_cast<bool>(in >> op.key);
            std::vector<std::uint64_t> values{std::istream_iterator<std::uint64_t>(in), {}};
            good = good && in.eof() && (kind == 'F' || !txns.empty());
            if (kind == 'F') {
                final_lists[op.key] = std::move(values);
            } else if (kind == 'R') {
                op.read = std::move(values);
                if (good) txns.back().ops.push_back(std::move(op));
            } else if (kind == 'A' && values.size() == 1) {
                op.append = true;
                op.value = values[0];
                if (good) txns.back().ops.push_back(std::move(op));
            } else {
                good = false;
            }
        }
        if (!good) {
            std::cerr << "history_check: cannot read: " << line << '\n';
            return 2;
        }
    }
    const Result r = Check(txns, final_lists, /*forbid_g_single=*/false);
    std::cout << "transactions=" << txns.size() << " committed=" << r.committed
              << " edges=" << r.edges << " rw_edges=" << r.rw_edges
              << " anomalies=" << r.anomalies.size() << '\n';
    for (const Anomaly& a : r.anomalies) std::cout << a.kind << ": " << a.detail << '\n';
    return r.anomalies.empty() ? 0 : 1;
}

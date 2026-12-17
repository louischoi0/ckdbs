// Random WHERE trees over `t (id, v, sym, n)` and `u (id, w)`, each in two
// spellings: with constant null tests, and with each of them written as a test
// of `id`, which is never NULL and which nothing folds (PLAN-AB-001-H1).
// Shared by `where_constant_null_test.cpp` and
// `where_constant_null_write_test.cpp`.

#pragma once

#include <random>
#include <string>

namespace kds::server {

// An `ANALYZE` reply less the first run of text from `from` to its line's end.
inline std::string LessToLineEnd(std::string reply, const std::string& from) {
    const std::size_t at = reply.find(from);
    if (at != std::string::npos) reply.erase(at, reply.find("\\n", at + 2) - at);
    return reply;
}

struct TwinWhere {
    std::string folded;
    std::string twin;
};

class TwinWhereTrees {
public:
    explicit TwinWhereTrees(unsigned seed) : rng_(seed) {}

    TwinWhere Tree(int depth = 3) {
        const int shape = depth == 0 ? Pick(3) : Pick(8);
        if (shape == 0) return Constant("id");
        if (shape == 1) {
            const char* const kOpen[] = {"v = 20",        "n = 1",           "n IS NULL",
                                         "sym = 'a'",     "id IN (1, 5)",    "v BETWEEN 20 AND 40",
                                         "sym LIKE 'b%'", "n NOT IN (1, 3)", "NOT n = 3",
                                         "id = 3",        "id BETWEEN 2 AND 4",
                                         "EXISTS (SELECT id FROM u WHERE u.id = t.id)"};
            const std::string leaf = kOpen[Pick(12)];
            return {leaf, leaf};
        }
        if (shape == 2) return Nested();
        if (shape == 3) {
            const TwinWhere x = Tree(depth - 1);
            return {"NOT (" + x.folded + ")", "NOT (" + x.twin + ")"};
        }
        return Group(Pick(2) == 0 ? " AND " : " OR ", depth);
    }

private:
    int Pick(int n) { return static_cast<int>(rng_() % static_cast<unsigned>(n)); }

    TwinWhere Constant(const std::string& never_null) {
        const char* const kTrue[] = {"NULL IS NULL", "7 IS NOT NULL"};
        const char* const kFalse[] = {"NULL IS NOT NULL", "'s' IS NULL"};
        const bool truth = Pick(2) == 0;
        return {truth ? kTrue[Pick(2)] : kFalse[Pick(2)],
                never_null + (truth ? " IS NOT NULL" : " IS NULL")};
    }

    // A subquery whose own WHERE holds a constant beside one of `u`'s rows.
    TwinWhere Nested() {
        const char* const kHead[] = {
            "EXISTS (SELECT id FROM u WHERE ", "NOT EXISTS (SELECT id FROM u WHERE ",
            "id IN (SELECT id FROM u WHERE ",  "n NOT IN (SELECT id FROM u WHERE ",
            "id = (SELECT id FROM u WHERE u.id = 2 AND "};
        const char* const kBeside[] = {"u.id = t.id", "u.id < 3", "u.w IS NULL"};
        const std::string head = kHead[Pick(5)];
        const std::string beside = std::string(Pick(2) == 0 ? " AND " : " OR ") + kBeside[Pick(3)];
        const TwinWhere c = Constant("u.id");
        return {head + "(" + c.folded + beside + "))", head + "(" + c.twin + beside + "))"};
    }

    TwinWhere Group(const std::string& word, int depth) {
        TwinWhere out = Tree(depth - 1);
        out = {"(" + out.folded + ")", "(" + out.twin + ")"};
        for (int i = 1 + Pick(2); i > 0; --i) {
            const TwinWhere x = Tree(depth - 1);
            out.folded += word + "(" + x.folded + ")";
            out.twin += word + "(" + x.twin + ")";
        }
        return out;
    }

    std::mt19937 rng_;
};

}  // namespace kds::server

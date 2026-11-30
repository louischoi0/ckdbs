#include "kds/catalog/well_known.hpp"
#include "kds/ext/extension.hpp"

// The reference extension module (FP-Q9 (a)): `bucket.thousand(x)`, the
// thousand `x` falls in - `floor(x / 1000)`. Small and pure on purpose: it
// exercises every part of the interface (an evaluator, a declared purity and
// a `cover`) and nothing else. `contrib/bucket/README.md` is its guide.

namespace {

using kds::ext::Value;

// floor(x / 1000), correct for negatives (C++ `/` truncates toward zero).
std::int64_t FloorThousand(std::int64_t x) noexcept {
    std::int64_t q = x / 1000;
    if (x % 1000 < 0) --q;
    return q;
}

// The argument is never NULL here (the engine answers NULL first, FP-R4).
Value Thousand(std::span<const Value* const> args, const kds::exec::StatementContext&) {
    Value out;
    out.type = kds::parser::ValueType::kInt;
    out.int_val = FloorThousand(args[0]->int_val);
    return out;
}

// Monotone non-decreasing, so the interval's two floors bound every result
// in it.
void CoverThousand(std::int64_t low, std::int64_t high, std::int64_t& first,
                   std::int64_t& last) {
    first = FloorThousand(low);
    last = FloorThousand(high);
}

constexpr kds::ext::Function kFunctions[] = {
    {
        .name = "thousand",
        .purity = kds::exec::Purity::kImmutable,
        .arity = 1,
        .arg_type_val = kds::catalog::kTypeValInt64,
        .result_type_val = kds::catalog::kTypeValInt64,
        .evaluate = &Thousand,
        .cover = &CoverThousand,
    },
};

}  // namespace

KDS_EXTENSION(bucket) {
    return kds::ext::Extension{
        .name = "bucket",
        .version = "1.0",
        .supplier = "KDS project (reference module)",
        .functions = kFunctions,
    };
}

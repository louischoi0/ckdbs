#pragma once

// **An index's catalog row by its name, a miss folded into `NotFound`**: for a
// cell that holds the name to exist and treats either failure alike. The
// engine's statements ask `Catalog::LookupIndexByName` and keep the miss
// apart, so this form lives here, with the cells that open an index by its
// name (FD-S2, KG-394). Declared in `kds::catalog` so a call finds it by its
// argument from any test namespace.

#include <string_view>

#include "kds/base/status.hpp"
#include "kds/catalog/catalog.hpp"

namespace kds::catalog {

inline StatusOr<SysIndexRow> IndexByName(Catalog& catalog, std::string_view name) {
    auto found = catalog.LookupIndexByName(name);
    if (!found.ok()) return found.status();
    if (found.value().has_value()) return *found.value();
    return Status::NotFound("no index by that name");
}

}  // namespace kds::catalog

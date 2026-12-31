#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "kds/base/status.hpp"
#include "kds/catalog/rows.hpp"
#include "kds/stats/column_statistics.hpp"
#include "kds/stats/managed_statistics.hpp"

// **The statistics export document** (CY-Q9 (a), CY-Q29 (a); `docs/spec/
// plan-stats.md` PS22, PS33): one line, `KDS-STATISTICS 1 <kind>`, then fields
// `key=value` apart by a space. `kind` is `RELATION` or `COLUMN`. Where an
// object came from - `origin`, `version`, `made_at`, `relation`, `column` - is
// carried and not taken: an `IMPORT` writes into what its `ON` names.
//
// Pure functions over text and values. **A refusal of a parse names a byte of
// the document** in `bad_at`.

namespace kds::exec {

// Of a managed version - or, with `stat` null, of the steward's observed prior
// of `observed_rows` - naming the relation as `label`.
std::string RelationStatisticsDocument(std::string_view label,
                                       const stats::RelationStatistic* stat,
                                       std::uint64_t observed_rows);
// `rows` and `leaves` of the document.
StatusOr<stats::RelationStatistic> ParseRelationStatistics(std::string_view document,
                                                           std::size_t& bad_at);

// Of a column's version; `type` is its column's type as SQL writes it. A value
// is written as a reply renders it, with `%`, `,`, `=`, a space and every byte
// outside printable ASCII as `%` and two hexadecimal digits.
std::string ColumnStatisticsDocument(std::string_view label, std::string_view column,
                                     std::string_view type, const stats::ColumnStatistic& stat);
// The version a document describes, for the column `row` of type `type`:
// refused where the document is of another type, since its values would not be
// this column's (R11). Each value goes through `CoerceLiteralToColumn`.
StatusOr<stats::ColumnStatistic> ParseColumnStatistics(std::string_view document,
                                                       const catalog::SysColumnRow& row,
                                                       std::string_view type,
                                                       std::size_t& bad_at);

}  // namespace kds::exec

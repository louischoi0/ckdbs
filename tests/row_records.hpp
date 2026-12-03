#pragma once

// **A log read as redo reads it** (GA,
// `instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` GA-R6):
// every row record and undo append the engine logs is packed where it packs
// (`WalManager::AppendRow`, kinds 38 to 41), and a test that asks a log what
// rows it wrote - their order, their tuples, their undo links - reads each
// through `wal::AsRowRecord`, the step redo and analysis take, and sees the
// row kind and the payload the row kind carries. `wal_packed_row_test.cpp`
// and `wal_redo_test.cpp` are where the packed form itself is checked.

#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "kds/wal/payload.hpp"
#include "kds/wal/record.hpp"

namespace kds::wal::test_rows {

// Rewrites each packed row record of `records` as its row kind, its rebuilt
// payload kept in `storage` (whose buffers the records then view), and
// returns how many were packed.
inline std::size_t ReadAsRowKinds(std::vector<DecodedRecord>& records,
                                  std::vector<std::vector<std::byte>>& storage) {
    std::size_t packed = 0;
    for (DecodedRecord& record : records) {
        if (!IsPackedRowRecord(record.type())) continue;
        std::vector<std::byte> payload;
        auto row = AsRowRecord(record, payload);
        EXPECT_TRUE(row.ok()) << RecordTypeName(record.type()) << " at lsn " << record.header.lsn
                              << ": " << row.status().message();
        if (!row.ok()) continue;
        // Moved, not copied: the vector's buffer, which the record views,
        // stays where it is.
        storage.push_back(std::move(payload));
        record = row.value();
        record.payload = storage.back();
        ++packed;
    }
    return packed;
}

}  // namespace kds::wal::test_rows

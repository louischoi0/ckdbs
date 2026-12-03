#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <vector>

#include <gtest/gtest.h>

#include "kds/wal/log_device.hpp"
#include "kds/wal/record.hpp"

// **The key a cell reads a segment's records under** (WAL-AB-001, wal.md
// §4.2): since segment format 3 a record's bytes 4 to 7 are a tag under the
// `RecordKey` its segment's header carries, so a cell that reads a log a
// stream wrote - off a device, or off a segment file - decodes it under that
// header's key, as `ScanLog` does. A key a cell makes up decodes nothing the
// stream wrote.
//
// Each form fails the cell and returns the empty key when the header does
// not decode; under the empty key the read that follows finds no record, so
// the failure is not mistaken for an empty log.
//
// No lock, no state.

namespace kds::wal::test_keys {

// From the first bytes of a segment: `segment` starts at the segment's byte
// 0 and holds at least the header block.
inline RecordKey SegmentKeyIn(std::span<const std::byte> segment) {
    if (segment.size() < kSegmentHeaderSize) {
        ADD_FAILURE() << "fewer bytes than a segment's header block";
        return {};
    }
    auto header = DecodeSegmentHeader(segment.first(kSegmentHeaderSize));
    if (!header.ok()) {
        ADD_FAILURE() << header.status().message();
        return {};
    }
    return header.value().record_key;
}

// Of segment `segment_no` of `device`.
inline RecordKey SegmentKey(LogDevice& device, std::uint64_t segment_no) {
    std::vector<std::byte> block(kSegmentHeaderSize);
    if (Status s = device.ReadAt(segment_no, 0, block); !s.ok()) {
        ADD_FAILURE() << s.message();
        return {};
    }
    return SegmentKeyIn(block);
}

// Of the segment file at `path`.
inline RecordKey SegmentKeyOfFile(const std::filesystem::path& path) {
    std::vector<std::byte> block(kSegmentHeaderSize);
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char*>(block.data()), static_cast<std::streamsize>(block.size()));
    if (!file.good()) {
        ADD_FAILURE() << path << " holds no whole segment header";
        return {};
    }
    return SegmentKeyIn(block);
}

}  // namespace kds::wal::test_keys

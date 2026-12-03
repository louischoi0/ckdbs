#include "kds/wal/log_device.hpp"

#include <string>

namespace kds::wal {

StatusOr<RecordKey> LogDevice::DrawRecordKey() {
    // splitmix64 over a counter: distinct keys in a fixed order. Known by
    // design (log_device.hpp); the stream serializes the call.
    const auto next = [this] {
        std::uint64_t z = (default_keys_drawn_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    };
    RecordKey key;
    key.k0 = next();
    key.k1 = next();
    return key;
}

Status CheckSegmentRange(std::uint64_t segment_no, std::uint64_t offset, std::size_t length,
                         std::uint64_t first, std::uint64_t end, std::uint64_t segment_size) {
    if (segment_no < first || segment_no >= end) {
        return Status::OutOfRange("wal: segment " + std::to_string(segment_no) +
                                  " is not in the live run [" + std::to_string(first) + ", " +
                                  std::to_string(end) + ")");
    }
    // Widened on purpose: offset + length can wrap near the top of u64,
    // and a wrapped range would silently address the start of the segment.
    if (offset > segment_size || length > segment_size - offset) {
        return Status::OutOfRange("wal: range at offset " + std::to_string(offset) + " + " +
                                  std::to_string(length) + " runs past the segment end (" +
                                  std::to_string(segment_size) + ")");
    }
    return Status::OK();
}

Status CheckDetachBound(std::uint64_t segment_no, std::uint64_t first, std::uint64_t end) {
    if (segment_no < first || segment_no >= end) {
        return Status::InvalidArgument(
            "wal: cannot detach below segment " + std::to_string(segment_no) +
            " from the live run [" + std::to_string(first) + ", " + std::to_string(end) +
            "); the last segment is never detached");
    }
    return Status::OK();
}

}  // namespace kds::wal

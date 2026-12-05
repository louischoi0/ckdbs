#pragma once

// Text helpers the inspect sources share (internal to src/platform/inspect/).
// Concurrency: none; pure functions.

#include <charconv>
#include <cstdint>
#include <string_view>

namespace kds::platform::inspect {

// Strips surrounding blanks and newlines, and the NULs a sysfs string ends in.
inline std::string_view Trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\n')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\n' || s.back() == '\0')) {
        s.remove_suffix(1);
    }
    return s;
}

// The whole of `text` as a decimal integer; false on anything else.
inline bool ParseInt64(std::string_view text, std::int64_t* out) {
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), *out);
    return !text.empty() && ec == std::errc() && end == text.data() + text.size();
}

}  // namespace kds::platform::inspect

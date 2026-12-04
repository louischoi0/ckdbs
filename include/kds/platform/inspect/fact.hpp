#pragma once

// kds::platform::inspect - the facts a host and a volume's devices report,
// read as they are (TOOL-AA-001, instructions/v3.6.0/workorder-tool-aa-001-inspect-tools.md
// §1). This header is the record: one fact, its typed value, where it came
// from and whether it was read.
//
// Concurrency: none. A reader builds a vector of facts on the calling
// thread from a FactSource it is handed; nothing is shared, cached or kept
// between calls. The library depends on no engine header and the server
// does not link it (the order's R7).

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kds::platform::inspect {

// read: the source answered and the value is its answer.
// refused: the source, or the first ancestor directory that would not list,
//   refused with `err` (census F1: an ENOENT under a refused directory is a
//   refusal, never an absence).
// absent: the kernel has no such file, or a call succeeded without the field
//   (census F5, F6).
// not_applicable: the fact does not exist for this layer or this run (a
//   partition's queue; the io_uring setup under --no-setup).
enum class FactStatus : std::uint8_t { kRead, kRefused, kAbsent, kNotApplicable };

// The value's JSON type. A CPU list is a string in the kernel's canonical
// range form ("0-3,8"), so two sources of one set compare as text.
enum class ValueKind : std::uint8_t { kBool, kInt, kString, kCpuList };

struct Fact {
    std::string name;    // dotted and stable (R5), e.g. "device.queue.fua"
    std::string layer;   // "host", "fs", a block device's name, or "config"
    std::string source;  // the path or call it came from (R3)
    FactStatus status = FactStatus::kAbsent;
    int err = 0;         // errno when refused, else 0
    ValueKind kind = ValueKind::kString;
    std::string value;   // canonical text of the value; empty unless read
    std::string unit;    // "bytes", "kB", "pages", ... or empty
    std::string note;    // why a status is what it is, when the source alone does not say
};

std::string_view StatusName(FactStatus status);
bool ParseStatusName(std::string_view text, FactStatus* out);
std::string_view KindName(ValueKind kind);
bool ParseKindName(std::string_view text, ValueKind* out);

// "EACCES" for 13, "E<n>" for an errno this table does not name; and back.
std::string ErrnoName(int err);
bool ParseErrnoName(std::string_view name, int* out);

// The CPUs of a kernel CPU list, ascending; false on text that is not one.
bool ParseCpuList(std::string_view text, std::vector<int>* out);

// "0,1,2,3" or "0-3" or "0-1, 3" -> "0-3" / "0-1,3"; an empty list is "".
// Returns false on text that is not a CPU list.
bool CanonicalCpuList(std::string_view text, std::string* out);

// Marks `f` read with `text` (trimmed), typed by `f.kind`: a bool as
// "true"/"false", an int in decimal ("48K" scaled when the unit is bytes), a
// CPU list canonical. Text the kind does not parse is kept as a string with
// a note and no unit (R4: never coerced), so a JSON int or bool is always one.
void SetReadValue(Fact& f, std::string_view text);

// True when any fact is refused: the tool then exits 2 (the order's §2).
bool AnyRefused(const std::vector<Fact>& facts);

}  // namespace kds::platform::inspect
